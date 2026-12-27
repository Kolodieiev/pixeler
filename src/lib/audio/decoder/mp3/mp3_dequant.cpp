#include "mp3_decoder.h"

static const uint8_t m_IMDCT_SCALE = 2;  // additional scaling (by sqrt(2)) for fast IMDCT36
static const uint32_t m_SQRTHALF = 0x5a82799a;  // sqrt(0.5) in Q31 format

/* pow(2,-i/4) * pow(j,4/3) for i=0..3 j=0..15, Q25 format */
static const int32_t pow43_14[4][16]  = { /* Q28 */
{   0x00000000, 0x10000000, 0x285145f3, 0x453a5cdb, 0x0cb2ff53, 0x111989d6,
    0x15ce31c8, 0x1ac7f203, 0x20000000, 0x257106b9, 0x2b16b4a3, 0x30ed74b4,
    0x36f23fa5, 0x3d227bd3, 0x437be656, 0x49fc823c, },

{   0x00000000, 0x0d744fcd, 0x21e71f26, 0x3a36abd9, 0x0aadc084, 0x0e610e6e,
    0x12560c1d, 0x168523cf, 0x1ae89f99, 0x1f7c03a4, 0x243bae49, 0x29249c67,
    0x2e34420f, 0x33686f85, 0x38bf3dff, 0x3e370182, },

{   0x00000000, 0x0b504f33, 0x1c823e07, 0x30f39a55, 0x08facd62, 0x0c176319,
    0x0f6b3522, 0x12efe2ad, 0x16a09e66, 0x1a79a317, 0x1e77e301, 0x2298d5b4,
    0x26da56fc, 0x2b3a902a, 0x2fb7e7e7, 0x3450f650, },

{   0x00000000, 0x09837f05, 0x17f910d7, 0x2929c7a9, 0x078d0dfa, 0x0a2ae661,
    0x0cf73154, 0x0fec91cb, 0x1306fe0a, 0x16434a6c, 0x199ee595, 0x1d17ae3d,
    0x20abd76a, 0x2459d551, 0x28204fbb, 0x2bfe1808, },
};

/* pow(j,4/3) for j=16..63, Q23 format */
static const int32_t pow43[48]  = {
    0x1428a2fa, 0x15db1bd6, 0x1796302c, 0x19598d85, 0x1b24e8bb, 0x1cf7fcfa,
    0x1ed28af2, 0x20b4582a, 0x229d2e6e, 0x248cdb55, 0x26832fda, 0x28800000,
    0x2a832287, 0x2c8c70a8, 0x2e9bc5d8, 0x30b0ff99, 0x32cbfd4a, 0x34eca001,
    0x3712ca62, 0x393e6088, 0x3b6f47e0, 0x3da56717, 0x3fe0a5fc, 0x4220ed72,
    0x44662758, 0x46b03e7c, 0x48ff1e87, 0x4b52b3f3, 0x4daaebfd, 0x5007b497,
    0x5268fc62, 0x54ceb29c, 0x5738c721, 0x59a72a59, 0x5c19cd35, 0x5e90a129,
    0x610b9821, 0x638aa47f, 0x660db90f, 0x6894c90b, 0x6b1fc80c, 0x6daeaa0d,
    0x70416360, 0x72d7e8b0, 0x75722ef9, 0x78102b85, 0x7ab1d3ec, 0x7d571e09,
};

static const int32_t ISFMpeg1[2][7]  = {
    {0x00000000, 0x0d8658ba, 0x176cf5d0, 0x20000000, 0x28930a2f, 0x3279a745, 0x40000000},
    {0x00000000, 0x13207f5c, 0x2120fb83, 0x2d413ccc, 0x39617e16, 0x4761fa3d, 0x5a827999}
};

