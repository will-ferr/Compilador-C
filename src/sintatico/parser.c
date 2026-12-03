/*
 * parser.c - Análise sintática descendente recursiva (LL).
 * Cada regra da gramática (ver README) é uma função com o mesmo nome.
 *
 * Modo pânico: no primeiro erro o parser para de reportar novos erros e,
 * ao fim do comando, descarta tokens até um ponto seguro (';', '{', '}' ou
 * início de comando). Assim acha vários erros sem gerar avalanche.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "parser.h"
#include "erros.h"

static Token *tokens;   /* sem comentários e diretivas */
static int qtd_tokens;
static int pos;
static int panico;
static int erros;

static Token *atual(void) { return &tokens[pos]; }

/* Lookahead: olha k tokens à frente sem consumir. */
static Token *espiar(int k)
{
    int i = pos + k;
    if (i >= qtd_tokens) i = qtd_tokens - 1;   /* o último é sempre T_FIM */
    return &tokens[i];
}

static int verificar(TipoToken tipo) { return atual()->tipo == tipo; }

static void avancar(void)
{
    if (atual()->tipo != T_FIM) pos++;
}

static int aceitar(TipoToken tipo)
{
    if (!verificar(tipo)) return 0;
    avancar();
    return 1;
}

static const char *lexema_atual(void)
{
    return verificar(T_FIM) ? "fim do arquivo" : atual()->lexema;
}

static void erro_sintatico(int linha, int coluna, const char *formato, ...)
{
    va_list args;

    if (panico) return;
    panico = 1;
    erros++;

    va_start(args, formato);
    registrar_erro_va("Sintático", linha, coluna, formato, args);
    va_end(args);
}

static void esperar(TipoToken tipo, const char *contexto)
{
    Token *t = atual();
    if (aceitar(tipo)) return;

    /* ';' ')' ']' faltando: aponta o fim do token anterior, onde deveria estar */
    if ((tipo == T_PONTO_VIRGULA || tipo == T_FECHA_PAR || tipo == T_FECHA_COLCHETE) && pos > 0) {
        Token *ant = &tokens[pos - 1];
        erro_sintatico(ant->linha, ant->coluna + (int)strlen(ant->lexema),
                       "esperado '%s' %s, mas encontrado '%s'",
                       texto_do_token(tipo), contexto, lexema_atual());
    } else {
        erro_sintatico(t->linha, t->coluna, "esperado '%s' %s, mas encontrado '%s'",
                       texto_do_token(tipo), contexto, lexema_atual());
    }
}

static int eh_tipo_base(TipoToken t)
{
    return t == T_INT || t == T_FLOAT || t == T_CHAR || t == T_VOID;
}

/* Um tipo começa com int/float/char/void ou com "struct Nome". */
static int eh_inicio_tipo(void)
{
    return eh_tipo_base(atual()->tipo) || (verificar(T_STRUCT) && espiar(1)->tipo == T_ID);
}

/* tipo -> ( 'int' | 'float' | 'char' | 'void' | 'struct' ID ) { '*' }
 * Só é chamada quando eh_inicio_tipo() é verdadeiro. */
static TipoDado ler_tipo(void)
{
    TipoDado t = tipo_simples(TIPO_VOID);
    TipoToken tk = atual()->tipo;
    avancar();

    if (tk == T_STRUCT) {
        t.base = TIPO_STRUCT;
        snprintf(t.estrutura, sizeof t.estrutura, "%.63s", atual()->lexema);
        avancar();
    } else if (tk == T_INT) {
        t.base = TIPO_INT;
    } else if (tk == T_FLOAT) {
        t.base = TIPO_FLOAT;
    } else if (tk == T_CHAR) {
        t.base = TIPO_CHAR;
    }
    while (aceitar(T_VEZES))
        t.ponteiros++;
    return t;
}

