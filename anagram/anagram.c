#include "anagram.h"
#include <stdlib.h>
#include <string.h>

Anagram *anagram_create(size_t n, size_t m_bits, unsigned k) {
    if (n == 0) return NULL;
    Anagram *a = malloc(sizeof *a);
    if (!a) return NULL;
    a->normal = bloom_create(m_bits, k);
    a->bad = bloom_create(m_bits, k);
    if (!a->normal || !a->bad) {
        bloom_free(a->normal);
        bloom_free(a->bad);
        free(a);
        return NULL;
    }
    a->n = n;
    a->bad_weight = 5.0;
    a->discard_fraction = 0.05;
    return a;
}

void anagram_free(Anagram *a) {
    if (!a) return;
    bloom_free(a->normal);
    bloom_free(a->bad);
    free(a);
}

long anagram_add_bad_content(Anagram *a, const uint8_t *sig, size_t len) {
    if (!a || (!sig && len > 0)) return -1;
    if (len < a->n) return 0;
    size_t windows = len - a->n + 1;
    for (size_t i = 0; i < windows; i++)
        bloom_insert(a->bad, sig + i, a->n);
    return (long)windows;
}

TrainResult anagram_train(Anagram *a, const uint8_t *pkt, size_t len) {
    if (!a || (!pkt && len > 0)) return TRAIN_INVALID;
    if (len < a->n) return TRAIN_TOO_SHORT;
    size_t windows = len - a->n + 1;

    /* 1) conta quantos n-grams do pacote casam com o BF ruim */
    size_t bad_hits = 0;
    for (size_t i = 0; i < windows; i++)
        if (bloom_query(a->bad, pkt + i, a->n)) bad_hits++;

    /* 2) pacote com muita coisa suspeita nao entra no treino (artigo, 2.3.2) */
    if ((double)bad_hits > a->discard_fraction * (double)windows)
        return TRAIN_DISCARDED;

    /* 3) insere no BF normal apenas os n-grams que nao casaram com o BF ruim (invariante A1) */
    for (size_t i = 0; i < windows; i++)
        if (!bloom_query(a->bad, pkt + i, a->n))
            bloom_insert(a->normal, pkt + i, a->n);
    return TRAIN_OK;
}

int anagram_score(const Anagram *a, const uint8_t *pkt, size_t len, ScoreResult *out) {
    if (!a || !out || (!pkt && len > 0)) return -1;
    memset(out, 0, sizeof *out);
    if (len < a->n) return 0; /* sem n-grams: total = 0, score = 0 */

    size_t windows = len - a->n + 1;
    for (size_t i = 0; i < windows; i++) {
        out->total++;
        if (!bloom_query(a->normal, pkt + i, a->n)) { /* n-gram novo */
            if (bloom_query(a->bad, pkt + i, a->n)) out->novel_bad++;
            else out->novel++;
        }
    }
    double T = (double)out->total;
    out->plain_score = (double)(out->novel + out->novel_bad) / T;
    out->score = ((double)out->novel + a->bad_weight * (double)out->novel_bad) / T;
    return 0;
}

bool anagram_is_anomalous(const ScoreResult *r, double threshold) {
    return r && r->score > threshold;
}