static const int32_t ISFMpeg2[2][2][16]  = {
{   {   /* intensityScale off, mid-side off */
        0x40000000, 0x35d13f32, 0x2d413ccc, 0x260dfc14, 0x1fffffff, 0x1ae89f99, 0x16a09e66, 0x1306fe0a,
        0x0fffffff, 0x0d744fcc, 0x0b504f33, 0x09837f05, 0x07ffffff, 0x06ba27e6, 0x05a82799, 0x04c1bf82 },
    {   /* intensityScale off, mid-side on */
        0x5a827999, 0x4c1bf827, 0x3fffffff, 0x35d13f32, 0x2d413ccc, 0x260dfc13, 0x1fffffff, 0x1ae89f99,
        0x16a09e66, 0x1306fe09, 0x0fffffff, 0x0d744fcc, 0x0b504f33, 0x09837f04, 0x07ffffff, 0x06ba27e6 },  },
{   {   /* intensityScale on, mid-side off */
        0x40000000, 0x2d413ccc, 0x20000000, 0x16a09e66, 0x10000000, 0x0b504f33, 0x08000000, 0x05a82799,
        0x04000000, 0x02d413cc, 0x02000000, 0x016a09e6, 0x01000000, 0x00b504f3, 0x00800000, 0x005a8279 },
    {   /* intensityScale on, mid-side on */
        0x5a827999, 0x3fffffff, 0x2d413ccc, 0x1fffffff, 0x16a09e66, 0x0fffffff, 0x0b504f33, 0x07ffffff,
        0x05a82799, 0x03ffffff, 0x02d413cc, 0x01ffffff, 0x016a09e6, 0x00ffffff, 0x00b504f3, 0x007fffff }   }
};

/* optional pre-emphasis for high-frequency scale factor bands */
static const char preTab[22] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 3, 2, 0};

/* pow(2,-i/4) for i=0..3, Q31 format */
static const int32_t pow14[4] = {
    0x7fffffff, 0x6ba27e65, 0x5a82799a, 0x4c1bf829};

/*
 * Minimax polynomial approximation to pow(x, 4/3), over the range
 *  poly43lo: x = [0.5, 0.7071]
 *  poly43hi: x = [0.7071, 1.0]
 *
 * Relative error < 1E-7
 * Coefs are scaled by 4, 2, 1, 0.5, 0.25
 */
static const uint32_t poly43lo[5] = {0x29a0bda9, 0xb02e4828, 0x5957aa1b, 0x236c498d, 0xff581859};
static const uint32_t poly43hi[5] = {0x10852163, 0xd333f6a4, 0x46e9408b, 0x27c2cef0, 0xfef577b4};

/* pow(2, i*4/3) as exp and frac */
static const int32_t pow2exp[8] = {14, 13, 11, 10, 9, 7, 6, 5};

static const int32_t pow2frac[8] = {
    0x6597fa94, 0x50a28be6, 0x7fffffff, 0x6597fa94,
    0x50a28be6, 0x7fffffff, 0x6597fa94, 0x50a28be6};

/* indexing = [intensity scale on/off][left/right]
 * format = Q30, range = [0.0, 1.414]
 *
 * illegal intensity position scalefactors (see comments on ISFMpeg1)
 */
static const int32_t ISFIIP[2][2] = {
    {0x40000000, 0x00000000}, /* mid-side off */
    {0x40000000, 0x40000000}, /* mid-side on */
};