/* dimensoes -> { '[' NUM_INT ']' } */
static void ler_dimensoes(TipoDado *t)
{
    while (verificar(T_ABRE_COLCHETE)) {
        Token *abre = atual();
        avancar();
        if (!verificar(T_NUM_INT)) {
            erro_sintatico(atual()->linha, atual()->coluna,
                           "esperado o tamanho do vetor (número inteiro), mas encontrado '%s'",
                           lexema_atual());
            return;
        }
        if (t->qtd_dims == MAX_DIMENSOES)
            erro_sintatico(abre->linha, abre->coluna,
                           "um vetor pode ter no máximo %d dimensões", MAX_DIMENSOES);
        else
            t->dims[t->qtd_dims++] = atoi(atual()->lexema);
        avancar();
        esperar(T_FECHA_COLCHETE, "para fechar o tamanho do vetor");
    }
}

/* Sai do modo pânico descartando tokens até um ponto seguro. */
static void sincronizar(void)
{
    while (!verificar(T_FIM)) {
        TipoToken t = atual()->tipo;
        if (aceitar(T_PONTO_VIRGULA)) break;
        if (t == T_FECHA_CHAVE || t == T_ABRE_CHAVE) break;
        if (eh_tipo_base(t) || t == T_STRUCT || t == T_IF || t == T_WHILE || t == T_DO ||
            t == T_FOR || t == T_SWITCH || t == T_CASE || t == T_DEFAULT ||
            t == T_BREAK || t == T_CONTINUE || t == T_RETURN) break;
        avancar();
    }
    panico = 0;
}

static No *comando(void);
static No *bloco(void);
static No *expressao(void);

/*
 * EXPRESSÕES: um nível de precedência por função; quanto mais funda,
 * maior a precedência:
 *   =  <  ||  <  &&  <  == !=  <  < > <= >=  <  + -  <  * / %  <  unário  <  [] . -> ++
 */

static No *operacao(Token *op, No *esquerda, No *direita)
{
    No *no = criar_no(NO_OPERACAO, op->lexema, op->linha);
    adicionar_filho(no, esquerda);
    adicionar_filho(no, direita);
    return no;
}

/* primaria -> NUM_INT | NUM_REAL | CARACTERE | TEXTO
 *           | ID | ID '(' [ argumentos ] ')' | '(' expressao ')' */
static No *primaria(void)
{
    Token *t = atual();
    No *no;

    switch (t->tipo) {
    case T_NUM_INT:   avancar(); return criar_no(NO_INTEIRO, t->lexema, t->linha);
    case T_NUM_REAL:  avancar(); return criar_no(NO_REAL, t->lexema, t->linha);
    case T_CARACTERE: avancar(); return criar_no(NO_CARACTERE, t->lexema, t->linha);
    case T_TEXTO:     avancar(); return criar_no(NO_TEXTO, t->lexema, t->linha);

    case T_ID:
        avancar();
        if (aceitar(T_ABRE_PAR)) {
            no = criar_no(NO_CHAMADA, t->lexema, t->linha);
            if (!verificar(T_FECHA_PAR)) {
                do {
                    adicionar_filho(no, expressao());
                } while (aceitar(T_VIRGULA));
            }
            esperar(T_FECHA_PAR, "para fechar a chamada da função");
            return no;
        }
        return criar_no(NO_VARIAVEL, t->lexema, t->linha);

    case T_ABRE_PAR:
        avancar();
        no = expressao();
        esperar(T_FECHA_PAR, "para fechar o parêntese");
        return no;

    default:
        erro_sintatico(t->linha, t->coluna, "expressão esperada, mas encontrado '%s'", lexema_atual());
        /* nó substituto para a árvore continuar inteira */
        return criar_no(NO_INTEIRO, "0", t->linha);
    }
}

