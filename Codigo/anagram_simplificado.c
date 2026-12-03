/*
 * anagram_simplificado.c
 *
 * Protótipo didático inspirado no artigo:
 * Wang, Parekh e Stolfo (2006), "Anagram: A Content Anomaly Detector
 * Resistant to Mimicry Attack".
 *
 * Simplificações:
 * - Cada arquivo é tratado como um único fluxo contínuo de bytes.
 * - Não captura pacotes de rede.
 * - Usa três hashes simples; não implementa o hash universal cumulativo H3
 *   otimizado descrito no artigo.
 * - Não implementa a estratégia de partições aleatórias.
 * - O limiar de alerta é configurável e deve ser avaliado experimentalmente.
 *
 * Uso:
 *   ./anagram normal.bin assinaturas.bin teste.bin [bits] [n_min] [n_max] [limiar]
 *
 * Exemplo:
 *   ./anagram normal.bin maliciosos.bin suspeito.bin 8388608 2 9 0.20
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>

#define BITS_PADRAO (8u * 1024u * 1024u)
#define N_MIN_PADRAO 2u
#define N_MAX_PADRAO 9u
#define PESO_MALICIOSO 5.0
#define LIMIAR_BAD_TREINAMENTO 0.05

typedef struct {
    uint8_t *bits;
    size_t tamanho_bits;
    size_t tamanho_bytes;
} Bloom;

typedef struct {
    unsigned char *dados;
    size_t tamanho;
} Arquivo;

/* Três funções hash distintas para o protótipo. */
static uint64_t hash1(const unsigned char *dados, size_t tamanho)
{
    uint64_t resultado = 0;

    for (size_t i = 0; i < tamanho; i++)
        resultado = resultado * 31u + dados[i];

    return resultado;
}

static uint64_t hash2(const unsigned char *dados, size_t tamanho)
{
    uint64_t resultado = 5381u;

    for (size_t i = 0; i < tamanho; i++)
        resultado = resultado * 33u + dados[i];

    return resultado;
}

static uint64_t hash3(const unsigned char *dados, size_t tamanho)
{
    uint64_t resultado = 0;

    for (size_t i = 0; i < tamanho; i++)
        resultado = dados[i] + (resultado << 6) +
                    (resultado << 16) - resultado;

    return resultado;
}

static int inicializarBloom(Bloom *bloom, size_t tamanho_bits)
{
    if (bloom == NULL || tamanho_bits == 0 || tamanho_bits > SIZE_MAX - 7)
        return 0;

    bloom->tamanho_bits = tamanho_bits;
    bloom->tamanho_bytes = (tamanho_bits + 7) / 8;
    bloom->bits = calloc(bloom->tamanho_bytes, sizeof(uint8_t));

    if (bloom->bits == NULL) {
        bloom->tamanho_bits = 0;
        bloom->tamanho_bytes = 0;
        return 0;
    }

    return 1;
}

static void liberarBloom(Bloom *bloom)
{
    if (bloom == NULL)
        return;

    free(bloom->bits);
    bloom->bits = NULL;
    bloom->tamanho_bits = 0;
    bloom->tamanho_bytes = 0;
}

static void inserirBloom(Bloom *bloom,
                         const unsigned char *dados,
                         size_t tamanho)
{
    uint64_t hashes[3];

    if (bloom == NULL || bloom->bits == NULL || dados == NULL ||
        tamanho == 0)
        return;

    hashes[0] = hash1(dados, tamanho);
    hashes[1] = hash2(dados, tamanho);
    hashes[2] = hash3(dados, tamanho);

    for (size_t i = 0; i < 3; i++) {
        size_t posicao = (size_t)(hashes[i] % bloom->tamanho_bits);
        size_t indice_byte = posicao / 8;
        unsigned int deslocamento = (unsigned int)(posicao % 8);

        bloom->bits[indice_byte] |= (uint8_t)(1u << deslocamento);
    }
}

