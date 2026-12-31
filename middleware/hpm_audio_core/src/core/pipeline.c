/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "pipeline_internal.h"
#include "../dsp/eqnb_internal.h"
#include "../dsp/te_internal.h"

#include <math.h>

/*
 * Worst-case boost (dB, >= 0) of the fixed frequency-shaping section
 * (EQ user / EQ product / treble). DBE protects its own enhancement branch
 * in both LOW_SHELF and DYNAMIC_BPF modes, so HDRM always excludes it.
 */
typedef struct pipeline_response {
    hpm_response_coef_t section[2 * HPM_EQ_MAX_SECTIONS + 1];
    unsigned int user_end, product_end, count;
    float sample_rate, treble_scale;
} pipeline_response_t;

static void pipeline_response_init(pipeline_response_t *response, const hpm_pipeline_t *pl)
{
    const hpm_eqnb_t *eqs[] = { &pl->eq_user, &pl->eq_prod };
    const int enabled[] = { pl->params.eq_user.enable, pl->params.eq_prod.enable };
    response->count = 0;
    response->sample_rate = pl->sample_rate;
    response->treble_scale = 1;
    for (unsigned int e = 0; e < 2; ++e) {
        if (enabled[e]) {
            for (unsigned int i = 0; i < eqs[e]->nsections; ++i) {
                response->section[response->count++] = hpm_eqnb_response_section(eqs[e], i);
            }
        }
        if (e == 0) {
            response->user_end = response->count;
        }
    }
    response->product_end = response->count;
    if (pl->params.te.enable) {
        response->section[response->count++] = hpm_te_response(&pl->te);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        response->treble_scale = pl->te.output_scale;
#endif
    }
}

static float pipeline_filter_db(const pipeline_response_t *response, float f)
{
    hpm_response_phase_t phase = hpm_response_phase(response->sample_rate, f);
    if (response->count == 1) {
        float mag = hpm_response_magnitude(&response->section[0], &phase);
        if (!response->product_end) {
            mag = response->treble_scale * mag;
        }
        return 20.0f * log10f(mag > 1e-9f ? mag : 1e-9f);
    }
    float user = 1, product = 1;
    unsigned int i = 0;
    /*
     * Preserve section and module multiplication order, including the float
     * rounding at each original magnitude API boundary.
     */
    for (; i < response->user_end; ++i) {
        user *= hpm_response_magnitude(&response->section[i], &phase);
    }
    for (; i < response->product_end; ++i) {
        product *= hpm_response_magnitude(&response->section[i], &phase);
    }
    float mag = user * product;
    if (i < response->count) {
        mag *= response->treble_scale * hpm_response_magnitude(&response->section[i], &phase);
    }
    return 20.0f * log10f(mag > 1e-9f ? mag : 1e-9f);
}

