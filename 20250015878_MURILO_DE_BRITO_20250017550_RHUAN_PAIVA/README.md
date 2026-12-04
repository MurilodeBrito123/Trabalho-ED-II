# Anagram — Detecção de Anomalias com N-grams e Filtros de Bloom

Projeto desenvolvido em **linguagem C**, inspirado no artigo científico *Anagram: A Content Anomaly Detector Resistant to Mimicry Attacks*, de Wang, Parekh e Stolfo (2006).

O objetivo é implementar uma versão didática do Anagram, um modelo de detecção de anomalias em tráfego de rede que utiliza **n-grams e Filtros de Bloom** para identificar conteúdos diferentes daqueles observados durante o treinamento.

O projeto foi desenvolvido como parte dos estudos de **Estruturas de Dados II**, com foco na aplicação prática de estruturas probabilísticas e algoritmos de análise de conteúdo.

## Sobre o projeto

O Anagram analisa o conteúdo de pacotes e identifica sequências de bytes que não foram observadas anteriormente durante o treinamento com dados considerados normais.

Para isso, o conteúdo é dividido em pequenas sequências de tamanho fixo, chamadas de **n-grams**.

Essas sequências são armazenadas e consultadas utilizando Filtros de Bloom, permitindo verificar rapidamente se determinado conteúdo já foi observado.

A partir da quantidade de n-grams novos encontrados, o sistema calcula um score de anomalia. Quanto maior esse valor, maior a diferença entre o pacote analisado e o padrão aprendido.

## Funcionalidades implementadas

- **Extração de n-grams:** divisão do conteúdo em sequências de tamanho configurável.
- **Filtro de Bloom normal:** armazenamento dos n-grams observados durante o treinamento.
- **Filtro de Bloom de conteúdo suspeito:** armazenamento de n-grams associados a assinaturas maliciosas conhecidas.
- **Treinamento do modelo:** aprendizado a partir de pacotes considerados normais.
- **Filtro de treinamento:** descarte de pacotes que apresentam mais de 5% de n-grams associados ao conteúdo suspeito.
- **Cálculo de score:** identificação e pontuação de n-grams novos e suspeitos.
- **Testes randomizados:** aplicação de uma máscara secreta para dividir o conteúdo em duas partições e avaliar cada uma separadamente.
- **Taxa teórica de falsos positivos:** cálculo da probabilidade teórica de falso positivo do Filtro de Bloom.

## Tecnologias e conceitos utilizados

| Tecnologia / Conceito | Aplicação |
|---|---|
| Linguagem C | Desenvolvimento da implementação |
| Estruturas de dados | Organização dos filtros e do modelo |
| Filtro de Bloom | Consulta probabilística de elementos |
| N-grams | Representação de sequências de bytes |
| Função hash | Mapeamento dos n-grams para posições do filtro |
| Alocação dinâmica | Gerenciamento de memória |
| Máscara aleatória | Divisão do conteúdo em partições |
| Matemática aplicada | Cálculo de scores e falsos positivos |

## Como funciona

O funcionamento da implementação pode ser dividido em quatro etapas:

### 1. Treinamento

O modelo recebe pacotes considerados normais e extrai seus n-grams.

Esses elementos são inseridos no Filtro de Bloom normal, formando uma representação do comportamento esperado.

### 2. Identificação de conteúdo suspeito

Assinaturas conhecidas são inseridas em um segundo Filtro de Bloom, destinado ao armazenamento de n-grams suspeitos.

Durante o treinamento, pacotes com mais de 5% de n-grams associados a esse filtro são descartados.

### 3. Detecção de anomalias

Quando um novo pacote é analisado, seus n-grams são consultados nos filtros.

O sistema identifica:
- N-grams já conhecidos no treinamento normal.
- N-grams novos, ausentes dos dois filtros.
- N-grams associados a conteúdo suspeito.

Com essas informações, calcula um score para indicar possíveis anomalias.

### 4. Testes randomizados

A implementação também apresenta uma demonstração de testes com máscara secreta.

O conteúdo do pacote é dividido em duas partições, que são avaliadas separadamente pelo modelo.

O maior score entre as duas partições é utilizado como resultado final do teste randomizado.

Essa abordagem é inspirada na técnica de *Randomized Testing* apresentada no artigo original.

## Exemplo de execução

O programa apresenta testes utilizando diferentes conteúdos:

