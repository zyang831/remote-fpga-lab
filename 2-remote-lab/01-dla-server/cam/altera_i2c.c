/* SPDX-License-Identifier: MIT */
#include "altera_i2c.h"

/* CSR register byte offsets (word index * 4) - altera_avalon_i2c_regs.h */
#define R_TFR_CMD       0x00
#define R_RX_DATA       0x04
#define R_CTRL          0x08
#define R_ISER          0x0c
#define R_ISR           0x10
#define R_STATUS        0x14
#define R_TFR_CMD_LVL   0x18
#define R_RX_DATA_LVL   0x1c
#define R_SCL_LOW       0x20
#define R_SCL_HIGH      0x24
#define R_SDA_HOLD      0x28

#define TFR_CMD_STA     (1u << 9)
#define TFR_CMD_STO     (1u << 8)

#define CTRL_EN         (1u << 0)

#define ISR_TX_READY    (1u << 0)
#define ISR_RX_READY    (1u << 1)
#define ISR_NACK_DET    (1u << 2)
#define ISR_ARBLOST_DET (1u << 3)
#define ISR_RX_OVER     (1u << 4)
#define ISR_CLEARABLE   (ISR_RX_OVER | ISR_ARBLOST_DET | ISR_NACK_DET)

/* HAL constant: scl_hcnt = lcnt + DIFF, scl_lcnt = lcnt - DIFF */
#define DIFF_LCNT_HCNT  60

#define SPIN_MAX        2000000u   /* generous; bus is >=100 kHz */

static inline uint32_t rd(struct altera_i2c *i, uint32_t o) { return mmio_rd(i->csr, o); }
static inline void     wr(struct altera_i2c *i, uint32_t o, uint32_t v) { mmio_wr(i->csr, o, v); }

static void ip_enable(struct altera_i2c *i)  { wr(i, R_CTRL, rd(i, R_CTRL) | CTRL_EN); }
static void ip_disable(struct altera_i2c *i) { wr(i, R_CTRL, rd(i, R_CTRL) & ~CTRL_EN); }
static int  ip_busy(struct altera_i2c *i)    { return rd(i, R_STATUS) & 1u; }

int i2c_init(struct altera_i2c *i2c, struct mmio *csr, uint32_t ip_hz, uint32_t bus_hz)
{
    if (!csr || !ip_hz || bus_hz < 1 || bus_hz > 400000)
        return I2C_BADARG;

    i2c->csr = csr;
    i2c->ip_hz = ip_hz;

    /* lcount = internal_clock / (2 * speed); then split by DIFF (HAL algorithm) */
    uint32_t lcnt = ip_hz / (bus_hz << 1);
    uint32_t scl_hcnt = lcnt + DIFF_LCNT_HCNT;
    uint32_t scl_lcnt = lcnt - DIFF_LCNT_HCNT;
    uint32_t sda_cnt  = scl_lcnt - (scl_lcnt / 2);

    ip_disable(i2c);
    wr(i2c, R_ISER, 0);                       /* no interrupts */
    wr(i2c, R_ISR, ISR_CLEARABLE);            /* clear latched */
    wr(i2c, R_SCL_HIGH, scl_hcnt);
    wr(i2c, R_SCL_LOW,  scl_lcnt);
    wr(i2c, R_SDA_HOLD, sda_cnt);
    return I2C_OK;
}

/* wait for TX FIFO space, push one command byte, return NACK/ARBLOST if flagged */
static int cmd_write(struct altera_i2c *i, uint8_t val, int sta, int sto)
{
    uint32_t spin = SPIN_MAX;
    while (!(rd(i, R_ISR) & ISR_TX_READY))
        if (--spin == 0) return I2C_TIMEOUT;

    wr(i, R_TFR_CMD, val | (sta ? TFR_CMD_STA : 0) | (sto ? TFR_CMD_STO : 0));

    uint32_t isr = rd(i, R_ISR);
    if (isr & ISR_NACK_DET)    return I2C_NACK;
    if (isr & ISR_ARBLOST_DET) return I2C_ARBLOST;
    return I2C_OK;
}

