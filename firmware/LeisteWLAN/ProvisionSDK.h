#include <mbedtls/md5.h>
#pragma once
// Öffentliche Konstanten der normalen Einrichtung, TuyaOpen ap_netcfg.c (ohne PIN).
// Kein Geräteschlüssel, keine persönlichen Daten.
namespace ApSDK {
// Originalfunktion aus TuyaOpen, src/system/netmgr/src/ap_netcfg.c (94f3831).
// Copyright (c) 2021-2024 Tuya Inc., Apache-2.0. Adapter für mbedTLS.
constexpr size_t APP_KEY_LEN = 16;
static inline int tal_md5_ret(const uint8_t *d, size_t n, uint8_t *out) {
  return mbedtls_md5(d,n,out);
}
static void ap_app_key_make(uint8_t *app_key)
{
    uint8_t app_key_encode[APP_KEY_LEN] = {0};

    app_key[0]  = 'O';
    app_key[1]  = 'X';
    app_key[2]  = 'L';
    app_key[3]  = 'v';
    app_key[4]  = 's';
    app_key[5]  = 'l';
    app_key[6]  = 'C';
    app_key[7]  = 'v';
    app_key[8]  = 'U';
    app_key[9]  = 'x';
    app_key[10] = 'c';
    app_key[11] = 'T';
    app_key[12] = 'P';
    app_key[13] = 'L';
    app_key[14] = 'G';
    app_key[15] = 'O';

    tal_md5_ret(app_key, APP_KEY_LEN, app_key_encode);
    memcpy(app_key, app_key_encode, APP_KEY_LEN);
}
inline unsigned char protokoll[APP_KEY_LEN];
constexpr unsigned char standardIdentitaet[] = "psk_identity";
constexpr unsigned char standardProfil[] = "123456";
}
