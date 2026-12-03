#include <stdio.h>
#include <string.h>

void gerarNgrams(unsigned char dados[], int tamanho, int n)
{
    for (int i = 0; i <= tamanho - n; i++)
    {
        for (int j = 0; j < n; j++)
        {
            printf("%02X ", dados[i + j]);
        }

        printf("\n");
    }
}

int main()
{
    unsigned char dados[] = {0x41, 0x42, 0x43, 0x44, 0x45, 0x46};

    gerarNgrams(dados, 6, 3);

    return 0;
}