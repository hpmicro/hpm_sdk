/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "hpm_ethernetif.h"
#include "hpm_rng_drv.h"
#include "lwip/init.h"

#include "httpd_mbedtls.h"
#include "lwip_conf.h"

#include "mbedtls/entropy.h"
#include "mbedtls/certs.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/debug.h"
#include "mbedtls/ssl.h"
#include "mbedtls/ssl_cache.h"
#include "mbedtls/x509.h"

#define DEBUG_LEVEL 0
#define PRINTF printf

const char *pers = "ssl_server";

mbedtls_entropy_context entropy;
mbedtls_ctr_drbg_context ctr_drbg;
mbedtls_ssl_context ssl;
mbedtls_ssl_config conf;
mbedtls_x509_crt srvcert;
mbedtls_pk_context pkey;
#if defined(MBEDTLS_SSL_CACHE_C)
mbedtls_ssl_cache_context cache;
#endif

/* Entropy poll callback for a hardware source */
#if defined(MBEDTLS_ENTROPY_HARDWARE_ALT)
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen)
{
    hpm_stat_t stat;

    (void)data;

    stat = rng_rand_wait(HPM_RNG, output, len);
    *olen = len;
    return (stat == status_success) ? 0 : (int)stat;
}
#endif

static void my_debug(void *ctx, int level, const char *file, int line, const char *str)
{
    (void)ctx;
    (void)level;

    PRINTF("\r\n%s, at line %d in file %s\n", str, line, file);
}

static int https_server_crypto_init(void)
{
    int ret;

    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&conf);
    mbedtls_x509_crt_init(&srvcert);
    mbedtls_pk_init(&pkey);
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&ctr_drbg);

#if defined(MBEDTLS_DEBUG_C)
    mbedtls_debug_set_threshold(DEBUG_LEVEL);
#endif

    /* Embedded test certificates; replace with a real cert/key for production. */
    ret = mbedtls_x509_crt_parse(&srvcert, (const unsigned char *)mbedtls_test_srv_crt,
                                 mbedtls_test_srv_crt_len);
    if (ret != 0) {
        printf("https_server: mbedtls_x509_crt_parse returned %d\n", ret);
        return ret;
    }

#if (!defined(MBEDTLS_ECDSA_C) || defined(MBEDTLS_ECP_DP_SECP384R1_ENABLED))
    ret = mbedtls_x509_crt_parse(&srvcert, (const unsigned char *)mbedtls_test_cas_pem,
                                 mbedtls_test_cas_pem_len);
    if (ret != 0) {
        printf("https_server: mbedtls_x509_crt_parse returned %d\n", ret);
        return ret;
    }
#endif

    ret = mbedtls_pk_parse_key(&pkey, (const unsigned char *)mbedtls_test_srv_key,
                               mbedtls_test_srv_key_len, NULL, 0);
    if (ret != 0) {
        printf("https_server: mbedtls_pk_parse_key returned %d\n", ret);
        return ret;
    }

    ret = mbedtls_ctr_drbg_seed(&ctr_drbg, mbedtls_entropy_func, &entropy,
                                (const unsigned char *)pers, strlen(pers));
    if (ret != 0) {
        printf("https_server: mbedtls_ctr_drbg_seed returned %d\n", ret);
        return ret;
    }

    ret = mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_SERVER,
                                      MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
    if (ret != 0) {
        printf("https_server: mbedtls_ssl_config_defaults returned %d\n", ret);
        return ret;
    }

    mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &ctr_drbg);
    mbedtls_ssl_conf_dbg(&conf, my_debug, NULL);
#if defined(MBEDTLS_SSL_CACHE_C)
    mbedtls_ssl_conf_session_cache(&conf, &cache, mbedtls_ssl_cache_get, mbedtls_ssl_cache_set);
#endif
    mbedtls_ssl_conf_ca_chain(&conf, srvcert.next, NULL);

    ret = mbedtls_ssl_conf_own_cert(&conf, &srvcert, &pkey);
    if (ret != 0) {
        printf("https_server: mbedtls_ssl_conf_own_cert returned %d\n", ret);
        return ret;
    }

    ret = mbedtls_ssl_setup(&ssl, &conf);
    if (ret != 0) {
        printf("https_server: mbedtls_ssl_setup returned %d\n", ret);
        return ret;
    }

    return 0;
}

int main(void)
{
    hpm_stat_t stat;

    board_init();

#if defined(CONFIG_MBEDTLS_USE_HPM_SDP) && CONFIG_MBEDTLS_USE_HPM_SDP
    clock_add_to_group(clock_sdp, BOARD_RUNNING_CORE & 0x1);
#endif
    clock_add_to_group(clock_rng, BOARD_RUNNING_CORE & 0x1);
    stat = rng_init(HPM_RNG);
    if (stat != status_success) {
        printf("https_server: rng_init failed: 0x%x\n", stat);
    }

    lwip_init();

    lwip_conf_status_register();
    if (lwip_conf_init_all() != 0) {
        printf("https_server: netif init failed\n");
        for (;;) {
        }
    }

    if (https_server_crypto_init() != 0) {
        for (;;) {
        }
    }

    httpd_mbedtls_init(&ssl);
    printf("\r\n***********************************************\r\n");
    printf(" mbedTLS HTTPS Server example\r\n");
    printf("***********************************************\r\n");

    /* NO_SYS: poll the ENET event loop, which also runs the lwIP timers. */
    for (;;) {
        hpm_lwip_enet_event_handle_loop();
    }
}
