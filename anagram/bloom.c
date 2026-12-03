#include "bloom.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- Hash proprio: FNV-1a de 64 bits + finalizador (splitmix64) ----
 * Duas funcoes base (sementes diferentes) geram as k posicoes por
 * "double hashing": pos_i = (h1 + i*h2) mod m  [C, Kirsch e Mitzenmacher].
 * O artigo usa hashing universal; esta e uma simplificacao a declarar. */
#define FNV_OFFSET 14695981039346656037ULL
#define FNV_PRIME  1099511628211ULL

static uint64_t fnv1a64(const uint8_t *d, size_t len, uint64_t seed) {
    uint64_t h = FNV_OFFSET ^ seed;
    for (size_t i = 0; i < len; i++) {
        h ^= d[i];
        h *= FNV_PRIME;
    }
    return h;
}

static uint64_t mix64(uint64_t x) {
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27; x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return x;
}

static void base_hashes(const uint8_t *d, size_t len, uint64_t *h1, uint64_t *h2) {
    *h1 = mix64(fnv1a64(d, len, 0));
    *h2 = mix64(fnv1a64(d, len, 0x9e3779b97f4a7c15ULL)) | 1ULL; /* impar: evita passo 0 */
}

Bloom *bloom_create(size_t m_bits, unsigned k) {
    if (m_bits == 0 || k == 0) return NULL;
    Bloom *bf = malloc(sizeof *bf);
    if (!bf) return NULL;
    bf->bits = calloc((m_bits + 7) / 8, 1);
    if (!bf->bits) { free(bf); return NULL; }
    bf->m = m_bits;
    bf->k = k;
    bf->inserts = 0;
    return bf;
}

void bloom_free(Bloom *bf) {
    if (!bf) return;
    free(bf->bits);
    free(bf);
}

void bloom_insert(Bloom *bf, const uint8_t *data, size_t len) {
    if (!bf || (!data && len > 0)) return;
    uint64_t h1, h2;
    base_hashes(data, len, &h1, &h2);
    for (unsigned i = 0; i < bf->k; i++) {
        size_t pos = (size_t)((h1 + (uint64_t)i * h2) % bf->m);
        bf->bits[pos >> 3] |= (uint8_t)(1u << (pos & 7));
    }
    bf->inserts++;
}

bool bloom_query(const Bloom *bf, const uint8_t *data, size_t len) {
    if (!bf || (!data && len > 0)) return false;
    uint64_t h1, h2;
    base_hashes(data, len, &h1, &h2);
    for (unsigned i = 0; i < bf->k; i++) {
        size_t pos = (size_t)((h1 + (uint64_t)i * h2) % bf->m);
        if (!(bf->bits[pos >> 3] & (1u << (pos & 7))))
            return false; /* algum bit 0: certamente ausente */
    }
    return true; /* todos 1: talvez presente */
}

int bloom_merge_or(Bloom *dst, const Bloom *src) {
    if (!dst || !src || dst->m != src->m || dst->k != src->k) return -1;
    size_t nbytes = (dst->m + 7) / 8;
    for (size_t i = 0; i < nbytes; i++) dst->bits[i] |= src->bits[i];
    dst->inserts += src->inserts;
    return 0;
}

double bloom_fill_ratio(const Bloom *bf) {
    if (!bf) return 0.0;
    size_t ones = 0, nbytes = (bf->m + 7) / 8;
    for (size_t i = 0; i < nbytes; i++)
        for (uint8_t b = bf->bits[i]; b; b &= (uint8_t)(b - 1)) ones++;
    return (double)ones / (double)bf->m;
}

double bloom_theoretical_fp(size_t m_bits, unsigned k, size_t n) {
    if (m_bits == 0 || k == 0) return 1.0;
    return pow(1.0 - exp(-(double)k * (double)n / (double)m_bits), (double)k);
}