/* posfixa -> primaria { '[' expressao ']' | '.' ID | '->' ID } [ '++' | '--' ] */
static No *posfixa(void)
{
    No *no = primaria();
    Token *t;

    for (;;) {
        t = atual();
        if (aceitar(T_ABRE_COLCHETE)) {
            No *indice = criar_no(NO_INDICE, "", t->linha);
            adicionar_filho(indice, no);
            adicionar_filho(indice, expressao());
            esperar(T_FECHA_COLCHETE, "para fechar o índice");
            no = indice;
        } else if (verificar(T_PONTO) || verificar(T_SETA)) {
            TipoNo tipo = verificar(T_PONTO) ? NO_MEMBRO : NO_MEMBRO_PONTEIRO;
            No *membro;
            avancar();
            if (!verificar(T_ID)) {
                erro_sintatico(atual()->linha, atual()->coluna,
                               "esperado o nome do campo depois de '%s', mas encontrado '%s'",
                               t->lexema, lexema_atual());
                break;
            }
            membro = criar_no(tipo, atual()->lexema, t->linha);
            avancar();
            adicionar_filho(membro, no);
            no = membro;
        } else {
            break;
        }
    }

    t = atual();
    if (verificar(T_INCREMENTO) || verificar(T_DECREMENTO)) {
        No *inc = criar_no(NO_INCREMENTO, t->lexema, t->linha);
        avancar();
        adicionar_filho(inc, no);
        return inc;
    }
    return no;
}

/* unaria -> ( '-' | '!' | '*' | '&' ) unaria | posfixa */
static No *unaria(void)
{
    Token *t = atual();
    if (verificar(T_MENOS) || verificar(T_NAO) || verificar(T_VEZES) || verificar(T_ENDERECO)) {
        No *no = criar_no(NO_OP_UNARIA, t->lexema, t->linha);
        avancar();
        adicionar_filho(no, unaria());
        return no;
    }
    return posfixa();
}

/* termo -> unaria { ( '*' | '/' | '%' ) unaria } */
static No *termo(void)
{
    No *esq = unaria();
    while (verificar(T_VEZES) || verificar(T_DIVIDIDO) || verificar(T_RESTO)) {
        Token *op = atual();
        avancar();
        esq = operacao(op, esq, unaria());
    }
    return esq;
}

/* soma -> termo { ( '+' | '-' ) termo } */
static No *soma(void)
{
    No *esq = termo();
    while (verificar(T_MAIS) || verificar(T_MENOS)) {
        Token *op = atual();
        avancar();
        esq = operacao(op, esq, termo());
    }
    return esq;
}

/* relacional -> soma { ( '<' | '>' | '<=' | '>=' ) soma } */
static No *relacional(void)
{
    No *esq = soma();
    while (verificar(T_MENOR) || verificar(T_MAIOR) ||
           verificar(T_MENOR_IGUAL) || verificar(T_MAIOR_IGUAL)) {
        Token *op = atual();
        avancar();
        esq = operacao(op, esq, soma());
    }
    return esq;
}

/* igualdade -> relacional { ( '==' | '!=' ) relacional } */
static No *igualdade(void)
{
    No *esq = relacional();
    while (verificar(T_IGUAL) || verificar(T_DIFERENTE)) {
        Token *op = atual();
        avancar();
        esq = operacao(op, esq, relacional());
    }
    return esq;
}

/* e_logico -> igualdade { '&&' igualdade } */
static No *e_logico(void)
{
    No *esq = igualdade();
    while (verificar(T_E)) {
        Token *op = atual();
        avancar();
        esq = operacao(op, esq, igualdade());
    }
    return esq;
}

/* ou_logico -> e_logico { '||' e_logico } */
static No *ou_logico(void)
{
    No *esq = e_logico();
    while (verificar(T_OU)) {
        Token *op = atual();
        avancar();
        esq = operacao(op, esq, e_logico());
    }
    return esq;
}

/* expressao -> ou_logico [ '=' expressao ]
 * Se o lado esquerdo pode receber valor (x, v[i], *p, s.c) é o semântico
 * quem verifica. A atribuição é associativa à direita: a = b = 1. */
