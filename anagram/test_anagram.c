/* test_anagram.c - Testes de correcao (sem framework externo). Saida 0 = tudo passou. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "anagram.h"

static int falhas = 0, total = 0;
#define CHECK(cond) do { total++; if (!(cond)) { falhas++; \
    printf("FALHOU: %s (linha %d)\n", #cond, __LINE__); } } while (0)
#define U8(s) ((const uint8_t *)(s))

static uint64_t rng = 88172645463325252ULL; /* semente fixa: testes reproduziveis */
static uint64_t next(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

static void testa_bloom(void) {
    /* criacao invalida */
    CHECK(bloom_create(0, 3) == NULL);
    CHECK(bloom_create(64, 0) == NULL);
    bloom_free(NULL); /* nao deve quebrar */

    Bloom *bf = bloom_create(1u << 16, 4);
    CHECK(bf != NULL);
    /* filtro vazio: nada presente */
    CHECK(!bloom_query(bf, U8("abc"), 3));
    CHECK(bloom_fill_ratio(bf) == 0.0);

    /* I1: sem falso negativo */
    uint64_t chaves[2000];
    for (int i = 0; i < 2000; i++) { chaves[i] = next() & ~(1ULL << 63); bloom_insert(bf, (const uint8_t *)&chaves[i], 8); }
    int perdidos = 0;
    for (int i = 0; i < 2000; i++) if (!bloom_query(bf, (const uint8_t *)&chaves[i], 8)) perdidos++;
    CHECK(perdidos == 0);

    /* I2: falsos positivos existem, mas ficam perto do valor teorico */
    int fp = 0, consultas = 100000;
    for (int i = 0; i < consultas; i++) {
        uint64_t x = next() | (1ULL << 63); /* bit 63 ligado: garante chave nunca inserida */
        if (bloom_query(bf, (const uint8_t *)&x, 8)) fp++;
    }
    double medida = (double)fp / consultas, teorica = bloom_theoretical_fp(1u << 16, 4, 2000);
    printf("  [info] FP medido = %.5f, teorico = %.5f\n", medida, teorica);
    CHECK(medida < 10 * teorica);

    /* entrada de tamanho 0 e argumentos nulos */
    bloom_insert(bf, NULL, 0);
    CHECK(bloom_query(bf, NULL, 0));
    bloom_insert(NULL, U8("x"), 1);
    CHECK(!bloom_query(NULL, U8("x"), 1));
    CHECK(!bloom_query(bf, NULL, 5));

    /* uniao OR */
    Bloom *a = bloom_create(256, 3), *b = bloom_create(256, 3), *c = bloom_create(512, 3);
    bloom_insert(a, U8("aa"), 2);
    bloom_insert(b, U8("bb"), 2);
    CHECK(bloom_merge_or(a, b) == 0);
    CHECK(bloom_query(a, U8("aa"), 2) && bloom_query(a, U8("bb"), 2));
    CHECK(bloom_merge_or(a, c) == -1); /* tamanhos diferentes */
    CHECK(bloom_merge_or(NULL, b) == -1);
    bloom_free(a); bloom_free(b); bloom_free(c); bloom_free(bf);
}

static void testa_anagram_exemplo(void) {
    /* Exemplo manual do guia (secao 1.6): n = 3 */
    CHECK(anagram_create(0, 1024, 3) == NULL);
    Anagram *a = anagram_create(3, 1u << 16, 4);
    CHECK(a != NULL);
    CHECK(anagram_train(a, U8("GET /index"), 10) == TRAIN_OK);
    CHECK(anagram_train(a, U8("GET /home"), 9) == TRAIN_OK);

    ScoreResult r;
    CHECK(anagram_score(a, U8("GET /index"), 10, &r) == 0);
    CHECK(r.total == 8 && r.novel == 0 && r.novel_bad == 0 && r.score == 0.0);   /* invariante A5 */

    CHECK(anagram_score(a, U8("GET /home/index"), 15, &r) == 0);
    CHECK(r.total == 13 && r.novel == 2);
    CHECK(fabs(r.plain_score - 2.0 / 13.0) < 1e-12);

    CHECK(anagram_score(a, U8("GET /cmd.exe"), 12, &r) == 0);
    CHECK(r.total == 10 && r.novel == 7 && fabs(r.plain_score - 0.7) < 1e-12);
    CHECK(anagram_is_anomalous(&r, 0.3));
    CHECK(!anagram_is_anomalous(&r, 0.7)); /* regra "score > limiar": igualdade nao gera alerta */

    /* BF ruim: assinatura "cmd.exe" -> 5 n-grams ruins; score ponderado = (2 + 5*5)/10 */
    CHECK(anagram_add_bad_content(a, U8("cmd.exe"), 7) == 5);
    CHECK(anagram_score(a, U8("GET /cmd.exe"), 12, &r) == 0);
    CHECK(r.novel == 2 && r.novel_bad == 5 && r.total == 10);
    CHECK(fabs(r.plain_score - 0.7) < 1e-12 && fabs(r.score - 2.7) < 1e-12);   /* invariante A3 */
    anagram_free(a);
}

static void testa_anagram_bordas(void) {
    Anagram *a = anagram_create(3, 4096, 3);
    ScoreResult r;
    /* pacote vazio ou menor que n */
    CHECK(anagram_train(a, U8(""), 0) == TRAIN_TOO_SHORT);
    CHECK(anagram_train(a, U8("ab"), 2) == TRAIN_TOO_SHORT);
    CHECK(anagram_score(a, U8("ab"), 2, &r) == 0 && r.total == 0 && r.score == 0.0);
    CHECK(anagram_score(a, NULL, 0, &r) == 0 && r.total == 0);
    /* argumentos invalidos */
    CHECK(anagram_train(NULL, U8("abc"), 3) == TRAIN_INVALID);
    CHECK(anagram_train(a, NULL, 5) == TRAIN_INVALID);
    CHECK(anagram_score(a, U8("abc"), 3, NULL) == -1);
    CHECK(anagram_score(NULL, U8("abc"), 3, &r) == -1);
    CHECK(anagram_add_bad_content(a, NULL, 4) == -1);
    CHECK(anagram_add_bad_content(a, U8("ab"), 2) == 0);
    /* n-grams repetidos: "aaaaaa" tem 4 janelas iguais, e T conta todas as janelas */
    CHECK(anagram_train(a, U8("aaaaaa"), 6) == TRAIN_OK);
    CHECK(anagram_score(a, U8("aaaaaa"), 6, &r) == 0 && r.total == 4 && r.novel == 0);
    /* treinar de novo o mesmo pacote nao muda o resultado */
    CHECK(anagram_train(a, U8("aaaaaa"), 6) == TRAIN_OK);
    CHECK(anagram_score(a, U8("aaaaaa"), 6, &r) == 0 && r.novel == 0);
    /* pacote do tamanho exato de n: uma unica janela */
    CHECK(anagram_score(a, U8("xyz"), 3, &r) == 0 && r.total == 1 && r.novel == 1 && r.score == 1.0);
    /* bytes nao textuais (incluindo 0x00 e 0xFF) */
    const uint8_t bin[] = {0x00, 0xFF, 0x00, 0xFF, 0x10};
    CHECK(anagram_train(a, bin, sizeof bin) == TRAIN_OK);
    CHECK(anagram_score(a, bin, sizeof bin, &r) == 0 && r.novel == 0 && r.total == 3);
    anagram_free(a);
    anagram_free(NULL); /* nao deve quebrar */
}

static void testa_treino_filtrado(void) {
    Anagram *a = anagram_create(3, 1u << 16, 4);
    ScoreResult r;
    anagram_add_bad_content(a, U8("cmd.exe"), 7);
    /* pacote com 100% de n-grams ruins e descartado e nada entra no BF normal (A1) */
    CHECK(anagram_train(a, U8("cmd.exe"), 7) == TRAIN_DISCARDED);
    CHECK(anagram_score(a, U8("cmd.exe"), 7, &r) == 0 && r.novel_bad == 5);
    /* pacote limpo e aceito */
    CHECK(anagram_train(a, U8("GET /index"), 10) == TRAIN_OK);
    /* limite do descarte (regra "> 5%"), com BF ruim contendo so "QQQ" */
    anagram_free(a);
    a = anagram_create(3, 1u << 16, 4);
    anagram_add_bad_content(a, U8("QQQ"), 3);
    CHECK(anagram_train(a, U8("abcdefghijklmnopqrstuvQQQ"), 25) == TRAIN_OK);   /* 23 janelas, 1 ruim: 4,3% -> aceito */
    CHECK(anagram_train(a, U8("QQQQabcdefghijklmnopqr"), 22) == TRAIN_DISCARDED); /* 20 janelas, 2 ruins: 10% -> descartado */
    anagram_free(a);
}

int main(void) {
    testa_bloom();
    testa_anagram_exemplo();
    testa_anagram_bordas();
    testa_treino_filtrado();
    printf("%d verificacoes, %d falhas\n", total, falhas);
    return falhas ? 1 : 0;
}
