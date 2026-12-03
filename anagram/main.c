/* main.c - Demonstracao: reproduz o exemplo manual do guia (n = 3).
 * Uso: ./anagram_demo            (usa o exemplo embutido)
 *      ./anagram_demo treino.txt teste.txt [n] [limiar]
 *        cada linha de treino.txt e um pacote limpo; cada linha de teste.txt e pontuada. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "anagram.h"

static void pontua(const Anagram *a, const char *s, double limiar) {
    ScoreResult r;
    if (anagram_score(a, (const uint8_t *)s, strlen(s), &r) != 0) { puts("erro"); return; }
    printf("%-22s T=%-3zu novos=%-2zu ruins=%-2zu  Nnew/T=%.2f  score=%.2f  %s\n", s, r.total,
           r.novel + r.novel_bad, r.novel_bad, r.plain_score, r.score,
           anagram_is_anomalous(&r, limiar) ? "ALERTA" : "ok");
}

static int roda_arquivos(const char *treino, const char *teste, size_t n, double limiar) {
    Anagram *a = anagram_create(n, 1u << 22, 4);
    if (!a) { fputs("falha ao criar o modelo\n", stderr); return 1; }
    FILE *f = fopen(treino, "r");
    if (!f) { perror(treino); anagram_free(a); return 1; }
    char linha[65536];
    size_t treinados = 0;
    while (fgets(linha, sizeof linha, f)) {
        size_t len = strcspn(linha, "\r\n");
        if (anagram_train(a, (const uint8_t *)linha, len) == TRAIN_OK) treinados++;
    }
    fclose(f);
    printf("pacotes usados no treino: %zu\n", treinados);
    f = fopen(teste, "r");
    if (!f) { perror(teste); anagram_free(a); return 1; }
    while (fgets(linha, sizeof linha, f)) {
        linha[strcspn(linha, "\r\n")] = '\0';
        pontua(a, linha, limiar);
    }
    fclose(f);
    anagram_free(a);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 3) {
        size_t n = argc > 3 ? (size_t)strtoul(argv[3], NULL, 10) : 3;
        double lim = argc > 4 ? strtod(argv[4], NULL) : 0.3;
        if (n == 0) { fputs("n deve ser >= 1\n", stderr); return 1; }
        return roda_arquivos(argv[1], argv[2], n, lim);
    }

    Anagram *a = anagram_create(3, 1u << 16, 4);
    if (!a) return 1;
    const char *p1 = "GET /index", *p2 = "GET /home";
    anagram_train(a, (const uint8_t *)p1, strlen(p1));
    anagram_train(a, (const uint8_t *)p2, strlen(p2));
    puts("== Sem BF de conteudo ruim (limiar 0.30) ==");
    pontua(a, "GET /index", 0.30);
    pontua(a, "GET /home/index", 0.30);
    pontua(a, "GET /cmd.exe", 0.30);

    const char *sig = "cmd.exe";
    anagram_add_bad_content(a, (const uint8_t *)sig, strlen(sig));
    puts("\n== Com assinatura \"cmd.exe\" no BF ruim (peso t = 5) ==");
    pontua(a, "GET /cmd.exe", 0.30);
    anagram_free(a);
    return 0;
}
