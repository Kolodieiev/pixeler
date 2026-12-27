#include "mp3_decoder.h"

/* scale factor lengths (num bits) */
static const char m_SFLenTab[16][2] = {{0, 0}, {0, 1}, {0, 2}, {0, 3}, {3, 0}, {1, 1}, {1, 2}, {1, 3}, {2, 1}, {2, 2}, {2, 3}, {3, 1}, {3, 2}, {3, 3}, {4, 2}, {4, 3}};

/* NRTab[size + 3*is_right][block type][partition]
 *   block type index: 0 = (bt0,bt1,bt3), 1 = bt2 non-mixed, 2 = bt2 mixed
 *   partition: scale factor groups (sfb1 through sfb4)
 * for block type = 2 (mixed or non-mixed) / by 3 is rolled into this table
 *   (for 3 short blocks per long block)
 * see 2.4.3.2 in MPEG 2 (low sample rate) spec
 * stuff rolled into this table:
 *   NRTab[x][1][y]   --> (NRTab[x][1][y])   / 3
 *   NRTab[x][2][>=1] --> (NRTab[x][2][>=1]) / 3  (first partition is long block)
 */
static const char NRTab[6][3][4] = {
    {{6, 5, 5, 5}, {3, 3, 3, 3}, {6, 3, 3, 3}},
    {{6, 5, 7, 3}, {3, 3, 4, 2}, {6, 3, 4, 2}},
    {{11, 10, 0, 0}, {6, 6, 0, 0}, {6, 3, 6, 0}},
    {{7, 7, 7, 0}, {4, 4, 4, 0}, {6, 5, 4, 0}},
    {{6, 6, 6, 3}, {4, 3, 3, 2}, {6, 4, 3, 2}},
    {{8, 8, 5, 0}, {5, 4, 3, 0}, {6, 6, 3, 0}}};

void MP3Decoder::UnpackSFMPEG1(BitStreamInfo_t* bsi, SideInfoSub_t* sis, ScaleFactorInfoSub_t* sfis, int32_t* scfsi, int32_t gr, ScaleFactorInfoSub_t* sfisGr0)
{
  int32_t sfb;
  const int32_t slen0 = static_cast<int32_t>(m_SFLenTab[sis->sfCompress][0]);
  const int32_t slen1 = static_cast<int32_t>(m_SFLenTab[sis->sfCompress][1]);

  if (sis->blockType == 2)
  {
    if (sis->mixedBlock)
    {
      for (sfb = 0; sfb < 8; sfb++)
        sfis->l[sfb] = static_cast<char>(GetBits(bsi, slen0));
      sfb = 3;
    }
    else
    {
      sfb = 0;
    }
    for (; sfb < 6; sfb++)
    {
      sfis->s[sfb][0] = static_cast<char>(GetBits(bsi, slen0));
      sfis->s[sfb][1] = static_cast<char>(GetBits(bsi, slen0));
      sfis->s[sfb][2] = static_cast<char>(GetBits(bsi, slen0));
    }
    for (; sfb < 12; sfb++)
    {
      sfis->s[sfb][0] = static_cast<char>(GetBits(bsi, slen1));
      sfis->s[sfb][1] = static_cast<char>(GetBits(bsi, slen1));
      sfis->s[sfb][2] = static_cast<char>(GetBits(bsi, slen1));
    }
    sfis->s[12][0] = sfis->s[12][1] = sfis->s[12][2] = 0;
  }
  else
  {
    if (gr == 0)
    {
      for (sfb = 0; sfb < 11; sfb++)
        sfis->l[sfb] = static_cast<char>(GetBits(bsi, slen0));
      for (sfb = 11; sfb < 21; sfb++)
        sfis->l[sfb] = static_cast<char>(GetBits(bsi, slen1));
    }
    else
    {
      sfb = 0;
      if (scfsi[0])
        for (; sfb < 6; sfb++)
          sfis->l[sfb] = sfisGr0->l[sfb];
      else
        for (; sfb < 6; sfb++)
          sfis->l[sfb] = static_cast<char>(GetBits(bsi, slen0));
      if (scfsi[1])
        for (; sfb < 11; sfb++)
          sfis->l[sfb] = sfisGr0->l[sfb];
      else
        for (; sfb < 11; sfb++)
          sfis->l[sfb] = static_cast<char>(GetBits(bsi, slen0));
      if (scfsi[2])
        for (; sfb < 16; sfb++)
          sfis->l[sfb] = sfisGr0->l[sfb];
      else
        for (; sfb < 16; sfb++)
          sfis->l[sfb] = static_cast<char>(GetBits(bsi, slen1));
      if (scfsi[3])
        for (; sfb < 21; sfb++)
          sfis->l[sfb] = sfisGr0->l[sfb];
      else
        for (; sfb < 21; sfb++)
          sfis->l[sfb] = static_cast<char>(GetBits(bsi, slen1));
    }
    sfis->l[21] = 0;
    sfis->l[22] = 0;
  }
}

