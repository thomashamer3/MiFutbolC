/**
 * @file pbkdf2_sha256.h
 * @brief SHA-256 (FIPS 180-4) y PBKDF2-HMAC-SHA256 (RFC 8018) sin dependencias,
 * para derivar el hash de las contraseñas locales.
 */
#ifndef PBKDF2_SHA256_H
#define PBKDF2_SHA256_H

#include <stddef.h>

#define SHA256_DIGEST_LEN 32

/** Calcula el SHA-256 de @p data y lo deja en @p out (32 bytes). */
void sha256(const unsigned char *data, size_t len, unsigned char out[SHA256_DIGEST_LEN]);

/**
 * @brief Deriva @p out_len bytes con PBKDF2-HMAC-SHA256.
 * @return 1 si pudo derivar; 0 si @p out es NULL o @p iteraciones es 0.
 */
[[nodiscard]] int pbkdf2_hmac_sha256(const unsigned char *pass, size_t pass_len,
                                     const unsigned char *salt, size_t salt_len,
                                     unsigned long iteraciones, unsigned char *out,
                                     size_t out_len);

#endif