static int consultarBloom(const Bloom *bloom,
                          const unsigned char *dados,
                          size_t tamanho)
{
    uint64_t hashes[3];

    if (bloom == NULL || bloom->bits == NULL || dados == NULL ||
        tamanho == 0)
        return 0;

    hashes[0] = hash1(dados, tamanho);
    hashes[1] = hash2(dados, tamanho);
    hashes[2] = hash3(dados, tamanho);

    for (size_t i = 0; i < 3; i++) {
        size_t posicao = (size_t)(hashes[i] % bloom->tamanho_bits);
        size_t indice_byte = posicao / 8;
        unsigned int deslocamento = (unsigned int)(posicao % 8);
        uint8_t mascara = (uint8_t)(1u << deslocamento);

        if ((bloom->bits[indice_byte] & mascara) == 0)
            return 0;
    }

    return 1;
}

/* Lê arquivos binários sem depender de strlen: bytes zero são permitidos. */
static int lerArquivo(const char *caminho, Arquivo *arquivo)
{
    FILE *fp;
    long tamanho_arquivo;
    size_t lidos;

    if (caminho == NULL || arquivo == NULL)
        return 0;

    arquivo->dados = NULL;
    arquivo->tamanho = 0;

    fp = fopen(caminho, "rb");
    if (fp == NULL) {
        fprintf(stderr, "Erro ao abrir '%s': %s\n",
                caminho, strerror(errno));
        return 0;
    }

    if (fseek(fp, 0, SEEK_END) != 0 ||
        (tamanho_arquivo = ftell(fp)) < 0 ||
        fseek(fp, 0, SEEK_SET) != 0) {
        fprintf(stderr, "Erro ao determinar o tamanho de '%s'.\n", caminho);
        fclose(fp);
        return 0;
    }

    if ((unsigned long)tamanho_arquivo > (unsigned long)SIZE_MAX) {
        fprintf(stderr, "Arquivo muito grande: '%s'.\n", caminho);
        fclose(fp);
        return 0;
    }

    arquivo->tamanho = (size_t)tamanho_arquivo;

    if (arquivo->tamanho == 0) {
        fclose(fp);
        return 1;
    }

    arquivo->dados = malloc(arquivo->tamanho);
    if (arquivo->dados == NULL) {
        fprintf(stderr, "Memoria insuficiente para '%s'.\n", caminho);
        arquivo->tamanho = 0;
        fclose(fp);
        return 0;
    }

    lidos = fread(arquivo->dados, 1, arquivo->tamanho, fp);
    if (lidos != arquivo->tamanho) {
        fprintf(stderr, "Erro ao ler '%s'.\n", caminho);
        free(arquivo->dados);
        arquivo->dados = NULL;
        arquivo->tamanho = 0;
        fclose(fp);
        return 0;
    }

    fclose(fp);
    return 1;
}

static void liberarArquivo(Arquivo *arquivo)
{
    if (arquivo == NULL)
        return;

    free(arquivo->dados);
    arquivo->dados = NULL;
    arquivo->tamanho = 0;
}

/* Insere no filtro todos os n-grams dos tamanhos n_min até n_max. */
static size_t inserirNgrams(Bloom *bloom,
                            const unsigned char *dados,
                            size_t tamanho,
                            size_t n_min,
                            size_t n_max)
{
    size_t quantidade = 0;

    if (bloom == NULL || dados == NULL || n_min == 0 || n_min > n_max)
        return 0;

    for (size_t n = n_min; n <= n_max && n <= tamanho; n++) {
        for (size_t i = 0; i <= tamanho - n; i++) {
            inserirBloom(bloom, &dados[i], n);
            quantidade++;
        }
    }

    return quantidade;
}

/*
 * Treina o filtro normal.
 * Antes, verifica se o arquivo normal contém muitos n-grams conhecidos
 * como maliciosos. Se a proporção superar 5%, o arquivo é rejeitado.
 * Caso contrário, insere no filtro normal apenas n-grams que não aparecem
 * no filtro malicioso.
 */