static No *expressao(void)
{
    No *esq = ou_logico();
    if (verificar(T_ATRIBUICAO)) {
        No *no = criar_no(NO_ATRIBUICAO, "=", esq->linha);
        avancar();
        adicionar_filho(no, esq);
        adicionar_filho(no, expressao());
        return no;
    }
    return esq;
}

/* lista_inicial -> '{' [ expressao { ',' expressao } ] '}' */
static No *lista_inicial(void)
{
    No *no = criar_no(NO_LISTA_INICIAL, "", atual()->linha);
    avancar();
    if (!verificar(T_FECHA_CHAVE)) {
        do {
            adicionar_filho(no, expressao());
        } while (aceitar(T_VIRGULA));
    }
    esperar(T_FECHA_CHAVE, "para fechar a lista de valores");
    return no;
}

/* COMANDOS */

/* declaracao -> tipo ID dimensoes [ '=' ( expressao | lista_inicial ) ] ';'
 * Recebe o tipo já lido (em programa() ele é lido antes de decidir
 * se é função ou variável). */
static No *declaracao_com_tipo(TipoDado tipo, int linha)
{
    No *no;

    if (!verificar(T_ID)) {
        erro_sintatico(atual()->linha, atual()->coluna,
                       "esperado o nome da variável, mas encontrado '%s'", lexema_atual());
        return NULL;
    }
    no = criar_no(NO_DECLARACAO, atual()->lexema, linha);
    avancar();
    ler_dimensoes(&tipo);
    no->tipo_declarado = tipo;

    if (aceitar(T_ATRIBUICAO))
        adicionar_filho(no, verificar(T_ABRE_CHAVE) ? lista_inicial() : expressao());
    esperar(T_PONTO_VIRGULA, "após a declaração");
    return no;
}

static No *declaracao(void)
{
    int linha = atual()->linha;
    TipoDado tipo = ler_tipo();
    return declaracao_com_tipo(tipo, linha);
}

/* def_struct -> 'struct' ID '{' { tipo ID dimensoes ';' } '}' ';' */
static No *def_struct(void)
{
    No *no;
    int linha = atual()->linha;

    avancar();                                   /* struct */
    no = criar_no(NO_STRUCT, atual()->lexema, linha);
    avancar();                                   /* nome   */
    avancar();                                   /* '{'    */

    while (!verificar(T_FECHA_CHAVE) && !verificar(T_FIM)) {
        int antes = pos;
        if (!eh_inicio_tipo()) {
            erro_sintatico(atual()->linha, atual()->coluna,
                           "esperado o tipo do campo, mas encontrado '%s'", lexema_atual());
        } else {
            int lin = atual()->linha;
            TipoDado tipo = ler_tipo();
            if (!verificar(T_ID)) {
                erro_sintatico(atual()->linha, atual()->coluna,
                               "esperado o nome do campo, mas encontrado '%s'", lexema_atual());
            } else {
                No *campo = criar_no(NO_CAMPO, atual()->lexema, lin);
                avancar();
                ler_dimensoes(&tipo);
                campo->tipo_declarado = tipo;
                adicionar_filho(no, campo);
                esperar(T_PONTO_VIRGULA, "após o campo");
            }
        }
        if (panico) sincronizar();
        if (pos == antes) avancar();
    }
    esperar(T_FECHA_CHAVE, "para fechar a struct");
    esperar(T_PONTO_VIRGULA, "após a definição da struct");
    return no;
}

/* comando_if -> 'if' '(' expressao ')' comando [ 'else' comando ] */
static No *comando_if(void)
{
    No *no = criar_no(NO_IF, "", atual()->linha);
    avancar();
    esperar(T_ABRE_PAR, "após 'if'");
    adicionar_filho(no, expressao());
    esperar(T_FECHA_PAR, "para fechar a condição do 'if'");
    adicionar_filho(no, comando());
    if (aceitar(T_ELSE))
        adicionar_filho(no, comando());
    return no;
}