static int rx_drain(struct altera_i2c *i, uint8_t *buf, size_t *n, size_t cap)
{
    while (rd(i, R_RX_DATA_LVL)) {
        if (*n >= cap) break;
        buf[(*n)++] = (uint8_t)rd(i, R_RX_DATA);
    }
    return I2C_OK;
}

static int rx_one(struct altera_i2c *i, uint8_t *out)
{
    uint32_t spin = SPIN_MAX;
    while (rd(i, R_RX_DATA_LVL) == 0)
        if (--spin == 0) return I2C_TIMEOUT;
    *out = (uint8_t)rd(i, R_RX_DATA);
    return I2C_OK;
}

static int wait_idle_disable(struct altera_i2c *i, int st)
{
    uint32_t spin = SPIN_MAX;
    while (ip_busy(i))
        if (--spin == 0) { st = st ? st : I2C_TIMEOUT; break; }
    if (rd(i, R_ISR) & ISR_NACK_DET) st = st ? st : I2C_NACK;
    ip_disable(i);
    return st;
}

/* transmit phase; when stop==0 the caller (write_read) continues with a read */
static int do_tx(struct altera_i2c *i, uint8_t addr7, const uint8_t *buf, size_t n,
                 int restart, int stop)
{
    int st;
    if (!restart) {
        ip_enable(i);
        wr(i, R_ISR, ISR_CLEARABLE);
    }
    st = cmd_write(i, (uint8_t)((addr7 << 1) | 0), restart, 0);
    for (size_t k = 0; k < n && st == I2C_OK; k++) {
        int last = (k == n - 1);
        st = cmd_write(i, buf[k], 0, (last && stop) ? 1 : 0);
    }
    if (stop || st != I2C_OK)
        st = wait_idle_disable(i, st);
    return st;
}

static int do_rx(struct altera_i2c *i, uint8_t addr7, uint8_t *buf, size_t n,
                 int restart, int stop)
{
    int st;
    size_t got = 0, sent = 0;

    if (!n) return I2C_OK;
    if (!restart) {
        ip_enable(i);
        wr(i, R_ISR, ISR_CLEARABLE);
    }
    st = cmd_write(i, (uint8_t)((addr7 << 1) | 1), restart, 0);

    while (sent < n - 1 && st == I2C_OK) {
        st = cmd_write(i, 0, 0, 0);
        sent++;
        if (st == I2C_OK) rx_drain(i, buf, &got, n);
    }
    if (st == I2C_OK)
        st = cmd_write(i, 0, 0, stop ? 1 : 0);   /* last byte */

    while (got < n && st == I2C_OK) {
        uint8_t b;
        st = rx_one(i, &b);
        if (st == I2C_OK) buf[got++] = b;
    }
    if (stop || st != I2C_OK)
        st = wait_idle_disable(i, st);
    return st;
}

int i2c_write(struct altera_i2c *i2c, uint8_t addr7, const uint8_t *buf, size_t n)
{
    return do_tx(i2c, addr7, buf, n, 0, 1);
}

int i2c_read(struct altera_i2c *i2c, uint8_t addr7, uint8_t *buf, size_t n)
{
    return do_rx(i2c, addr7, buf, n, 0, 1);
}

int i2c_write_read(struct altera_i2c *i2c, uint8_t addr7,
                   const uint8_t *tx, size_t txn, uint8_t *rx, size_t rxn)
{
    int st = do_tx(i2c, addr7, tx, txn, 0, 0);   /* no STOP */
    if (st != I2C_OK) { ip_disable(i2c); return st; }
    return do_rx(i2c, addr7, rx, rxn, 1, 1);      /* repeated START, STOP */
}