static int treinarNormal(Bloom *normal,
                         const Bloom *malicioso,
                         const Arquivo *arquivo,
                         size_t n_min,
                         size_t n_max)
{
    size_t total = 0;
    size_t encontrados_bad = 0;

    if (arquivo == NULL || arquivo->tamanho == 0) {
        fprintf(stderr, "O arquivo normal esta vazio.\n");
        return 0;
    }

    for (size_t n = n_min; n <= n_max && n <= arquivo->tamanho; n++) {
        for (size_t i = 0; i <= arquivo->tamanho - n; i++) {
            total++;
            if (consultarBloom(malicioso, &arquivo->dados[i], n))
                encontrados_bad++;
        }
    }

    if (total == 0) {
        fprintf(stderr, "Arquivo normal curto demais para os N-grams escolhidos.\n");
        return 0;
    }

    double proporcao_bad = (double)encontrados_bad / (double)total;

    printf("Treinamento normal: %zu N-grams analisados.\n", total);
    printf("N-grams que coincidem com o filtro malicioso: %zu (%.2f%%).\n",
           encontrados_bad, proporcao_bad * 100.0);

    if (proporcao_bad > LIMIAR_BAD_TREINAMENTO) {
        printf("Treinamento rejeitado: proporcao maliciosa acima de %.0f%%.\n",
               LIMIAR_BAD_TREINAMENTO * 100.0);
        return 0;
    }

    size_t inseridos = 0;

    for (size_t n = n_min; n <= n_max && n <= arquivo->tamanho; n++) {
        for (size_t i = 0; i <= arquivo->tamanho - n; i++) {
            if (!consultarBloom(malicioso, &arquivo->dados[i], n)) {
                inserirBloom(normal, &arquivo->dados[i], n);
                inseridos++;
            }
        }
    }

    printf("N-grams inseridos no filtro normal: %zu.\n", inseridos);
    return 1;
}

/*
 * Detecta o arquivo de teste.
 * Score base = N-grams novos / total.
 * Um N-gram novo que também aparece no filtro malicioso recebe peso 5.
 * O score ponderado pode ultrapassar 1 (100%), pois e uma pontuacao,
 * nao uma probabilidade.
 */
static void detectar(const Bloom *normal,
                     const Bloom *malicioso,
                     const Arquivo *arquivo,
                     size_t n_min,
                     size_t n_max,
                     double limiar)
{
    size_t total = 0;
    size_t novos = 0;
    size_t novos_maliciosos = 0;

    for (size_t n = n_min; n <= n_max && n <= arquivo->tamanho; n++) {
        for (size_t i = 0; i <= arquivo->tamanho - n; i++) {
            int esta_normal;
            int esta_malicioso;

            total++;
            esta_normal = consultarBloom(normal, &arquivo->dados[i], n);
            esta_malicioso = consultarBloom(malicioso, &arquivo->dados[i], n);

            if (!esta_normal) {
                novos++;

                if (esta_malicioso)
                    novos_maliciosos++;
            }
        }
    }

    printf("\n--- Resultado da deteccao ---\n");

    if (total == 0) {
        printf("Nao ha N-grams para analisar. Verifique o tamanho do arquivo e os valores de n.\n");
        return;
    }

    double score_base = (double)novos / (double)total;
    double score_ponderado =
        ((double)novos + (PESO_MALICIOSO - 1.0) *
         (double)novos_maliciosos) / (double)total;

    printf("Total de N-grams: %zu\n", total);
    printf("N-grams novos em relacao ao normal: %zu\n", novos);
    printf("N-grams novos tambem conhecidos como maliciosos: %zu\n",
           novos_maliciosos);
    printf("Score base: %.4f (%.2f%%)\n",
           score_base, score_base * 100.0);
    printf("Score ponderado: %.4f (%.2f%%)\n",
           score_ponderado, score_ponderado * 100.0);
    printf("Limiar configurado: %.4f\n", limiar);

    if (score_ponderado >= limiar)
        printf("Classificacao experimental: SUSPEITO\n");
    else
        printf("Classificacao experimental: NAO SUSPEITO\n");

    printf("\nNota: Bloom Filters podem produzir falsos positivos.\n");
    printf("A classificacao depende dos dados, do tamanho dos filtros e do limiar.\n");
}

static int converterTamanho(const char *texto, size_t *valor)
{
    char *fim;
    unsigned long long numero;

    errno = 0;
    numero = strtoull(texto, &fim, 10);

    if (errno != 0 || texto[0] == '\0' || *fim != '\0' ||
        numero == 0 || numero > (unsigned long long)SIZE_MAX)
        return 0;

    *valor = (size_t)numero;
    return 1;
}

