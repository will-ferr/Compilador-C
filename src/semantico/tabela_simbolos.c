/*
 * tabela_simbolos.c - Tabela hash por escopo e pilha de escopos.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tabela_simbolos.h"

static Escopo *escopo_atual = NULL;

/* Todos os símbolos já criados (vetor dinâmico). Ao sair de um escopo eles
 * somem da busca, mas continuam aqui para a impressão e a liberação. */
static Simbolo **todos = NULL;
static int qtd_todos = 0;
static int cap_todos = 0;

static unsigned int hash(const char *nome)
{
    unsigned int h = 0;
    while (*nome)
        h = h * 31 + (unsigned char)*nome++;
    return h % TAMANHO_HASH;
}

void entrar_escopo(const char *nome)
{
    Escopo *e = calloc(1, sizeof(Escopo));
    snprintf(e->nome, sizeof e->nome, "%s", nome);
    e->nivel = escopo_atual ? escopo_atual->nivel + 1 : 0;
    e->anterior = escopo_atual;
    escopo_atual = e;
}

void sair_escopo(void)
{
    Escopo *e = escopo_atual;
    if (!e) return;
    escopo_atual = e->anterior;
    free(e);
}

Simbolo *inserir_simbolo(const char *nome, Categoria categoria, TipoDado tipo, int linha)
{
    Simbolo *s = calloc(1, sizeof(Simbolo));
    unsigned int posicao = hash(nome);

    snprintf(s->nome, sizeof s->nome, "%s", nome);
    s->categoria = categoria;
    s->tipo = tipo;
    s->linha = linha;
    s->nivel = escopo_atual->nivel;
    snprintf(s->escopo, sizeof s->escopo, "%s", escopo_atual->nome);

    s->proximo = escopo_atual->tabela[posicao];
    escopo_atual->tabela[posicao] = s;

    if (qtd_todos == cap_todos) {
        int nova_cap = cap_todos ? cap_todos * 2 : 64;
        todos = realloc(todos, nova_cap * sizeof(Simbolo *));
        cap_todos = nova_cap;
    }
    todos[qtd_todos++] = s;
    return s;
}

static Simbolo *buscar_em(Escopo *e, const char *nome)
{
    Simbolo *s;
    for (s = e->tabela[hash(nome)]; s; s = s->proximo)
        if (strcmp(s->nome, nome) == 0) return s;
    return NULL;
}

Simbolo *buscar_no_escopo_atual(const char *nome)
{
    return escopo_atual ? buscar_em(escopo_atual, nome) : NULL;
}

Simbolo *buscar_simbolo(const char *nome)
{
    Escopo *e;
    for (e = escopo_atual; e; e = e->anterior) {
        Simbolo *s = buscar_em(e, nome);
        if (s) return s;
    }
    return NULL;
}

static const char *nome_categoria(Categoria c)
{
    if (c == VARIAVEL) return "variável";
    if (c == PARAMETRO) return "parâmetro";
    if (c == ESTRUTURA) return "struct";
    return "função";
}

/* printf("%-10s") conta bytes, e letras acentuadas têm 2 bytes em UTF-8;
 * aqui contamos só os bytes que iniciam uma letra. */
static void imprimir_coluna(const char *texto, int largura)
{
    int visiveis = 0;
    const char *c;
    for (c = texto; *c; c++)
        if ((*c & 0xC0) != 0x80) visiveis++;
    printf("%s", texto);
    for (; visiveis < largura; visiveis++) printf(" ");
    printf(" ");
}

void imprimir_tabela_simbolos(void)
{
    int i, j;
    printf("  %-14s %-10s %-22s %-22s %-6s %s\n",
           "Nome", "Categoria", "Tipo", "Escopo", "Nível", "Linha");
    printf("  -------------- ---------- ---------------------- ---------------------- ----- -----\n");
    for (i = 0; i < qtd_todos; i++) {
        Simbolo *s = todos[i];
        char tipo[1024];   /* cabe a assinatura com MAX_PARAMETROS parâmetros */
        char parte[96];
        if (s->predefinida) continue;

        if (s->categoria == FUNCAO) {
            descrever_tipo(&s->tipo, parte, sizeof parte);
            snprintf(tipo, sizeof tipo, "%s (", parte);
            for (j = 0; j < s->qtd_parametros; j++) {
                descrever_tipo(&s->parametros[j], parte, sizeof parte);
                strcat(tipo, j ? ", " : "");
                strcat(tipo, parte);
            }
            strcat(tipo, ")");
        } else if (s->categoria == ESTRUTURA) {
            snprintf(tipo, sizeof tipo, "%d campo(s)", s->definicao ? s->definicao->qtd_filhos : 0);
        } else {
            descrever_tipo(&s->tipo, tipo, sizeof tipo);
        }
        printf("  %-14s ", s->nome);
        imprimir_coluna(nome_categoria(s->categoria), 10);
        printf("%-22s %-22s %-5d %d\n", tipo, s->escopo, s->nivel, s->linha);
    }
}

void liberar_tabela_simbolos(void)
{
    int i;
    while (escopo_atual) sair_escopo();
    for (i = 0; i < qtd_todos; i++) free(todos[i]);
    free(todos);
    todos = NULL;
    qtd_todos = cap_todos = 0;
}