int32_t MP3Decoder::MP3Dequantize(int32_t gr)
{
  if (!m_MP3DecInfo || !m_FrameHeader || !m_HuffmanInfo || !m_DequantInfo || !m_ScaleFactorJS)
    return -1;

  int32_t i, ch, nSamps, mOut[2];
  CriticalBandInfo_t* cbi = &m_CriticalBandInfo[0];
  mOut[0] = mOut[1] = 0;

  for (ch = 0; ch < m_MP3DecInfo->nChans; ch++)
  {
    m_HuffmanInfo->gb[ch] = DequantChannel(
        m_HuffmanInfo->huffDecBuf[ch],
        m_DequantInfo->workBuf,
        &m_HuffmanInfo->nonZeroBound[ch],
        &m_SideInfoSub[gr][ch],
        &m_ScaleFactorInfoSub[gr][ch],
        &cbi[ch]);
  }

  const int32_t modeExt = (m_sMode == Joint && m_MP3DecInfo->nChans == 2) ? m_FrameHeader->modeExt : 0;

  if (modeExt && (m_HuffmanInfo->gb[0] < 1 || m_HuffmanInfo->gb[1] < 1))
  {
    const int32_t nzb0 = (m_HuffmanInfo->nonZeroBound[0] > m_MAX_NSAMP) ? m_MAX_NSAMP : m_HuffmanInfo->nonZeroBound[0];
    const int32_t nzb1 = (m_HuffmanInfo->nonZeroBound[1] > m_MAX_NSAMP) ? m_MAX_NSAMP : m_HuffmanInfo->nonZeroBound[1];
    for (i = 0; i < nzb0; i++)
    {
      if (m_HuffmanInfo->huffDecBuf[0][i] < -0x3fffffff)
        m_HuffmanInfo->huffDecBuf[0][i] = -0x3fffffff;
      else if (m_HuffmanInfo->huffDecBuf[0][i] > 0x3fffffff)
        m_HuffmanInfo->huffDecBuf[0][i] = 0x3fffffff;
    }
    for (i = 0; i < nzb1; i++)
    {
      if (m_HuffmanInfo->huffDecBuf[1][i] < -0x3fffffff)
        m_HuffmanInfo->huffDecBuf[1][i] = -0x3fffffff;
      else if (m_HuffmanInfo->huffDecBuf[1][i] > 0x3fffffff)
        m_HuffmanInfo->huffDecBuf[1][i] = 0x3fffffff;
    }
  }

  if (modeExt >> 1)
  {
    if (modeExt & 0x01)
    {
      if (cbi[1].cbType == 0)
      {
        int32_t idx = cbi[1].cbEndL + 1;
        if (idx < 0)
          idx = 0;
        else if (idx > 22)
          idx = 22;
        nSamps = m_SFBandTable.l[idx];
      }
      else
      {
        int32_t idx = cbi[1].cbEndSMax + 1;
        if (idx < 0)
          idx = 0;
        else if (idx > 13)
          idx = 13;
        nSamps = 3 * m_SFBandTable.s[idx];
      }
    }
    else
    {
      nSamps = (m_HuffmanInfo->nonZeroBound[0] > m_HuffmanInfo->nonZeroBound[1] ? m_HuffmanInfo->nonZeroBound[0] : m_HuffmanInfo->nonZeroBound[1]);
    }
    if (nSamps > m_MAX_NSAMP)
      nSamps = m_MAX_NSAMP;
    MidSideProc(m_HuffmanInfo->huffDecBuf, nSamps, mOut);
  }

  if (modeExt & 0x01)
  {
    nSamps = m_HuffmanInfo->nonZeroBound[0];
    if (nSamps > m_MAX_NSAMP)
      nSamps = m_MAX_NSAMP;
    if (m_MPEGVersion == MPEG1)
    {
      IntensityProcMPEG1(m_HuffmanInfo->huffDecBuf, nSamps, &m_ScaleFactorInfoSub[gr][1], &m_CriticalBandInfo[0], modeExt >> 1, m_SideInfoSub[gr][1].mixedBlock, mOut);
    }
    else
    {
      IntensityProcMPEG2(m_HuffmanInfo->huffDecBuf, nSamps, &m_ScaleFactorInfoSub[gr][1], &m_CriticalBandInfo[0], m_ScaleFactorJS, modeExt >> 1, m_SideInfoSub[gr][1].mixedBlock, mOut);
    }
  }

  if (modeExt)
  {
    int32_t gb0 = CLZ(static_cast<uint32_t>(mOut[0])) - 1;
    int32_t gb1 = CLZ(static_cast<uint32_t>(mOut[1])) - 1;
    if (gb0 < 0)
      gb0 = 0;
    if (gb1 < 0)
      gb1 = 0;
    if ((modeExt >> 1) == 0)
    {
      if (gb0 > m_HuffmanInfo->gb[0])
        gb0 = m_HuffmanInfo->gb[0];
      if (gb1 > m_HuffmanInfo->gb[1])
        gb1 = m_HuffmanInfo->gb[1];
    }
    m_HuffmanInfo->gb[0] = gb0;
    m_HuffmanInfo->gb[1] = gb1;
    nSamps = (m_HuffmanInfo->nonZeroBound[0] > m_HuffmanInfo->nonZeroBound[1] ? m_HuffmanInfo->nonZeroBound[0] : m_HuffmanInfo->nonZeroBound[1]);
    m_HuffmanInfo->nonZeroBound[0] = nSamps;
    m_HuffmanInfo->nonZeroBound[1] = nSamps;
  }

  return 0;
}


