#include "mp3_decoder.h"

static const uint8_t m_DQ_FRACBITS_OUT = 25;  // number of fraction bits in output of dequant
static const uint8_t m_CSHIFT = 12;           // coefficients have 12 leading sign bits for early-terminating mulitplies

static const uint32_t m_COS0_0 = 0x4013c251;  /* Q31 */
static const uint32_t m_COS0_1 = 0x40b345bd;  /* Q31 */
static const uint32_t m_COS0_2 = 0x41fa2d6d;  /* Q31 */
static const uint32_t m_COS0_3 = 0x43f93421;  /* Q31 */
static const uint32_t m_COS0_4 = 0x46cc1bc4;  /* Q31 */
static const uint32_t m_COS0_5 = 0x4a9d9cf0;  /* Q31 */
static const uint32_t m_COS0_6 = 0x4fae3711;  /* Q31 */
static const uint32_t m_COS0_7 = 0x56601ea7;  /* Q31 */
static const uint32_t m_COS0_8 = 0x5f4cf6eb;  /* Q31 */
static const uint32_t m_COS0_9 = 0x6b6fcf26;  /* Q31 */
static const uint32_t m_COS0_10 = 0x7c7d1db3; /* Q31 */
static const uint32_t m_COS0_11 = 0x4ad81a97; /* Q30 */
static const uint32_t m_COS0_12 = 0x5efc8d96; /* Q30 */
static const uint32_t m_COS0_13 = 0x41d95790; /* Q29 */
static const uint32_t m_COS0_14 = 0x6d0b20cf; /* Q29 */
static const uint32_t m_COS0_15 = 0x518522fb; /* Q27 */
static const uint32_t m_COS1_0 = 0x404f4672;  /* Q31 */
static const uint32_t m_COS1_1 = 0x42e13c10;  /* Q31 */
static const uint32_t m_COS1_2 = 0x48919f44;  /* Q31 */
static const uint32_t m_COS1_3 = 0x52cb0e63;  /* Q31 */
static const uint32_t m_COS1_4 = 0x64e2402e;  /* Q31 */
static const uint32_t m_COS1_5 = 0x43e224a9;  /* Q30 */
static const uint32_t m_COS1_6 = 0x6e3c92c1;  /* Q30 */
static const uint32_t m_COS1_7 = 0x519e4e04;  /* Q28 */
static const uint32_t m_COS2_0 = 0x4140fb46;  /* Q31 */
static const uint32_t m_COS2_1 = 0x4cf8de88;  /* Q31 */
static const uint32_t m_COS2_2 = 0x73326bbf;  /* Q31 */
static const uint32_t m_COS2_3 = 0x52036742;  /* Q29 */
static const uint32_t m_COS3_0 = 0x4545e9ef;  /* Q31 */
static const uint32_t m_COS3_1 = 0x539eba45;  /* Q30 */
static const uint32_t m_COS4_0 = 0x5a82799a;  /* Q31 */

