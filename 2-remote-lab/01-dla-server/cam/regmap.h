/* SPDX-License-Identifier: MIT */
/*
 * regmap.h - HPS-visible address map for the DE25-Nano CoreDLA+camera bitstream
 * (CoreDLA_GHRD_VVP_alt, qsys_top.qsys, Option B mSGDMA capture path).
 *
 * All camera control interfaces hang off the HPS lightweight H2F bridge
 * (subsys_hps.lwhps2fpga -> mm_interconnect_5). CPU physical address =
 * LWH2F window base (0x2000_0000 on Agilex 5) + Platform Designer offset.
 * Offsets verified against qsys_top/qsys_top.html (memory map panel).
 */
#ifndef CAMERA_HPS_REGMAP_H
#define CAMERA_HPS_REGMAP_H

#define LWH2F_BASE            0x20000000u

/* --- CoreDLA (already handled by the coredla runtime + msgdma_userio.ko) --- */
#define DLA_CSR_BASE          (LWH2F_BASE + 0x20000u)  /* 0x2002_0000, 0x800  */
#define CORE_MSGDMA_DESC_BASE (LWH2F_BASE + 0x21000u)  /* 0x2002_1000, 0x20   */
#define CORE_MSGDMA_CSR_BASE  (LWH2F_BASE + 0x21020u)  /* 0x2002_1020, 0x20   */

/* --- camera control blocks (this file's concern) ---
 * Option B (CoreDLA_GHRD_VVP_alt/add_camera_capture_msgdma.tcl): the licensed
 * VVP ISP (demosaic/pip_conv/VFB) was dropped. Raw CSI-2 Bayer goes straight
 * to DDR via a plain mSGDMA (cam_msgdma) in Streaming-to-Memory-Mapped mode.
 */
#define CSI2_RX_BASE          (LWH2F_BASE + 0x22000u)  /* 0x2002_2000, 0x1000 : csi2_rx Avalon-MM control  */
#define CAM_MSGDMA_BASE        (LWH2F_BASE + 0x23000u)  /* 0x2002_3000, 0x1000 : cam_msgdma desc+csr */
#define MIPI_DPHY_BASE        (LWH2F_BASE + 0x24000u)  /* 0x2002_4000, 0x1000 : mipi_dphy AXI4-Lite        */
#define CAM_I2C_BASE          (LWH2F_BASE + 0x25000u)  /* 0x2002_5000, 0x40   : altera_avalon_i2c CSR      */

/* cam_msgdma register windows, relative to CAM_MSGDMA_BASE
 * (rebuild_camera_capture.tcl: descriptor_slave baseAddress 0x23000, csr
 * baseAddress 0x23020 -- Extended Descriptor Format, 0x20 bytes, same layout
 * as coredla_msgdma / Intel's msgdma_ext_desc_t in fpga_dma_internal.h). */
#define CAM_MSGDMA_DESC_OFF   0x000u   /* 0x2002_3000, 0x20 : descriptor slave */
#define CAM_MSGDMA_CSR_OFF    0x020u   /* 0x2002_3020, 0x14 : CSR              */

/* --- camera frame ring in HPS LPDDR4 ---
 * edge-ai-demo: moved from the reference 0xAC000000 (which needs a
 * reserved-memory node or mem=704M; that 619 MB layout makes dwc2 take SMMU
 * faults with a USB webcam attached) into the middle of the DLA's own
 * 0xB0000000-0xBFFFFFFF window, outside Linux's mem=768M. The DLA runtime
 * allocates intermediates bottom-up (3.6 MB) and graph buffers top-down
 * (<= 52 MB for every model in models/), leaving 0xB4000000-0xB7FFFFFF free.
 * ponytail: nothing enforces that; if a model's configFilterBuffer ever tops
 * ~130 MB (compile log) the DLA will overwrite frames, then shrink
 * dla_mmd_get_ddr_size_per_instance to 192 MB and move the ring to 0xBC000000. */
#define CAM_FRAME_PHYS        0xB4000000u
#define CAM_FRAME_SIZE        0x04000000u   /* 64 MiB */

#endif /* CAMERA_HPS_REGMAP_H */
