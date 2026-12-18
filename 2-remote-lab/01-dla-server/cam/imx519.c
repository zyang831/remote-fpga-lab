/* SPDX-License-Identifier: MIT */
#include "imx519.h"

int imx519_rd8(struct altera_i2c *i2c, uint16_t reg, uint8_t *val)
{
    uint8_t tx[2] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xff) };
    return i2c_write_read(i2c, IMX519_I2C_ADDR, tx, 2, val, 1);
}

int imx519_rd16(struct altera_i2c *i2c, uint16_t reg, uint16_t *val)
{
    uint8_t tx[2] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xff) };
    uint8_t rx[2];
    int st = i2c_write_read(i2c, IMX519_I2C_ADDR, tx, 2, rx, 2);
    if (st == I2C_OK)
        *val = (uint16_t)((rx[0] << 8) | rx[1]);   /* big-endian */
    return st;
}

int imx519_wr8(struct altera_i2c *i2c, uint16_t reg, uint8_t val)
{
    uint8_t tx[3] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xff), val };
    return i2c_write(i2c, IMX519_I2C_ADDR, tx, 3);
}

int imx519_identify(struct altera_i2c *i2c, uint16_t *id)
{
    return imx519_rd16(i2c, IMX519_REG_CHIP_ID, id);
}
