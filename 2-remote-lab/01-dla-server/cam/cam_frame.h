/* SPDX-License-Identifier: MIT */
/*
 * cam_frame.h - raw Bayer frame -> gray8 downsample, shared by cam_video and
 * its host self-check (src/test_cam_frame.c).
 *
 * Input is what the fabric puts in DDR: 1920x1080, one 16-bit little-endian
 * container per pixel, 10-bit value in the low bits (see imx519_modes.h).
 * cam_frame_to_gray8() averages a decim x decim block of whole 2x2 Bayer
 * cells, so the checkerboard cancels; that also discards chroma.
 * cam_frame_to_rgb8() keeps it: the CFA phase was measured on hardware as
 * RGGB (red object in frame drove phase (0,0) from 153.5 to 943.8 while
 * (1,1) fell), so R = (0,0), G = mean of (0,1) and (1,0), B = (1,1).
 */
#ifndef CAMERA_HPS_CAM_FRAME_H
#define CAMERA_HPS_CAM_FRAME_H

#include <stdint.h>
#include <stddef.h>

/* Averages (2*decim)x(2*decim) source pixels per output pixel and scales the
 * 10-bit result to 8 bits. dst must hold (w/(2*decim)) * (h/(2*decim)) bytes. */
static inline void cam_frame_to_gray8(const uint16_t *src, unsigned w, unsigned h,
                                      unsigned decim, uint8_t *dst)
{
    const unsigned blk = 2u * decim;              /* source pixels per output pixel, per axis */
    const unsigned ow = w / blk, oh = h / blk;
    const unsigned n = blk * blk;

    for (unsigned oy = 0; oy < oh; oy++) {
        for (unsigned ox = 0; ox < ow; ox++) {
            uint32_t sum = 0;
            for (unsigned y = 0; y < blk; y++) {
                const uint16_t *row = src + (size_t)(oy * blk + y) * w + ox * blk;
                for (unsigned x = 0; x < blk; x++)
                    sum += row[x] & 0x3FFu;
            }
            dst[oy * ow + ox] = (uint8_t)((sum / n) >> 2);   /* 10-bit -> 8-bit */
        }
    }
}

/* As above but keeping colour: one output RGB pixel per (2*decim)^2 block,
 * each channel averaged over its own CFA phase. dst holds 3 bytes per pixel. */
static inline void cam_frame_to_rgb8(const uint16_t *src, unsigned w, unsigned h,
                                     unsigned decim, uint8_t *dst)
{
    const unsigned blk = 2u * decim;
    const unsigned ow = w / blk, oh = h / blk;
    const unsigned cells = decim * decim;          /* 2x2 cells per output pixel */

    for (unsigned oy = 0; oy < oh; oy++) {
        for (unsigned ox = 0; ox < ow; ox++) {
            uint32_t r = 0, g = 0, b = 0;
            for (unsigned y = 0; y < blk; y += 2) {
                const uint16_t *r0 = src + (size_t)(oy * blk + y) * w + ox * blk;
                const uint16_t *r1 = r0 + w;
                for (unsigned x = 0; x < blk; x += 2) {
                    r += r0[x] & 0x3FFu;                               /* (0,0) */
                    g += (r0[x + 1] & 0x3FFu) + (r1[x] & 0x3FFu);      /* (0,1),(1,0) */
                    b += r1[x + 1] & 0x3FFu;                           /* (1,1) */
                }
            }
            uint8_t *o = dst + 3u * (oy * ow + ox);
            o[0] = (uint8_t)((r / cells) >> 2);
            o[1] = (uint8_t)((g / (2u * cells)) >> 2);
            o[2] = (uint8_t)((b / cells) >> 2);
        }
    }
}

#endif /* CAMERA_HPS_CAM_FRAME_H */
