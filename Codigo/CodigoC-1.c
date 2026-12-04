#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * 1. FILTRO DE BLOOM (BF)
 * ========================================================================= */

typedef struct {
    uint8_t *bits;   /* vetor de bits empacotado em bytes */
    size_t   m;      /* quantidade total de bits */
    unsigned k;      /* quantidade de funcoes de hash */
} Bloom;

/* Cria um Filtro de Bloom com 'm' bits zerados e 'k' hashes */
Bloom *bloom_criar(size_t m, unsigned k) {
    if (m == 0 || k == 0) return NULL;
    Bloom *bf = (Bloom *)malloc(sizeof(Bloom));
    if (!bf) return NULL;

    bf->bits = (uint8_t *)calloc((m + 7) / 8, 1); /* arredonda para cima em bytes */
    if (!bf->bits) {
        free(bf);
        return NULL;
    }
    bf->m = m;
    bf->k = k;
    return bf;
}

void bloom_liberar(Bloom *bf) {
    if (!bf) return;
    free(bf->bits);
    free(bf);
}

/* Gera o i-esimo indice (0 <= i < k) no intervalo [0, m - 1]
 * Usando hash DJB2 com semente variando por i (simples e facil de explicar) */
static size_t bloom_hash(const uint8_t *dados, size_t len, unsigned i, size_t m) {
    uint64_t h = 5381ULL + (uint64_t)i * 1315423911ULL;
    for (size_t j = 0; j < len; j++) {
        h = ((h << 5) + h) ^ dados[j]; /* h * 33 ^ byte */
    }
    return (size_t)(h % m);
}

/* Insere um elemento ligando k bits no vetor */
void bloom_inserir(Bloom *bf, const uint8_t *dados, size_t len) {
    if (!bf || !dados) return;
    for (unsigned i = 0; i < bf->k; i++) {
        size_t pos = bloom_hash(dados, len, i, bf->m);
        bf->bits[pos / 8] |= (1u << (pos % 8));
    }
}

/* Consulta: se algum dos k bits for 0, o elemento certamente NAO esta no filtro */
bool bloom_consultar(const Bloom *bf, const uint8_t *dados, size_t len) {
    if (!bf || !dados) return false;
    for (unsigned i = 0; i < bf->k; i++) {
        size_t pos = bloom_hash(dados, len, i, bf->m);
        if ((bf->bits[pos / 8] & (1u << (pos % 8))) == 0) {
            return false; /* certeza de ausencia */
        }
    }
    return true; /* presente ou falso positivo */
}

/* Taxa teorica de falsos positivos: (1 - e^(-k*n/m))^k */
double bloom_fp_teorico(size_t m, unsigned k, size_t n_elementos) {
    return pow(1.0 - exp(-(double)k * (double)n_elementos / (double)m), (double)k);
}

/* =========================================================================
 * 2. ANAGRAM (MODELO DE N-GRAMS COM BF NORMAL E BF RUIM)
 * ========================================================================= */

typedef struct {
    Bloom  *normal;           /* n-grams vistos no trafego limpo */
    Bloom  *ruim;             /* n-grams de assinaturas maliciosas */
    size_t  n;                /* tamanho da janela (n-gram) */
    double  peso_ruim;        /* peso t para n-grams ruins (artigo: 5.0) */
    double  limite_descarte;  /* descarta pacote de treino se > 5% ruim (0.05) */
} Anagram;

typedef struct {
    size_t total;       /* T: total de n-grams do pacote */
    size_t novos;       /* n-grams ausentes no BF normal e ausentes no BF ruim */
    size_t novos_ruins; /* n-grams ausentes no BF normal, mas presentes no BF ruim */
    double score_puro;  /* (novos + novos_ruins) / T */
    double score;       /* (novos + peso_ruim * novos_ruins) / T */
} ResultadoScore;

Anagram *anagram_criar(size_t n, size_t m_bits, unsigned k) {
    if (n == 0) return NULL;
    Anagram *a = (Anagram *)malloc(sizeof(Anagram));
    if (!a) return NULL;

    a->normal = bloom_criar(m_bits, k);
    a->ruim   = bloom_criar(m_bits, k);
    if (!a->normal || !a->ruim) {
        bloom_liberar(a->normal);
        bloom_liberar(a->ruim);
        free(a);
        return NULL;
    }
    a->n = n;
    a->peso_ruim = 5.0;
    a->limite_descarte = 0.05;
    return a;
}

void anagram_liberar(Anagram *a) {
    if (!a) return;
    bloom_liberar(a->normal);
    bloom_liberar(a->ruim);
    free(a);
}

/* Adiciona todos os n-grams de uma assinatura conhecida ao BF ruim */
void anagram_adicionar_ruim(Anagram *a, const char *assinatura) {
    if (!a || !assinatura) return;
    size_t len = strlen(assinatura);
    if (len < a->n) return;

    size_t janelas = len - a->n + 1;
    for (size_t i = 0; i < janelas; i++) {
        bloom_inserir(a->ruim, (const uint8_t *)(assinatura + i), a->n);
    }
}

