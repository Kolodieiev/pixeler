#pragma once
#include "neaacdec.h"

extern const uint8_t ObjectTypesTable[32];
extern const real_t pow2_table[];

#ifdef FIXED_POINT
#define TABLE_BITS 6
#define INTERP_BITS (REAL_BITS - TABLE_BITS)
extern const real_t pow2_tab[];
extern const real_t log2_tab[];
#endif
#ifdef FIXED_POINT
extern const complex_t cfft_tab_512[];
#endif // FIXED_POINT
#ifdef FIXED_POINT
    #ifdef ALLOW_SMALL_FRAMELENGTH
extern const complex_t cfft_tab_480[];
    #endif // ALLOW_SMALL_FRAMELENGTH
#endif     // FIXED_POINT
#ifdef FIXED_POINT
extern const complex_t cfft_tab_64[];
#endif // FIXED POINT
#ifdef FIXED_POINT
    #ifdef ALLOW_SMALL_FRAMELENGTH
extern const complex_t cfft_tab_60[];
    #endif // ALLOW_SMALL_FRAMELENGTH
#endif     // FIXED POINT
#ifdef FIXED_POINT
    #ifdef LD_DEC
extern const complex_t cfft_tab_256[];
    #endif // LD_DEC
#endif     // FIXED POINT
#ifdef FIXED_POINT
    #ifdef LD_DEC
        #ifdef ALLOW_SMALL_FRAMELENGTH
extern const complex_t cfft_tab_240[];
        #endif // ALLOW_SMALL_FRAMELENGTH
    #endif     // LD_DEC
#endif         // FIXED POINT
#ifdef FIXED_POINT
extern const complex_t cfft_tab_128[];
#endif // FIXED_POINT
#ifdef FIXED_POINT
extern const real_t drc_pow2_table[];
#endif
#ifdef DRM
extern const int8_t f_huffman_sa[][2];
#endif
#ifdef DRM
extern const int8_t t_huffman_sa[][2];
#endif
#ifdef DRM
extern const int8_t f_huffman_pan[][2];
#endif
#ifdef DRM
extern const int8_t t_huffman_pan[][2];
#endif
#ifdef DRM
extern const real_t sa_quant[8][2];
#endif
#ifdef DRM
    #if 0
extern const real_t pan_quant[8][5];
    #endif
#endif
#ifdef DRM
extern const real_t pan_pow_2_pos[8][5];
#endif
#ifdef DRM
extern const real_t pan_pow_2_neg[8][5];
#endif
#ifdef DRM
extern const real_t pan_pow_2_30_pos[8][5];
#endif
#ifdef DRM
extern const real_t pan_pow_2_30_neg[8][5];
#endif
#ifdef DRM
extern const real_t g_decayslope[MAX_SA_BAND];
#endif
#ifdef DRM
extern const real_t sa_sqrt_1_minus[8][2];
#endif
#ifdef DRM
extern const uint8_t sa_freq_scale[9];
extern const uint8_t pan_freq_scale[21];
extern const uint8_t pan_quant_class[20];
extern const uint8_t pan_inv_freq[64];
extern const uint8_t sa_inv_freq[MAX_SA_BAND];
extern const real_t filter_coeff[];
extern const uint8_t delay_length[3];
extern const real_t delay_fraction[];
extern const real_t peak_decay;
extern const real_t smooth_coeff;
#endif
#ifdef DRM
extern const complex_t Q_Fract_allpass_Qmf[][3];
#endif
extern const complex_t Phi_Fract_Qmf[];
extern const hcb hcb1_1[];
extern const hcb_2_quad hcb1_2[];
extern const hcb hcb2_1[];
extern const hcb_2_quad hcb2_2[];
extern const hcb_bin_quad hcb3[];
extern const hcb hcb4_1[];
extern const hcb_2_quad hcb4_2[];
extern const hcb_bin_pair hcb5[];
extern const hcb hcb6_1[];
extern const hcb_2_pair hcb6_2[];
extern const hcb_bin_pair hcb7[];
extern const hcb hcb8_1[];
extern const hcb_2_pair hcb8_2[];
extern const hcb_bin_pair hcb9[];
extern const hcb hcb10_1[];
extern const hcb_2_pair hcb10_2[];
extern const hcb hcb11_1[];
extern const hcb_2_pair hcb11_2[];
extern const uint8_t hcb_sf[][2];
#ifdef FIXED_POINT
extern const complex_t mdct_tab_2048[];
extern const complex_t mdct_tab_256[];
    #ifdef LD_DEC
extern const complex_t mdct_tab_1024[];
    #endif // LD_DEC
    #ifdef ALLOW_SMALL_FRAMELENGTH
extern const complex_t mdct_tab_1920[];
        #ifdef LD_DEC
extern const complex_t mdct_tab_960[];
        #endif // LD_DEC
extern const complex_t mdct_tab_240[];
    #endif // ALLOW_SMALL_FRAMELENGTH
    #ifdef SSR_DEC
extern const complex_t mdct_tab_512[];
extern const complex_t mdct_tab_64[];
    #endif // SSR_DEC
