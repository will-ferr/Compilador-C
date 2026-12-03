/*
 * ast.h - Árvore sintática abstrata (AST).
 *
 *   x = 2 + 3 * y;     Atribuição =
 *                      ├── Variável x
 *                      └── Operação +
 *                          ├── Inteiro 2
 *                          └── Operação *
 *                              ├── Inteiro 3
 *                              └── Variável y
 *
 * A precedência (* antes de +) já fica na forma da árvore.
 */
#ifndef AST_H
#define AST_H

#include <stddef.h>

typedef enum {
    TIPO_NENHUM,   /* ainda não calculado */
    TIPO_INT,
    TIPO_FLOAT,
    TIPO_CHAR,
    TIPO_VOID,
    TIPO_STRUCT,   /* o nome fica em TipoDado.estrutura */
    TIPO_TEXTO,    /* literal "..." */
    TIPO_ERRO      /* expressão com erro: evita mensagens repetidas */
} Tipo;

#define MAX_DIMENSOES 4

/* Tipo completo de um valor. Lê-se como "vetor (dims) de (base + ponteiros)":
 *   int *p        -> base int, ponteiros 1
 *   int m[3][4]   -> base int, dims {3, 4}
 *   struct No *v[5] -> base struct "No", ponteiros 1, dims {5} */
typedef struct {
    Tipo base;
    char estrutura[64];
    int ponteiros;
    int qtd_dims;              /* 0 = não é vetor */
    int dims[MAX_DIMENSOES];
} TipoDado;

/* O que cada nó guarda em 'texto' e em 'filhos'. */
typedef enum {
    NO_PROGRAMA,        /* filhos = structs, funções e declarações globais */
    NO_STRUCT,          /* texto = nome; filhos = campos                   */
    NO_CAMPO,           /* texto = nome                                    */
    NO_FUNCAO,          /* texto = nome; filhos = parâmetros..., corpo      */
    NO_PARAMETRO,       /* texto = nome                                    */
    NO_DECLARACAO,      /* texto = nome; filho opcional = valor inicial    */
    NO_LISTA_INICIAL,   /* filhos = valores de { a, b, c }                 */
    NO_BLOCO,           /* filhos = comandos                               */
    NO_IF,              /* filhos = condição, então, [senão]               */
    NO_WHILE,           /* filhos = condição, corpo                        */
    NO_DO_WHILE,        /* filhos = corpo, condição                        */
    NO_FOR,             /* filhos = início, condição, passo, corpo         */
    NO_SWITCH,          /* filhos = expressão, casos...                    */
    NO_CASO,            /* texto = valor; filhos = comandos                */
    NO_DEFAULT,         /* filhos = comandos                               */
    NO_BREAK,
    NO_CONTINUE,
    NO_RETURN,          /* filho opcional = valor                          */
    NO_COMANDO_EXPR,    /* filho = expressão                               */
    NO_ATRIBUICAO,      /* filhos = alvo, valor                            */
    NO_OPERACAO,        /* texto = operador; filhos = esq, dir             */
    NO_OP_UNARIA,       /* texto = - ! * &; filho = operando               */
    NO_INCREMENTO,      /* texto = ++ ou --; filho = alvo                  */
    NO_INDICE,          /* filhos = vetor, índice      (v[i])              */
    NO_MEMBRO,          /* texto = campo; filho = struct    (s.campo)      */
    NO_MEMBRO_PONTEIRO, /* texto = campo; filho = ponteiro  (p->campo)     */
    NO_CHAMADA,         /* texto = função; filhos = argumentos             */
    NO_VARIAVEL,        /* texto = nome                                    */
    NO_INTEIRO,         /* texto = valor (idem para os três abaixo)        */
    NO_REAL,
    NO_CARACTERE,
    NO_TEXTO
} TipoNo;

typedef struct No {
    TipoNo tipo;
    char texto[256];
    TipoDado tipo_declarado;    /* declarações, campos, parâmetros e funções */
    TipoDado tipo_calculado;    /* preenchido pelo semântico                 */
    int linha;
    struct No **filhos;
    int qtd_filhos;
    int capacidade;
} No;

No *criar_no(TipoNo tipo, const char *texto, int linha);
void adicionar_filho(No *pai, No *filho);
void imprimir_arvore(const No *no, int nivel);
void liberar_arvore(No *no);

TipoDado tipo_simples(Tipo base);
const char *nome_do_tipo(Tipo tipo);
/* Texto de um tipo completo: "int", "char*", "int[3][4]", "struct Ponto*". */
void descrever_tipo(const TipoDado *t, char *destino, size_t tamanho);

#endif