void MP3Decoder::UnpackSFMPEG2(BitStreamInfo_t* bsi, SideInfoSub_t* sis, ScaleFactorInfoSub_t* sfis, int32_t gr, int32_t ch, int32_t modeExt, ScaleFactorJS_t* sfjs)
{
  int32_t i, sfb, sfcIdx, btIdx, nrIdx;  // iipTest;
  int32_t slen[4], nr[4];
  int32_t sfCompress, preFlag, intensityScale;
  (void)gr;
  sfCompress = sis->sfCompress;
  preFlag = 0;
  intensityScale = 0;

  /* stereo mode bits (1 = on): bit 1 = mid-side on/off, bit 0 = intensity on/off */
  if (!((modeExt & 0x01) && (ch == 1)))
  {
    /* in other words: if ((modeExt & 0x01) == 0 || ch == 0) */
    if (sfCompress < 400)
    {
      /* max slen = floor[(399/16) / 5] = 4 */
      slen[0] = (sfCompress >> 4) / 5;
      slen[1] = (sfCompress >> 4) % 5;
      slen[2] = (sfCompress & 0x0f) >> 2;
      slen[3] = (sfCompress & 0x03);
      sfcIdx = 0;
    }
    else if (sfCompress < 500)
    {
      /* max slen = floor[(99/4) / 5] = 4 */
      sfCompress -= 400;
      slen[0] = (sfCompress >> 2) / 5;
      slen[1] = (sfCompress >> 2) % 5;
      slen[2] = (sfCompress & 0x03);
      slen[3] = 0;
      sfcIdx = 1;
    }
    else
    {
      /* max slen = floor[11/3] = 3 (sfCompress = 9 bits in MPEG2) */
      sfCompress -= 500;
      slen[0] = sfCompress / 3;
      slen[1] = sfCompress % 3;
      slen[2] = slen[3] = 0;
      if (sis->mixedBlock)
      {
        /* adjust for long/short mix logic (see comment above in NRTab[] definition) */
        slen[2] = slen[1];
        slen[1] = slen[0];
      }
      preFlag = 1;
      sfcIdx = 2;
    }
  }
  else
  {
    /* intensity stereo ch = 1 (right) */
    intensityScale = sfCompress & 0x01;
    sfCompress >>= 1;
    if (sfCompress < 180)
    {
      /* max slen = floor[35/6] = 5 (from mod 36) */
      slen[0] = (sfCompress / 36);
      slen[1] = (sfCompress % 36) / 6;
      slen[2] = (sfCompress % 36) % 6;
      slen[3] = 0;
      sfcIdx = 3;
    }
    else if (sfCompress < 244)
    {
      /* max slen = floor[63/16] = 3 */
      sfCompress -= 180;
      slen[0] = (sfCompress & 0x3f) >> 4;
      slen[1] = (sfCompress & 0x0f) >> 2;
      slen[2] = (sfCompress & 0x03);
      slen[3] = 0;
      sfcIdx = 4;
    }
    else
    {
      /* max slen = floor[11/3] = 3 (max sfCompress >> 1 = 511/2 = 255) */
      sfCompress -= 244;
      slen[0] = (sfCompress / 3);
      slen[1] = (sfCompress % 3);
      slen[2] = slen[3] = 0;
      sfcIdx = 5;
    }
  }
  /* set index based on block type: (0,1,3) --> 0, (2 non-mixed) --> 1, (2 mixed) ---> 2 */
  btIdx = 0;
  if (sis->blockType == 2)
    btIdx = (sis->mixedBlock ? 2 : 1);
  for (i = 0; i < 4; i++)
    nr[i] = (int32_t)NRTab[sfcIdx][btIdx][i];

  /* save intensity stereo scale factor info */
  if ((modeExt & 0x01) && (ch == 1))
  {
    for (i = 0; i < 4; i++)
    {
      sfjs->slen[i] = slen[i];
      sfjs->nr[i] = nr[i];
    }
    sfjs->intensityScale = intensityScale;
  }
  sis->preFlag = preFlag;

  /* short blocks */
  if (sis->blockType == 2)
  {
    if (sis->mixedBlock)
    {
      /* do long block portion */
      // iipTest = (1 << slen[0]) - 1;
      for (sfb = 0; sfb < 6; sfb++)
      {
        sfis->l[sfb] = (char)GetBits(bsi, slen[0]);
      }
      sfb = 3; /* start sfb for short */
      nrIdx = 1;
    }
    else
    {
      /* all short blocks, so start nr, sfb at 0 */
      sfb = 0;
      nrIdx = 0;
    }

    /* remaining short blocks, sfb just keeps incrementing */
    for (; nrIdx <= 3; nrIdx++)
    {
      // iipTest = (1 << slen[nrIdx]) - 1;
      for (i = 0; i < nr[nrIdx]; i++, sfb++)
      {
        sfis->s[sfb][0] = (char)GetBits(bsi, slen[nrIdx]);
        sfis->s[sfb][1] = (char)GetBits(bsi, slen[nrIdx]);
        sfis->s[sfb][2] = (char)GetBits(bsi, slen[nrIdx]);
      }
    }
    /* last sf band not transmitted */
    sfis->s[12][0] = sfis->s[12][1] = sfis->s[12][2] = 0;
  }
  else
  {
    /* long blocks */
    sfb = 0;
    for (nrIdx = 0; nrIdx <= 3; nrIdx++)
    {
      // iipTest = (1 << slen[nrIdx]) - 1;
      for (i = 0; i < nr[nrIdx]; i++, sfb++)
      {
        sfis->l[sfb] = (char)GetBits(bsi, slen[nrIdx]);
      }
    }
    /* last sf band not transmitted */
    sfis->l[21] = sfis->l[22] = 0;
  }
}

