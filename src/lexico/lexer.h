/*
 * lexer.h - Análise léxica (1ª fase): agrupa os caracteres em tokens.
 *   int x = 10;  ->  [int] [x] [=] [10] [;]
 */
#ifndef LEXER_H
#define LEXER_H

/* A ordem importa: categoria() em lexer.c usa intervalos deste enum. */
typedef enum {
    T_FIM,
    T_ERRO,

    T_ID, T_NUM_INT, T_NUM_REAL, T_CARACTERE, T_TEXTO,

    /* palavras-chave (T_INT ... T_RETURN) */
    T_INT, T_FLOAT, T_CHAR, T_VOID, T_STRUCT,
    T_IF, T_ELSE, T_WHILE, T_DO, T_FOR,
    T_SWITCH, T_CASE, T_DEFAULT, T_BREAK, T_CONTINUE,
    T_RETURN,

    /* operadores (T_MAIS ... T_SETA) */
    T_MAIS, T_MENOS, T_VEZES, T_DIVIDIDO, T_RESTO,  /* + - * / %  */
    T_INCREMENTO, T_DECREMENTO,                     /* ++ --      */
    T_ATRIBUICAO,                                   /* =          */
    T_IGUAL, T_DIFERENTE,                           /* == !=      */
    T_MENOR, T_MAIOR, T_MENOR_IGUAL, T_MAIOR_IGUAL, /* < > <= >=  */
    T_E, T_OU, T_NAO,                               /* && || !    */
    T_ENDERECO,                                     /* & (unário) */
    T_PONTO, T_SETA,                                /* . ->       */

    /* delimitadores (T_ABRE_PAR ... T_DOIS_PONTOS) */
    T_ABRE_PAR, T_FECHA_PAR,           /* ( ) */
    T_ABRE_COLCHETE, T_FECHA_COLCHETE, /* [ ] */
    T_ABRE_CHAVE, T_FECHA_CHAVE,       /* { } */
    T_PONTO_VIRGULA, T_VIRGULA,        /* ; , */
    T_DOIS_PONTOS,                     /* :   */

    /* reconhecidos, mas ignorados pelo parser */
    T_COMENTARIO,
    T_DIRETIVA
} TipoToken;

typedef struct {
    TipoToken tipo;
    char lexema[256];   /* texto original do token */
    int linha;
    int coluna;
} Token;

typedef struct {
    Token *itens;
    int quantidade;
    int capacidade;
} ListaTokens;

ListaTokens analisar_lexico(const char *codigo);

/* Texto de um tipo de token para mensagens: "int", "+", ";"... */
const char *texto_do_token(TipoToken tipo);

void imprimir_tokens(const ListaTokens *lista);
void imprimir_tabela_inicial(void);
void liberar_tokens(ListaTokens *lista);   /* libera também a tabela inicial */

#endif
