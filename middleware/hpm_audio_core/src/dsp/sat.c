/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "sat.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI HPM_AUDIO_PI
#endif

#define HPM_SAT_BLOCK          64U
#define HPM_SAT_SMOOTH_MS      5.0f
#define HPM_SAT_DC_HZ          2.0f
#define HPM_SAT_CURVE_MAX_K    1.5f
#define HPM_SAT_ASYMMETRY_MAX  0.05f
#define HPM_SAT_TANH_LUT_SCALE 64.0f
#define HPM_SAT_TANH_LUT_MAX   4.0f

/* tanh(x), x=0..4 in steps of 1/64. This table is private to SAT. */
static const float s_tanh_lut[257] = {
    0.0000000000e+0f, 1.5623728558e-2f, 3.1239831446e-2f, 4.6840697873e-2f, 6.2418746748e-2f, 7.7966441375e-2f, 9.3476303969e-2f, 1.0894092992e-1f,
    1.2435300177e-1f, 1.3970530283e-1f, 1.5499073037e-1f, 1.7020230841e-1f, 1.8533319991e-1f, 2.0037671852e-1f, 2.1532633967e-1f, 2.3017571103e-1f,
    2.4491866240e-1f, 2.5954921481e-1f, 2.7406158896e-1f, 2.8845021297e-1f, 3.0270972933e-1f, 3.1683500112e-1f, 3.3082111749e-1f, 3.4466339836e-1f,
    3.5835739835e-1f, 3.7189891002e-1f, 3.8528396627e-1f, 3.9850884212e-1f, 4.1157005567e-1f, 4.2446436848e-1f, 4.3718878514e-1f, 4.4974055235e-1f,
    4.6211715726e-1f, 4.7431632526e-1f, 4.8633601722e-1f, 4.9817442623e-1f, 5.0982997374e-1f, 5.2130130535e-1f, 5.3258728617e-1f, 5.4368699568e-1f,
    5.5459972235e-1f, 5.6532495791e-1f, 5.7586239129e-1f, 5.8621190237e-1f, 5.9637355548e-1f, 6.0634759271e-1f, 6.1613442711e-1f, 6.2573463568e-1f,
    6.3514895239e-1f, 6.4437826104e-1f, 6.5342358814e-1f, 6.6228609572e-1f, 6.7096707421e-1f, 6.7946793534e-1f, 6.8779020511e-1f, 6.9593551676e-1f,
    7.0390560394e-1f, 7.1170229393e-1f, 7.1932750102e-1f, 7.2678321995e-1f, 7.3407151960e-1f, 7.4119453682e-1f, 7.4815447033e-1f, 7.5495357496e-1f,
    7.6159415596e-1f, 7.6807856349e-1f, 7.7440918743e-1f, 7.8058845224e-1f, 7.8661881211e-1f, 7.9250274627e-1f, 7.9824275454e-1f, 8.0384135306e-1f,
    8.0930107020e-1f, 8.1462444272e-1f, 8.1981401208e-1f, 8.2487232095e-1f, 8.2980190999e-1f, 8.3460531465e-1f, 8.3928506236e-1f, 8.4384366971e-1f,
    8.4828363996e-1f, 8.5260746059e-1f, 8.5681760111e-1f, 8.6091651099e-1f, 8.6490661772e-1f, 8.6879032508e-1f, 8.7257001150e-1f, 8.7624802855e-1f,
    8.7982669965e-1f, 8.8330831878e-1f, 8.8669514938e-1f, 8.8998942341e-1f, 8.9319334040e-1f, 8.9630906670e-1f, 8.9933873481e-1f, 9.0228444276e-1f,
    9.0514825364e-1f, 9.0793219520e-1f, 9.1063825945e-1f, 9.1326840247e-1f, 9.1582454417e-1f, 9.1830856818e-1f, 9.2072232180e-1f, 9.2306761596e-1f,
    9.2534622531e-1f, 9.2755988827e-1f, 9.2971030720e-1f, 9.3179914858e-1f, 9.3382804322e-1f, 9.3579858657e-1f, 9.3771233893e-1f, 9.3957082587e-1f,
    9.4137553850e-1f, 9.4312793391e-1f, 9.4482943555e-1f, 9.4648143363e-1f, 9.4808528560e-1f, 9.4964231660e-1f, 9.5115381989e-1f, 9.5262105740e-1f,
    9.5404526018e-1f, 9.5542762892e-1f, 9.5676933447e-1f, 9.5807151836e-1f, 9.5933529331e-1f, 9.6056174379e-1f, 9.6175192650e-1f, 9.6290687098e-1f,
    9.6402758008e-1f, 9.6511503053e-1f, 9.6617017347e-1f, 9.6719393497e-1f, 9.6818721658e-1f, 9.6915089584e-1f, 9.7008582681e-1f, 9.7099284062e-1f,
    9.7187274591e-1f, 9.7272632944e-1f, 9.7355435650e-1f, 9.7435757147e-1f, 9.7513669829e-1f, 9.7589244097e-1f, 9.7662548401e-1f, 9.7733649294e-1f,
    9.7802611474e-1f, 9.7869497832e-1f, 9.7934369496e-1f, 9.7997285875e-1f, 9.8058304704e-1f, 9.8117482082e-1f, 9.8174872522e-1f, 9.8230528983e-1f,
    9.8284502917e-1f, 9.8336844305e-1f, 9.8387601694e-1f, 9.8436822242e-1f, 9.8484551746e-1f, 9.8530834685e-1f, 9.8575714251e-1f, 9.8619232386e-1f,
    9.8661429815e-1f, 9.8702346081e-1f, 9.8742019573e-1f, 9.8780487561e-1f, 9.8817786229e-1f, 9.8853950697e-1f, 9.8889015059e-1f, 9.8923012408e-1f,
    9.8955974861e-1f, 9.8987933594e-1f, 9.9018918859e-1f, 9.9048960018e-1f, 9.9078085564e-1f, 9.9106323147e-1f, 9.9133699596e-1f, 9.9160240946e-1f,
    9.9185972457e-1f, 9.9210918639e-1f, 9.9235103271e-1f, 9.9258549425e-1f, 9.9281279484e-1f, 9.9303315161e-1f, 9.9324677524e-1f, 9.9345387006e-1f,
    9.9365463432e-1f, 9.9384926030e-1f, 9.9403793454e-1f, 9.9422083796e-1f, 9.9439814607e-1f, 9.9457002906e-1f, 9.9473665205e-1f, 9.9489817516e-1f,
    9.9505475369e-1f, 9.9520653826e-1f, 9.9535367495e-1f, 9.9549630544e-1f, 9.9563456711e-1f, 9.9576859320e-1f, 9.9589851292e-1f, 9.9602445158e-1f,
    9.9614653067e-1f, 9.9626486804e-1f, 9.9637957795e-1f, 9.9649077118e-1f, 9.9659855518e-1f, 9.9670303412e-1f, 9.9680430901e-1f, 9.9690247781e-1f,
    9.9699763549e-1f, 9.9708987412e-1f, 9.9717928301e-1f, 9.9726594871e-1f, 9.9734995517e-1f, 9.9743138376e-1f, 9.9751031340e-1f, 9.9758682058e-1f,
    9.9766097947e-1f, 9.9773286199e-1f, 9.9780253785e-1f, 9.9787007466e-1f, 9.9793553793e-1f, 9.9799899120e-1f, 9.9806049606e-1f, 9.9812011224e-1f,
    9.9817789761e-1f, 9.9823390830e-1f, 9.9828819873e-1f, 9.9834082162e-1f, 9.9839182813e-1f, 9.9844126781e-1f, 9.9848918873e-1f, 9.9853563748e-1f,
    9.9858065920e-1f, 9.9862429769e-1f, 9.9866659538e-1f, 9.9870759342e-1f, 9.9874733168e-1f, 9.9878584884e-1f, 9.9882318236e-1f, 9.9885936859e-1f,
    9.9889444273e-1f, 9.9892843892e-1f, 9.9896139027e-1f, 9.9899332885e-1f, 9.9902428575e-1f, 9.9905429113e-1f, 9.9908337420e-1f, 9.9911156328e-1f,
    9.9913888584e-1f, 9.9916536848e-1f, 9.9919103700e-1f, 9.9921591642e-1f, 9.9924003097e-1f, 9.9926340415e-1f, 9.9928605873e-1f, 9.9930801679e-1f,
    9.9932929974e-1f
};