int32_t MP3Decoder::DequantBlock(int32_t* inbuf, int32_t* outbuf, int32_t num, int32_t scale)
{
  if (!inbuf || !outbuf || num <= 0)
    return 0;

  int32_t tab4[4];
  int32_t scalef, scalei, shift;
  int32_t sx, x, y;
  int32_t mask = 0;
  const int32_t* tab16;
  const uint32_t* coef;

  tab16 = pow43_14[scale & 0x3];
  scalef = pow14[scale & 0x3];
  scalei = scale >> 2;

  /* cache first 4 values (pow43_14[0..3] stored in Q28, i.e., +3 bits vs [4..15]) */
  tab4[0] = 0;
  shift = scalei + 3;
  if (shift < 0)
  {
    const int32_t s = -shift;
    for (int32_t k = 1; k < 4; k++)
    {
      const int32_t v = tab16[k];
      tab4[k] = (s >= 31 || v > (0x7fffffff >> s)) ? 0x7fffffff : shl32(v, s);
    }
  }
  else if (shift >= 31)
  {
    tab4[1] = 0;
    tab4[2] = 0;
    tab4[3] = 0;
  }
  else
  {
    tab4[1] = tab16[1] >> shift;
    tab4[2] = tab16[2] >> shift;
    tab4[3] = tab16[3] >> shift;
  }

  do
  {
    sx = *inbuf++;
    x = sx & 0x7fffffff; /* sx = sign|mag */
    if (x < 4)
    {
      y = tab4[x];
    }
    else if (x < 16)
    {
      y = tab16[x];
      if (scalei < 0)
      {
        const int32_t s = -scalei;
        y = (s >= 31 || y > (0x7fffffff >> s)) ? 0x7fffffff : shl32(y, s);
      }
      else if (scalei >= 31)
      {
        y = 0;
      }
      else
      {
        y >>= scalei;
      }
    }
    else
    {
      if (x < 64)
      {
        y = pow43[x - 16];
        /* fractional scale */
        y = MULSHIFT32(y, scalef);
        shift = scalei - 3;
      }
      else
      {
        /* normalize to [0x40000000, 0x7fffffff] */
        if (x > 8206)
        {
          x = 8206;
        }
        const int32_t lz = CLZ(static_cast<uint32_t>(x)); /* 18..25 for x in [64, 8206] */
        shift = lz - 18;                                  /* 0..7 */
        x = static_cast<int32_t>(static_cast<uint32_t>(x) << (lz - 1));

        coef = (static_cast<uint32_t>(x) < m_SQRTHALF) ? poly43lo : poly43hi;

        /* polynomial */
        y = static_cast<int32_t>(coef[0]);
        y = MULSHIFT32(y, x) + static_cast<int32_t>(coef[1]);
        y = MULSHIFT32(y, x) + static_cast<int32_t>(coef[2]);
        y = MULSHIFT32(y, x) + static_cast<int32_t>(coef[3]);
        y = MULSHIFT32(y, x) + static_cast<int32_t>(coef[4]);
        y = shl32(MULSHIFT32(y, pow2frac[shift]), 3);

        /* fractional scale */
        y = MULSHIFT32(y, scalef);
        shift = scalei - pow2exp[shift];
      }

      /* integer scale */
      if (shift < 0)
      {
        shift = -shift;
        if (y > 0)
        {
          if (shift >= 31 || y > (0x7fffffff >> shift))
            y = 0x7fffffff; /* clip */
          else
            y = shl32(y, shift);
        }
      }
      else if (shift >= 31)
      {
        y = 0;
      }
      else
      {
        y >>= shift;
      }
    }

    /* sign and store */
    mask |= y;
    *outbuf++ = (sx < 0) ? -y : y;

  } while (--num);

  return mask;
}