/* Treina o modelo com um pacote considerado normal.
 * Retorna true se o pacote foi aceito no treino, false se foi descartado. */
bool anagram_treinar(Anagram *a, const char *pacote) {
    if (!a || !pacote) return false;
    size_t len = strlen(pacote);
    if (len < a->n) return false;

    size_t janelas = len - a->n + 1;

    /* Passo 1: conta quantos n-grams casam com o BF ruim */
    size_t ruins = 0;
    for (size_t i = 0; i < janelas; i++) {
        if (bloom_consultar(a->ruim, (const uint8_t *)(pacote + i), a->n)) {
            ruins++;
        }
    }

    /* Passo 2: se mais de 5% for suspeito, descarta o pacote inteiro */
    if ((double)ruins / (double)janelas > a->limite_descarte) {
        return false;
    }

    /* Passo 3: insere no BF normal apenas o que nao esta no BF ruim */
    for (size_t i = 0; i < janelas; i++) {
        const uint8_t *ngram = (const uint8_t *)(pacote + i);
        if (!bloom_consultar(a->ruim, ngram, a->n)) {
            bloom_inserir(a->normal, ngram, a->n);
        }
    }
    return true;
}

/* Calcula o score de anomalia de um pacote */
ResultadoScore anagram_avaliar(const Anagram *a, const char *pacote) {
    ResultadoScore r = {0, 0, 0, 0.0, 0.0};
    if (!a || !pacote) return r;

    size_t len = strlen(pacote);
    if (len < a->n) return r;

    size_t janelas = len - a->n + 1;
    r.total = janelas;

    for (size_t i = 0; i < janelas; i++) {
        const uint8_t *ngram = (const uint8_t *)(pacote + i);

        /* Se nao foi visto no treino normal, e um n-gram novo */
        if (!bloom_consultar(a->normal, ngram, a->n)) {
            if (bloom_consultar(a->ruim, ngram, a->n)) {
                r.novos_ruins++;
            } else {
                r.novos++;
            }
        }
    }

    r.score_puro = (double)(r.novos + r.novos_ruins) / (double)r.total;
    r.score      = (double)(r.novos + a->peso_ruim * r.novos_ruins) / (double)r.total;
    return r;
}

/* =========================================================================
 * 3. DEMONSTRACAO (EXEMPLO DO SLIDE + TESTES RAPIDOS)
 * ========================================================================= */

static void testar_pacote(const Anagram *a, const char *pacote, double limiar) {
    ResultadoScore r = anagram_avaliar(a, pacote);
    bool alerta = r.score > limiar;
    printf("%-18s | T=%-2zu | novos=%-2zu | ruins=%-2zu | score=%.2f -> %s\n",
           pacote, r.total, r.novos + r.novos_ruins, r.novos_ruins,
           r.score, alerta ? "ALERTA" : "normal");
}

int main(void) {
    /* Cria modelo com n = 3 (trigramas), 65536 bits (8 KB) e k = 4 hashes */
    Anagram *modelo = anagram_criar(3, 65536, 4);
    if (!modelo) return 1;

    /* 1) Treino com os exatos exemplos do slide 6 */
    anagram_treinar(modelo, "GET /index");
    anagram_treinar(modelo, "GET /home");

    printf("=== 1. Teste sem BF ruim (limiar = 0.30) ===\n");
    testar_pacote(modelo, "GET /index",      0.30); /* esperado: score 0.00 */
    testar_pacote(modelo, "GET /home/index", 0.30); /* esperado: score 0.15 */
    testar_pacote(modelo, "GET /cmd.exe",    0.30); /* esperado: score 0.70 */

    /* 2) Adicionando assinatura maliciosa no BF ruim (peso t = 5) */
    anagram_adicionar_ruim(modelo, "cmd.exe");

    printf("\n=== 2. Teste com 'cmd.exe' no BF ruim (peso t = 5) ===\n");
    testar_pacote(modelo, "GET /cmd.exe",    0.30); /* score sobe de 0.70 para 2.70 */

    /* 3) Tentativa de envenenar o treino com pacote suspeito (> 5% ruim) */
    bool aceito = anagram_treinar(modelo, "GET /cmd.exe");
    printf("\n=== 3. Filtro de treino ===\n");
    printf("Pacote suspeito aceito no treino? %s\n", aceito ? "SIM" : "NAO (descartado)");

    /* 4) Comparacao rapida de falso positivo teorico do BF */
    printf("\n=== 4. Taxa teorica de FP (m=65536, k=3) ===\n");
    printf("n=5000  -> %.4f%%\n", bloom_fp_teorico(65536, 3, 5000) * 100.0);
    printf("n=20000 -> %.4f%%\n", bloom_fp_teorico(65536, 3, 20000) * 100.0);

    anagram_liberar(modelo);
    return 0;
}