#else      // FIXED_POINT
extern const complex_t mdct_tab_2048[];
extern const complex_t mdct_tab_256[];
    #ifdef LD_DEC
extern const complex_t mdct_tab_1024[];
    #endif // LD_DEC
    #ifdef ALLOW_SMALL_FRAMELENGTH
extern const complex_t mdct_tab_1920[];
        #ifdef LD_DEC
extern const complex_t mdct_tab_960[];
        #endif // LD_DEC
extern const complex_t mdct_tab_240[];
    #endif     // ALLOW_SMALL_FRAMELENGTH
    #ifdef SSR_DEC
extern const complex_t mdct_tab_512[];
extern const complex_t mdct_tab_64[];
    #endif // SSR_DEC
#endif     // FIXED_POINT
extern const real_t kbd_long_1024[];
#ifdef ALLOW_SMALL_FRAMELENGTH
extern const real_t kbd_long_960[];
#endif
extern const real_t kbd_short_128[];
#ifdef ALLOW_SMALL_FRAMELENGTH
extern const real_t kbd_short_120[];
#endif
extern const real_t sine_long_1024[];
#ifdef ALLOW_SMALL_FRAMELENGTH
extern const real_t sine_long_960[];
#endif
extern const real_t sine_short_128[];
#ifdef ALLOW_SMALL_FRAMELENGTH
extern const real_t sine_short_120[];
#endif
#ifdef LD_DEC
extern const real_t sine_mid_512[];
    #ifdef ALLOW_SMALL_FRAMELENGTH
extern const real_t sine_mid_480[];
    #endif
extern const real_t ld_mid_512[];
    #ifdef ALLOW_SMALL_FRAMELENGTH
extern const real_t ld_mid_480[];
    #endif
#endif
#ifdef FIXED_POINT
extern const real_t pow05_table[];
#endif
#ifdef MAIN_DEC
extern const real_t mnt_table[128];
extern const real_t exp_table[128];
#endif /* MAIN_DEC */
#ifndef FIXED_POINT
extern const real_t pow2sf_tab[];
#endif
#ifdef LD_DEC
extern const uint8_t num_swb_512_window[];
extern const uint8_t num_swb_480_window[];
#endif
extern const uint8_t num_swb_960_window[];
extern const uint8_t num_swb_1024_window[];
extern const uint8_t num_swb_128_window[];
extern const uint16_t swb_offset_1024_96[];
extern const uint16_t swb_offset_128_96[];
extern const uint16_t swb_offset_1024_64[];
extern const uint16_t swb_offset_128_64[];
extern const uint16_t swb_offset_1024_48[];
#ifdef LD_DEC
extern const uint16_t swb_offset_512_48[];
extern const uint16_t swb_offset_480_48[];
#endif
extern const uint16_t swb_offset_128_48[];
extern const uint16_t swb_offset_1024_32[];
#ifdef LD_DEC
extern const uint16_t swb_offset_512_32[];
extern const uint16_t swb_offset_480_32[];
#endif
extern const uint16_t swb_offset_1024_24[];
#ifdef LD_DEC
extern const uint16_t swb_offset_512_24[];
extern const uint16_t swb_offset_480_24[];
#endif
extern const uint16_t swb_offset_128_24[];
extern const uint16_t swb_offset_1024_16[];
extern const uint16_t swb_offset_128_16[];
extern const uint16_t swb_offset_1024_8[];
extern const uint16_t swb_offset_128_8[];
extern const uint16_t* const swb_offset_1024_window[];
#ifndef FIXED_POINT
#ifdef BIG_IQ_TABLE
#define IQ_TABLE_SIZE 8192
#else
#define IQ_TABLE_SIZE 1026
#endif
extern const real_t iq_table[IQ_TABLE_SIZE];
#else
    #ifdef BIG_IQ_TABLE
    #else
    #endif
#ifdef BIG_IQ_TABLE
#define IQ_TABLE_SIZE 8192
#else
#define IQ_TABLE_SIZE 1026
#endif
extern const real_t iq_table[IQ_TABLE_SIZE];
#endif
extern const real_t tns_coef_0_3[];
extern const real_t tns_coef_0_4[];
extern const real_t tns_coef_1_3[];
extern const real_t tns_coef_1_4[];
#ifdef ERROR_RESILIENCE
extern const rvlc_huff_table book_escape[];
#endif // ERROR_RESILIENCE
#ifdef SBR_DEC
    #ifndef SBR_LOW_POWER
        #undef n
        #undef log2n
extern const real_t dct4_64_tab[];
    #endif // SBR_LOW_POWER
#endif // SBR_DEC
#ifdef SSR_DEC
extern const real_t sine_short_32[];
#ifdef SSR_DEC
#endif /*SSR_DEC*/
extern const real_t sine_long_256[];
#ifdef SSR_DEC
#endif /*SSR_DEC*/
extern const real_t kbd_short_32[];
#ifdef SSR_DEC
#endif /*SSR_DEC*/
extern const real_t kbd_long_256[];
#endif /*SSR_DEC*/
#ifdef PS_DEC
extern const real_t p8_13_20[7];
extern const real_t p2_13_20[7];
extern const real_t p12_13_34[7];
extern const real_t p8_13_34[7];
extern const real_t p4_13_34[7];
    #ifdef PARAM_32KHZ