int32_t MP3Decoder::UnpackScaleFactors(uint8_t* buf, int32_t* bitOffset, int32_t bitsAvail, int32_t gr, int32_t ch)
{
  if (!buf || !bitOffset || !m_MP3DecInfo || !m_SideInfo || !m_FrameHeader || !m_ScaleFactorJS)
  {
    return -1;
  }
  if (bitsAvail < 0 || *bitOffset < 0 || *bitOffset > 7)
  {
    return -1;
  }

  uint8_t* startBuf = buf;
  BitStreamInfo_t bitStreamInfo;
  BitStreamInfo_t* bsi = &bitStreamInfo;

  SetBitstreamPointer(bsi, (bitsAvail + *bitOffset + 7) / 8, buf);
  if (*bitOffset)
  {
    GetBits(bsi, *bitOffset);
  }

  if (m_MPEGVersion == MPEG1)
  {
    UnpackSFMPEG1(bsi, &m_SideInfoSub[gr][ch], &m_ScaleFactorInfoSub[gr][ch], m_SideInfo->scfsi[ch], gr, &m_ScaleFactorInfoSub[0][ch]);
  }
  else
  {
    UnpackSFMPEG2(bsi, &m_SideInfoSub[gr][ch], &m_ScaleFactorInfoSub[gr][ch], gr, ch, m_FrameHeader->modeExt, m_ScaleFactorJS);
  }

  m_MP3DecInfo->part23Length[gr][ch] = m_SideInfoSub[gr][ch].part23Length;

  const int32_t bitsUsed = CalcBitsUsed(bsi, buf, *bitOffset);
  if (bitsUsed < 0 || bitsUsed > bitsAvail)
  {
    return -1;
  }

  buf += (bitsUsed + *bitOffset) >> 3;
  *bitOffset = (bitsUsed + *bitOffset) & 0x07;
  return static_cast<int32_t>(buf - startBuf);
}
