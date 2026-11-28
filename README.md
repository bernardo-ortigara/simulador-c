# Simulador de Memória Cache

Simulador de memória cache configurável, escrito em C, para o trabalho "Análise dos Impactos na Memória Cache" da disciplina Fundamentos de Arquitetura de Computadores (UCS).

Autores: Bernardo Ortigara e Pedro Weber.

## Compilação

```bash
gcc -O2 -Wall -std=c99 -o simula_cache simula_cache.c
```

## Uso

```bash
./simula_cache arquivo politica_escrita tamanho_linha numero_linhas associatividade hit_time substituicao tempo_memoria
```

| Parâmetro | Descrição |
|---|---|
| `arquivo` | arquivo de endereços (um endereço hexadecimal de 32 bits e uma operação R/W por linha) |
| `politica_escrita` | `0` = write-through, `1` = write-back |
| `tamanho_linha` | tamanho do bloco em bytes (potência de 2) |
| `numero_linhas` | número de linhas (blocos) da cache (potência de 2) |
| `associatividade` | linhas por conjunto (potência de 2, de 1 até `numero_linhas`) |
| `hit_time` | tempo de acerto da cache, em ns |
| `substituicao` | `LRU` ou `Aleatoria` (também aceita `Aleatória`) |
| `tempo_memoria` | tempo de leitura/escrita da memória principal, em ns |

Exemplo:

```bash
./simula_cache simula.txt 0 128 64 4 4 LRU 60
```

Mapeamento: associatividade `1` = mapeamento direto; associatividade igual ao número de linhas = totalmente associativo; valores intermediários = associativo por conjunto.

## Saída

Parâmetros de entrada; total de leituras, escritas e endereços do arquivo; leituras e escritas na memória principal; taxa de acerto por leitura, escrita e global (com as quantidades); tempo médio de acesso, calculado por `Tm = hit_time + taxa_de_falha × tempo_memoria`. Números reais com 4 casas decimais.

## Decisões de implementação

- Escrita com alocação (write-allocate) nas duas políticas: uma falha de escrita traz o bloco para a cache.
- Write-through: toda escrita também é enviada à memória principal.
- Write-back: linhas sujas são escritas na memória principal quando substituídas e ao final da simulação.
- Substituição aleatória com semente fixa (`12345`), para que os resultados sejam reproduzíveis.