/* comando_while -> 'while' '(' expressao ')' comando */
static No *comando_while(void)
{
    No *no = criar_no(NO_WHILE, "", atual()->linha);
    avancar();
    esperar(T_ABRE_PAR, "após 'while'");
    adicionar_filho(no, expressao());
    esperar(T_FECHA_PAR, "para fechar a condição do 'while'");
    adicionar_filho(no, comando());
    return no;
}

/* comando_do -> 'do' comando 'while' '(' expressao ')' ';' */
static No *comando_do(void)
{
    No *no = criar_no(NO_DO_WHILE, "", atual()->linha);
    avancar();
    adicionar_filho(no, comando());
    esperar(T_WHILE, "depois do corpo do 'do'");
    esperar(T_ABRE_PAR, "após 'while'");
    adicionar_filho(no, expressao());
    esperar(T_FECHA_PAR, "para fechar a condição do 'do-while'");
    esperar(T_PONTO_VIRGULA, "após o 'do-while'");
    return no;
}

/* comando_for -> 'for' '(' ( declaracao | expressao ';' ) expressao ';' expressao ')' comando */
static No *comando_for(void)
{
    No *no = criar_no(NO_FOR, "", atual()->linha);
    avancar();
    esperar(T_ABRE_PAR, "após 'for'");

    if (eh_inicio_tipo()) {
        adicionar_filho(no, declaracao());
    } else {
        adicionar_filho(no, expressao());
        esperar(T_PONTO_VIRGULA, "após o início do 'for'");
    }
    adicionar_filho(no, expressao());
    esperar(T_PONTO_VIRGULA, "após a condição do 'for'");
    adicionar_filho(no, expressao());
    esperar(T_FECHA_PAR, "para fechar o 'for'");
    adicionar_filho(no, comando());
    return no;
}

/* Lê os comandos de um 'case' ou 'default' até o próximo rótulo ou '}'. */
static void comandos_do_caso(No *caso)
{
    while (!verificar(T_CASE) && !verificar(T_DEFAULT) &&
           !verificar(T_FECHA_CHAVE) && !verificar(T_FIM)) {
        int antes = pos;
        No *cmd = comando();
        if (cmd) adicionar_filho(caso, cmd);
        if (panico) sincronizar();
        if (pos == antes) avancar();
    }
}

/* comando_switch -> 'switch' '(' expressao ')' '{' { caso } '}'
 * caso           -> ( 'case' [ '-' ] ( NUM_INT | CARACTERE ) | 'default' ) ':' { comando } */
static No *comando_switch(void)
{
    No *no = criar_no(NO_SWITCH, "", atual()->linha);
    avancar();
    esperar(T_ABRE_PAR, "após 'switch'");
    adicionar_filho(no, expressao());
    esperar(T_FECHA_PAR, "para fechar a expressão do 'switch'");
    esperar(T_ABRE_CHAVE, "para abrir o corpo do 'switch'");

    while (!verificar(T_FECHA_CHAVE) && !verificar(T_FIM)) {
        int antes = pos;
        No *caso = NULL;
        Token *t = atual();

        if (aceitar(T_CASE)) {
            int negativo = aceitar(T_MENOS);
            caso = criar_no(NO_CASO, "", t->linha);
            if (verificar(T_NUM_INT) || verificar(T_CARACTERE)) {
                snprintf(caso->texto, sizeof caso->texto, "%s%s", negativo ? "-" : "", atual()->lexema);
                avancar();
            } else {
                erro_sintatico(atual()->linha, atual()->coluna,
                               "esperado um número inteiro ou caractere após 'case', mas encontrado '%s'",
                               lexema_atual());
            }
            esperar(T_DOIS_PONTOS, "após o valor do 'case'");
        } else if (aceitar(T_DEFAULT)) {
            caso = criar_no(NO_DEFAULT, "", t->linha);
            esperar(T_DOIS_PONTOS, "após 'default'");
        } else {
            erro_sintatico(t->linha, t->coluna,
                           "esperado 'case' ou 'default' dentro do 'switch', mas encontrado '%s'",
                           lexema_atual());
        }

        if (caso) {
            adicionar_filho(no, caso);
            if (!panico) comandos_do_caso(caso);
        }
        if (panico) sincronizar();
        if (pos == antes) avancar();
    }
    esperar(T_FECHA_CHAVE, "para fechar o 'switch'");
    return no;
}