int32_t MP3Decoder::DequantChannel(int32_t* sampleBuf, int32_t* workBuf, int32_t* nonZeroBound, SideInfoSub_t* sis, ScaleFactorInfoSub_t* sfis, CriticalBandInfo_t* cbi)
{
  int32_t i, j, w, cb;
  int32_t cbEndL, cbStartS, cbEndS;
  int32_t nSamps, nonZero, sfactMultiplier, gbMask;
  int32_t globalGain, gainI;
  int32_t cbMax[3];

  if (sis->blockType == 2)
  {
    if (sis->mixedBlock)
    {
      cbEndL = (m_MPEGVersion == MPEG1 ? 8 : 6);
      cbStartS = 3;
    }
    else
    {
      cbEndL = 0;
      cbStartS = 0;
    }
    cbEndS = 13;
  }
  else
  {
    cbEndL = 22;
    cbStartS = 13;
    cbEndS = 13;
  }
  cbMax[2] = cbMax[1] = cbMax[0] = 0;
  gbMask = 0;
  i = 0;

  sfactMultiplier = 2 * (sis->sfactScale + 1);

  globalGain = sis->globalGain;
  if (m_sMode == Joint && m_MP3DecInfo->nChans == 2 && (m_FrameHeader->modeExt >> 1))
    globalGain -= 2;
  globalGain += m_IMDCT_SCALE; /* scale everything by sqrt(2), for fast IMDCT36 */

  /* long blocks */
  for (cb = 0; cb < cbEndL; cb++)
  {
    nSamps = m_SFBandTable.l[cb + 1] - m_SFBandTable.l[cb];
    if (nSamps <= 0 || i + nSamps > m_MAX_NSAMP)
      break;

    gainI = 210 - globalGain + sfactMultiplier * (sfis->l[cb] + (sis->preFlag ? static_cast<int32_t>(preTab[cb]) : 0));
    nonZero = DequantBlock(sampleBuf + i, sampleBuf + i, nSamps, gainI);
    i += nSamps;

    if (nonZero)
      cbMax[0] = cb;
    gbMask |= nonZero;

    if (i >= *nonZeroBound)
      break;
  }

  cbi->cbType = 0; /* long only */
  cbi->cbEndL = cbMax[0];
  cbi->cbEndS[0] = cbi->cbEndS[1] = cbi->cbEndS[2] = 0;
  cbi->cbEndSMax = 0;

  if (cbStartS >= 12)
    return CLZ(static_cast<uint32_t>(gbMask)) - 1;

  /* short blocks */
  cbMax[2] = cbMax[1] = cbMax[0] = cbStartS;
  for (cb = cbStartS; cb < cbEndS; cb++)
  {
    nSamps = m_SFBandTable.s[cb + 1] - m_SFBandTable.s[cb];
    if (nSamps <= 0 || 3 * nSamps > m_MAX_REORDER_SAMPS || i + 3 * nSamps > m_MAX_NSAMP)
      break;

    for (w = 0; w < 3; w++)
    {
      gainI = 210 - globalGain + 8 * sis->subBlockGain[w] + sfactMultiplier * (sfis->s[cb][w]);
      nonZero = DequantBlock(sampleBuf + i + nSamps * w, workBuf + nSamps * w, nSamps, gainI);

      if (nonZero)
        cbMax[w] = cb;
      gbMask |= nonZero;
    }

    /* reorder blocks without strict-aliasing cast */
    int32_t* dst = sampleBuf + i;
    const int32_t* w0 = workBuf;
    const int32_t* w1 = workBuf + nSamps;
    const int32_t* w2 = workBuf + 2 * nSamps;
    i += 3 * nSamps;
    for (j = 0; j < nSamps; j++)
    {
      *dst++ = *w0++;
      *dst++ = *w1++;
      *dst++ = *w2++;
    }

    if (i >= *nonZeroBound)
      break;
  }

  *nonZeroBound = i;

  cbi->cbType = (sis->mixedBlock ? 2 : 1);
  cbi->cbEndS[0] = cbMax[0];
  cbi->cbEndS[1] = cbMax[1];
  cbi->cbEndS[2] = cbMax[2];

  cbi->cbEndSMax = cbMax[0];
  if (cbMax[1] > cbi->cbEndSMax)
    cbi->cbEndSMax = cbMax[1];
  if (cbMax[2] > cbi->cbEndSMax)
    cbi->cbEndSMax = cbMax[2];

  return CLZ(static_cast<uint32_t>(gbMask)) - 1;
}


