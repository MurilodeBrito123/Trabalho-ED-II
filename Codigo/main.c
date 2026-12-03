#include <stdio.h>
#include <string.h>
#include <stdlib.h>

unsigned int hash1(unsigned char dados[], int tamanho)
{
    unsigned int resultado = 0;

    for (int i = 0; i < tamanho; i++)
    {
        resultado = resultado * 31 + dados[i]; // 31 é uma constante que evita uma ordem parecida
    }

    return resultado;
}

unsigned int hash2(unsigned char dados[], int tamanho)
{
    unsigned int resultado = 5381;

    for (int i = 0; i < tamanho; i++)
    {
        resultado = resultado * 33 + dados[i];
    }

    return resultado;
}

unsigned int hash3(unsigned char dados[], int tamanho)
{
    unsigned int resultado = 0;

    for (int i = 0; i < tamanho; i++)
    {
        resultado = dados[i] + (resultado << 6) + (resultado << 16) - resultado;
    }

    return resultado;
}

typedef struct
{
    unsigned char *bits;
    int tamanho;
} Bloom;

void inicializarBloom(Bloom *bloom, int tamanho)
{
    bloom->tamanho = tamanho;
    bloom->bits = malloc((tamanho + 7) / 8); // tamanho em bytes

    for (int i = 0; i < (tamanho + 7) / 8; i++)
    {
        bloom->bits[i] = 0;
    }
}

void inserirBloom(Bloom *bloom, unsigned char dados[], int tamanho)
{
    int pos1 = hash1(dados, tamanho) % bloom->tamanho;
    int pos2 = hash2(dados, tamanho) % bloom->tamanho;
    int pos3 = hash3(dados, tamanho) % bloom->tamanho;

    bloom->bits[pos1 / 8] |= (1 << (pos1 % 8));
    bloom->bits[pos2 / 8] |= (1 << (pos2 % 8));
    bloom->bits[pos3 / 8] |= (1 << (pos3 % 8));
}

int consultarBloom(Bloom *bloom, unsigned char dados[], int tamanho)
{
    int pos1 = hash1(dados, tamanho) % bloom->tamanho;
    int pos2 = hash2(dados, tamanho) % bloom->tamanho;
    int pos3 = hash3(dados, tamanho) % bloom->tamanho;

    if (!(bloom->bits[pos1 / 8] & (1 << (pos1 % 8))))
        return 0;

    if (!(bloom->bits[pos2 / 8] & (1 << (pos2 % 8))))
        return 0;

    if (!(bloom->bits[pos3 / 8] & (1 << (pos3 % 8))))
        return 0;

    return 1;
}

void gerarNgrams(unsigned char dados[], int tamanho, int n, Bloom *bloom)
{
    for (int i = 0; i <= tamanho - n; i++)
    {

        for (int j = 0; j < n; j++)
        {
            printf("%02X ", dados[i + j]);
        }

        printf("\n");

        // Inserir o N-gram no Bloom
        inserirBloom(bloom, &dados[i], n);
    }
}

void compararDados(unsigned char dados[], int tamanho, int n, Bloom *bloom)
{
    int novos = 0;
    int total = 0;

    for (int i = 0; i <= tamanho - n; i++)
    {
        total++;

        if (!consultarBloom(bloom, &dados[i], n))
        {
            novos++;

            printf("N-gram novo: ");

            for (int j = 0; j < n; j++)
                printf("%02X ", dados[i + j]);

            printf("\n");
        }
    }

    printf("\nTotal de N-grams: %d\n", total);
    printf("N-grams novos: %d\n", novos);

    if (total > 0)
    {
        float score = (float)novos / total;
        printf("Score de anomalia: %.2f%%\n", score * 100);
    }
}

int main()
{
    unsigned char dadosA[] = "ABCDEF";
    unsigned char dadosB[] = "ABCGHI";

    int n = 3;

    Bloom b;
    inicializarBloom(&b, 1000);

    printf("Inserindo N-grams de A:\n");
    gerarNgrams(dadosA, strlen((char *)dadosA), n, &b);

    printf("\nComparando com B:\n");
    compararDados(dadosB, strlen((char *)dadosB), n, &b);

    free(b.bits);

    return 0;
}