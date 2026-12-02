/*
 * tabela_simbolos.h - Tabela de símbolos com escopos.
 *
 * Cada escopo é uma tabela hash; os escopos formam uma pilha:
 *
 *      topo ->  [ bloco do if ]   nível 2
 *               [ função main ]   nível 1
 *               [ global      ]   nível 0
 *
 * A busca vai do topo para baixo, então o escopo mais interno vence.
 */
#ifndef TABELA_SIMBOLOS_H
#define TABELA_SIMBOLOS_H

#include "ast.h"

#define TAMANHO_HASH 31
#define MAX_PARAMETROS 16

typedef enum { VARIAVEL, PARAMETRO, FUNCAO } Categoria;

typedef struct Simbolo {
    char nome[64];
    Categoria categoria;
    Tipo tipo;                 /* em funções, o tipo de retorno */
    int linha;
    int nivel;
    char escopo[64];

    /* só para funções */
    Tipo parametros[MAX_PARAMETROS];
    int qtd_parametros;
    int aceita_mais_argumentos;   /* printf */
    int predefinida;              /* não aparece na tabela impressa */

    struct Simbolo *proximo;   /* próximo na mesma posição da hash */
} Simbolo;

typedef struct Escopo {
    Simbolo *tabela[TAMANHO_HASH];
    char nome[64];
    int nivel;
    struct Escopo *anterior;
} Escopo;

void entrar_escopo(const char *nome);
void sair_escopo(void);

Simbolo *inserir_simbolo(const char *nome, Categoria categoria, Tipo tipo, int linha);
Simbolo *buscar_no_escopo_atual(const char *nome);  /* só no topo da pilha */
Simbolo *buscar_simbolo(const char *nome);          /* em todos os escopos */

void imprimir_tabela_simbolos(void);
void liberar_tabela_simbolos(void);

#endif
