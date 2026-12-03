/* experiment.c - Pergunta: a taxa de falsos positivos MEDIDA do filtro de Bloom
 * acompanha a formula teorica (1 - e^(-kn/m))^k quando variamos m e o numero n de
 * elementos inseridos?
 *
 * Metodo: para cada (m, n), repetimos R vezes com sementes diferentes. Em cada repeticao
 * inserimos n chaves distintas (16 bytes: contador com bit 63 desligado + valor aleatorio) e
 * consultamos Q chaves NUNCA inseridas (contador com bit 63 ligado). Todo "presente" e,
 * portanto, falso positivo (erro permitido do metodo, nao defeito).
 * A preparacao dos dados (geracao das chaves) fica fora da medida de tempo.
 *
 * Uso: ./experiment [repeticoes=10] [consultas=200000]    Saida: CSV em stdout. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bloom.h"

typedef struct { uint64_t ctr, rnd; } Chave;

static uint64_t splitmix(uint64_t *s) {
    uint64_t z = (*s += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

int main(int argc, char **argv) {
    int R = argc > 1 ? atoi(argv[1]) : 10;
    long Q = argc > 2 ? atol(argv[2]) : 200000;
    if (R < 2 || Q < 1) { fputs("uso: experiment [repeticoes>=2] [consultas>=1]\n", stderr); return 1; }

    const size_t ms[] = {1u << 16, 1u << 18};
    const size_t ns[] = {5000, 20000, 80000};
    const unsigned k = 3;

    puts("m_bits,k,n,repeticoes,consultas,fp_medio,fp_desvio,fp_teorico,razao,ms_por_1000_consultas");
    for (size_t im = 0; im < sizeof ms / sizeof *ms; im++)
        for (size_t in = 0; in < sizeof ns / sizeof *ns; in++) {
            size_t m = ms[im], n = ns[in];
            double soma = 0, soma2 = 0, tempo = 0;
            for (int r = 0; r < R; r++) {
                uint64_t seed = 1000u + (uint64_t)r;           /* semente registrada */
                Bloom *bf = bloom_create(m, k);
                Chave *q = malloc(sizeof(Chave) * (size_t)Q);
                if (!bf || !q) { fputs("sem memoria\n", stderr); return 1; }
                for (size_t i = 0; i < n; i++) {               /* preparacao + insercao (fora do tempo medido) */
                    Chave c = { (uint64_t)i & ~(1ULL << 63), splitmix(&seed) };
                    bloom_insert(bf, (const uint8_t *)&c, sizeof c);
                }
                for (long i = 0; i < Q; i++) {
                    q[i].ctr = (uint64_t)i | (1ULL << 63);
                    q[i].rnd = splitmix(&seed);
                }
                long fp = 0;
                clock_t t0 = clock();                          /* so as consultas sao medidas */
                for (long i = 0; i < Q; i++)
                    if (bloom_query(bf, (const uint8_t *)&q[i], sizeof(Chave))) fp++;
                tempo += 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;
                double taxa = (double)fp / (double)Q;
                soma += taxa; soma2 += taxa * taxa;
                free(q); bloom_free(bf);
            }
            double media = soma / R;
            double var = (soma2 - R * media * media) / (R - 1);
            double desvio = var > 0 ? sqrt(var) : 0;
            double teor = bloom_theoretical_fp(m, k, n);
            printf("%zu,%u,%zu,%d,%ld,%.6f,%.6f,%.6f,%.3f,%.3f\n", m, k, n, R, Q, media, desvio, teor,
                   teor > 0 ? media / teor : 0.0, tempo / R / ((double)Q / 1000.0));
        }
    return 0;
}