/*
 * The halfband filters were designed for a normalized 20/24 passband edge
 * and 28/24 stopband edge at each 2x stage. Coefficients on the center parity
 * are zero except for the center tap. Only one half of the symmetric side
 * coefficients is stored.
 *
 * NORMAL: 25 taps, about 0.19 dB passband ripple and 39 dB stopband rejection.
 * HIGH:   33 taps, about 0.06 dB passband ripple and 49 dB stopband rejection.
 * The historical unity-DC normalization biased the cascaded response upward.
 * Center the halfband ripple with -0.05 dB per NORMAL filter and -0.025 dB
 * per HIGH filter. The complete paths also include the full final decimators
 * below. The interpolation scale slightly reduces the curve input gain.
 */
static const float s_hb25_side[6] = { -1.1552492734e-02f, 1.6918663943e-02f, -2.9749913722e-02f, 5.1745822084e-02f, -9.8950720479e-02f, 3.1737122749e-01f };

static const float s_hb33_side[8] = { -3.9347406634e-03f, 6.5847445491e-03f, -1.1856590114e-02f, 1.9900655101e-02f,
                                      -3.2419683356e-02f, 5.3754736719e-02f, -9.9936275044e-02f, 3.1633965679e-01f };

static const hpm_fir_halfband_desc_t s_hb25 = { s_hb25_side, 6U, 5.0269490079e-01f };