static int converterDouble(const char *texto, double *valor)
{
    char *fim;
    double numero;

    errno = 0;
    numero = strtod(texto, &fim);

    if (errno != 0 || texto[0] == '\0' || *fim != '\0' ||
        numero < 0.0)
        return 0;

    *valor = numero;
    return 1;
}

int main(int argc, char *argv[])
{
    const char *arquivo_normal;
    const char *arquivo_malicioso;
    const char *arquivo_teste;
    size_t bits = BITS_PADRAO;
    size_t n_min = N_MIN_PADRAO;
    size_t n_max = N_MAX_PADRAO;
    double limiar = 0.20;

    Arquivo normal_data = {NULL, 0};
    Arquivo bad_data = {NULL, 0};
    Arquivo teste_data = {NULL, 0};
    Bloom bloom_normal = {NULL, 0, 0};
    Bloom bloom_malicioso = {NULL, 0, 0};
    int sucesso = EXIT_FAILURE;

    if (argc < 4 || argc > 8) {
        fprintf(stderr,
            "Uso: %s normal.bin assinaturas.bin teste.bin [bits] [n_min] [n_max] [limiar]\n",
            argv[0]);
        fprintf(stderr,
            "Exemplo: %s normal.bin maliciosos.bin teste.bin 8388608 2 9 0.20\n",
            argv[0]);
        return EXIT_FAILURE;
    }

    arquivo_normal = argv[1];
    arquivo_malicioso = argv[2];
    arquivo_teste = argv[3];

    if (argc >= 5 && !converterTamanho(argv[4], &bits)) {
        fprintf(stderr, "Quantidade de bits invalida.\n");
        goto fim;
    }

    if (argc >= 6 && !converterTamanho(argv[5], &n_min)) {
        fprintf(stderr, "N minimo invalido.\n");
        goto fim;
    }

    if (argc >= 7 && !converterTamanho(argv[6], &n_max)) {
        fprintf(stderr, "N maximo invalido.\n");
        goto fim;
    }

    if (argc >= 8 && !converterDouble(argv[7], &limiar)) {
        fprintf(stderr, "Limiar invalido.\n");
        goto fim;
    }

    if (n_min > n_max) {
        fprintf(stderr, "O N minimo nao pode ser maior que o N maximo.\n");
        goto fim;
    }

    if (!lerArquivo(arquivo_normal, &normal_data) ||
        !lerArquivo(arquivo_malicioso, &bad_data) ||
        !lerArquivo(arquivo_teste, &teste_data))
        goto fim;

    if (bad_data.tamanho == 0) {
        fprintf(stderr, "O arquivo de assinaturas maliciosas esta vazio.\n");
        goto fim;
    }

    if (!inicializarBloom(&bloom_normal, bits) ||
        !inicializarBloom(&bloom_malicioso, bits)) {
        fprintf(stderr, "Falha ao inicializar os Bloom Filters.\n");
        goto fim;
    }

    printf("--- Construindo filtro de conteudo malicioso ---\n");
    size_t bad_ngrams = inserirNgrams(&bloom_malicioso,
                                     bad_data.dados,
                                     bad_data.tamanho,
                                     n_min, n_max);
    printf("N-grams inseridos no filtro malicioso: %zu.\n", bad_ngrams);

    printf("\n--- Treinando conteudo normal ---\n");
    if (!treinarNormal(&bloom_normal, &bloom_malicioso,
                       &normal_data, n_min, n_max))
        goto fim;

    printf("\n--- Analisando arquivo de teste ---\n");
    printf("Bytes no arquivo de teste: %zu.\n", teste_data.tamanho);
    detectar(&bloom_normal, &bloom_malicioso, &teste_data,
             n_min, n_max, limiar);

    sucesso = EXIT_SUCCESS;

fim:
    liberarBloom(&bloom_normal);
    liberarBloom(&bloom_malicioso);
    liberarArquivo(&normal_data);
    liberarArquivo(&bad_data);
    liberarArquivo(&teste_data);
    return sucesso;
}
