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
    int eh_aviso;
    int linha, coluna;
    char mensagem[256];
} Erro;

static Erro *erros = NULL;
static int qtd_erros = 0;
static int capacidade = 0;

/* Corta a mensagem sem partir uma letra acentuada (2 bytes em UTF-8)
 * e termina com "..." para indicar o corte. */
static void cortar_mensagem(char *msg, size_t tamanho)
{
    size_t fim = tamanho - 4;
    while (fim > 0 && ((unsigned char)msg[fim] & 0xC0) == 0x80)
        fim--;
    strcpy(msg + fim, "...");
}

static void registrar(const char *fase, int eh_aviso, int linha, int coluna,
                      const char *formato, va_list args)
{
    Erro *e;
    int n;

    if (qtd_erros == capacidade) {
        Erro *novo;
        int nova_cap = capacidade ? capacidade * 2 : 32;
        novo = realloc(erros, nova_cap * sizeof(Erro));
        if (!novo) return;
        erros = novo;
        capacidade = nova_cap;
    }

    e = &erros[qtd_erros++];
    snprintf(e->fase, sizeof e->fase, "%s", fase);
    e->eh_aviso = eh_aviso;
    e->linha = linha;
    e->coluna = coluna;
    n = vsnprintf(e->mensagem, sizeof e->mensagem, formato, args);
    if (n < 0)
        snprintf(e->mensagem, sizeof e->mensagem, "(mensagem inválida)");
    else if (n >= (int)sizeof e->mensagem)
        cortar_mensagem(e->mensagem, sizeof e->mensagem);
}

void registrar_erro(const char *fase, int linha, int coluna, const char *formato, ...)
{
    va_list args;
    va_start(args, formato);
    registrar(fase, 0, linha, coluna, formato, args);
    va_end(args);
}

void registrar_erro_va(const char *fase, int linha, int coluna, const char *formato, va_list args)
{
    registrar(fase, 0, linha, coluna, formato, args);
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

/* "linha:coluna", ou só "linha" quando a coluna é desconhecida (semântico). */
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
    int larg_num = 3;
    int larg_pos = 7;
    char texto[32];

    if (qtd_erros == 0) {
        printf("  Nenhum erro encontrado.\n");
        return;
    }

    /* as colunas "#" e "Posição" crescem para caber o maior valor */
    snprintf(texto, sizeof texto, "%d", qtd_erros);
    if ((int)strlen(texto) > larg_num) larg_num = (int)strlen(texto);
    for (i = 0; i < qtd_erros; i++) {
        formatar_posicao(&erros[i], texto, sizeof texto);
        if ((int)strlen(texto) > larg_pos) larg_pos = (int)strlen(texto);
    }

    /* printf conta bytes e as letras acentuadas têm 2: por isso "Posição"
     * (7 letras, 9 bytes) é completada à mão e as fases usam %-11s para
     * ocupar 10 colunas na tela. */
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
