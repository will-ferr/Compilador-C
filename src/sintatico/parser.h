/*
 * parser.h - Análise sintática (2ª fase): confere a ordem dos tokens
 * segundo a gramática e monta a árvore sintática (AST).
 */
#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"
#include "ast.h"

/* Devolve a raiz da árvore; em *qtd_erros, o número de erros sintáticos. */
No *analisar_sintatico(const ListaTokens *tokens, int *qtd_erros);

#endif
