/* SPDX-License-Identifier: MIT */
#include "cam_msgdma.h"
#include "regmap.h"

#include <unistd.h>

int cam_msgdma_open(struct cam_msgdma *d)
{
    return mmio_open(&d->win, CAM_MSGDMA_BASE, 0x1000);
}

void cam_msgdma_close(struct cam_msgdma *d)
{
    mmio_close(&d->win);
}

static inline void desc_wr(const struct cam_msgdma *d, uint32_t off, uint32_t val)
{
    mmio_wr(&d->win, CAM_MSGDMA_DESC_OFF + off, val);
}
static inline uint32_t csr_rd(const struct cam_msgdma *d, uint32_t off)
{
    return mmio_rd(&d->win, CAM_MSGDMA_CSR_OFF + off);
}
static inline void csr_wr(const struct cam_msgdma *d, uint32_t off, uint32_t val)
{
    mmio_wr(&d->win, CAM_MSGDMA_CSR_OFF + off, val);
}

void cam_msgdma_reset(struct cam_msgdma *d)
{
    csr_wr(d, MSGDMA_CSR_CONTROL, MSGDMA_CONTROL_RESET_DISPATCHER);
    /* status.resetting clears once the reset completes */
    for (int i = 0; i < 10000 && (csr_rd(d, MSGDMA_CSR_STATUS) & MSGDMA_STATUS_RESETTING); i++)
        ;
    csr_wr(d, MSGDMA_CSR_CONTROL, 0);
}

void cam_msgdma_start_frame(struct cam_msgdma *d, uint32_t wr_phys, uint32_t max_len)
{
    desc_wr(d, MSGDMA_DESC_RD_ADDRESS, 0);
    desc_wr(d, MSGDMA_DESC_WR_ADDRESS, wr_phys);
    desc_wr(d, MSGDMA_DESC_LEN, max_len);
    /* wr_burst (bits 31:24) must match the IP's MAX_BURST_COUNT (16 words of
     * 256 bits = 512-byte DDR bursts); it is only honoured because the IP is
     * now generated with BURST_ENABLE=1. rd_burst is unused on a stream sink. */
    desc_wr(d, MSGDMA_DESC_SEQ_BURST, (16u << 24) | (1u << 16));
    desc_wr(d, MSGDMA_DESC_STRIDE, (1u << 16) | 1u);            /* rd_stride=wr_stride=1 (STRIDE_ENABLE=0) */
    desc_wr(d, MSGDMA_DESC_RD_ADDRESS_EXT, 0);
    desc_wr(d, MSGDMA_DESC_WR_ADDRESS_EXT, 0);
    /* No end_on_eop: in CSI-2 every video *line* is its own packet, so tlast
     * lands at each line end, not the frame end -- with end_on_eop the
     * descriptor completed after a single 3840-byte line. Run to the max_len
     * cap instead, which is exactly one frame. */
    desc_wr(d, MSGDMA_DESC_CONTROL, MSGDMA_CTRL_GO);
}

int cam_msgdma_wait_frame(struct cam_msgdma *d, unsigned timeout_ms)
{
    for (unsigned waited = 0; waited < timeout_ms; waited++) {
        uint32_t st = csr_rd(d, MSGDMA_CSR_STATUS);
        if (st & (MSGDMA_STATUS_STOPPED_ON_ERROR | MSGDMA_STATUS_STOPPED_ON_EARLY_TERM))
            return -2;
        /* The dispatcher pops the descriptor (desc_buf_empty=1) before it
         * raises busy, so polling for "idle" straight after go reports a
         * completion that never happened -- give it a few ms to start. */
        if (waited > 2 && !(st & MSGDMA_STATUS_BUSY))
            return 0;
        usleep(1000);
    }
    return -1;
}

int cam_msgdma_capture_frame(struct cam_msgdma *d, uint32_t ddr_phys, uint32_t max_len,
                              unsigned timeout_ms)
{
    cam_msgdma_start_frame(d, ddr_phys, max_len);
    return cam_msgdma_wait_frame(d, timeout_ms);
}
