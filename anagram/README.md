# Anagram em C – núcleo do trabalho de ED2 (GEX1210)

Implementação do núcleo do artigo **Wang, Parekh e Stolfo, *Anagram: A Content Anomaly Detector Resistant to Mimicry Attack*, RAID 2006**.
Integrantes: Rhuan Leandro Paiva e Murilo de Brito.

> **Declaração de uso de IA:** o código-base e os testes foram gerados com auxílio do Claude (Anthropic) para fins de aprendizagem e como ponto de partida.
> O grupo deve ler, executar, verificar e entender cada parte antes da entrega, e ajustar esta declaração conforme as orientações dos docentes.

## Compilar e executar

Requisitos: `gcc` (ou outro compilador C11) e `make`. Nenhuma biblioteca externa além da biblioteca padrão (e `libm`).

```
make                 # compila anagram_demo, test_anagram e experiment
./test_anagram       # testes de correção (saída 0 = tudo passou)
make test            # os mesmos testes com AddressSanitizer + UBSan (vazamentos, estouros, UB)
./anagram_demo       # reproduz o exemplo manual do guia (n = 3)
./anagram_demo exemplos/treino.txt exemplos/teste.txt 3 0.3   # treino/teste a partir de arquivos (1 pacote por linha)
./experiment 10 200000                                        # experimento do filtro de Bloom (CSV em stdout)
make clean
```

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| `bloom.h/.c` | Filtro de Bloom próprio: criar, inserir, consultar, unir (OR), taxa de preenchimento, fórmula teórica de falsos positivos |
| `anagram.h/.c` | n-grams por janela deslizante, treino, BF de conteúdo ruim, pontuação e decisão |
| `main.c` | Demonstração e modo "arquivos" |
| `test_anagram.c` | 53 verificações de correção e casos-limite |
| `experiment.c` | Experimento: falso positivo medido × teórico |
| `resultados_experimento.csv` | Saída do experimento (ambiente abaixo) |

## Correspondência com o artigo

| Função | Artigo | Observação |
|---|---|---|
| `anagram_train` | 2.1 (modelo binário) e 2.3.2 (treino com BF ruim) | descarta o pacote se mais de 5% dos n-grams casam com o BF ruim; n-grams ruins não entram no BF normal |
| `anagram_add_bad_content` | 2.3.2 | popula o BF ruim com n-grams de uma assinatura |
| `anagram_score` | 2.1 e 2.3.2 | `plain_score` = Nnew/T; `score` aplica o peso t a n-grams novos que também são ruins |
| `anagram_is_anomalous` | 3.3 | alerta se `score > limiar` |
| `bloom_*` | 2.2 | sem falso negativo; falso positivo por colisão; OR para mesclar |

## Invariantes

- **Bloom:** I1 sem falso negativo; I2 falsos positivos permitidos; I3 bit ligado nunca desliga; I4 m e k fixos.
- **Anagram:** A1 só entra no BF normal o que não casou com o BF ruim; A2 T = len − n + 1 (ou 0 se len < n); A3 novel + novel_bad = Nnew ≤ T; A4 `plain_score` ∈ [0,1]; A5 sem colisões, treinar e pontuar o mesmo pacote dá 0 (um falso positivo só pode *diminuir* Nnew).

## Simplificações e diferenças em relação ao artigo (a combinar com os docentes)

1. **Hash:** FNV-1a de 64 bits com finalizador, e *double hashing* para gerar os k índices. O artigo usa hashing universal.
2. **Extração de n-grams:** recalcula o hash de cada janela (O(L·n)); o artigo usa hash incremental (O(L)). Para n pequeno a diferença é pequena.
3. **Um único n** por modelo; o artigo usa mistura de tamanhos e n = 2…9 no BF ruim.
4. **"Pacotes" são linhas de texto ou buffers de bytes**, sem captura de rede e sem as regras do Snort. O BF ruim é alimentado manualmente.
5. **T conta todas as janelas**, incluindo repetições (o artigo não é totalmente claro sobre n-grams distintos).
6. **Fórmula do peso t:** o artigo diz que o score é ponderado por t, sem dar a fórmula. Usamos `(novel + t·novel_bad) / T`, que pode passar de 1.
7. **Não implementado:** randomização por máscara, servidor sombra, remoção de n-grams comuns do BF ruim, treino contínuo.

## Experimento

**Pergunta:** a taxa de falsos positivos medida do filtro de Bloom acompanha a fórmula teórica (1 − e^(−kn/m))^k quando variamos m e n?
**Método:** k = 3; m ∈ {2^16, 2^18} bits; n ∈ {5 000, 20 000, 80 000} chaves inseridas; 200 000 consultas por repetição a chaves nunca inseridas (todo "presente" é falso positivo); 10 repetições com sementes 1000 a 1009. A geração das chaves fica fora do tempo medido.
**Resultado (média ± desvio; teórico):**

| m (bits) | n | medido | teórico |
|---|---|---|---|
| 65 536 | 5 000 | 0,00863 ± 0,00015 | 0,00856 |
| 65 536 | 20 000 | 0,2161 ± 0,0010 | 0,2157 |
| 65 536 | 80 000 | 0,9257 ± 0,0012 | 0,9249 |
| 262 144 | 5 000 | 0,000168 ± 0,000030 | 0,000172 |
| 262 144 | 20 000 | 0,00857 ± 0,00022 | 0,00856 |
| 262 144 | 80 000 | 0,2157 ± 0,0011 | 0,2157 |

**Interpretação:** o medido segue a teoria (razão entre 0,98 e 1,01), o que indica que o hash distribui bem e que a implementação não tem defeito além do erro permitido do método. Perceba que a taxa depende só de n/m: m quatro vezes maior com n quatro vezes maior dá a mesma taxa. O BF satura (≈ 93% de falsos positivos) quando n/m passa de ~1.
**Limitações:** as chaves são aleatórias (tráfego real tem n-grams muito repetidos e distribuição enviesada); o tempo por consulta (~0,03 a 0,05 µs por consulta, em CPU de teste) é apenas indicativo e **não comprova complexidade assintótica**; não avaliamos a *detecção* do Anagram em si, apenas o filtro.

**Ambiente:** gcc 13 (verifique com `gcc --version`), Linux x86-64, `-std=c11 -O2`.

## Limitações conhecidas

- O BF não é redimensionável; se m for pequeno para o volume de n-grams, os falsos positivos disparam (ver experimento).
- Falsos positivos do BF normal *escondem* n-grams novos (subestimam o score); falsos positivos do BF ruim aumentam o score.
- Não há tratamento de concorrência; o código não é thread-safe para escrita simultânea.