static const uint32_t polyCoef[264] = {
    /* shuffled vs. original from 0, 1, ... 15 to 0, 15, 2, 13, ... 14, 1 */
    0x00000000,
    0x00000074,
    0x00000354,
    0x0000072c,
    0x00001fd4,
    0x00005084,
    0x000066b8,
    0x000249c4,
    0x00049478,
    0xfffdb63c,
    0x000066b8,
    0xffffaf7c,
    0x00001fd4,
    0xfffff8d4,
    0x00000354,
    0xffffff8c,
    0xfffffffc,
    0x00000068,
    0x00000368,
    0x00000644,
    0x00001f40,
    0x00004ad0,
    0x00005d1c,
    0x00022ce0,
    0x000493c0,
    0xfffd9960,
    0x00006f78,
    0xffffa9cc,
    0x0000203c,
    0xfffff7e4,
    0x00000340,
    0xffffff84,
    0xfffffffc,
    0x00000060,
    0x00000378,
    0x0000056c,
    0x00001e80,
    0x00004524,
    0x000052a0,
    0x00020ffc,
    0x000491a0,
    0xfffd7ca0,
    0x00007760,
    0xffffa424,
    0x00002080,
    0xfffff6ec,
    0x00000328,
    0xffffff74,
    0xfffffffc,
    0x00000054,
    0x00000384,
    0x00000498,
    0x00001d94,
    0x00003f7c,
    0x00004744,
    0x0001f32c,
    0x00048e18,
    0xfffd6008,
    0x00007e70,
    0xffff9e8c,
    0x0000209c,
    0xfffff5ec,
    0x00000310,
    0xffffff68,
    0xfffffffc,
    0x0000004c,
    0x0000038c,
    0x000003d0,
    0x00001c78,
    0x000039e4,
    0x00003b00,
    0x0001d680,
    0x00048924,
    0xfffd43ac,
    0x000084b0,
    0xffff990c,
    0x00002094,
    0xfffff4e4,
    0x000002f8,
    0xffffff5c,
    0xfffffffc,
    0x00000044,
    0x00000390,
    0x00000314,
    0x00001b2c,
    0x0000345c,
    0x00002ddc,
    0x0001ba04,
    0x000482d0,
    0xfffd279c,
    0x00008a20,
    0xffff93a4,
    0x0000206c,
    0xfffff3d4,
    0x000002dc,
    0xffffff4c,
    0xfffffffc,
    0x00000040,
    0x00000390,
    0x00000264,
    0x000019b0,
    0x00002ef0,
    0x00001fd4,
    0x00019dc8,
    0x00047b1c,
    0xfffd0be8,
    0x00008ecc,
    0xffff8e64,
    0x00002024,
    0xfffff2c0,
    0x000002c0,
    0xffffff3c,
    0xfffffff8,
    0x00000038,
    0x0000038c,
    0x000001bc,
    0x000017fc,
    0x0000299c,
    0x000010e8,
    0x000181d8,
    0x0004720c,
    0xfffcf09c,
    0x000092b4,
    0xffff894c,
    0x00001fc0,
    0xfffff1a4,
    0x000002a4,
    0xffffff2c,
    0xfffffff8,
    0x00000034,
    0x00000380,
    0x00000120,
    0x00001618,
    0x00002468,
    0x00000118,
    0x00016644,
    0x000467a4,
    0xfffcd5cc,
    0x000095e0,
    0xffff8468,
    0x00001f44,
    0xfffff084,
    0x00000284,
    0xffffff18,
    0xfffffff8,
    0x0000002c,
    0x00000374,
    0x00000090,
    0x00001400,
    0x00001f58,
    0xfffff068,
    0x00014b14,
    0x00045bf0,
    0xfffcbb88,
    0x00009858,
    0xffff7fbc,
    0x00001ea8,
    0xffffef60,
    0x00000268,
    0xffffff04,
    0xfffffff8,
    0x00000028,
    0x0000035c,
    0x00000008,
    0x000011ac,
    0x00001a70,
    0xffffded8,
    0x00013058,
    0x00044ef8,
    0xfffca1d8,
    0x00009a1c,
    0xffff7b54,
    0x00001dfc,
    0xffffee3c,
    0x0000024c,
    0xfffffef0,
    0xfffffff4,
    0x00000024,
    0x00000340,
    0xffffff8c,
    0x00000f28,
    0x000015b0,
    0xffffcc70,
    0x0001161c,
    0x000440bc,
    0xfffc88d8,
    0x00009b3c,
    0xffff7734,
    0x00001d38,
    0xffffed18,
    0x0000022c,
    0xfffffedc,
    0xfffffff4,
    0x00000020,
    0x00000320,
    0xffffff1c,
    0x00000c68,
    0x0000111c,
    0xffffb92c,
    0x0000fc6c,
    0x00043150,
    0xfffc708c,
    0x00009bb8,
    0xffff7368,
    0x00001c64,
    0xffffebf4,
    0x00000210,
    0xfffffec4,
    0xfffffff0,
    0x0000001c,
    0x000002f4,
    0xfffffeb4,
    0x00000974,
    0x00000cb8,
    0xffffa518,
    0x0000e350,
    0x000420b4,
    0xfffc5908,
    0x00009b9c,
    0xffff6ff4,
    0x00001b7c,
    0xffffead0,
    0x000001f4,
    0xfffffeac,
    0xfffffff0,
    0x0000001c,
    0x000002c4,
    0xfffffe58,
    0x00000648,
    0x00000884,
    0xffff9038,
    0x0000cad0,
    0x00040ef8,
    0xfffc425c,
    0x00009af0,
    0xffff6ce0,
    0x00001a88,
    0xffffe9b0,
    0x000001d4,
    0xfffffe94,
    0xffffffec,
    0x00000018,
    0x0000028c,
    0xfffffe04,
    0x000002e4,
    0x00000480,
    0xffff7a90,
    0x0000b2fc,
    0x0003fc28,
    0xfffc2c90,
    0x000099b8,
    0xffff6a3c,
    0x00001988,
    0xffffe898,
    0x000001bc,
    0xfffffe7c,
    0x000001a0,
    0x0000187c,
    0x000097fc,
    0x0003e84c,
    0xffff6424,
    0xffffff4c,
    0x00000248,
    0xffffffec,
};

