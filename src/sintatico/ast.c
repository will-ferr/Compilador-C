/*
 * ast.c - Criação, impressão e liberação da árvore sintática.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"

No *criar_no(TipoNo tipo, const char *texto, int linha)
{
    No *no = calloc(1, sizeof(No));
    no->tipo = tipo;
    no->linha = linha;
    snprintf(no->texto, sizeof no->texto, "%s", texto ? texto : "");
    return no;
}

void adicionar_filho(No *pai, No *filho)
{
    if (pai->qtd_filhos == pai->capacidade) {
        pai->capacidade = pai->capacidade ? pai->capacidade * 2 : 4;
        pai->filhos = realloc(pai->filhos, pai->capacidade * sizeof(No *));
    }
    pai->filhos[pai->qtd_filhos++] = filho;
}

TipoDado tipo_simples(Tipo base)
{
    TipoDado t;
    memset(&t, 0, sizeof t);
    t.base = base;
    return t;
}

const char *nome_do_tipo(Tipo tipo)
{
    switch (tipo) {
    case TIPO_INT:    return "int";
    case TIPO_FLOAT:  return "float";
    case TIPO_CHAR:   return "char";
    case TIPO_VOID:   return "void";
    case TIPO_STRUCT: return "struct";
    case TIPO_TEXTO:  return "texto";
    case TIPO_ERRO:   return "erro";
    default:          return "?";
    }
}

void descrever_tipo(const TipoDado *t, char *destino, size_t tamanho)
{
    size_t n;
    int i;

    if (t->base == TIPO_STRUCT)
        snprintf(destino, tamanho, "struct %s", t->estrutura);
    else
        snprintf(destino, tamanho, "%s", nome_do_tipo(t->base));
    n = strlen(destino);

    for (i = 0; i < t->ponteiros && n + 1 < tamanho; i++)
        destino[n++] = '*';
    destino[n] = '\0';

    for (i = 0; i < t->qtd_dims && n + 1 < tamanho; i++) {
        snprintf(destino + n, tamanho - n, "[%d]", t->dims[i]);
        n = strlen(destino);
    }
}

static void descrever(const No *no)
{
    char tipo[96];
    descrever_tipo(&no->tipo_declarado, tipo, sizeof tipo);

    switch (no->tipo) {
    case NO_PROGRAMA:        printf("Programa"); break;
    case NO_STRUCT:          printf("Struct %s", no->texto); break;
    case NO_CAMPO:           printf("Campo %s %s", tipo, no->texto); break;
    case NO_FUNCAO:          printf("Função %s (retorna %s)", no->texto, tipo); break;
    case NO_PARAMETRO:       printf("Parâmetro %s %s", tipo, no->texto); break;
    case NO_DECLARACAO:      printf("Declaração %s %s", tipo, no->texto); break;
    case NO_LISTA_INICIAL:   printf("Lista { }"); break;
    case NO_BLOCO:           printf("Bloco { }"); break;
    case NO_IF:              printf("If"); break;
    case NO_WHILE:           printf("While"); break;
    case NO_DO_WHILE:        printf("Do-while"); break;
    case NO_FOR:             printf("For"); break;
    case NO_SWITCH:          printf("Switch"); break;
    case NO_CASO:            printf("Case %s", no->texto); break;
    case NO_DEFAULT:         printf("Default"); break;
    case NO_BREAK:           printf("Break"); break;
    case NO_CONTINUE:        printf("Continue"); break;
    case NO_RETURN:          printf("Return"); break;
    case NO_COMANDO_EXPR:    printf("Comando"); break;
    case NO_ATRIBUICAO:      printf("Atribuição ="); break;
    case NO_OPERACAO:        printf("Operação %s", no->texto); break;
    case NO_OP_UNARIA:       printf("Operação unária %s", no->texto); break;
    case NO_INCREMENTO:      printf("Incremento %s", no->texto); break;
    case NO_INDICE:          printf("Índice [ ]"); break;
    case NO_MEMBRO:          printf("Campo .%s", no->texto); break;
    case NO_MEMBRO_PONTEIRO: printf("Campo ->%s", no->texto); break;
    case NO_CHAMADA:         printf("Chamada %s()", no->texto); break;
    case NO_VARIAVEL:        printf("Variável %s", no->texto); break;
    case NO_INTEIRO:         printf("Inteiro %s", no->texto); break;
    case NO_REAL:            printf("Real %s", no->texto); break;
    case NO_CARACTERE:       printf("Caractere %s", no->texto); break;
    case NO_TEXTO:           printf("Texto %s", no->texto); break;
    }
}

/* Percorre em pré-ordem (nó, depois filhos); cada nível recua 4 espaços. */
void imprimir_arvore(const No *no, int nivel)
{
    int i;
    if (!no) return;

    printf("  ");
    for (i = 0; i < nivel; i++)
        printf(i == nivel - 1 ? "|-- " : "|   ");

    descrever(no);
    if (no->tipo_calculado.base != TIPO_NENHUM) {
        char tipo[96];
        descrever_tipo(&no->tipo_calculado, tipo, sizeof tipo);
        printf("  : %s", tipo);
    }
    if (no->tipo != NO_PROGRAMA)
        printf("   (linha %d)", no->linha);
    printf("\n");

    for (i = 0; i < no->qtd_filhos; i++)
        imprimir_arvore(no->filhos[i], nivel + 1);
}

void liberar_arvore(No *no)
{
    int i;
    if (!no) return;
    for (i = 0; i < no->qtd_filhos; i++)
        liberar_arvore(no->filhos[i]);
    free(no->filhos);
    free(no);
}
