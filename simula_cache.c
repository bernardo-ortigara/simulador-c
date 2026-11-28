#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define SEMENTE_ALEATORIA 12345u

typedef struct {
    unsigned int tag;
    int valido;
    int dirty;
    unsigned long long uso;
} LinhaCache;

typedef struct {
    char arquivo[256];
    int escrita;
    unsigned int tam_linha;
    unsigned int linhas;
    unsigned int assoc;
    double hit_time;
    int lru;
    double tempo_memoria;
} Config;

typedef struct {
    unsigned long long acessos;
    unsigned long long leituras;
    unsigned long long escritas;
    unsigned long long hits_leitura;
    unsigned long long hits_escrita;
    unsigned long long leituras_mp;
    unsigned long long escritas_mp;
} Stats;

int eh_potencia_2(unsigned int n) {
    return n > 0 && (n & (n - 1)) == 0;
}

int comeca_com(const char *s, const char *prefixo) {
    while (*prefixo) {
        if (tolower((unsigned char) *s) != tolower((unsigned char) *prefixo))
            return 0;
        s++;
        prefixo++;
    }
    return 1;
}

int ler_substituicao(const char *s) {
    if (comeca_com(s, "LRU") && s[3] == '\0')
        return 1;
    if (comeca_com(s, "aleat"))
        return 0;
    return -1;
}

void uso(const char *nome) {
    printf("Uso: %s arquivo politica_escrita tamanho_linha numero_linhas "
           "associatividade hit_time substituicao tempo_memoria\n", nome);
    printf("Exemplo: %s simula.txt 0 128 64 4 4 LRU 60\n", nome);
}

void formatar_decimal(char *destino, size_t tamanho, double valor, int casas) {
    int i;

    snprintf(destino, tamanho, "%.*f", casas, valor);
    for (i = 0; destino[i] != '\0'; i++)
        if (destino[i] == '.')
            destino[i] = ',';
}

int ler_config(int argc, char **argv, Config *c) {
    if (argc != 9)
        return 0;

    strncpy(c->arquivo, argv[1], sizeof(c->arquivo) - 1);
    c->arquivo[sizeof(c->arquivo) - 1] = '\0';
    c->escrita = atoi(argv[2]);
    c->tam_linha = (unsigned int) strtoul(argv[3], NULL, 10);
    c->linhas = (unsigned int) strtoul(argv[4], NULL, 10);
    c->assoc = (unsigned int) strtoul(argv[5], NULL, 10);
    c->hit_time = atof(argv[6]);
    c->lru = ler_substituicao(argv[7]);
    c->tempo_memoria = atof(argv[8]);

    return 1;
}

int validar_config(const Config *c) {
    return (c->escrita == 0 || c->escrita == 1) &&
           eh_potencia_2(c->tam_linha) &&
           eh_potencia_2(c->linhas) &&
           eh_potencia_2(c->assoc) &&
           c->assoc <= c->linhas &&
           c->hit_time >= 0 &&
           c->tempo_memoria >= 0 &&
           c->lru != -1;
}

int procurar_hit(const LinhaCache *cache, int inicio, int assoc, unsigned int tag) {
    int i;

    for (i = 0; i < assoc; i++)
        if (cache[inicio + i].valido && cache[inicio + i].tag == tag)
            return inicio + i;

    return -1;
}

int escolher_vitima(const LinhaCache *cache, int inicio, int assoc, int lru) {
    int i, vitima = inicio;

    for (i = 0; i < assoc; i++)
        if (!cache[inicio + i].valido)
            return inicio + i;

    if (!lru)
        return inicio + rand() % assoc;

    for (i = 1; i < assoc; i++)
        if (cache[inicio + i].uso < cache[vitima].uso)
            vitima = inicio + i;

    return vitima;
}

void tratar_hit(LinhaCache *cache, int pos, char op, const Config *c, Stats *s,
                unsigned long long *relogio) {
    cache[pos].uso = ++(*relogio);

    if (op == 'R') {
        s->hits_leitura++;
        return;
    }

    s->hits_escrita++;
    if (c->escrita == 0)
        s->escritas_mp++;
    else
        cache[pos].dirty = 1;
}

void tratar_falha(LinhaCache *cache, int inicio, unsigned int tag, char op,
                  const Config *c, Stats *s, unsigned long long *relogio) {
    int vitima = escolher_vitima(cache, inicio, (int) c->assoc, c->lru);

    if (cache[vitima].valido && cache[vitima].dirty)
        s->escritas_mp++;

    s->leituras_mp++;

    cache[vitima].tag = tag;
    cache[vitima].valido = 1;
    cache[vitima].uso = ++(*relogio);
    cache[vitima].dirty = (op == 'W' && c->escrita == 1);

    if (op == 'W' && c->escrita == 0)
        s->escritas_mp++;
}

void finalizar_write_back(const LinhaCache *cache, const Config *c, Stats *s) {
    unsigned int i;

    if (c->escrita != 1)
        return;

    for (i = 0; i < c->linhas; i++)
        if (cache[i].valido && cache[i].dirty)
            s->escritas_mp++;
}

