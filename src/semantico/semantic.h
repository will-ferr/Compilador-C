/*
 * semantic.h - Análise semântica (3ª fase): verifica se o programa faz
 * sentido (declaração antes do uso, tipos, escopos, chamadas de função).
 */
#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast.h"

/* Devolve o número de erros semânticos. */
int analisar_semantico(No *programa);

#endif