static const uint32_t m_dcttab[48] = {
    // faster in ROM
    /* first pass */
    m_COS0_0,
    m_COS0_15,
    m_COS1_0, /* 31, 27, 31 */
    m_COS0_1,
    m_COS0_14,
    m_COS1_1, /* 31, 29, 31 */
    m_COS0_2,
    m_COS0_13,
    m_COS1_2, /* 31, 29, 31 */
    m_COS0_3,
    m_COS0_12,
    m_COS1_3, /* 31, 30, 31 */
    m_COS0_4,
    m_COS0_11,
    m_COS1_4, /* 31, 30, 31 */
    m_COS0_5,
    m_COS0_10,
    m_COS1_5, /* 31, 31, 30 */
    m_COS0_6,
    m_COS0_9,
    m_COS1_6, /* 31, 31, 30 */
    m_COS0_7,
    m_COS0_8,
    m_COS1_7, /* 31, 31, 28 */
              /* second pass */
    m_COS2_0,
    m_COS2_3,
    m_COS3_0, /* 31, 29, 31 */
    m_COS2_1,
    m_COS2_2,
    m_COS3_1, /* 31, 31, 30 */
    -m_COS2_0,
    -m_COS2_3,
    m_COS3_0, /* 31, 29, 31 */
    -m_COS2_1,
    -m_COS2_2,
    m_COS3_1, /* 31, 31, 30 */
    m_COS2_0,
    m_COS2_3,
    m_COS3_0, /* 31, 29, 31 */
    m_COS2_1,
    m_COS2_2,
    m_COS3_1, /* 31, 31, 30 */
    -m_COS2_0,
    -m_COS2_3,
    m_COS3_0, /* 31, 29, 31 */
    -m_COS2_1,
    -m_COS2_2,
    m_COS3_1, /* 31, 31, 30 */
};

static const uint8_t FDCT32s1s2[16] = {5, 3, 3, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 4};

int32_t MP3Decoder::Subband(int16_t* pcmBuf)
{
  if (!pcmBuf || !m_MP3DecInfo || !m_IMDCTInfo || !m_SubbandInfo)
    return -1;

  int32_t* const vbuf = m_SubbandInfo->vbuf;
  int32_t vindex = m_SubbandInfo->vindex;
  const int32_t gb0 = m_IMDCTInfo->gb[0];

  if (m_MP3DecInfo->nChans == 2)
  {
    const int32_t gb1 = m_IMDCTInfo->gb[1];
    for (int32_t b = 0; b < m_BLOCK_SIZE; b++)
    {
      const int32_t odd = b & 0x01;
      FDCT32(m_IMDCTInfo->outBuf[0][b], vbuf, vindex, odd, gb0);
      FDCT32(m_IMDCTInfo->outBuf[1][b], vbuf + 32, vindex, odd, gb1);
      PolyphaseStereo(pcmBuf, vbuf + vindex + m_VBUF_LENGTH * odd, polyCoef);
      vindex = (vindex - odd) & 7;
      pcmBuf += (2 * m_NBANDS);
    }
  }
  else
  {
    for (int32_t b = 0; b < m_BLOCK_SIZE; b++)
    {
      const int32_t odd = b & 0x01;
      FDCT32(m_IMDCTInfo->outBuf[0][b], vbuf, vindex, odd, gb0);
      PolyphaseMono(pcmBuf, vbuf + vindex + m_VBUF_LENGTH * odd, polyCoef);
      vindex = (vindex - odd) & 7;
      pcmBuf += m_NBANDS;
    }
  }

  m_SubbandInfo->vindex = vindex;
  return 0;
}

#undef D32FP
#define D32FP(idx, s1, s2)                                                             \
  do                                                                                   \
  {                                                                                    \
    a0 = buf[idx];                                                                     \
    a3 = buf[31 - (idx)];                                                              \
    a1 = buf[15 - (idx)];                                                              \
    a2 = buf[16 + (idx)];                                                              \
    b0 = a0 + a3;                                                                      \
    b3 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr++), a0 - a3), 1);                 \
    b1 = a1 + a2;                                                                      \
    b2 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr++), a1 - a2), (s1));              \
    buf[idx] = b0 + b1;                                                                \
    buf[15 - (idx)] = shl32(MULSHIFT32(static_cast<int32_t>(*cptr), b0 - b1), (s2));   \
    buf[16 + (idx)] = b2 + b3;                                                         \
    buf[31 - (idx)] = shl32(MULSHIFT32(static_cast<int32_t>(*cptr++), b3 - b2), (s2)); \
  } while (0)