void MP3Decoder::MidSideProc(int32_t x[m_MAX_NCHAN][m_MAX_NSAMP], int32_t nSamps, int32_t mOut[2])
{
  if (nSamps > m_MAX_NSAMP)
    nSamps = m_MAX_NSAMP;

  uint32_t mOutL = 0, mOutR = 0;
  for (int32_t i = 0; i < nSamps; i++)
  {
    const uint32_t xl = static_cast<uint32_t>(x[0][i]);
    const uint32_t xr = static_cast<uint32_t>(x[1][i]);
    const int32_t l = static_cast<int32_t>(xl + xr);
    const int32_t r = static_cast<int32_t>(xl - xr);
    x[0][i] = l;
    x[1][i] = r;
    mOutL |= uabs32(l);
    mOutR |= uabs32(r);
  }
  mOut[0] |= static_cast<int32_t>(mOutL);
  mOut[1] |= static_cast<int32_t>(mOutR);
}


void MP3Decoder::IntensityProcMPEG1(int32_t x[m_MAX_NCHAN][m_MAX_NSAMP], int32_t nSamps, ScaleFactorInfoSub_t* sfis, CriticalBandInfo_t* cbi, int32_t midSideFlag, int32_t mixFlag, int32_t mOut[2])
{
  int32_t i = 0, j = 0, n = 0, cb = 0, w = 0;
  int32_t sampsLeft, isf, xl, xr;
  int32_t fl, fr, fls[3], frs[3];
  int32_t cbStartL = 0, cbStartS = 0, cbEndL = 0, cbEndS = 0;
  uint32_t mOutL = 0, mOutR = 0;
  (void)mixFlag;

  midSideFlag = (midSideFlag != 0) ? 1 : 0;
  const int32_t* isfTab = ISFMpeg1[midSideFlag];

  if (nSamps > m_MAX_NSAMP)
    nSamps = m_MAX_NSAMP;

  if (cbi[1].cbType == 0)
  {
    cbStartL = cbi[1].cbEndL + 1;
    cbEndL = cbi[0].cbEndL + 1;
    if (cbStartL < 0)
      cbStartL = 0;
    else if (cbStartL > 22)
      cbStartL = 22;
    if (cbEndL > 22)
      cbEndL = 22;
    cbStartS = cbEndS = 0;
    i = m_SFBandTable.l[cbStartL];
  }
  else if (cbi[1].cbType == 1 || cbi[1].cbType == 2)
  {
    cbStartS = cbi[1].cbEndSMax + 1;
    cbEndS = cbi[0].cbEndSMax + 1;
    if (cbStartS < 0)
      cbStartS = 0;
    else if (cbStartS > 13)
      cbStartS = 13;
    if (cbEndS > 13)
      cbEndS = 13;
    cbStartL = cbEndL = 0;
    i = 3 * m_SFBandTable.s[cbStartS];
  }
  sampsLeft = nSamps - i;

  for (cb = cbStartL; cb < cbEndL && sampsLeft > 0; cb++)
  {
    isf = static_cast<int32_t>(sfis->l[cb]);
    if (isf < 0 || isf >= 7)
    {
      fl = ISFIIP[midSideFlag][0];
      fr = ISFIIP[midSideFlag][1];
    }
    else
    {
      fl = isfTab[isf];
      fr = isfTab[6] - isfTab[isf];
    }

    n = m_SFBandTable.l[cb + 1] - m_SFBandTable.l[cb];
    for (j = 0; j < n && sampsLeft > 0; j++, i++)
    {
      const int32_t x0 = x[0][i];
      xr = shl32(MULSHIFT32(fr, x0), 2);
      x[1][i] = xr;
      mOutR |= uabs32(xr);
      xl = shl32(MULSHIFT32(fl, x0), 2);
      x[0][i] = xl;
      mOutL |= uabs32(xl);
      sampsLeft--;
    }
  }

  for (cb = cbStartS; cb < cbEndS && sampsLeft >= 3; cb++)
  {
    for (w = 0; w < 3; w++)
    {
      isf = static_cast<int32_t>(sfis->s[cb][w]);
      if (isf < 0 || isf >= 7)
      {
        fls[w] = ISFIIP[midSideFlag][0];
        frs[w] = ISFIIP[midSideFlag][1];
      }
      else
      {
        fls[w] = isfTab[isf];
        frs[w] = isfTab[6] - isfTab[isf];
      }
    }
    n = m_SFBandTable.s[cb + 1] - m_SFBandTable.s[cb];
    for (j = 0; j < n && sampsLeft >= 3; j++, i += 3)
    {
      for (w = 0; w < 3; w++)
      {
        const int32_t x0 = x[0][i + w];
        xr = shl32(MULSHIFT32(frs[w], x0), 2);
        x[1][i + w] = xr;
        mOutR |= uabs32(xr);
        xl = shl32(MULSHIFT32(fls[w], x0), 2);
        x[0][i + w] = xl;
        mOutL |= uabs32(xl);
      }
      sampsLeft -= 3;
    }
  }

  mOut[0] |= static_cast<int32_t>(mOutL);
  mOut[1] |= static_cast<int32_t>(mOutR);
}