/* comando_return -> 'return' [ expressao ] ';' */
static No *comando_return(void)
{
    No *no = criar_no(NO_RETURN, "", atual()->linha);
    avancar();
    if (!verificar(T_PONTO_VIRGULA))
        adicionar_filho(no, expressao());
    esperar(T_PONTO_VIRGULA, "após o 'return'");
    return no;
}

/* 'break' ';'  e  'continue' ';' */
static No *comando_salto(TipoNo tipo)
{
    No *no = criar_no(tipo, "", atual()->linha);
    char contexto[32];
    snprintf(contexto, sizeof contexto, "após o '%.10s'", atual()->lexema);
    avancar();
    esperar(T_PONTO_VIRGULA, contexto);
    return no;
}

/* comando -> declaracao | bloco | comando_if | comando_while | comando_do
 *          | comando_for | comando_switch | comando_return
 *          | 'break' ';' | 'continue' ';' | expressao ';' */
static No *comando(void)
{
    No *no;
    Token *t = atual();

    if (verificar(T_STRUCT) && espiar(1)->tipo == T_ID && espiar(2)->tipo == T_ABRE_CHAVE) {
        /* analisa a definição para continuar do lugar certo, mas a descarta */
        erro_sintatico(t->linha, t->coluna, "uma struct só pode ser definida fora das funções");
        panico = 0;
        liberar_arvore(def_struct());
        return NULL;
    }
    if (eh_inicio_tipo()) return declaracao();

    switch (t->tipo) {
    case T_ABRE_CHAVE: return bloco();
    case T_IF:         return comando_if();
    case T_WHILE:      return comando_while();
    case T_DO:         return comando_do();
    case T_FOR:        return comando_for();
    case T_SWITCH:     return comando_switch();
    case T_RETURN:     return comando_return();
    case T_BREAK:      return comando_salto(NO_BREAK);
    case T_CONTINUE:   return comando_salto(NO_CONTINUE);
    case T_CASE:
    case T_DEFAULT:
        /* rótulo perdido: reporta e pula até o ':' para seguir com os comandos */
        erro_sintatico(t->linha, t->coluna, "'%s' só pode aparecer dentro de um 'switch'", t->lexema);
        while (!verificar(T_DOIS_PONTOS) && !verificar(T_FECHA_CHAVE) && !verificar(T_FIM))
            avancar();
        aceitar(T_DOIS_PONTOS);
        panico = 0;
        return NULL;
    default:
        no = criar_no(NO_COMANDO_EXPR, "", t->linha);
        adicionar_filho(no, expressao());
        esperar(T_PONTO_VIRGULA, "após o comando");
        return no;
    }
}

/* bloco -> '{' { comando } '}' */
static No *bloco(void)
{
    No *no = criar_no(NO_BLOCO, "", atual()->linha);
    esperar(T_ABRE_CHAVE, "para abrir o bloco");

    while (!verificar(T_FECHA_CHAVE) && !verificar(T_FIM)) {
        int antes = pos;
        No *cmd = comando();
        if (cmd) adicionar_filho(no, cmd);

        if (panico) sincronizar();
        if (pos == antes) avancar();   /* garante progresso: evita laço infinito */
    }
    esperar(T_FECHA_CHAVE, "para fechar o bloco");
    return no;
}

/* FUNÇÕES E PROGRAMA */

