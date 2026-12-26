//
// ESP32-P4/S31 RISC-V PIE SIMD optimized code
// Based on ESP32-S3 SIMD implementation by Larry Bank (BitBank Software, Inc.)
//
#ifdef ARDUINO_ARCH_ESP32

#include "sdkconfig.h"
#if defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32S31)
	.text
	.align 4

// Convert N pixels of RGBA (RGB8888) to RGB565
//                             A0            A1            A2           A3
// Call as void s3_rgb565(uint8_t *pSrc, uint8_t *pDest, int iCount, bool bBigEndian);
	.global s3_rgb565
    .type   s3_rgb565,@function

s3_rgb565:
  blez a2, .rgb565_done
  addi a2, a2, 7             # process pixels in groups of 8
  andi a2, a2, -8
  esp.xorq q4, q4, q4        # q4 = 0x0000...
  esp.vcmp.eq.s16 q2, q2, q2 # q2 = 0xFFFF... (-1)
  esp.vsub.s16 q3, q4, q2    # q3 = 0x0001... (16-bit 1's)
  li a4, 5
  esp.movx.w.sar a4
  esp.vsl.32 q4, q3          # q4 = 0x0020...
  esp.vsub.s16 q4, q4, q3    # q4 = 0x001F... (5-bit mask for R/B)
.top_rgb565:
  esp.vld.128.ip q0, a0, 16  # load 4 RGBA pixels into Q0
  esp.vld.128.ip q1, a0, 16  # load another 4 RGBA pixels into Q1
  esp.vunzip.16 q0, q1       # deinterleave RG (Q0) and BA (Q1)
  li a4, 10                  # shift right by 10 for green
  esp.movx.w.sar a4
  esp.vmul.u16 q5, q0, q3    # shift green into lower 6 bits of Q5
  li a4, 3                   # shift right by 3 for red and blue
  esp.movx.w.sar a4
  esp.vmul.u16 q6, q0, q3    # shift red into lower 5 bits of Q6
  esp.vmul.u16 q7, q1, q3    # shift blue into lower 5 bits of Q7
  esp.andq q6, q4, q6        # mask off 5 bits of red
  esp.andq q7, q4, q7        # mask off 5 bits of blue
  li a4, 5
  esp.movx.w.sar a4
  esp.vsl.32 q5, q5          # shift green left 5
  li a4, 11
  esp.movx.w.sar a4
  esp.vsl.32 q6, q6          # shift red left 11
  esp.orq q6, q6, q5         # combine red + green
  esp.orq q6, q6, q7         # combine rg + blue
  esp.orq q5, q6, q6         # copy for little-endian output
  beq a3, x0, .rgb565_out    # RGB565 little endian?
  esp.vunzip.8 q6, q5        # swap byte order to big-endian
  esp.vzip.8 q5, q6
.rgb565_out:
  esp.vst.128.ip q5, a1, 16  # store 8 RGB565 pixels
  addi a2, a2, -8
  bne a2, x0, .top_rgb565
.rgb565_done:
  ret
#endif // CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
#endif // ARDUINO_ARCH_ESP32