static const hpm_fir_halfband_desc_t s_hb33 = { s_hb33_side, 8U, 5.0026089881e-01f };

/*
 * Final HIGH decimator: full symmetric FIR, passband 0..5/24 and
 * stopband 1/4..1/2 of its input rate. Unlike a halfband, it suppresses
 * nonlinear sum tones already at the destination Nyquist boundary.
 * A +0.01 dB coefficient scale centers the full path including DC blocking.
 */
static const float s_high_final[31] = { -1.13133264757e-03f, -2.70837529019e-03f, 1.58958319093e-03f,  2.24861269176e-03f,  -7.54708718303e-04f,
                                        -3.67120624139e-03f, 2.52985436328e-05f,  4.94011103561e-03f,  1.47241663103e-03f,  -6.10706634779e-03f,
                                        -3.75722145992e-03f, 6.83703114259e-03f,  6.89669996305e-03f,  -6.76511457737e-03f, -1.08553348740e-02f,
                                        5.45452617218e-03f,  1.55017262262e-02f,  -2.39793365955e-03f, -2.06067135000e-02f, -3.03133170038e-03f,
                                        2.58585786367e-02f,  1.17433352226e-02f,  -3.08907297852e-02f, -2.54403175607e-02f, 3.53184667048e-02f,
                                        4.84178544174e-02f,  -3.87821689648e-02f, -9.66248243970e-02f, 4.09886746121e-02f,  3.15405741908e-01f,
                                        4.58829508652e-01f };

static float high_final_down(hpm_sat_final_down_t *state, float even, float odd)
{
    unsigned int i;
    unsigned int newest;
    float sum = 0;
    state->history[state->pos] = even;
    state->pos = (state->pos + 1U) % 61U;
    state->history[state->pos] = odd;
    newest = state->pos;
    state->pos = (state->pos + 1U) % 61U;
    for (i = 0; i < 30; ++i) {
        unsigned int left = newest >= i ? newest - i : newest + 61 - i;
        unsigned int delay = 60 - i;
        unsigned int right = newest >= delay ? newest - delay : newest + 61 - delay;
        sum += s_high_final[i] * (state->history[left] + state->history[right]);
    }
    i = newest >= 30 ? newest - 30 : newest + 31;
    return sum + s_high_final[30] * state->history[i];
}

/*
 * NORMAL final decimator: 37 taps, passband 0..5/24, stopband 1/4..1/2.
 * Mirrored storage removes wrap checks from the convolution; two independent
 * sums shorten the accumulation dependency. Storage fits the existing union.
 */
static const float s_normal_final[19] = { 0.00760855013505f, -0.012614807114f,  -0.0120859928429f, 0.00289036263712f, 0.0124760894105f,
                                          -0.0023327646777f, -0.0185098648071f, -0.0029027860146f, 0.0238818023354f,  0.0111051732674f,
                                          -0.0293914712965f, -0.0245930496603f, 0.0343060418963f,  0.0475612729788f,  -0.0382170341909f,
                                          -0.0959392338991f, 0.0407318547368f,  0.31483450532f,    0.458400040865f };