static float pipeline_max_boost_db(const hpm_pipeline_t *pl)
{
    const hpm_audio_params_t *p = &pl->params;
    float avl_boost = p->avl.enable && isfinite(p->avl.max_boost_db) && p->avl.max_boost_db > 0 ? p->avl.max_boost_db : 0;
    unsigned int sections = (p->eq_user.enable ? pl->eq_user.nsections : 0) + (p->eq_prod.enable ? pl->eq_prod.nsections : 0);
    int treble_active = p->te.enable && p->te.effect_db != 0;
    if (!sections && !treble_active) {
        return avl_boost;
    }
    /*
     * A lone nonnegative peaking section has one response maximum. Its
     * exact center is sampled below, so only the two neighboring intervals
     * need refinement. Composite responses retain the full interval scan.
     */
    int single_peak = !treble_active && sections == 1 &&
                      ((p->eq_user.enable && p->eq_user.nbands == 1 && !p->eq_user.hpf_enable && !p->eq_user.lpf_enable && p->eq_user.bands[0].gain_db >= 0) ||
                       (p->eq_prod.enable && p->eq_prod.nbands == 1 && !p->eq_prod.hpf_enable && !p->eq_prod.lpf_enable && p->eq_prod.bands[0].gain_db >= 0));
    unsigned int best = 0;
    /*
     * Include the exact centers of narrow bands; a fixed log grid alone
     * can miss almost the entire boost at Q=50. Search the full effective
     * band, not only 20 Hz..20 kHz. These are control-rate computations.
     */
    float frequencies[96 + 2 * HPM_EQ_MAX_BANDS + 1];
    const hpm_eqnb_params_t *eqs[] = { &p->eq_user, &p->eq_prod };
    float hi = pl->sample_rate * 0.499999f;
    float max_db = 0;
    unsigned int count = 96, i, e;
    if (hi <= 1) {
        return 0;
    }
    for (i = 0; i < 96; ++i) {
        frequencies[i] = powf(hi, (float)i / 95);
    }
    for (e = 0; e < 2; ++e) {
        if (!eqs[e]->enable) {
            continue;
        }
        for (i = 0; i < eqs[e]->nbands && i < HPM_EQ_MAX_BANDS; ++i) {
            frequencies[count++] = eqs[e]->bands[i].freq_hz;
        }
    }
    if (p->te.enable) {
        frequencies[count++] = p->te.corner_hz;
    }
    for (i = 1; i < count; ++i) {
        float f = frequencies[i];
        unsigned int j = i;
        while (j && frequencies[j - 1] > f) {
            frequencies[j] = frequencies[j - 1];
            --j;
        }
        frequencies[j] = f;
    }
    /*
     * Repeated EQ centers are one search location. Keeping duplicates can
     * turn equal-height adjacent peaks into a sampled plateau and exclude
     * the whole interval between them from refinement.
     */
    {
        unsigned int unique = 0;
        for (i = 0; i < count; ++i) {
            if (!unique || frequencies[i] != frequencies[unique - 1]) {
                frequencies[unique++] = frequencies[i];
            }
        }
        count = unique;
    }
    pipeline_response_t response_cache;
    pipeline_response_init(&response_cache, pl);
    for (i = 0; i < count; ++i) {
        float response = pipeline_filter_db(&response_cache, frequencies[i]);
        if (response > max_db) {
            max_db = response;
            best = i;
        }
    }
    /*
     * Examine every distinct interval. Closely overlapping boosts and cuts
     * can hide a peak between samples that are not sampled local maxima.
     * Splitting at every exact band center also avoids one wide bracket
     * spanning several different peaks.
     */
    for (i = 0; i + 1 < count; ++i) {
        if (single_peak && i != best && i + 1 != best) {
            continue;
        }
        float left = logf(frequencies[i]), right = logf(frequencies[i + 1]);
        for (unsigned int iteration = 0; iteration < 24; ++iteration) {
            float x1 = left + (right - left) / 3;
            float x2 = right - (right - left) / 3;
            if (x1 <= left || x2 >= right || x1 >= x2) {
                break;
            }
            float y1 = pipeline_filter_db(&response_cache, expf(x1));
            float y2 = pipeline_filter_db(&response_cache, expf(x2));
            if (y1 > max_db) {
                max_db = y1;
            }
            if (y2 > max_db) {
                max_db = y2;
            }
            if (y1 < y2) {
                left = x1;
            } else {
                right = x2;
            }
        }
    }
    /* Reserve headroom for the maximum AVL boost as well as the joint filter response. */
    return max_db + avl_boost;
}

static void pipeline_update_headroom(hpm_pipeline_t *pl)
{
    /*
     * Disabled HDRM ignores the supplied boost and restores unity. Avoid
     * running a control-rate response search whose result would be discarded.
     */
    float boost = pl->hdrm.enable ? pipeline_max_boost_db(pl) : 0.0f;
    hpm_hdrm_set_max_boost_db(&pl->hdrm, boost);
}

static float pipeline_post_volume_db(const hpm_pipeline_t *pl)
{
    float requested = hpm_vc_clamp_volume_db(pl->params.vc.volume_db);
    float pre_atten_db = pl->params.hdrm.enable ? hpm_hdrm_gain_db(&pl->hdrm) : 0.0f;

    if (!(pre_atten_db <= 0.0f)) {
        pre_atten_db = 0.0f;
    }
    return hpm_vc_clamp_volume_db(requested - pre_atten_db);
}

static void pipeline_update_post_volume(hpm_pipeline_t *pl, int params_changed, int immediate)
{
    float post_db = pipeline_post_volume_db(pl);

    if (params_changed) {
        hpm_vc_params_t post = pl->params.vc;
        post.volume_db = post_db;
        hpm_vc_set_params(&pl->vc, &post);
    } else if (fabsf(post_db - pl->post_vc_db) > 1e-6f) {
        hpm_vc_set_volume_target_db(&pl->vc, &pl->params.vc, post_db);
    }
    pl->post_vc_db = post_db;
    if (immediate) {
        hpm_vc_reset(&pl->vc);
    }
}

