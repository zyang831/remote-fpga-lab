/* SPDX-License-Identifier: MIT */
/*
 * imx519.h - Sony IMX519 (ArduCam 16MP) register helpers over altera_i2c.
 * Constants from VVP_MIPI_CSI2_IMX519/software/camera_app/IMX519_reg.h,
 * originally https://github.com/ArduCAM/IMX519_AK7375/blob/main/IMX519/imx519.c
 */
#ifndef CAMERA_HPS_IMX519_H
#define CAMERA_HPS_IMX519_H

#include "altera_i2c.h"

#define IMX519_I2C_ADDR      0x1A       /* 7-bit */
#define AK7375_I2C_ADDR      0x0C       /* 7-bit, VCM autofocus */

#define IMX519_REG_CHIP_ID   0x0016
#define IMX519_CHIP_ID       0x0519

#define IMX519_REG_MODE_SEL  0x0100
#define IMX519_MODE_STANDBY  0x00
#define IMX519_MODE_STREAM   0x01

/* 16-bit register address, big-endian on the wire. */
int imx519_rd8 (struct altera_i2c *i2c, uint16_t reg, uint8_t  *val);
int imx519_rd16(struct altera_i2c *i2c, uint16_t reg, uint16_t *val);
int imx519_wr8 (struct altera_i2c *i2c, uint16_t reg, uint8_t   val);

/* Read chip id; returns I2C_OK and *id on success. */
int imx519_identify(struct altera_i2c *i2c, uint16_t *id);

#endif /* CAMERA_HPS_IMX519_H */
