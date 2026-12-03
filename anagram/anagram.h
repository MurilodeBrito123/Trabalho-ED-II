/* anagram.h - Nucleo do Anagram (Wang, Parekh, Stolfo, RAID 2006) em C.
 *
 * Mapa codigo -> artigo:
 *   anagram_train          -> secao 2.1 (modelo binario) + 2.3.2 (treino com conteudo ruim)
 *   anagram_add_bad_content-> secao 2.3.2 (BF de conteudo ruim)
 *   anagram_score          -> secao 2.1 (Score = Nnew / T) + peso t da secao 2.3.2
 *   anagram_is_anomalous   -> secao 3.3 (limiar de decisao)
 *
 * Invariantes:
 *   A1. Um n-gram so entra no BF normal se NAO casou com o BF ruim no treino.
 *   A2. total (T) = len - n + 1 janelas, ou 0 se len < n.
 *   A3. novel + novel_bad = Nnew e Nnew <= T.
 *   A4. plain_score esta em [0,1]; score pode passar de 1 se bad_weight > 1.
 *   A5. Sem colisoes, treinar com um pacote e pontuar o mesmo pacote da score 0.
 *       Falsos positivos do BF so podem DIMINUIR Nnew (nunca aumentar).
 */
#ifndef ANAGRAM_H
#define ANAGRAM_H

#include "bloom.h"

typedef struct {
    Bloom  *normal;           /* n-grams vistos no treino limpo */
    Bloom  *bad;              /* n-grams de conteudo sabidamente ruim */
    size_t  n;                /* tamanho do n-gram (bytes) */
    double  bad_weight;       /* peso t de n-gram novo que tambem esta no BF ruim (artigo: 5) */
    double  discard_fraction; /* descarta pacote de treino se > esta fracao casa com o BF ruim (artigo: 0,05) */
} Anagram;

typedef enum {
    TRAIN_OK = 0,
    TRAIN_DISCARDED = 1,   /* pacote suspeito: nada foi inserido */
    TRAIN_TOO_SHORT = 2,   /* len < n: nao ha n-grams */
    TRAIN_INVALID = -1     /* argumentos invalidos */
} TrainResult;

typedef struct {
    size_t total;       /* T: numero de n-grams (janelas) do pacote */
    size_t novel;       /* novos (ausentes do BF normal) e que NAO estao no BF ruim */
    size_t novel_bad;   /* novos e que tambem estao no BF ruim */
    double plain_score; /* (novel + novel_bad) / total  = Nnew/T do artigo */
    double score;       /* (novel + bad_weight * novel_bad) / total  (interpretacao do grupo) */
} ScoreResult;

/* Cria o modelo com dois BFs de m_bits bits e k hashes cada. NULL em erro (n == 0, m == 0, k == 0, memoria). */
Anagram *anagram_create(size_t n, size_t m_bits, unsigned k);
void     anagram_free(Anagram *a);

/* Insere os n-grams de uma assinatura/amostra maliciosa no BF ruim.
 * Devolve quantos n-grams foram inseridos (0 se len < n) ou -1 em argumento invalido. */
long anagram_add_bad_content(Anagram *a, const uint8_t *sig, size_t len);

/* Treina com UM pacote considerado limpo. Custo O(len * (n + k)). */
TrainResult anagram_train(Anagram *a, const uint8_t *pkt, size_t len);

/* Pontua um pacote. Devolve 0 em sucesso (inclusive len < n, com total = 0 e score = 0) e -1 em erro. */
int anagram_score(const Anagram *a, const uint8_t *pkt, size_t len, ScoreResult *out);

/* true se score > limiar. */
bool anagram_is_anomalous(const ScoreResult *r, double threshold);

#endif