hpm_audio_status_t hpm_pipeline_init(hpm_pipeline_t *pl, const hpm_audio_params_t *params, float sample_rate, uint16_t channels,
                                     hpm_rev_quality_t rev_max_quality, void *rev_mem, uint32_t rev_mem_bytes)
{
    hpm_audio_status_t st;

    pl->params = *params;
    pl->params.vc.volume_db = hpm_vc_clamp_volume_db(pl->params.vc.volume_db);
    pl->sample_rate = sample_rate;
    pl->channels = channels;

    hpm_tg_init(&pl->tg, &params->tg, sample_rate);
    hpm_hdrm_init(&pl->hdrm, &params->hdrm);
    hpm_hdrm_set_sample_rate(&pl->hdrm, sample_rate);
    hpm_vc_init(&pl->vc, &pl->params.vc, sample_rate, channels);
    st = hpm_eqnb_init(&pl->eq_user, &params->eq_user, sample_rate, channels);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_eqnb_init(&pl->eq_prod, &params->eq_prod, sample_rate, channels);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_dbe_init(&pl->dbe, &params->dbe, sample_rate, channels);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_te_init(&pl->te, &params->te, sample_rate, channels);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_sat_init(&pl->sat, &params->sat, sample_rate, channels);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_ve_init(&pl->ve, &params->ve, sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_cs_init(&pl->cs, &params->cs, sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    if (rev_mem_bytes > 0u) {
        st = hpm_rev_init(&pl->rev, &params->rev, sample_rate, channels, rev_max_quality, rev_mem, rev_mem_bytes);
        if (st != HPM_AUDIO_STATUS_OK) {
            return st;
        }
        /* Echo the effective tier if the init params exceeded capacity. */
        pl->params.rev.quality = pl->rev.quality;
    }
    /*
     * rev_mem_bytes == 0: REVERB was not declared in the config, so no
     * storage was provisioned; pl->rev stays zeroed and inert.
     */
    st = hpm_xo_init(&pl->xo, &params->xo, sample_rate, channels);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_mbc_init(&pl->mbc, &params->mbc, sample_rate, channels);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_avl_init(&pl->avl, &params->avl, sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_limr_init(&pl->limr, &params->limr, sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_lm_init(&pl->lm, &params->lm, sample_rate, channels);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_limp_init(&pl->limp, &params->limp, sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_psa_init(&pl->psa, &params->psa, sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }

    pipeline_update_headroom(pl);
    pipeline_update_post_volume(pl, 1, 1);
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_pipeline_set_params(hpm_pipeline_t *pl, const hpm_audio_params_t *params)
{
    hpm_audio_status_t st = HPM_AUDIO_STATUS_OK;
    const hpm_eqnb_params_t eq_user_prev = pl->params.eq_user;
    const hpm_eqnb_params_t eq_prod_prev = pl->params.eq_prod;
    const hpm_dbe_params_t dbe_prev = pl->params.dbe;
    const hpm_te_params_t te_prev = pl->params.te;
    const hpm_sat_params_t sat_prev = pl->params.sat;
    const hpm_ve_params_t ve_prev = pl->params.ve;
    const hpm_cs_params_t cs_prev = pl->params.cs;
    const hpm_xo_params_t xo_prev = pl->params.xo;
    const hpm_mbc_params_t mbc_prev = pl->params.mbc;
    const hpm_avl_params_t avl_prev = pl->params.avl;
    const hpm_limr_params_t limr_prev = pl->params.limr;
    const hpm_lm_params_t lm_prev = pl->params.lm;
    const hpm_limp_params_t limp_prev = pl->params.limp;
    const hpm_psa_params_t psa_prev = pl->params.psa;

    pl->params = *params;
    pl->params.vc.volume_db = hpm_vc_clamp_volume_db(pl->params.vc.volume_db);
    hpm_tg_set_params(&pl->tg, &params->tg);
    hpm_hdrm_set_params(&pl->hdrm, &params->hdrm);
    {
        hpm_audio_status_t mst = hpm_eqnb_set_params(&pl->eq_user, &params->eq_user);
        if (mst != HPM_AUDIO_STATUS_OK) {
            pl->params.eq_user = eq_user_prev;
            st = mst;
        }
    }
    {
        hpm_audio_status_t mst = hpm_eqnb_set_params(&pl->eq_prod, &params->eq_prod);
        if (mst != HPM_AUDIO_STATUS_OK) {
            pl->params.eq_prod = eq_prod_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = mst;
            }
        }
    }
    {
        hpm_audio_status_t mst = hpm_dbe_set_params(&pl->dbe, &params->dbe);
        if (mst != HPM_AUDIO_STATUS_OK) {
            pl->params.dbe = dbe_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = mst;
            }
        }
    }
    {
        hpm_audio_status_t mst = hpm_te_set_params(&pl->te, &params->te);
        if (mst != HPM_AUDIO_STATUS_OK) {
            pl->params.te = te_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = mst;
            }
        }
    }
    {
        hpm_audio_status_t mst = hpm_sat_set_params(&pl->sat, &params->sat);
        if (mst != HPM_AUDIO_STATUS_OK) {
            pl->params.sat = sat_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = mst;
            }
        }
    }
    {
        hpm_audio_status_t mst = hpm_ve_set_params(&pl->ve, &params->ve);
        if (mst != HPM_AUDIO_STATUS_OK) {
            pl->params.ve = ve_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = mst;
            }
        }
    }
    {
        hpm_audio_status_t mst = hpm_cs_set_params(&pl->cs, &params->cs);
        if (mst != HPM_AUDIO_STATUS_OK) {
            pl->params.cs = cs_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = mst;
            }
        }
    }

    {
        hpm_audio_status_t rst = hpm_rev_set_params(&pl->rev, &params->rev);
        if (rst != HPM_AUDIO_STATUS_OK) {

            pl->params.rev.enable = 0;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = rst;
            }
        } else {
            /* Record the quality that fits the allocated delay storage. */
            pl->params.rev.quality = pl->rev.quality;
        }
    }

    {
        hpm_audio_status_t xst = hpm_xo_set_params(&pl->xo, &params->xo);
        if (xst != HPM_AUDIO_STATUS_OK) {
            pl->params.xo = xo_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = xst;
            }
        }
    }

    {
        hpm_audio_status_t mst = hpm_mbc_set_params(&pl->mbc, &params->mbc);
        if (mst != HPM_AUDIO_STATUS_OK) {
            pl->params.mbc = mbc_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = mst;
            }
        }
    }
    {
        hpm_audio_status_t dst = hpm_avl_set_params(&pl->avl, &params->avl);
        if (dst != HPM_AUDIO_STATUS_OK) {
            pl->params.avl = avl_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = dst;
            }
        }
    }
    {
        hpm_audio_status_t dst = hpm_limr_set_params(&pl->limr, &params->limr);
        if (dst != HPM_AUDIO_STATUS_OK) {
            pl->params.limr = limr_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = dst;
            }
        }
    }
    {
        hpm_audio_status_t dst = hpm_lm_set_params(&pl->lm, &params->lm);
        if (dst != HPM_AUDIO_STATUS_OK) {
            pl->params.lm = lm_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = dst;
            }
        }
    }
    {
        hpm_audio_status_t dst = hpm_limp_set_params(&pl->limp, &params->limp);
        if (dst != HPM_AUDIO_STATUS_OK) {
            pl->params.limp = limp_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = dst;
            }
        }
    }
    {
        hpm_audio_status_t pst = hpm_psa_set_params(&pl->psa, &params->psa);
        if (pst != HPM_AUDIO_STATUS_OK) {
            pl->params.psa = psa_prev;
            if (st == HPM_AUDIO_STATUS_OK) {
                st = pst;
            }
        }
    }

    pipeline_update_headroom(pl);
    pipeline_update_post_volume(pl, 1, 0);
    return st;
}

