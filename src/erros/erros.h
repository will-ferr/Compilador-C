/*
 * erros.h - Tabela de erros compartilhada pelas três fases.
 */
#ifndef ERROS_H
#define ERROS_H

#include <stdarg.h>

/* fase = "Léxico", "Sintático" ou "Semântico"; formato igual ao printf.
 * Use coluna = 0 quando a posição exata não for conhecida. */
void registrar_erro(const char *fase, int linha, int coluna, const char *formato, ...);

/* Aviso: algo suspeito que não impede a compilação. */
/* Igual a registrar_erro, para quem já recebeu um va_list (funções com "..."). */
void registrar_erro_va(const char *fase, int linha, int coluna, const char *formato, va_list args);
void registrar_aviso(const char *fase, int linha, int coluna, const char *formato, ...);

int contar_erros(const char *fase);   /* não conta avisos */
int contar_avisos(void);

void imprimir_tabela_erros(void);
void liberar_erros(void);

#endif