```text
=== 1. Teste sem BF ruim (limiar = 0.30) ===
GET /index         | T=8  | novos=0  | ruins=0  | score=0.00 -> normal
GET /home/index    | T=13 | novos=2  | ruins=0  | score=0.15 -> normal
GET /cmd.exe       | T=10 | novos=7  | ruins=0  | score=0.70 -> ALERTA

=== 2. Teste com 'cmd.exe' no BF ruim (peso t = 5) ===
GET /cmd.exe       | T=10 | novos=7  | ruins=5  | score=2.70 -> ALERTA

=== 3. Filtro de treino ===
Pacote suspeito aceito no treino? NAO (descartado)
```

Os resultados demonstram como o modelo identifica conteúdos diferentes daqueles observados durante o treinamento e atribui maior peso aos n-grams associados a assinaturas suspeitas.

Os resultados dos testes randomizados podem variar entre execuções, pois a máscara é gerada aleatoriamente.

## Como executar

É necessário possuir um compilador C, como o GCC.

**1. Clone o repositório:**

```bash
git clone https://github.com/SEU-USUARIO/SEU-REPOSITORIO.git
```

**2. Entre na pasta do projeto:**

```bash
cd SEU-REPOSITORIO
```

**3. Compile o código:**

```bash
gcc -std=c11 -Wall -Wextra -O2 CodigoC_Anagram_com_testes_randomizados.c -o anagram -lm
```

**4. Execute:**

```bash
./anagram
```

## Parâmetros principais

Na implementação atual, o modelo é inicializado com:

| Parâmetro | Valor | Descrição |
|---|---:|---|
| Tamanho do n-gram | 3 | Utilização de trigramas |
| Tamanho do Filtro de Bloom | 65.536 bits | Aproximadamente 8 KB por filtro |
| Funções hash | 4 | Quantidade de posições consultadas por elemento |
| Peso de conteúdo suspeito | 5.0 | Peso aplicado aos n-grams suspeitos |
| Limite de descarte | 5% | Percentual máximo de conteúdo suspeito no treinamento |
| Máscara randomizada | 100 bytes | Máscara utilizada na demonstração de divisão em partições |

## Limitações da implementação

Este projeto é uma implementação didática inspirada no artigo original, não uma reprodução completa do sistema Anagram.

Algumas limitações importantes:

- A geração da máscara utiliza `rand()`, que não é adequado para aplicações que exigem segurança criptográfica.
- O código trabalha com strings C e utiliza `strlen()`, portanto não trata corretamente payloads binários que contenham bytes nulos.
- A demonstração de testes randomizados utiliza uma interpretação prática da divisão em subsequências.
- Não foram implementados servidores de produção ou a arquitetura completa de Shadow Server apresentada no artigo.

## Referência científica

WANG, Ke; PAREKH, Janak J.; STOLFO, Salvatore J.

**Anagram: A Content Anomaly Detector Resistant to Mimicry Attacks.**

2006.

Artigo original:
https://ids.cs.columbia.edu/sites/default/files/anagram-camera-fixed.pdf

## Objetivo acadêmico

O desenvolvimento deste projeto proporcionou a aplicação prática de conceitos de Estruturas de Dados, principalmente Filtros de Bloom, funções hash, análise de sequências e estruturas probabilísticas.

Além disso, permitiu explorar como esses conceitos podem ser utilizados em um problema real de segurança computacional: a identificação de anomalias em conteúdos de rede.

## Como compilar e executar

Para executar o projeto, é necessário ter o compilador GCC instalado e realizar a compilação vinculando a biblioteca matemática (`libm`), utilizada nas funções de cálculo do Filtro de Bloom.

**1. Instale o GCC (Ubuntu/Debian):**

```bash
sudo apt update
sudo apt install build-essential
```

**2. Compile o programa:**

```bash
gcc -std=c11 -Wall -Wextra -O2 CodigoC_Anagram_com_testes_randomizados.c -o anagram -lm
```

> **Importante:** O parâmetro `-lm` deve ser utilizado para vincular a biblioteca matemática, necessária para as funções `pow()` e `exp()` utilizadas no projeto. Sem essa vinculação, a compilação pode apresentar erros de referência indefinida (*undefined reference*).

**3. Execute o programa:**

```bash
./anagram
```

### Compilação pelo VS Code

Caso utilize o VS Code com a extensão C/C++, lembre-se de adicionar `-lm` às opções de vinculação (*linker flags*) nas configurações de compilação.

Apenas configurar o GCC como compilador não é suficiente: a biblioteca matemática também precisa ser vinculada ao executável.