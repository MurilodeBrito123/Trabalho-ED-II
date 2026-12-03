/* bloom.h - Filtro de Bloom escrito pelo grupo (sem biblioteca pronta).
 *
 * Invariantes (Wang et al. 2006, secao 2.2, p. 233):
 *  I1. Sem falso negativo: se bloom_insert(x) foi chamado, bloom_query(x) devolve true.
 *  I2. Falsos positivos podem ocorrer (colisao de bits); sao um erro PERMITIDO do metodo.
 *  I3. Um bit ligado nunca volta a 0 (nao ha remocao).
 *  I4. O tamanho m e o numero de hashes k sao fixos apos a criacao (o BF nao e redimensionavel).
 */
#ifndef BLOOM_H
#define BLOOM_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t *bits;     /* vetor de m bits, empacotado em bytes */
    size_t   m;        /* numero de bits */
    unsigned k;        /* numero de funcoes de hash */
    size_t   inserts;  /* quantas vezes bloom_insert foi chamado (com repeticoes) */
} Bloom;

/* Cria um filtro zerado. Devolve NULL se m == 0, k == 0 ou faltar memoria. */
Bloom *bloom_create(size_t m_bits, unsigned k);
void   bloom_free(Bloom *bf);

/* Insere/consulta uma sequencia de bytes. Retornam false/sem efeito se bf == NULL
 * ou (data == NULL e len > 0). Custo: O(len + k). */
void bloom_insert(Bloom *bf, const uint8_t *data, size_t len);
bool bloom_query(const Bloom *bf, const uint8_t *data, size_t len);

/* Uniao bit a bit (OR) de src em dst (artigo, p. 233). Exige mesmo m e k.
 * Devolve 0 em sucesso e -1 se os filtros forem incompativeis. */
int bloom_merge_or(Bloom *dst, const Bloom *src);

/* Fracao de bits ligados (util para ver saturacao). */
double bloom_fill_ratio(const Bloom *bf);

/* Taxa teorica de falsos positivos apos inserir n elementos distintos:
 * (1 - e^(-k n / m))^k  [formula classica; nao aparece no artigo]. */
double bloom_theoretical_fp(size_t m_bits, unsigned k, size_t n);

#endif
