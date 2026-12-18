/* SPDX-License-Identifier: MIT */
/*
 * altera_i2c.h - userspace polled driver for the altera_avalon_i2c soft IP
 * (cam_i2c_master in qsys_top.qsys, CSR at CAM_I2C_BASE).
 *
 * Ported from the Quartus HAL
 * ip/altera/eip/altera_avalon_i2c/HAL/src/altera_avalon_i2c.c
 * (polled path only - the reference camera app uses ALT_AVALON_I2C_NO_INTERRUPTS).
 */
#ifndef CAMERA_HPS_ALTERA_I2C_H
#define CAMERA_HPS_ALTERA_I2C_H

#include <stdint.h>
#include <stddef.h>
#include "mmio.h"

enum i2c_status {
    I2C_OK = 0,
    I2C_NACK = -1,
    I2C_ARBLOST = -2,
    I2C_TIMEOUT = -3,
    I2C_BADARG = -4,
};

struct altera_i2c {
    struct mmio *csr;      /* mapped CAM_I2C_BASE window */
    uint32_t ip_hz;        /* IP clock (100 MHz on clk_100) */
};

/* Program SCL_LOW/SCL_HIGH/SDA_HOLD for bus_hz (100000 or 400000). */
int i2c_init(struct altera_i2c *i2c, struct mmio *csr, uint32_t ip_hz, uint32_t bus_hz);

/* 7-bit addr. Each call is one full START..STOP transaction. */
int i2c_write(struct altera_i2c *i2c, uint8_t addr7, const uint8_t *buf, size_t n);
int i2c_read(struct altera_i2c *i2c, uint8_t addr7, uint8_t *buf, size_t n);
/* write tx then repeated-START read rx (the register-read pattern). */
int i2c_write_read(struct altera_i2c *i2c, uint8_t addr7,
                   const uint8_t *tx, size_t txn, uint8_t *rx, size_t rxn);

#endif /* CAMERA_HPS_ALTERA_I2C_H */