void MP3Decoder::IntensityProcMPEG2(int32_t x[m_MAX_NCHAN][m_MAX_NSAMP], int32_t nSamps, ScaleFactorInfoSub_t* sfis, CriticalBandInfo_t* cbi, ScaleFactorJS_t* sfjs, int32_t midSideFlag, int32_t mixFlag, int32_t mOut[2])
{
  int32_t i, j, k, n, r, cb, w;
  int32_t fl, fr, xl, xr;
  int32_t sampsLeft;
  int32_t isf, sfIdx, tmp;
  int32_t il[23];
  uint32_t mOutL = 0, mOutR = 0;
  int32_t cbStartL, cbStartS, cbEndL, cbEndS;
  (void)mixFlag;

  midSideFlag = (midSideFlag != 0) ? 1 : 0;
  const int32_t intensityScale = sfjs->intensityScale & 0x01;
  const int32_t* isfTab = ISFMpeg2[intensityScale][midSideFlag];

  if (nSamps > m_MAX_NSAMP)
    nSamps = m_MAX_NSAMP;

  for (k = 0; k < 23; k++)
  {
    il[k] = 1;
  }

  if (cbi[1].cbType == 2)
  {
    /* mixed block: UnpackSFMPEG2 unpacks short bands 3..11 using nrIdx = 1..3 */
    for (k = 3, r = 1; r < 4; r++)
    {
      const int32_t sl = (sfjs->slen[r] >= 0 && sfjs->slen[r] < 31) ? sfjs->slen[r] : 0;
      tmp = static_cast<int32_t>((1u << sl) - 1u);
      for (j = 0; j < sfjs->nr[r] && k < 12; j++, k++)
      {
        il[k] = tmp;
      }
    }
  }
  else
  {
    for (k = 0, r = 0; r < 4; r++)
    {
      const int32_t sl = (sfjs->slen[r] >= 0 && sfjs->slen[r] < 31) ? sfjs->slen[r] : 0;
      tmp = static_cast<int32_t>((1u << sl) - 1u);
      for (j = 0; j < sfjs->nr[r] && k < 23; j++, k++)
      {
        il[k] = tmp;
      }
    }
  }

  if (cbi[1].cbType == 0)
  {
    il[21] = il[22] = 1;
    cbStartL = cbi[1].cbEndL + 1;
    cbEndL = cbi[0].cbEndL + 1;
    if (cbStartL < 0)
      cbStartL = 0;
    else if (cbStartL > 22)
      cbStartL = 22;
    if (cbEndL > 22)
      cbEndL = 22;

    i = m_SFBandTable.l[cbStartL];
    sampsLeft = nSamps - i;

    for (cb = cbStartL; cb < cbEndL && sampsLeft > 0; cb++)
    {
      sfIdx = static_cast<int32_t>(sfis->l[cb]);
      if (sfIdx < 0 || sfIdx >= il[cb])
      {
        fl = ISFIIP[midSideFlag][0];
        fr = ISFIIP[midSideFlag][1];
      }
      else
      {
        isf = (sfIdx + 1) >> 1;
        if (isf > 15)
          isf = 15;
        fl = isfTab[(sfIdx & 0x01) ? isf : 0];
        fr = isfTab[(sfIdx & 0x01) ? 0 : isf];
      }
      const int32_t bandLen = m_SFBandTable.l[cb + 1] - m_SFBandTable.l[cb];
      n = (bandLen < sampsLeft ? bandLen : sampsLeft);
      for (j = 0; j < n; j++, i++)
      {
        const int32_t x0 = x[0][i];
        xr = shl32(MULSHIFT32(fr, x0), 2);
        x[1][i] = xr;
        mOutR |= uabs32(xr);
        xl = shl32(MULSHIFT32(fl, x0), 2);
        x[0][i] = xl;
        mOutL |= uabs32(xl);
      }
      sampsLeft -= n;
    }
  }
  else
  {
    il[12] = 1;
    for (w = 0; w < 3; w++)
    {
      cbStartS = cbi[1].cbEndS[w] + 1;
      cbEndS = cbi[0].cbEndS[w] + 1;
      if (cbStartS < 0)
        cbStartS = 0;
      else if (cbStartS > 13)
        cbStartS = 13;
      if (cbEndS > 13)
        cbEndS = 13;

      i = 3 * m_SFBandTable.s[cbStartS] + w;

      for (cb = cbStartS; cb < cbEndS && i < m_MAX_NSAMP; cb++)
      {
        sfIdx = static_cast<int32_t>(sfis->s[cb][w]);
        if (sfIdx < 0 || sfIdx >= il[cb])
        {
          fl = ISFIIP[midSideFlag][0];
          fr = ISFIIP[midSideFlag][1];
        }
        else
        {
          isf = (sfIdx + 1) >> 1;
          if (isf > 15)
            isf = 15;
          fl = isfTab[(sfIdx & 0x01) ? isf : 0];
          fr = isfTab[(sfIdx & 0x01) ? 0 : isf];
        }
        n = m_SFBandTable.s[cb + 1] - m_SFBandTable.s[cb];
        for (j = 0; j < n && i < m_MAX_NSAMP; j++, i += 3)
        {
          const int32_t x0 = x[0][i];
          xr = shl32(MULSHIFT32(fr, x0), 2);
          x[1][i] = xr;
          mOutR |= uabs32(xr);
          xl = shl32(MULSHIFT32(fl, x0), 2);
          x[0][i] = xl;
          mOutL |= uabs32(xl);
        }
      }
    }
  }

  mOut[0] |= static_cast<int32_t>(mOutL);
  mOut[1] |= static_cast<int32_t>(mOutR);
}

