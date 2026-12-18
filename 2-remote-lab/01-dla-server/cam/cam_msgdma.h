/* SPDX-License-Identifier: MIT */
/*
 * cam_msgdma.h - userspace driver for the `cam_msgdma` Altera mSGDMA
 * instance (Streaming-to-Memory-Mapped, Extended Descriptor Format,
 * response port disabled) added by
 * ../../CoreDLA_GHRD_VVP_alt/rebuild_camera_capture.tcl.
 *
 * Register layout matches Intel's own msgdma_ext_desc_t / msgdma_csr_t
 * (coredla_work/runtime_de25nano/coredla_device/mmd/dcp_a10_pac/host/
 * fpga_dma_internal.h) -- confirmed against this design by the 0x20-byte
 * gap between the descriptor slave (baseAddress 0x23000) and the csr
 * (baseAddress 0x23020) in rebuild_camera_capture.tcl.
 *
 * One descriptor per frame: write_address = destination in DDR, length =
 * frame_bytes, and end_on_eop deliberately OFF -- CSI-2 puts each video line
 * in its own packet, so tlast marks a line boundary, not the frame end, and
 * end_on_eop stopped the transfer after one 3840-byte line. The length cap is
 * therefore what ends the transfer. No interrupt is wired for cam_msgdma
 * (see CAM_MSGDMA_BASE comment in regmap.h) -- poll the CSR status word.
 */
#ifndef CAMERA_HPS_CAM_MSGDMA_H
#define CAMERA_HPS_CAM_MSGDMA_H

#include <stdint.h>
#include "mmio.h"

/* --- descriptor slave, offset CAM_MSGDMA_DESC_OFF, Extended Descriptor Format --- */
#define MSGDMA_DESC_RD_ADDRESS      0x00u  /* unused (no read side on a stream sink) */
#define MSGDMA_DESC_WR_ADDRESS      0x04u
#define MSGDMA_DESC_LEN             0x08u
#define MSGDMA_DESC_SEQ_BURST       0x0Cu  /* seq_num:16, rd_burst:8, wr_burst:8 */
#define MSGDMA_DESC_STRIDE          0x10u  /* rd_stride:16, wr_stride:16 */
#define MSGDMA_DESC_RD_ADDRESS_EXT  0x14u
#define MSGDMA_DESC_WR_ADDRESS_EXT  0x18u
#define MSGDMA_DESC_CONTROL         0x1Cu

/* control word bits (msgdma_desc_ctrl_t) */
#define MSGDMA_CTRL_GENERATE_SOP    (1u << 8)
#define MSGDMA_CTRL_GENERATE_EOP    (1u << 9)
#define MSGDMA_CTRL_PARK_READS      (1u << 10)
#define MSGDMA_CTRL_PARK_WRITES     (1u << 11)
#define MSGDMA_CTRL_END_ON_EOP      (1u << 12)
#define MSGDMA_CTRL_TRANSFER_IRQ_EN (1u << 14)
#define MSGDMA_CTRL_EARLY_TERM_IRQ_EN (1u << 15)
#define MSGDMA_CTRL_EARLY_DONE_EN   (1u << 24)
#define MSGDMA_CTRL_GO              (1u << 31)

/* --- csr, offset CAM_MSGDMA_CSR_OFF --- */
#define MSGDMA_CSR_STATUS           0x00u
#define MSGDMA_CSR_CONTROL          0x04u
#define MSGDMA_CSR_FILL_LEVEL       0x08u
#define MSGDMA_CSR_RESP_LEVEL       0x0Cu  /* rsp_fill_level:16 -- RESPONSE_PORT disabled, stays 0 */
#define MSGDMA_CSR_SEQ_NUM          0x10u

#define MSGDMA_STATUS_BUSY               (1u << 0)
#define MSGDMA_STATUS_DESC_BUF_EMPTY     (1u << 1)
#define MSGDMA_STATUS_DESC_BUF_FULL      (1u << 2)
#define MSGDMA_STATUS_STOPPED            (1u << 5)
#define MSGDMA_STATUS_RESETTING          (1u << 6)
#define MSGDMA_STATUS_STOPPED_ON_ERROR   (1u << 7)
#define MSGDMA_STATUS_STOPPED_ON_EARLY_TERM (1u << 8)
#define MSGDMA_STATUS_IRQ                (1u << 9)  /* write 1 to clear */

#define MSGDMA_CONTROL_STOP_DISPATCHER   (1u << 0)
#define MSGDMA_CONTROL_RESET_DISPATCHER  (1u << 1)
#define MSGDMA_CONTROL_STOP_ON_ERROR     (1u << 2)
#define MSGDMA_CONTROL_STOP_ON_EARLY_TERM (1u << 3)
#define MSGDMA_CONTROL_GLOBAL_INTR_EN    (1u << 4)

struct cam_msgdma {
    struct mmio win;   /* mapped CAM_MSGDMA_BASE, 0x1000 */
};

int  cam_msgdma_open(struct cam_msgdma *d);
void cam_msgdma_close(struct cam_msgdma *d);

/* Reset the dispatcher (clears any prior stuck/errored state). */
void cam_msgdma_reset(struct cam_msgdma *d);

/* Program and start one descriptor: wr_phys must fit in 32 bits (DDR carveout
 * is inside the low 4 GiB), max_len is the frame size and is what ends the
 * transfer (end_on_eop is off -- see the file header). */
void cam_msgdma_start_frame(struct cam_msgdma *d, uint32_t wr_phys, uint32_t max_len);

/* Poll until the descriptor completes (desc_buf_empty && !busy) or timeout.
 * Returns 0 on completion, -1 on timeout, -2 if stopped_on_error/early_term. */
int cam_msgdma_wait_frame(struct cam_msgdma *d, unsigned timeout_ms);

/* Capture exactly one frame into [ddr_phys, ddr_phys+max_len): start + wait.
 * Returns 0 on success, matches cam_msgdma_wait_frame() otherwise. */
int cam_msgdma_capture_frame(struct cam_msgdma *d, uint32_t ddr_phys, uint32_t max_len,
                              unsigned timeout_ms);

#endif /* CAMERA_HPS_CAM_MSGDMA_H */
