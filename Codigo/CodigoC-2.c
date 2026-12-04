#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
    uint8_t *mascara;          /* máscara secreta para testes randomizados */
    size_t   tam_mascara;      /* tamanho da máscara em bytes */
} Anagram;

typedef struct {
    double score_max;
    double score_particao[2];
    size_t total[2];
    size_t novos[2];
    unsigned particao_vencedora;
} ResultadoRandomizado;

typedef struct {
    size_t total;       /* T: total de n-grams do pacote */
    size_t novos;       /* n-grams ausentes no BF normal e ausentes no BF ruim */
    size_t novos_ruins; /* n-grams ausentes no BF normal, mas presentes no BF ruim */
    double score_puro;  /* (novos + novos_ruins) / T */
    double score;       /* (novos + peso_ruim * novos_ruins) / T */
} ResultadoScore;


ResultadoScore anagram_avaliar(const Anagram *a, const char *pacote);

/* Gera uma máscara balanceada em blocos de 10 bytes.
 * Para a demonstração, usamos 100 bytes: 10 blocos, sendo 5 de cada partição.
 * A máscara é mantida no modelo e não é exibida ao analisar os pacotes. */
static uint8_t *mascara_criar(size_t *tamanho) {
    const size_t blocos = 10;
    const size_t bloco_bytes = 10;
    const size_t total = blocos * bloco_bytes;

    uint8_t *mascara = (uint8_t *)malloc(total);
    if (!mascara) return NULL;

    unsigned ordem[10] = {1, 1, 1, 1, 1, 0, 0, 0, 0, 0};

    /* Embaralhamento Fisher-Yates dos blocos: 5 blocos por partição. */
    for (size_t i = blocos - 1; i > 0; i--) {
        size_t j = (size_t)rand() % (i + 1);
        unsigned tmp = ordem[i];
        ordem[i] = ordem[j];
        ordem[j] = tmp;
    }

    for (size_t b = 0; b < blocos; b++) {
        memset(mascara + b * bloco_bytes, ordem[b], bloco_bytes);
    }

    *tamanho = total;
    return mascara;
}

/* Avalia duas subsequências produzidas pela máscara secreta.
 * O score randomizado é o maior score puro entre as duas partições,
 * conforme a fórmula descrita no artigo. */
ResultadoRandomizado anagram_avaliar_randomizado(
    const Anagram *a, const char *pacote
) {
    ResultadoRandomizado rr = {0};
    if (!a || !pacote || !a->mascara || a->tam_mascara == 0) return rr;

    size_t len = strlen(pacote);
    char *partes[2] = {
        (char *)malloc(len + 1),
        (char *)malloc(len + 1)
    };
    if (!partes[0] || !partes[1]) {
        free(partes[0]);
        free(partes[1]);
        return rr;
    }

    size_t usados[2] = {0, 0};

    /* A máscara é aplicada ciclicamente às posições do payload.
       Bytes com bit 1 vão para a partição 1; bytes com bit 0, para a 0. */
    for (size_t i = 0; i < len; i++) {
        unsigned grupo = a->mascara[i % a->tam_mascara] ? 1u : 0u;
        partes[grupo][usados[grupo]++] = pacote[i];
    }

    for (unsigned p = 0; p < 2; p++) {
        partes[p][usados[p]] = '\0';
        ResultadoScore r = anagram_avaliar(a, partes[p]);
        rr.score_particao[p] = r.score_puro;
        rr.total[p] = r.total;
        rr.novos[p] = r.novos + r.novos_ruins;
        if (rr.score_particao[p] > rr.score_max) {
            rr.score_max = rr.score_particao[p];
            rr.particao_vencedora = p;
        }
    }

    free(partes[0]);
    free(partes[1]);
    return rr;
}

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
    a->mascara = mascara_criar(&a->tam_mascara);
    if (!a->mascara) {
        bloom_liberar(a->normal);
        bloom_liberar(a->ruim);
        free(a);
        return NULL;
    }
    return a;
}

void anagram_liberar(Anagram *a) {
    if (!a) return;
    bloom_liberar(a->normal);
    bloom_liberar(a->ruim);
    free(a->mascara);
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


static void testar_pacote_randomizado(
    const Anagram *a, const char *pacote, double limiar
) {
    ResultadoRandomizado r = anagram_avaliar_randomizado(a, pacote);
    bool alerta = r.score_max > limiar;

    printf("Score particao 0 = %.2f (novos=%zu, T=%zu)\n",
           r.score_particao[0], r.novos[0], r.total[0]);
    printf("Score particao 1 = %.2f (novos=%zu, T=%zu)\n",
           r.score_particao[1], r.novos[1], r.total[1]);
    printf("Maior score      = %.2f -> %s\n",
           r.score_max, alerta ? "ALERTA" : "normal");
}

int main(void) {
    /* Semente aleatória para a demonstração da máscara.
       rand() serve para fins didáticos; não é gerador criptográfico. */
    srand((unsigned)time(NULL));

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

    /* 5) Demonstração de teste randomizado.
       O artigo usa máscaras em blocos (ex.: blocos de pelo menos 10 bytes).
       Para ter dados suficientes nas duas partições, usamos payloads maiores. */
    printf("\n=== 5. Teste randomizado com mascara secreta ===\n");
    const char *base_limpa = "GET /index GET /home ";
    char treino_longo[512] = "";
    for (int i = 0; i < 12; i++) strcat(treino_longo, base_limpa);

    Anagram *modelo_random = anagram_criar(3, 65536, 4);
    if (modelo_random) {
        anagram_treinar(modelo_random, treino_longo);

        char pacote_teste[512];
        strcpy(pacote_teste, treino_longo);
        /* Introduz uma sequência diferente no payload de teste. */
        memcpy(pacote_teste + 105, "cmd.exe", 7);

        printf("Payload longo com trecho diferente:\n");
        testar_pacote_randomizado(modelo_random, pacote_teste, 0.10);
        anagram_liberar(modelo_random);
    }

    anagram_liberar(modelo);
    return 0;
}