extern const uint8_t delay_length_d[2][NO_ALLPASS_LINKS];
    #else                                    //  PARAM_32KHZ
extern const uint8_t delay_length_d[NO_ALLPASS_LINKS];
    #endif                                   //  PARAM_32KHZ
extern const real_t filter_a[NO_ALLPASS_LINKS];
extern const uint8_t group_border20[10 + 12 + 1];
extern const uint8_t group_border34[32 + 18 + 1];
extern const uint16_t map_group2bk20[10 + 12];
extern const uint16_t map_group2bk34[32 + 18];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t f_huff_iid_def[][2];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t t_huff_iid_def[][2];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t f_huff_iid_fine[][2];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t t_huff_iid_fine[][2];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t f_huff_icc[][2];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t t_huff_icc[][2];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t f_huff_ipd[][2];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t t_huff_ipd[][2];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t f_huff_opd[][2];
#endif //  PS_DEC
#ifdef PS_DEC
extern const int8_t t_huff_opd[][2];
#endif //  PS_DEC
extern const complex_t Phi_Fract_SubQmf20[];
extern const complex_t Phi_Fract_SubQmf34[];
extern const complex_t Q_Fract_allpass_Qmf[][3];
extern const complex_t Q_Fract_allpass_SubQmf20[][3];
extern const complex_t Q_Fract_allpass_SubQmf34[][3];
#if 0
extern const float quant_rho[8];
extern const uint8_t quant_iid_normal[7];
extern const uint8_t quant_iid_fine[15];
#endif
extern const real_t cos_alphas[];
extern const real_t sin_alphas[];
extern const real_t cos_betas_normal[][8];
extern const real_t sin_betas_normal[][8];
extern const real_t cos_betas_fine[][8];
extern const real_t sin_betas_fine[][8];
extern const real_t sincos_alphas_B_normal[][8];
extern const real_t sincos_alphas_B_fine[][8];
extern const real_t cos_gammas_normal[][8];
extern const real_t cos_gammas_fine[][8];
extern const real_t sin_gammas_normal[][8];
extern const real_t sin_gammas_fine[][8];
extern const real_t sf_iid_normal[];
extern const real_t sf_iid_fine[];
#ifdef SSR_DEC
void gc_set_protopqf(real_t* p_proto);
#endif
#ifdef SBR_DEC
    #ifndef FIXED_POINT
extern const real_t E_pan_tab[25];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifndef FIXED_POINT
extern const real_t E_deq_tab[64];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifndef FIXED_POINT
extern const real_t Q_div2_tab[31];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifndef FIXED_POINT
extern const real_t Q_div2_tab_left[31][13];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifndef FIXED_POINT
extern const real_t Q_div2_tab_right[31][13];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifndef FIXED_POINT
extern const real_t Q_div_tab[31];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifndef FIXED_POINT
extern const real_t Q_div_tab_left[31][13];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifndef FIXED_POINT
extern const real_t Q_div_tab_right[31][13];
    #endif // FIXED_POINT
#endif // SBR_DEC
extern const int8_t t_huffman_env_1_5dB[120][2];
extern const int8_t f_huffman_env_1_5dB[120][2];
extern const int8_t t_huffman_env_bal_1_5dB[48][2];
extern const int8_t f_huffman_env_bal_1_5dB[48][2];
extern const int8_t t_huffman_env_3_0dB[62][2];
extern const int8_t f_huffman_env_3_0dB[62][2];
extern const int8_t t_huffman_env_bal_3_0dB[24][2];
extern const int8_t f_huffman_env_bal_3_0dB[24][2];
extern const int8_t t_huffman_noise_3_0dB[62][2];
extern const int8_t t_huffman_noise_bal_3_0dB[24][2];
#ifdef SBR_DEC
    #ifndef FIXED_POINT
        #ifdef LOG2_TEST
extern const real_t log_Qplus1_pan[31][13];
        #endif // LOG2_TEST
    #endif // FIXED_POINT
#endif // SBR_DEC
extern const complex_t V[];
#ifdef SBR_DEC
    #ifndef FIXED_POINT
        #ifdef LOG2_TEST
extern const real_t log_Qplus1[31];
        #endif // LOG2_TEST
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifdef FIXED_POINT
extern const real_t log2_int_tab[];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifdef FIXED_POINT
extern const real_t pan_log2_tab[];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifdef FIXED_POINT
extern const real_t log_Qplus1_pan[31][13];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifdef FIXED_POINT
extern const real_t log_Qplus1[31];
    #endif // FIXED_POINT
#endif // SBR_DEC
#ifdef SBR_DEC
    #ifndef FIXED_POINT
        #ifdef LOG2_TEST
extern const real_t log2_int_tab[];
extern const real_t pan_log2_tab[];
        #endif // LOG2_TEST
    #endif // FIXED_POINT
#endif // SBR_DEC
extern const real_t qmf_c[640];
#ifdef SBR_DEC
extern const complex_t qmf32_pre_twiddle[];
#endif /*SBR_DEC*/