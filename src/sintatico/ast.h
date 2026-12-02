/*
 * ast.h - Árvore sintática abstrata (AST).
 *
 *   x = 2 + 3 * y;     Atribuição x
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

typedef enum {
    TIPO_NENHUM,   /* ainda não calculado */
    TIPO_INT,
    TIPO_FLOAT,
    TIPO_CHAR,
    TIPO_VOID,
    TIPO_TEXTO,    /* literal "...": só pode ser argumento do printf */
    TIPO_ERRO      /* expressão com erro: evita mensagens repetidas */
} Tipo;

/* O que cada nó guarda em 'texto' e em 'filhos'. */
typedef enum {
    NO_PROGRAMA,     /* filhos = funções e declarações globais     */
    NO_FUNCAO,       /* texto = nome; filhos = parâmetros..., corpo */
    NO_PARAMETRO,    /* texto = nome                               */
    NO_DECLARACAO,   /* texto = nome; filho opcional = valor       */
    NO_BLOCO,        /* filhos = comandos                          */
    NO_IF,           /* filhos = condição, então, [senão]          */
    NO_WHILE,        /* filhos = condição, corpo                   */
    NO_FOR,          /* filhos = início, condição, passo, corpo    */
    NO_RETURN,       /* filho opcional = valor                     */
    NO_COMANDO_EXPR, /* filho = expressão                          */
    NO_ATRIBUICAO,   /* texto = variável; filho = valor            */
    NO_OPERACAO,     /* texto = operador; filhos = esq, dir        */
    NO_OP_UNARIA,    /* texto = - ou !; filho = operando           */
    NO_INCREMENTO,   /* texto = ++ ou --; filho = variável         */
    NO_CHAMADA,      /* texto = função; filhos = argumentos        */
    NO_VARIAVEL,     /* texto = nome                               */
    NO_INTEIRO,      /* texto = valor (idem para os três abaixo)   */
    NO_REAL,
    NO_CARACTERE,
    NO_TEXTO
} TipoNo;

typedef struct No {
    TipoNo tipo;
    char texto[256];
    Tipo tipo_declarado;    /* declarações, parâmetros e funções */
    Tipo tipo_calculado;    /* preenchido pelo semântico         */
    int linha;
    struct No **filhos;
    int qtd_filhos;
    int capacidade;
} No;

No *criar_no(TipoNo tipo, const char *texto, int linha);
void adicionar_filho(No *pai, No *filho);
void imprimir_arvore(const No *no, int nivel);
void liberar_arvore(No *no);
const char *nome_do_tipo(Tipo tipo);

#endif