void MP3Decoder::FDCT32(int32_t* buf, int32_t* dest, int32_t offset, int32_t oddBlock, int32_t gb)
{
  int32_t i, s, tmp, es;
  const uint32_t* cptr = m_dcttab;
  const int32_t cos4_0 = static_cast<int32_t>(m_COS4_0);
  int32_t a0, a1, a2, a3, a4, a5, a6, a7;
  int32_t b0, b1, b2, b3, b4, b5, b6, b7;
  int32_t* d;

  es = 0;
  if (gb < 6)
  {
    es = 6 - gb;
    if (es > 31)
      es = 31;
    for (i = 0; i < 32; i++)
      buf[i] >>= es;
  }

  /* first pass */
#pragma GCC unroll 8
  for (i = 0; i < 8; i++)
  {
    D32FP(i, FDCT32s1s2[0 + i], FDCT32s1s2[8 + i]);
  }

  /* second pass */
  for (i = 4; i > 0; i--)
  {
    a0 = buf[0];
    a7 = buf[7];
    a3 = buf[3];
    a4 = buf[4];
    b0 = a0 + a7;
    b7 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr++), a0 - a7), 1);
    b3 = a3 + a4;
    b4 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr++), a3 - a4), 3);
    a0 = b0 + b3;
    a3 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr), b0 - b3), 1);
    a4 = b4 + b7;
    a7 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr++), b7 - b4), 1);

    a1 = buf[1];
    a6 = buf[6];
    a2 = buf[2];
    a5 = buf[5];
    b1 = a1 + a6;
    b6 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr++), a1 - a6), 1);
    b2 = a2 + a5;
    b5 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr++), a2 - a5), 1);
    a1 = b1 + b2;
    a2 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr), b1 - b2), 2);
    a5 = b5 + b6;
    a6 = shl32(MULSHIFT32(static_cast<int32_t>(*cptr++), b6 - b5), 2);

    b0 = a0 + a1;
    b1 = shl32(MULSHIFT32(cos4_0, a0 - a1), 1);
    b2 = a2 + a3;
    b3 = shl32(MULSHIFT32(cos4_0, a3 - a2), 1);
    buf[0] = b0;
    buf[1] = b1;
    buf[2] = b2 + b3;
    buf[3] = b3;

    b4 = a4 + a5;
    b5 = shl32(MULSHIFT32(cos4_0, a4 - a5), 1);
    b6 = a6 + a7;
    b7 = shl32(MULSHIFT32(cos4_0, a7 - a6), 1);
    b6 += b7;
    buf[4] = b4 + b6;
    buf[5] = b5 + b7;
    buf[6] = b5 + b6;
    buf[7] = b7;

    buf += 8;
  }
  buf -= 32;

  /* sample 0 - always delayed one block */
  d = dest + 64 * 16 + ((offset - oddBlock) & 7) + (oddBlock ? 0 : m_VBUF_LENGTH);
  s = buf[0];
  d[0] = d[8] = s;

  /* samples 16 to 31 */
  d = dest + offset + (oddBlock ? m_VBUF_LENGTH : 0);
  s = buf[1];
  d[0] = d[8] = s;
  d += 64;

  tmp = buf[25] + buf[29];
  s = buf[17] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[9] + buf[13];
  d[0] = d[8] = s;
  d += 64;
  s = buf[21] + tmp;
  d[0] = d[8] = s;
  d += 64;

  tmp = buf[29] + buf[27];
  s = buf[5];
  d[0] = d[8] = s;
  d += 64;
  s = buf[21] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[13] + buf[11];
  d[0] = d[8] = s;
  d += 64;
  s = buf[19] + tmp;
  d[0] = d[8] = s;
  d += 64;

  tmp = buf[27] + buf[31];
  s = buf[3];
  d[0] = d[8] = s;
  d += 64;
  s = buf[19] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[11] + buf[15];
  d[0] = d[8] = s;
  d += 64;
  s = buf[23] + tmp;
  d[0] = d[8] = s;
  d += 64;

  tmp = buf[31];
  s = buf[7];
  d[0] = d[8] = s;
  d += 64;
  s = buf[23] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[15];
  d[0] = d[8] = s;
  d += 64;
  s = tmp;
  d[0] = d[8] = s;

  /* samples 16 to 1 */
  d = dest + 16 + ((offset - oddBlock) & 7) + (oddBlock ? 0 : m_VBUF_LENGTH);
  s = buf[1];
  d[0] = d[8] = s;
  d += 64;

  tmp = buf[30] + buf[25];
  s = buf[17] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[14] + buf[9];
  d[0] = d[8] = s;
  d += 64;
  s = buf[22] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[6];
  d[0] = d[8] = s;
  d += 64;

  tmp = buf[26] + buf[30];
  s = buf[22] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[10] + buf[14];
  d[0] = d[8] = s;
  d += 64;
  s = buf[18] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[2];
  d[0] = d[8] = s;
  d += 64;

  tmp = buf[28] + buf[26];
  s = buf[18] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[12] + buf[10];
  d[0] = d[8] = s;
  d += 64;
  s = buf[20] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[4];
  d[0] = d[8] = s;
  d += 64;

  tmp = buf[24] + buf[28];
  s = buf[20] + tmp;
  d[0] = d[8] = s;
  d += 64;
  s = buf[8] + buf[12];
  d[0] = d[8] = s;
  d += 64;
  s = buf[16] + tmp;
  d[0] = d[8] = s;

  if (es)
  {
    const int32_t clipBits = 31 - es;
    d = dest + 64 * 16 + ((offset - oddBlock) & 7) + (oddBlock ? 0 : m_VBUF_LENGTH);
    s = clip2n(d[0], clipBits);
    d[0] = d[8] = shl32(s, es);

    d = dest + offset + (oddBlock ? m_VBUF_LENGTH : 0);
    for (i = 16; i <= 31; i++)
    {
      s = clip2n(d[0], clipBits);
      d[0] = d[8] = shl32(s, es);
      d += 64;
    }

    d = dest + 16 + ((offset - oddBlock) & 7) + (oddBlock ? 0 : m_VBUF_LENGTH);
    for (i = 15; i >= 0; i--)
    {
      s = clip2n(d[0], clipBits);
      d[0] = d[8] = shl32(s, es);
      d += 64;
    }
  }
}

