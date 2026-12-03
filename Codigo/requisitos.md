Leitura dos dados
-O sistema recebe arquivos ou sequências de dados para analisar.

Geração de n-grams
-Divide os dados em pequenos grupos de bytes. Por exemplo, com n = 3, ABCDEF gera ABC, BCD, CDE e DEF.

Filtro de Bloom
-Armazena uma representação compacta dos n-grams encontrados durante o treinamento.

Detecção de anomalias
-Consulta o filtro para verificar quais n-grams já foram encontrados e quais parecem ser novos.

Resultado da análise
-Informa quantos n-grams foram considerados conhecidos ou desconhecidos e classifica a entrada conforme um limite definido.