int simular(const Config *c, Stats *s) {
    FILE *entrada = fopen(c->arquivo, "r");
    LinhaCache *cache = calloc(c->linhas, sizeof(LinhaCache));
    unsigned int conjuntos = c->linhas / c->assoc;
    unsigned long long relogio = 0;
    char endereco_txt[64], op;

    if (!entrada || !cache) {
        if (entrada)
            fclose(entrada);
        free(cache);
        return 0;
    }

    memset(s, 0, sizeof(Stats));
    srand(SEMENTE_ALEATORIA);

    while (fscanf(entrada, "%63s %c", endereco_txt, &op) == 2) {
        unsigned int endereco = (unsigned int) strtoul(endereco_txt, NULL, 16);
        unsigned int bloco = endereco / c->tam_linha;
        unsigned int conjunto = bloco % conjuntos;
        unsigned int tag = bloco / conjuntos;
        int inicio = (int) (conjunto * c->assoc);
        int pos;

        op = (char) toupper((unsigned char) op);
        if (op != 'R' && op != 'W')
            continue;

        s->acessos++;
        if (op == 'R')
            s->leituras++;
        else
            s->escritas++;

        pos = procurar_hit(cache, inicio, (int) c->assoc, tag);

        if (pos >= 0)
            tratar_hit(cache, pos, op, c, s, &relogio);
        else
            tratar_falha(cache, inicio, tag, op, c, s, &relogio);
    }

    finalizar_write_back(cache, c, s);
    fclose(entrada);
    free(cache);
    return 1;
}

double percentual(unsigned long long parte, unsigned long long total) {
    return total ? (double) parte / (double) total * 100.0 : 0.0;
}

void imprimir_resultado(const Config *c, const Stats *s) {
    unsigned long long hits = s->hits_leitura + s->hits_escrita;
    double taxa_acerto = s->acessos ? (double) hits / (double) s->acessos : 0.0;

    double tempo_medio = c->hit_time + (1.0 - taxa_acerto) * c->tempo_memoria;
    char a[32], b[32], d[32];
    const char *mapeamento =
        c->assoc == 1 ? "direto" :
        c->assoc == c->linhas ? "totalmente associativo" : "associativo por conjunto";

    printf("\n=== Parametros de entrada ===\n");
    printf("Arquivo de enderecos        : %s\n", c->arquivo);
    printf("Politica de escrita         : %d (%s)\n", c->escrita,
           c->escrita == 0 ? "write-through" : "write-back");
    printf("Tamanho da linha            : %u bytes\n", c->tam_linha);
    printf("Numero de linhas            : %u\n", c->linhas);
    printf("Associatividade             : %u linhas por conjunto\n", c->assoc);
    printf("Numero de conjuntos         : %u\n", c->linhas / c->assoc);
    printf("Tamanho da cache            : %u bytes\n", c->linhas * c->tam_linha);
    printf("Mapeamento                  : %s\n", mapeamento);
    formatar_decimal(a, sizeof(a), c->hit_time, 4);
    printf("Hit time                    : %s ns\n", a);
    printf("Politica de substituicao    : %s\n", c->lru ? "LRU" : "Aleatoria");
    formatar_decimal(a, sizeof(a), c->tempo_memoria, 4);
    printf("Tempo de leitura/escrita MP : %s ns\n", a);

    printf("\n=== Enderecos no arquivo de entrada ===\n");
    printf("Leituras                    : %llu\n", s->leituras);
    printf("Escritas                    : %llu\n", s->escritas);
    printf("Total                       : %llu\n", s->acessos);

    printf("\n=== Acessos a memoria principal ===\n");
    printf("Leituras na MP              : %llu\n", s->leituras_mp);
    printf("Escritas na MP              : %llu\n", s->escritas_mp);
    printf("Total                       : %llu\n", s->leituras_mp + s->escritas_mp);

    formatar_decimal(a, sizeof(a), percentual(s->hits_leitura, s->leituras), 4);
    formatar_decimal(b, sizeof(b), percentual(s->hits_escrita, s->escritas), 4);
    formatar_decimal(d, sizeof(d), percentual(hits, s->acessos), 4);
    printf("\n=== Taxa de acerto (hit rate) ===\n");
    printf("Leitura                     : %s%% (%llu de %llu)\n", a, s->hits_leitura, s->leituras);
    printf("Escrita                     : %s%% (%llu de %llu)\n", b, s->hits_escrita, s->escritas);
    printf("Global                      : %s%% (%llu de %llu)\n", d, hits, s->acessos);

    formatar_decimal(a, sizeof(a), tempo_medio, 4);
    printf("\n=== Tempo medio de acesso ===\n");
    printf("Tempo medio                 : %s ns\n", a);
}

int main(int argc, char **argv) {
    Config c;
    Stats s;

    if (!ler_config(argc, argv, &c)) {
        uso(argv[0]);
        return 1;
    }

    if (!validar_config(&c)) {
        printf("Parametros invalidos.\n");
        uso(argv[0]);
        return 1;
    }

    if (!simular(&c, &s)) {
        printf("Nao foi possivel abrir o arquivo ou alocar memoria.\n");
        return 1;
    }

    imprimir_resultado(&c, &s);
    return 0;
}