static float normal_final_down(hpm_sat_normal_down_t *state, float even, float odd)
{
    unsigned int pos = state->pos;
    float sum = 0, sum_odd = 0;
    state->history[pos] = state->history[pos + 37] = even;
    if (++pos == 37) {
        pos = 0;
    }
    state->history[pos] = state->history[pos + 37] = odd;
    const float *newest = &state->history[pos + 37];
    if (++pos == 37) {
        pos = 0;
    }
    state->pos = pos;
    for (unsigned int i = 0; i < 18; i += 2) {
        sum += s_normal_final[i] * (newest[-(int)i] + newest[-(int)(36 - i)]);
        sum_odd += s_normal_final[i + 1] * (newest[-(int)(i + 1)] + newest[-(int)(35 - i)]);
    }
    return (sum + sum_odd) + s_normal_final[18] * newest[-18];
}

typedef struct hpm_sat_curve {
    float k;
    float inv_k;
    float asymmetry;
} hpm_sat_curve_t;

static float clamp_unit(float x)
{
    if (!isfinite(x)) {
        return 0.0f;
    }
    if (x < 0.0f) {
        return 0.0f;
    }
    if (x > 1.0f) {
        return 1.0f;
    }
    return x;
}

static hpm_audio_status_t sat_validate(const hpm_sat_params_t *p, float sample_rate)
{
    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate < 1000.0f) || ((p->enable != 0) && (p->enable != 1)) || (p->quality < HPM_SAT_LOW) ||
        (p->quality > HPM_SAT_HIGH) || !isfinite(p->drive) || (p->drive < 0.0f) || (p->drive > 1.0f) || !isfinite(p->mix) || (p->mix < 0.0f) ||
        (p->mix > 1.0f) || !isfinite(p->output_db) || (p->output_db < -24.0f) || (p->output_db > 12.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

static float tanh_lut(float x)
{
    float ax = fabsf(x);
    float pos;
    float frac;
    float y;
    uint16_t index;

    if (ax >= HPM_SAT_TANH_LUT_MAX) {
        return (x < 0.0f) ? -1.0f : 1.0f;
    }

    pos = ax * HPM_SAT_TANH_LUT_SCALE;
    index = (uint16_t)pos;
    frac = pos - (float)index;
    y = s_tanh_lut[index] + frac * (s_tanh_lut[index + 1U] - s_tanh_lut[index]);
    return (x < 0.0f) ? -y : y;
}

static hpm_sat_curve_t curve_from_drive(float drive)
{
    hpm_sat_curve_t c;
    drive = clamp_unit(drive);
    c.k = HPM_SAT_CURVE_MAX_K * drive;
    c.inv_k = (c.k > 1.0e-6f) ? (1.0f / c.k) : 0.0f;
    c.asymmetry = HPM_SAT_ASYMMETRY_MAX * drive;
    return c;
}

static float waveshape(float x, const hpm_sat_curve_t *curve)
{
    float z;
    float s;

    if (curve->k <= 1.0e-6f) {
        return x;
    }

    z = curve->k * x;
    if (fabsf(z) < (1.0f / HPM_SAT_TANH_LUT_SCALE)) {
        float z2 = z * z;
        /*
         * tanh(z)/k around zero. This avoids magnifying LUT interpolation
         * error when drive is extremely small.
         */
        s = x * (1.0f - z2 / 3.0f);
    } else {
        s = tanh_lut(z) * curve->inv_k;
    }

    return s - curve->asymmetry * s * s;
}

static float mix_sample(float linear, float mix, const hpm_sat_curve_t *curve)
{
    float nonlinear = waveshape(linear, curve);
    return linear + mix * (nonlinear - linear);
}

static float dc_block_tick(hpm_sat_dc_t *state, float x, float coef)
{
    float y = x - state->x1 + coef * state->y1;
    state->x1 = x;
    state->y1 = y;
    return y;
}

static void configure_quality(hpm_sat_t *s, hpm_sat_quality_t quality)
{
    s->quality = quality;
    switch (s->quality) {
    case HPM_SAT_LOW:
        s->os_factor = 1U;
        s->os_stages = 0U;
        s->latency_samples = 0U;
        break;
    case HPM_SAT_HIGH:
        s->os_factor = 4U;
        s->os_stages = 2U;
        /*
         * The two multirate stages have 30.25 samples of group delay.
         * Report the nearest whole sample for integer-delay compensation.
         */
        s->latency_samples = 30U;
        break;
    case HPM_SAT_NORMAL:
    default:
        s->os_factor = 2U;
        s->os_stages = 1U;
        s->latency_samples = 15U;
        break;
    }
}

static void reset_signal_states(hpm_sat_t *s)
{
    uint16_t channel;
    uint16_t stage;

    memset(s->dc, 0, sizeof(s->dc));
    memset(s->down, 0, sizeof(s->down));
    for (channel = 0U; channel < HPM_MAX_CHANNELS; ++channel) {
        for (stage = 0U; stage < HPM_SAT_MAX_OS_STAGES; ++stage) {
            hpm_fir_halfband_up_reset(&s->up[channel][stage]);
        }
    }
}

static void set_smooth_targets(hpm_sat_t *s, const hpm_sat_params_t *p)
{
    float output = hpm_db_to_linear(p->output_db);

    hpm_gain_set_target_linear(&s->drive_smooth, p->drive);
    hpm_gain_set_target_linear(&s->mix_smooth, p->mix);
    hpm_gain_set_target_linear(&s->out_smooth, output);
}

void hpm_sat_params_default(hpm_sat_params_t *p)
{
    if (p == NULL) {
        return;
    }
    p->enable = 0;
    p->quality = HPM_SAT_NORMAL;
    p->drive = 0.50f;
    p->mix = 1.0f;
    p->output_db = 0.0f;
}

hpm_audio_status_t hpm_sat_init(hpm_sat_t *s, const hpm_sat_params_t *p, float sample_rate, uint16_t channels)
{
    hpm_audio_status_t st;
    hpm_sat_params_t safe;

    if (s == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }

    memset(s, 0, sizeof(*s));
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }

    st = sat_validate(p, sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        hpm_sat_params_default(&safe);
        safe.enable = 0;
        p = &safe;
    }

    s->enable = p->enable;
    s->channels = channels;
    s->sample_rate = (isfinite(sample_rate) && (sample_rate >= 1000.0f)) ? sample_rate : 48000.0f;
    s->dc_coef = expf(-2.0f * (float)M_PI * HPM_SAT_DC_HZ / s->sample_rate);
    configure_quality(s, p->quality);

    hpm_gain_init(&s->drive_smooth, p->drive);
    hpm_gain_set_time(&s->drive_smooth, HPM_SAT_SMOOTH_MS, s->sample_rate);
    hpm_gain_init(&s->mix_smooth, p->mix);
    hpm_gain_set_time(&s->mix_smooth, HPM_SAT_SMOOTH_MS, s->sample_rate);
    hpm_gain_init(&s->out_smooth, hpm_db_to_linear(p->output_db));
    hpm_gain_set_time(&s->out_smooth, HPM_SAT_SMOOTH_MS, s->sample_rate);
    reset_signal_states(s);
    return st;
}