/* funcao     -> tipo ID '(' [ parametros ] ')' bloco
 * parametros -> 'void' | parametro { ',' parametro }
 * parametro  -> tipo ID [ '[' [ NUM_INT ] ']' ]
 * Um parâmetro vetor (int v[]) vira ponteiro (int *v), como em C. */
static No *funcao(TipoDado tipo, int linha)
{
    No *no = criar_no(NO_FUNCAO, atual()->lexema, linha);
    no->tipo_declarado = tipo;
    avancar();   /* nome e '(' já conferidos em programa() */
    avancar();

    if (verificar(T_VOID) && espiar(1)->tipo == T_FECHA_PAR) {
        avancar();
    } else if (!verificar(T_FECHA_PAR)) {
        do {
            No *param;
            TipoDado tipo_param;
            if (!eh_inicio_tipo()) {
                erro_sintatico(atual()->linha, atual()->coluna,
                               "esperado o tipo do parâmetro, mas encontrado '%s'", lexema_atual());
                break;
            }
            tipo_param = ler_tipo();
            param = criar_no(NO_PARAMETRO, atual()->lexema, atual()->linha);
            esperar(T_ID, "(nome do parâmetro)");
            if (aceitar(T_ABRE_COLCHETE)) {
                aceitar(T_NUM_INT);
                esperar(T_FECHA_COLCHETE, "no parâmetro vetor");
                tipo_param.ponteiros++;
            }
            param->tipo_declarado = tipo_param;
            adicionar_filho(no, param);
        } while (aceitar(T_VIRGULA));
    }
    esperar(T_FECHA_PAR, "para fechar a lista de parâmetros");

    /* cabeçalho com erro: pula até o '{' e analisa o corpo mesmo assim */
    if (panico) {
        while (!verificar(T_ABRE_CHAVE) && !verificar(T_FIM)) avancar();
        panico = 0;
    }
    adicionar_filho(no, bloco());   /* o corpo é sempre o ÚLTIMO filho */
    return no;
}

/* programa -> { def_struct | funcao | declaracao } FIM
 * "struct ID {" é definição de struct. Nos outros casos o tipo é lido
 * primeiro; depois dele, "ID (" indica função. */
static No *programa(void)
{
    No *raiz = criar_no(NO_PROGRAMA, "", 1);

    while (!verificar(T_FIM)) {
        int antes = pos;
        Token *t = atual();

        if (verificar(T_STRUCT) && espiar(1)->tipo == T_ID && espiar(2)->tipo == T_ABRE_CHAVE) {
            adicionar_filho(raiz, def_struct());
        } else if (eh_inicio_tipo()) {
            int linha = t->linha;
            TipoDado tipo = ler_tipo();
            if (verificar(T_ID) && espiar(1)->tipo == T_ABRE_PAR) {
                adicionar_filho(raiz, funcao(tipo, linha));
            } else {
                No *decl = declaracao_com_tipo(tipo, linha);
                if (decl) adicionar_filho(raiz, decl);
            }
        } else {
            erro_sintatico(t->linha, t->coluna,
                           "esperada uma declaração de variável, função ou struct, mas encontrado '%s'",
                           t->lexema);
        }

        if (panico) sincronizar();
        if (pos == antes) avancar();
    }
    return raiz;
}

No *analisar_sintatico(const ListaTokens *lista, int *qtd_erros)
{
    No *raiz;
    int i;

    tokens = malloc(lista->quantidade * sizeof(Token));
    qtd_tokens = 0;
    for (i = 0; i < lista->quantidade; i++) {
        TipoToken t = lista->itens[i].tipo;
        if (t != T_COMENTARIO && t != T_DIRETIVA)
            tokens[qtd_tokens++] = lista->itens[i];
    }
    pos = 0;
    panico = 0;
    erros = 0;

    raiz = programa();

    free(tokens);
    *qtd_erros = erros;
    return raiz;
}
