/*
 * erros.c - Guarda os erros em um vetor dinâmico e imprime a tabela.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "erros.h"

typedef struct {
    char fase[16];
    int eh_aviso;        /* 1 = aviso, 0 = erro */
    int linha, coluna;
    char mensagem[256];
} Erro;

/* Vetor dinâmico: cresce com realloc, então nenhum erro é descartado
 * e o resumo final sempre bate com a tabela. */
static Erro *erros = NULL;
static int qtd_erros = 0;
static int capacidade = 0;

/* Se a mensagem não coube no campo, corta sem quebrar uma letra acentuada
 * (em UTF-8 ela ocupa 2 bytes) e termina com "..." para indicar o corte. */
static void cortar_mensagem(char *msg, size_t tamanho)
{
    size_t fim = tamanho - 4;                    /* espaço para "..." e '\0' */
    while (fim > 0 && ((unsigned char)msg[fim] & 0xC0) == 0x80)
        fim--;                                   /* volta ao início da letra */
    strcpy(msg + fim, "...");
}

/* Função interna usada por registrar_erro e registrar_aviso. */
static void registrar(const char *fase, int eh_aviso, int linha, int coluna,
                      const char *formato, va_list args)
{
    Erro *e;
    int n;

    if (qtd_erros == capacidade) {  /* vetor cheio: dobra o tamanho */
        Erro *novo;
        int nova_cap = capacidade ? capacidade * 2 : 32;
        novo = realloc(erros, nova_cap * sizeof(Erro));
        if (!novo) return;          /* sem memória: não há o que fazer */
        erros = novo;
        capacidade = nova_cap;
    }

    e = &erros[qtd_erros++];
    snprintf(e->fase, sizeof e->fase, "%s", fase);
    e->eh_aviso = eh_aviso;
    e->linha = linha;
    e->coluna = coluna;
    n = vsnprintf(e->mensagem, sizeof e->mensagem, formato, args);
    if (n >= (int)sizeof e->mensagem)
        cortar_mensagem(e->mensagem, sizeof e->mensagem);
}

void registrar_erro(const char *fase, int linha, int coluna, const char *formato, ...)
{
    va_list args;
    va_start(args, formato);
    registrar(fase, 0, linha, coluna, formato, args);
    va_end(args);
}

void registrar_aviso(const char *fase, int linha, int coluna, const char *formato, ...)
{
    va_list args;
    va_start(args, formato);
    registrar(fase, 1, linha, coluna, formato, args);
    va_end(args);
}

int contar_erros(const char *fase)
{
    int i, total = 0;
    for (i = 0; i < qtd_erros; i++)
        if (!erros[i].eh_aviso && strcmp(erros[i].fase, fase) == 0)
            total++;
    return total;
}

int contar_avisos(void)
{
    int i, total = 0;
    for (i = 0; i < qtd_erros; i++)
        if (erros[i].eh_aviso) total++;
    return total;
}

/* Texto da posição: "linha:coluna", ou só "linha" (o semântico não sabe a coluna). */
static void formatar_posicao(const Erro *e, char *destino, size_t tamanho)
{
    if (e->coluna > 0)
        snprintf(destino, tamanho, "%d:%d", e->linha, e->coluna);
    else
        snprintf(destino, tamanho, "%d", e->linha);
}

static void repetir(char c, int vezes)
{
    while (vezes-- > 0) putchar(c);
}

void imprimir_tabela_erros(void)
{
    int i;
    int larg_num = 3;   /* largura da coluna "#"       */
    int larg_pos = 7;   /* largura da coluna "Posição" */
    char texto[32];

    if (qtd_erros == 0) {
        printf("  Nenhum erro encontrado.\n");
        return;
    }

    /* As colunas "#" e "Posição" crescem se algum valor não couber
     * (ex.: posição 1201:133), para a tabela não ficar desalinhada. */
    snprintf(texto, sizeof texto, "%d", qtd_erros);
    if ((int)strlen(texto) > larg_num) larg_num = (int)strlen(texto);
    for (i = 0; i < qtd_erros; i++) {
        formatar_posicao(&erros[i], texto, sizeof texto);
        if ((int)strlen(texto) > larg_pos) larg_pos = (int)strlen(texto);
    }

    /* "Posição" tem 7 letras, mas 9 bytes (ç e ã ocupam 2 bytes em UTF-8),
     * por isso é impressa à parte e completada com espaços.
     * Pelo mesmo motivo, "Léxico", "Sintático" e "Semântico" usam %-11s
     * nas linhas para ocupar 10 colunas na tela. */
    printf("  %-*s %-10s %-6s Posição", larg_num, "#", "Fase", "Tipo");
    repetir(' ', larg_pos - 7);
    printf(" Mensagem\n");

    printf("  ");
    repetir('-', larg_num);
    printf(" ---------- ------ ");
    repetir('-', larg_pos);
    printf(" ----------------------------------------\n");

    for (i = 0; i < qtd_erros; i++) {
        formatar_posicao(&erros[i], texto, sizeof texto);
        printf("  %-*d %-11s %-6s %-*s %s\n", larg_num, i + 1, erros[i].fase,
               erros[i].eh_aviso ? "AVISO" : "ERRO", larg_pos, texto, erros[i].mensagem);
    }
}

void liberar_erros(void)
{
    free(erros);
    erros = NULL;
    qtd_erros = capacidade = 0;
}