hpm_audio_status_t hpm_sat_set_params(hpm_sat_t *s, const hpm_sat_params_t *p)
{
    hpm_audio_status_t st;
    int was_enabled;

    if (s == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = sat_validate(p, s->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }

    was_enabled = s->enable;
    if (p->quality != s->quality) {
        configure_quality(s, p->quality);
        reset_signal_states(s);
    } else if (!was_enabled && p->enable) {
        reset_signal_states(s);
    }

    s->enable = p->enable;
    set_smooth_targets(s, p);
    return HPM_AUDIO_STATUS_OK;
}

void hpm_sat_reset(hpm_sat_t *s)
{
    if (s == NULL) {
        return;
    }
    reset_signal_states(s);
    hpm_gain_set_now_linear(&s->drive_smooth, s->drive_smooth.target);
    hpm_gain_set_now_linear(&s->mix_smooth, s->mix_smooth.target);
    hpm_gain_set_now_linear(&s->out_smooth, s->out_smooth.target);
}

uint16_t hpm_sat_get_latency_samples(const hpm_sat_t *s)
{
    return (s != NULL) ? s->latency_samples : 0U;
}

static float process_sample_low(float x, float mix, const hpm_sat_curve_t *curve)
{
    return mix_sample(x, mix, curve);
}

static float process_sample_normal(hpm_sat_t *s, uint16_t channel, float x, float mix, const hpm_sat_curve_t *curve)
{
    float linear[2];
    float mixed[2];

    hpm_fir_halfband_upsample2(&s->up[channel][0], &s_hb25, x, &linear[0], &linear[1]);
    mixed[0] = mix_sample(linear[0], mix, curve);
    mixed[1] = mix_sample(linear[1], mix, curve);
    return normal_final_down(&s->down[channel].normal_final, mixed[0], mixed[1]);
}

static float process_sample_high(hpm_sat_t *s, uint16_t channel, float x, float mix, const hpm_sat_curve_t *curve)
{
    float stage1[2];
    float linear[4];
    float mixed[4];
    float stage_down[2];

    hpm_fir_halfband_upsample2(&s->up[channel][0], &s_hb33, x, &stage1[0], &stage1[1]);
    hpm_fir_halfband_upsample2(&s->up[channel][1], &s_hb33, stage1[0], &linear[0], &linear[1]);
    hpm_fir_halfband_upsample2(&s->up[channel][1], &s_hb33, stage1[1], &linear[2], &linear[3]);

    mixed[0] = mix_sample(linear[0], mix, curve);
    mixed[1] = mix_sample(linear[1], mix, curve);
    mixed[2] = mix_sample(linear[2], mix, curve);
    mixed[3] = mix_sample(linear[3], mix, curve);

    stage_down[0] = hpm_fir_halfband_downsample2(&s->down[channel].high.inner, &s_hb33, mixed[0], mixed[1]);
    stage_down[1] = hpm_fir_halfband_downsample2(&s->down[channel].high.inner, &s_hb33, mixed[2], mixed[3]);
    return high_final_down(&s->down[channel].high.outer, stage_down[0], stage_down[1]);
}

void hpm_sat_process(hpm_sat_t *s, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    uint32_t offset;

    if (s == NULL || ch_bufs == NULL || !s->enable || channels == 0U || n == 0U) {
        return;
    }
    if (channels > s->channels) {
        channels = s->channels;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }

    for (offset = 0U; offset < n; offset += HPM_SAT_BLOCK) {
        uint32_t block = n - offset;
        uint16_t channel;
        float mix_values[HPM_SAT_BLOCK];
        float output_values[HPM_SAT_BLOCK];
        hpm_sat_curve_t curves[HPM_SAT_BLOCK];
        int params_are_steady;

        if (block > HPM_SAT_BLOCK) {
            block = HPM_SAT_BLOCK;
        }

        params_are_steady =
            s->drive_smooth.current == s->drive_smooth.target && s->mix_smooth.current == s->mix_smooth.target && s->out_smooth.current == s->out_smooth.target;

        if (params_are_steady) {
            curves[0] = curve_from_drive(s->drive_smooth.current);
            mix_values[0] = s->mix_smooth.current;
            output_values[0] = s->out_smooth.current;
        } else {
            uint32_t i;
            for (i = 0U; i < block; ++i) {
                curves[i] = curve_from_drive(hpm_gain_step_value(&s->drive_smooth));
                mix_values[i] = hpm_gain_step_value(&s->mix_smooth);
                output_values[i] = hpm_gain_step_value(&s->out_smooth);
            }
        }

        for (channel = 0U; channel < channels; ++channel) {
            uint32_t i;
            for (i = 0U; i < block; ++i) {
                float x = hpm_s2f(ch_bufs[channel][offset + i]);
                float y;
                uint32_t param_index = params_are_steady ? 0U : i;

                if (s->quality == HPM_SAT_LOW) {
                    y = process_sample_low(x, mix_values[param_index], &curves[param_index]);
                } else if (s->quality == HPM_SAT_HIGH) {
                    y = process_sample_high(s, channel, x, mix_values[param_index], &curves[param_index]);
                } else {
                    y = process_sample_normal(s, channel, x, mix_values[param_index], &curves[param_index]);
                }

                y = dc_block_tick(&s->dc[channel], y, s->dc_coef);
                ch_bufs[channel][offset + i] = hpm_f2s(y * output_values[param_index]);
            }
        }
    }
}