void hpm_pipeline_reset(hpm_pipeline_t *pl)
{
    hpm_tg_reset(&pl->tg);
    hpm_hdrm_reset(&pl->hdrm);
    hpm_vc_reset(&pl->vc);
    hpm_eqnb_reset(&pl->eq_user);
    hpm_eqnb_reset(&pl->eq_prod);
    hpm_dbe_reset(&pl->dbe);
    hpm_te_reset(&pl->te);
    hpm_sat_reset(&pl->sat);
    hpm_ve_reset(&pl->ve);
    hpm_cs_reset(&pl->cs);
    hpm_rev_reset(&pl->rev);
    hpm_xo_reset(&pl->xo);
    hpm_mbc_reset(&pl->mbc);
    hpm_avl_reset(&pl->avl);
    hpm_limr_reset(&pl->limr);
    hpm_lm_reset(&pl->lm);
    hpm_limp_reset(&pl->limp);
    hpm_psa_reset(&pl->psa);
}

uint32_t hpm_pipeline_latency_samples(const hpm_pipeline_t *pl)
{
    uint32_t latency = 0u;

    if (pl == NULL) {
        return 0u;
    }
    if (pl->sat.enable) {
        latency += (uint32_t)hpm_sat_get_latency_samples(&pl->sat);
    }
    if (pl->lm.enable) {
        latency += hpm_limp_latency(&pl->lm.limiter);
    }
    if (pl->limp.enable) {
        latency += hpm_limp_latency(&pl->limp);
    }
    return latency;
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
/*
 * Preserve wide intermediate signals through the adjacent linear modules.
 * Each module retains its own parameters, state and enable/reset semantics.
 */
static void pipeline_process_filters(hpm_pipeline_t *pl, uint16_t ch, hpm_sample_t *buf, uint32_t n)
{
    if (ch >= HPM_MAX_CHANNELS) {
        return;
    }
    int64_t work[64];
    for (uint32_t off = 0; off < n;) {
        uint32_t count = n - off < 64 ? n - off : 64;
        for (uint32_t i = 0; i < count; ++i) {
            work[i] = (int64_t)buf[off + i] * 4;
        }
        if (pl->params.eq_user.enable) {
            hpm_eqnb_process_wide_channel(&pl->eq_user, ch, work, count);
        }
        if (pl->params.eq_prod.enable) {
            hpm_eqnb_process_wide_channel(&pl->eq_prod, ch, work, count);
        }
        if (pl->params.te.enable) {
            hpm_te_process_wide_channel(&pl->te, ch, work, count);
        }
        for (uint32_t i = 0; i < count; ++i) {
            buf[off + i] = hpm__sat_i32(hpm__rshift_round_i64(work[i], 2));
        }
        off += count;
    }
}
#endif

/*
 * Run the full-range chain in place over planar per-channel buffers.
 * The crossover is deliberately NOT applied here: its bands leave the chain
 * (see hpm_pipeline_process_split), there is no in-chain recombine.
 */
static void pipeline_process_chain(hpm_pipeline_t *pl, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    uint16_t c;
    const hpm_audio_params_t *p = &pl->params;
    float input_rms = 0.0f;

    /*
     * With a physical input source, REF_INPUT is measured at the pipeline
     * entrance, before headroom, EQ or any other effect. When TG replaces the
     * source below, its generated block becomes the effective pipeline input
     * and is measured after generation instead.
     */
    if (p->limr.enable && (p->limr.reference == HPM_LIMR_REF_INPUT) && (p->tg.mode == HPM_TG_OFF)) {
        input_rms = hpm_limr_measure_rms(ch_bufs, channels, n);
    }

    /*
     * Tone generator first: the test signal is produced ahead of every
     * other algorithm and REPLACES the input, so a sweep measures the whole
     * downstream chain. Off by default.
     */
    if (p->tg.mode != HPM_TG_OFF) {
        hpm_tg_generate(&pl->tg, ch_bufs[0], n);
        for (c = 1; c < channels; ++c) {
            uint32_t i;
            for (i = 0; i < n; ++i) {
                ch_bufs[c][i] = ch_bufs[0][i];
            }
        }
        if (p->limr.enable && (p->limr.reference == HPM_LIMR_REF_INPUT)) {
            input_rms = hpm_limr_measure_rms(ch_bufs, channels, n);
        }
    }

    /* Automatic head-room: pre-attenuate ahead of the boost section. */
    if (p->hdrm.enable) {
        hpm_hdrm_process(&pl->hdrm, ch_bufs, channels, n);
    }

    /* Per-channel frequency-shaping modules. */
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    if (p->eq_user.enable || p->eq_prod.enable || p->te.enable) {
        for (c = 0; c < channels; ++c) {
            pipeline_process_filters(pl, c, ch_bufs[c], n);
        }
    }
#else
    {
        if (p->eq_user.enable) {
            for (c = 0; c < channels; ++c) {
                hpm_eqnb_process_channel(&pl->eq_user, c, ch_bufs[c], n);
            }
        }
        if (p->eq_prod.enable) {
            for (c = 0; c < channels; ++c) {
                hpm_eqnb_process_channel(&pl->eq_prod, c, ch_bufs[c], n);
            }
        }
    }
    if (p->te.enable) {
        for (c = 0; c < channels; ++c) {
            hpm_te_process_channel(&pl->te, c, ch_bufs[c], n);
        }
    }
#endif
    if (p->dbe.enable) {
        hpm_dbe_process(&pl->dbe, ch_bufs, channels, n);
    }

    /* Saturation distortion (after EQ/enhancement section, before dynamics). */
    if (p->sat.enable) {
        hpm_sat_process(&pl->sat, ch_bufs, channels, n);
    }

    /* Voice enhancer. */
    if (p->ve.enable) {
        hpm_ve_process(&pl->ve, ch_bufs, channels, n);
    }

    /* Stereo widening (stereo only). */
    if (p->cs.enable && channels == 2) {
        hpm_cs_process_stereo(&pl->cs, ch_bufs[0], ch_bufs[1], n);
    }

    /* Product reverb: after spatial widening, before dynamics/limiters. */
    if (p->rev.enable) {
        hpm_rev_process(&pl->rev, ch_bufs, channels, n);
    }

    /* Multiband dynamics (channel-linked). */
    if (p->mbc.enable) {
        hpm_mbc_process(&pl->mbc, ch_bufs, channels, n);
    }

    /* Dynamics (channel-linked). */
    if (p->avl.enable) {
        hpm_avl_process(&pl->avl, ch_bufs, channels, n);
    }
    if (p->lm.enable) {
        hpm_lm_process(&pl->lm, ch_bufs, channels, n);
    }
    /*
     * RMS limiting follows every gain-raising dynamics stage. LIMP and the
     * final volume split can only attenuate after this point, so the LIMR
     * ceiling remains valid at the pipeline output.
     */
    if (p->limr.enable) {
        hpm_limr_process_with_input_rms(&pl->limr, ch_bufs, channels, n, input_rms);
    }
    if (p->limp.enable) {
        hpm_limp_process(&pl->limp, ch_bufs, channels, n);
    }

    /* Analysis tap (does not modify audio). */
    if (p->psa.enable) {
        hpm_psa_process(&pl->psa, ch_bufs, channels, n);
    }

    /*
     * Output volume control. HDRM already provides the automatic
     * pre-attenuation needed by the boost section, so VC is post-only. Keep it
     * after PSA so that volume control does not affect the reported
     * spectrum.
     */
    if (p->vc.enable) {
        /*
         * HDRM may be releasing adaptively, so derive the post-VC remainder
         * from the pre-attenuation actually applied to this block.
         */
        pipeline_update_post_volume(pl, 0, 0);
        for (c = 0; c < channels; ++c) {
            hpm_vc_process_channel(&pl->vc, c, ch_bufs[c], n);
        }
    }
}

hpm_audio_status_t hpm_pipeline_process(hpm_pipeline_t *pl, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    pipeline_process_chain(pl, ch_bufs, channels, n);
    return pl->params.xo.enable ? HPM_AUDIO_STATUS_XO_BANDS_DROPPED : HPM_AUDIO_STATUS_OK;
}

void hpm_pipeline_process_split(hpm_pipeline_t *pl, hpm_sample_t *const *ch_bufs, hpm_sample_t *const *low_bufs, hpm_sample_t *const *high_bufs,
                                uint16_t channels, uint32_t n)
{
    uint16_t c;
    uint32_t i;

    pipeline_process_chain(pl, ch_bufs, channels, n);

    /*
     * Output crossover: LAST stage, right before the DAC/outputs. Each
     * channel is split into an independent low and high band; the caller
     * routes the bands to separate drivers. low_bufs[c] may alias
     * ch_bufs[c]; high_bufs[c] must not.
     */
    if (pl->params.xo.enable) {
        for (c = 0; c < channels; ++c) {
            hpm_xo_process_channel(&pl->xo, c, ch_bufs[c], low_bufs[c], high_bufs[c], n);
        }
    } else {
        /*
         * Crossover off: low carries the full-range signal, high is silence,
         * so low+high still reconstructs the processed signal.
         */
        for (c = 0; c < channels; ++c) {
            for (i = 0; i < n; ++i) {
                low_bufs[c][i] = ch_bufs[c][i];
                high_bufs[c][i] = hpm_f2s(0.0f);
            }
        }
    }
}