void MP3Decoder::PolyphaseMono(int16_t* pcm, int32_t* vbuf, const uint32_t* coefBase)
{
  constexpr int32_t polyShift = 32 - m_CSHIFT;
  constexpr int32_t clipFracBits = m_DQ_FRACBITS_OUT - 2 - 2 - 15;
  constexpr int32_t totalShift = polyShift + clipFracBits;
  constexpr int64_t rndVal = 1LL << (totalShift - 1);

  int64_t sum1L, sum2L;
  const uint32_t* __restrict coef = coefBase;
  const int32_t* __restrict vb1 = vbuf;

  /* special case, output sample 0 */
  sum1L = rndVal;
#pragma GCC unroll 8
  for (int32_t j = 0; j < 8; j++)
  {
    const int32_t c1 = static_cast<int32_t>(*coef++);
    const int32_t c2 = static_cast<int32_t>(*coef++);
    sum1L = MADD64(sum1L, vb1[j], c1);
    sum1L = MADD64(sum1L, vb1[23 - j], -c2);
  }
  pcm[0] = ClipToShort(static_cast<int32_t>(SAR64(sum1L, totalShift)));

  /* special case, output sample 16 */
  coef = coefBase + 256;
  vb1 = vbuf + 64 * 16;
  sum1L = rndVal;
#pragma GCC unroll 8
  for (int32_t j = 0; j < 8; j++)
  {
    const int32_t c1 = static_cast<int32_t>(*coef++);
    sum1L = MADD64(sum1L, vb1[j], c1);
  }
  pcm[16] = ClipToShort(static_cast<int32_t>(SAR64(sum1L, totalShift)));

  /* main convolution loop: sum1L = samples 1..15, sum2L = samples 31..17 */
  coef = coefBase + 16;
  vb1 = vbuf + 64;
  pcm++;

  for (int32_t i = 15; i > 0; i--)
  {
    sum1L = sum2L = rndVal;
#pragma GCC unroll 8
    for (int32_t j = 0; j < 8; j++)
    {
      const int32_t c1 = static_cast<int32_t>(*coef++);
      const int32_t c2 = static_cast<int32_t>(*coef++);
      const int32_t vLo = vb1[j];
      const int32_t vHi = vb1[23 - j];
      sum1L = MADD64(sum1L, vLo, c1);
      sum2L = MADD64(sum2L, vLo, c2);
      sum1L = MADD64(sum1L, vHi, -c2);
      sum2L = MADD64(sum2L, vHi, c1);
    }
    vb1 += 64;
    pcm[0] = ClipToShort(static_cast<int32_t>(SAR64(sum1L, totalShift)));
    pcm[2 * i] = ClipToShort(static_cast<int32_t>(SAR64(sum2L, totalShift)));
    pcm++;
  }
}

