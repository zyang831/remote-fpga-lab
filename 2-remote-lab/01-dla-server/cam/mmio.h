/* SPDX-License-Identifier: MIT */
/* mmio.h - /dev/mem mmap of FPGA register windows and the DDR frame carveout.
 *
 * The kernel has CONFIG_STRICT_DEVMEM=y but CONFIG_IO_STRICT_DEVMEM off, so
 * /dev/mem can map soft-IP register space (not System RAM) and no-map
 * reserved-memory regions. No kernel driver needed for bring-up.
 */
#ifndef CAMERA_HPS_MMIO_H
#define CAMERA_HPS_MMIO_H

#include <stdint.h>
#include <stddef.h>

struct mmio {
    volatile uint8_t *base;   /* mapped virtual base */
    size_t            len;
    uint32_t          phys;
};

/* Map [phys, phys+len) from /dev/mem. Returns 0 on success, -1 + errno on fail. */
int  mmio_open(struct mmio *m, uint32_t phys, size_t len);
void mmio_close(struct mmio *m);

/* 32-bit register access. `off` is a BYTE offset (Altera CSRs are word-indexed;
 * multiply the datasheet register index by 4 before calling). */
static inline uint32_t mmio_rd(const struct mmio *m, uint32_t off)
{
    return *(volatile uint32_t *)(m->base + off);
}
static inline void mmio_wr(const struct mmio *m, uint32_t off, uint32_t val)
{
    *(volatile uint32_t *)(m->base + off) = val;
}

#endif /* CAMERA_HPS_MMIO_H */
