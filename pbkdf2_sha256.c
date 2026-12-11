/**
 * @file pbkdf2_sha256.c
 * @brief SHA-256 (FIPS 180-4) y PBKDF2-HMAC-SHA256 (RFC 8018).
 */
#include "pbkdf2_sha256.h"
#include "utils.h"

#include <stdint.h>
#include <string.h>

enum
{
    BLOQUE_SHA256 = 64
};

typedef struct
{
    uint32_t estado[8];
    uint64_t total;
    unsigned char bloque[BLOQUE_SHA256];
    size_t usado;
} Sha256;

static constexpr uint32_t ESTADO_INICIAL[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                               0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
                                              };

static constexpr uint32_t K[64] =
{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static inline uint32_t rotr(uint32_t x, unsigned n)
{
    return (x >> n) | (x << (32 - n));
}

static void sha256_comprimir(uint32_t estado[8], const unsigned char bloque[BLOQUE_SHA256])
{
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
    {
        w[i] = ((uint32_t)bloque[4 * i] << 24) | ((uint32_t)bloque[4 * i + 1] << 16) |
               ((uint32_t)bloque[4 * i + 2] << 8) | (uint32_t)bloque[4 * i + 3];
    }
    for (int i = 16; i < 64; i++)
    {
        uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = estado[0];
    uint32_t b = estado[1];
    uint32_t c = estado[2];
    uint32_t d = estado[3];
    uint32_t e = estado[4];
    uint32_t f = estado[5];
    uint32_t g = estado[6];
    uint32_t h = estado[7];
    for (int i = 0; i < 64; i++)
    {
        uint32_t t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] +
                      w[i];
        uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    estado[0] += a;
    estado[1] += b;
    estado[2] += c;
    estado[3] += d;
    estado[4] += e;
    estado[5] += f;
    estado[6] += g;
    estado[7] += h;
}

static void sha256_iniciar(Sha256 *ctx)
{
    memcpy(ctx->estado, ESTADO_INICIAL, sizeof(ESTADO_INICIAL));
    ctx->total = 0;
    ctx->usado = 0;
}

static void sha256_agregar(Sha256 *ctx, const unsigned char *datos, size_t largo)
{
    ctx->total += largo;
    while (largo > 0)
    {
        size_t libre = BLOQUE_SHA256 - ctx->usado;
        size_t copiar = largo < libre ? largo : libre;
        memcpy(ctx->bloque + ctx->usado, datos, copiar);
        ctx->usado += copiar;
        datos += copiar;
        largo -= copiar;
        if (ctx->usado == BLOQUE_SHA256)
        {
            sha256_comprimir(ctx->estado, ctx->bloque);
            ctx->usado = 0;
        }
    }
}

static void sha256_terminar(Sha256 *ctx, unsigned char out[SHA256_DIGEST_LEN])
{
    uint64_t bits = ctx->total * 8;

    ctx->bloque[ctx->usado++] = 0x80;
    if (ctx->usado > BLOQUE_SHA256 - 8)
    {
        memset(ctx->bloque + ctx->usado, 0, BLOQUE_SHA256 - ctx->usado);
        sha256_comprimir(ctx->estado, ctx->bloque);
        ctx->usado = 0;
    }
    memset(ctx->bloque + ctx->usado, 0, BLOQUE_SHA256 - 8 - ctx->usado);
    for (int i = 0; i < 8; i++)
    {
        ctx->bloque[BLOQUE_SHA256 - 8 + i] = (unsigned char)(bits >> (56 - 8 * i));
    }
    sha256_comprimir(ctx->estado, ctx->bloque);

    for (int i = 0; i < 8; i++)
    {
        out[4 * i] = (unsigned char)(ctx->estado[i] >> 24);
        out[4 * i + 1] = (unsigned char)(ctx->estado[i] >> 16);
        out[4 * i + 2] = (unsigned char)(ctx->estado[i] >> 8);
        out[4 * i + 3] = (unsigned char)ctx->estado[i];
    }
}

void sha256(const unsigned char *data, size_t len, unsigned char out[SHA256_DIGEST_LEN])
{
    Sha256 ctx;
    sha256_iniciar(&ctx);
    sha256_agregar(&ctx, data, len);
    sha256_terminar(&ctx, out);
}

/* Estados con la clave ya absorbida: cada HMAC de la iteracion cuesta dos
 * compresiones en vez de cuatro. */
typedef struct
{
    Sha256 interno;
    Sha256 externo;
} Hmac;

static void hmac_preparar(Hmac *hmac, const unsigned char *clave, size_t largo)
{
    unsigned char k[BLOQUE_SHA256] = {0};
    unsigned char pad[BLOQUE_SHA256];

    if (largo > BLOQUE_SHA256)
    {
        sha256(clave, largo, k);
    }
    else if (largo > 0)
    {
        memcpy(k, clave, largo);
    }

    for (int i = 0; i < BLOQUE_SHA256; i++)
    {
        pad[i] = k[i] ^ 0x36;
    }
    sha256_iniciar(&hmac->interno);
    sha256_agregar(&hmac->interno, pad, sizeof(pad));

    for (int i = 0; i < BLOQUE_SHA256; i++)
    {
        pad[i] = k[i] ^ 0x5c;
    }
    sha256_iniciar(&hmac->externo);
    sha256_agregar(&hmac->externo, pad, sizeof(pad));

    secure_zero(k, sizeof(k));
    secure_zero(pad, sizeof(pad));
}

/* HMAC(msg || extra). @p out puede ser el mismo buffer que @p msg. */
static void hmac_calcular(const Hmac *hmac, const unsigned char *msg, size_t largo,
                          const unsigned char *extra, size_t largo_extra,
                          unsigned char out[SHA256_DIGEST_LEN])
{
    unsigned char interno[SHA256_DIGEST_LEN];
    Sha256 ctx = hmac->interno;
    sha256_agregar(&ctx, msg, largo);
    sha256_agregar(&ctx, extra, largo_extra);
    sha256_terminar(&ctx, interno);

    ctx = hmac->externo;
    sha256_agregar(&ctx, interno, sizeof(interno));
    sha256_terminar(&ctx, out);
}

int pbkdf2_hmac_sha256(const unsigned char *pass, size_t pass_len, const unsigned char *salt,
                       size_t salt_len, unsigned long iteraciones, unsigned char *out,
                       size_t out_len)
{
    if (!out || iteraciones == 0 || (!pass && pass_len > 0) || (!salt && salt_len > 0))
    {
        return 0;
    }

    Hmac hmac;
    unsigned char u[SHA256_DIGEST_LEN];
    unsigned char t[SHA256_DIGEST_LEN];
    hmac_preparar(&hmac, pass, pass_len);

    uint32_t bloque = 0;
    while (out_len > 0)
    {
        bloque++;
        const unsigned char indice[4] = {(unsigned char)(bloque >> 24),
                                         (unsigned char)(bloque >> 16),
                                         (unsigned char)(bloque >> 8), (unsigned char)bloque
                                        };
        hmac_calcular(&hmac, salt, salt_len, indice, sizeof(indice), u);
        memcpy(t, u, sizeof(t));
        for (unsigned long i = 1; i < iteraciones; i++)
        {
            hmac_calcular(&hmac, u, sizeof(u), NULL, 0, u);
            for (size_t j = 0; j < sizeof(t); j++)
            {
                t[j] ^= u[j];
            }
        }

        size_t copiar = out_len < sizeof(t) ? out_len : sizeof(t);
        memcpy(out, t, copiar);
        out += copiar;
        out_len -= copiar;
    }

    secure_zero(&hmac, sizeof(hmac));
    secure_zero(u, sizeof(u));
    secure_zero(t, sizeof(t));
    return 1;
}