void MP3Decoder::PolyphaseStereo(int16_t* pcm, int32_t* vbuf, const uint32_t* coefBase)
{
  constexpr int32_t polyShift = 32 - m_CSHIFT;
  constexpr int32_t clipFracBits = m_DQ_FRACBITS_OUT - 2 - 2 - 15;
  constexpr int32_t totalShift = polyShift + clipFracBits;
  constexpr int64_t rndVal = 1LL << (totalShift - 1);

  int64_t sum1L, sum2L, sum1R, sum2R;
  const uint32_t* __restrict coef = coefBase;
  const int32_t* __restrict vb1 = vbuf;

  /* special case, output sample 0 */
  sum1L = sum1R = rndVal;
#pragma GCC unroll 8
  for (int32_t j = 0; j < 8; j++)
  {
    const int32_t c1 = static_cast<int32_t>(*coef++);
    const int32_t c2 = static_cast<int32_t>(*coef++);
    sum1L = MADD64(sum1L, vb1[j], c1);
    sum1L = MADD64(sum1L, vb1[23 - j], -c2);
    sum1R = MADD64(sum1R, vb1[32 + j], c1);
    sum1R = MADD64(sum1R, vb1[32 + 23 - j], -c2);
  }
  pcm[0] = ClipToShort(static_cast<int32_t>(SAR64(sum1L, totalShift)));
  pcm[1] = ClipToShort(static_cast<int32_t>(SAR64(sum1R, totalShift)));

  /* special case, output sample 16 */
  coef = coefBase + 256;
  vb1 = vbuf + 64 * 16;
  sum1L = sum1R = rndVal;
#pragma GCC unroll 8
  for (int32_t j = 0; j < 8; j++)
  {
    const int32_t c1 = static_cast<int32_t>(*coef++);
    sum1L = MADD64(sum1L, vb1[j], c1);
    sum1R = MADD64(sum1R, vb1[32 + j], c1);
  }
  pcm[32] = ClipToShort(static_cast<int32_t>(SAR64(sum1L, totalShift)));
  pcm[33] = ClipToShort(static_cast<int32_t>(SAR64(sum1R, totalShift)));

  /* main convolution loop */
  coef = coefBase + 16;
  vb1 = vbuf + 64;
  pcm += 2;

  for (int32_t i = 15; i > 0; i--)
  {
    sum1L = sum2L = sum1R = sum2R = rndVal;
#pragma GCC unroll 8
    for (int32_t j = 0; j < 8; j++)
    {
      const int32_t c1 = static_cast<int32_t>(*coef++);
      const int32_t c2 = static_cast<int32_t>(*coef++);
      const int32_t vLoL = vb1[j];
      const int32_t vHiL = vb1[23 - j];
      const int32_t vLoR = vb1[32 + j];
      const int32_t vHiR = vb1[32 + 23 - j];
      sum1L = MADD64(sum1L, vLoL, c1);
      sum2L = MADD64(sum2L, vLoL, c2);
      sum1L = MADD64(sum1L, vHiL, -c2);
      sum2L = MADD64(sum2L, vHiL, c1);
      sum1R = MADD64(sum1R, vLoR, c1);
      sum2R = MADD64(sum2R, vLoR, c2);
      sum1R = MADD64(sum1R, vHiR, -c2);
      sum2R = MADD64(sum2R, vHiR, c1);
    }
    vb1 += 64;
    pcm[0] = ClipToShort(static_cast<int32_t>(SAR64(sum1L, totalShift)));
    pcm[1] = ClipToShort(static_cast<int32_t>(SAR64(sum1R, totalShift)));
    pcm[4 * i] = ClipToShort(static_cast<int32_t>(SAR64(sum2L, totalShift)));
    pcm[4 * i + 1] = ClipToShort(static_cast<int32_t>(SAR64(sum2R, totalShift)));
    pcm += 2;
  }
}
