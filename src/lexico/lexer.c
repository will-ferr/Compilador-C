/*
 * lexer.c - Análise léxica: transforma o texto do arquivo em tokens.
 * O primeiro caractere decide o tipo de token; o que não se encaixa em
 * nenhum vira erro léxico.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "lexer.h"
#include "erros.h"

static const char *codigo;
static int pos;
static int linha, coluna;
static ListaTokens lista;

/* Tabela de símbolos inicial: cada identificador distinto (vetor dinâmico). */
typedef struct {
    char nome[64];
    int linha;           /* primeira ocorrência */
    int ocorrencias;
} EntradaInicial;
static EntradaInicial *tabela_inicial = NULL;
static int qtd_identificadores = 0;
static int cap_identificadores = 0;

static const struct {
    const char *palavra;
    TipoToken tipo;
} palavras_chave[] = {
    { "int", T_INT },         { "float", T_FLOAT },       { "char", T_CHAR },
    { "void", T_VOID },       { "struct", T_STRUCT },     { "if", T_IF },
    { "else", T_ELSE },       { "while", T_WHILE },       { "do", T_DO },
    { "for", T_FOR },         { "switch", T_SWITCH },     { "case", T_CASE },
    { "default", T_DEFAULT }, { "break", T_BREAK },       { "continue", T_CONTINUE },
    { "return", T_RETURN },
};
#define QTD_PALAVRAS_CHAVE (int)(sizeof palavras_chave / sizeof palavras_chave[0])

static char atual(void)  { return codigo[pos]; }
static char proximo(void) { return codigo[pos] ? codigo[pos + 1] : '\0'; }

static void avancar(void)
{
    if (codigo[pos] == '\0') return;
    if (codigo[pos] == '\n') {
        linha++;
        coluna = 1;
    } else if ((codigo[pos] & 0xC0) != 0x80) {
        /* em UTF-8 uma letra acentuada tem 2 bytes; só o 1º conta como coluna */
        coluna++;
    }
    pos++;
}

/* Cria um token com o texto de 'inicio' até a posição atual. */
static void adicionar_token(TipoToken tipo, int inicio, int lin, int col)
{
    Token *t;
    int tamanho = pos - inicio;

    if (lista.quantidade == lista.capacidade) {
        lista.capacidade = lista.capacidade ? lista.capacidade * 2 : 64;
        lista.itens = realloc(lista.itens, lista.capacidade * sizeof(Token));
    }
    t = &lista.itens[lista.quantidade++];
    t->tipo = tipo;
    t->linha = lin;
    t->coluna = col;
    if (tamanho > 255) {
        tamanho = 255;
        /* não parte uma letra acentuada (bytes de continuação UTF-8) */
        while (tamanho > 0 && ((unsigned char)codigo[inicio + tamanho] & 0xC0) == 0x80)
            tamanho--;
    }
    memcpy(t->lexema, codigo + inicio, tamanho);
    t->lexema[tamanho] = '\0';
}

static void registrar_identificador(const char *nome, int lin)
{
    int i;
    EntradaInicial *e;

    for (i = 0; i < qtd_identificadores; i++) {
        if (strcmp(tabela_inicial[i].nome, nome) == 0) {
            tabela_inicial[i].ocorrencias++;
            return;
        }
    }
    if (qtd_identificadores == cap_identificadores) {
        EntradaInicial *novo;
        int nova_cap = cap_identificadores ? cap_identificadores * 2 : 64;
        novo = realloc(tabela_inicial, nova_cap * sizeof(EntradaInicial));
        if (!novo) return;
        tabela_inicial = novo;
        cap_identificadores = nova_cap;
    }
    e = &tabela_inicial[qtd_identificadores++];
    snprintf(e->nome, sizeof e->nome, "%s", nome);
    e->linha = lin;
    e->ocorrencias = 1;
}

/* identificador: (letra | _) { letra | dígito | _ } */
static void ler_identificador(int inicio, int lin, int col)
{
    int i;
    Token *t;

    while (isalnum((unsigned char)atual()) || atual() == '_')
        avancar();
    adicionar_token(T_ID, inicio, lin, col);

    t = &lista.itens[lista.quantidade - 1];
    for (i = 0; i < QTD_PALAVRAS_CHAVE; i++) {
        if (strcmp(t->lexema, palavras_chave[i].palavra) == 0) {
            t->tipo = palavras_chave[i].tipo;
            return;
        }
    }
    registrar_identificador(t->lexema, lin);
}

/* inteiro: dígito { dígito }
 * real:    dígito { dígito } '.' dígito { dígito } [ 'f' ] */
static void ler_numero(int inicio, int lin, int col)
{
    TipoToken tipo = T_NUM_INT;

    while (isdigit((unsigned char)atual())) avancar();

    if (atual() == '.' && isdigit((unsigned char)proximo())) {
        tipo = T_NUM_REAL;
        avancar();
        while (isdigit((unsigned char)atual())) avancar();
    }
    if (tipo == T_NUM_REAL && (atual() == 'f' || atual() == 'F'))
        avancar();

    /* letra ou ponto grudado no número ("12abc", "1.2.3") é erro */
    if (isalpha((unsigned char)atual()) || atual() == '_' || atual() == '.') {
        while (isalnum((unsigned char)atual()) || atual() == '_' || atual() == '.')
            avancar();
        adicionar_token(T_ERRO, inicio, lin, col);
        registrar_erro("Léxico", lin, col, "número malformado '%s'",
                       lista.itens[lista.quantidade - 1].lexema);
        return;
    }
    adicionar_token(tipo, inicio, lin, col);
}

/* texto: '"' { caractere exceto '"' ou quebra de linha } '"' */
static void ler_texto(int inicio, int lin, int col)
{
    avancar();
    while (atual() != '"') {
        if (atual() == '\0' || atual() == '\n') {
            adicionar_token(T_ERRO, inicio, lin, col);
            registrar_erro("Léxico", lin, col, "texto (string) não foi fechado com aspas");
            return;
        }
        if (atual() == '\\') avancar();   /* escape: pula a barra e o próximo */
        avancar();
    }
    avancar();
    adicionar_token(T_TEXTO, inicio, lin, col);
}

/* caractere: '\'' ( caractere | '\\' caractere ) '\'' */
static void ler_caractere(int inicio, int lin, int col)
{
    avancar();

    if (atual() == '\'') {
        avancar();
        adicionar_token(T_ERRO, inicio, lin, col);
        registrar_erro("Léxico", lin, col, "caractere vazio ''");
        return;
    }
    if (atual() == '\\') avancar();
    if (atual() != '\0' && atual() != '\n') avancar();

    if (atual() != '\'') {
        /* 'abc' ou sem fechamento: consome até o ' ou o fim da linha */
        while (atual() != '\'' && atual() != '\n' && atual() != '\0') avancar();
        if (atual() == '\'') avancar();
        adicionar_token(T_ERRO, inicio, lin, col);
        registrar_erro("Léxico", lin, col, "caractere malformado %s (use apenas um caractere entre apóstrofos)",
                       lista.itens[lista.quantidade - 1].lexema);
        return;
    }
    avancar();
    adicionar_token(T_CARACTERE, inicio, lin, col);
}

/* Operador de 1 ou 2 caracteres: '=' é atribuição, "==" é comparação. */
static TipoToken operador_duplo(char segundo, TipoToken se_duplo, TipoToken se_simples)
{
    avancar();
    if (atual() == segundo) {
        avancar();
        return se_duplo;
    }
    return se_simples;
}

static void ler_operador(int inicio, int lin, int col)
{
    TipoToken tipo;

    switch (atual()) {
    case '+': tipo = operador_duplo('+', T_INCREMENTO, T_MAIS); break;
    case '-':   /* - -- -> */
        avancar();
        if (atual() == '-')      { avancar(); tipo = T_DECREMENTO; }
        else if (atual() == '>') { avancar(); tipo = T_SETA; }
        else                     tipo = T_MENOS;
        break;
    case '=': tipo = operador_duplo('=', T_IGUAL, T_ATRIBUICAO); break;
    case '!': tipo = operador_duplo('=', T_DIFERENTE, T_NAO); break;
    case '<': tipo = operador_duplo('=', T_MENOR_IGUAL, T_MENOR); break;
    case '>': tipo = operador_duplo('=', T_MAIOR_IGUAL, T_MAIOR); break;
    case '&': tipo = operador_duplo('&', T_E, T_ENDERECO); break;
    case '|': tipo = operador_duplo('|', T_OU, T_ERRO); break;  /* só || existe */
    case '*': avancar(); tipo = T_VEZES; break;
    case '/': avancar(); tipo = T_DIVIDIDO; break;
    case '%': avancar(); tipo = T_RESTO; break;
    case '.': avancar(); tipo = T_PONTO; break;
    case ':': avancar(); tipo = T_DOIS_PONTOS; break;
    case '(': avancar(); tipo = T_ABRE_PAR; break;
    case ')': avancar(); tipo = T_FECHA_PAR; break;
    case '[': avancar(); tipo = T_ABRE_COLCHETE; break;
    case ']': avancar(); tipo = T_FECHA_COLCHETE; break;
    case '{': avancar(); tipo = T_ABRE_CHAVE; break;
    case '}': avancar(); tipo = T_FECHA_CHAVE; break;
    case ';': avancar(); tipo = T_PONTO_VIRGULA; break;
    case ',': avancar(); tipo = T_VIRGULA; break;
    default:
        /* caractere fora da linguagem (@, $, ç...): consome a letra UTF-8 inteira */
        avancar();
        while ((atual() & 0xC0) == 0x80) avancar();
        tipo = T_ERRO;
        break;
    }

    adicionar_token(tipo, inicio, lin, col);
    if (tipo == T_ERRO) {
        const char *lex = lista.itens[lista.quantidade - 1].lexema;
        unsigned char c = (unsigned char)lex[0];
        /* byte solto acima de 127 não é UTF-8 válido (ex.: arquivo em Latin-1):
         * mostrar o código evita imprimir lixo no terminal */
        size_t esperado = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        if (c >= 0x80 && (c < 0xC2 || c > 0xF4 || strlen(lex) != esperado))
            registrar_erro("Léxico", lin, col,
                           "caractere inválido (byte 0x%02X; salve o arquivo em UTF-8)", c);
        else
            registrar_erro("Léxico", lin, col, "caractere inválido '%s'", lex);
    }
}

ListaTokens analisar_lexico(const char *texto)
{
    codigo = texto;
    pos = 0;
    linha = 1;
    coluna = 1;
    lista.itens = NULL;
    lista.quantidade = 0;
    lista.capacidade = 0;

    for (;;) {
        int inicio, lin, col;
        char c;

        while (isspace((unsigned char)atual())) avancar();

        inicio = pos;
        lin = linha;
        col = coluna;
        c = atual();

        if (c == '\0') {
            adicionar_token(T_FIM, inicio, lin, col);
            break;
        } else if (c == '#') {
            while (atual() != '\n' && atual() != '\0') avancar();
            adicionar_token(T_DIRETIVA, inicio, lin, col);
        } else if (c == '/' && proximo() == '/') {
            while (atual() != '\n' && atual() != '\0') avancar();
            adicionar_token(T_COMENTARIO, inicio, lin, col);
        } else if (c == '/' && proximo() == '*') {
            avancar();
            avancar();
            while (atual() != '\0' && !(atual() == '*' && proximo() == '/')) avancar();
            if (atual() == '\0') {
                registrar_erro("Léxico", lin, col, "comentário de bloco não foi fechado com */");
                adicionar_token(T_ERRO, inicio, lin, col);
            } else {
                avancar();
                avancar();
                adicionar_token(T_COMENTARIO, inicio, lin, col);
            }
        } else if (isalpha((unsigned char)c) || c == '_') {
            ler_identificador(inicio, lin, col);
        } else if (isdigit((unsigned char)c)) {
            ler_numero(inicio, lin, col);
        } else if (c == '"') {
            ler_texto(inicio, lin, col);
        } else if (c == '\'') {
            ler_caractere(inicio, lin, col);
        } else {
            ler_operador(inicio, lin, col);
        }
    }
    return lista;
}

const char *texto_do_token(TipoToken tipo)
{
    switch (tipo) {
    case T_FIM:            return "fim do arquivo";
    case T_ERRO:           return "erro";
    case T_ID:             return "identificador";
    case T_NUM_INT:        return "número inteiro";
    case T_NUM_REAL:       return "número real";
    case T_CARACTERE:      return "caractere";
    case T_TEXTO:          return "texto";
    case T_INT:            return "int";
    case T_FLOAT:          return "float";
    case T_CHAR:           return "char";
    case T_VOID:           return "void";
    case T_STRUCT:         return "struct";
    case T_IF:             return "if";
    case T_ELSE:           return "else";
    case T_WHILE:          return "while";
    case T_DO:             return "do";
    case T_FOR:            return "for";
    case T_SWITCH:         return "switch";
    case T_CASE:           return "case";
    case T_DEFAULT:        return "default";
    case T_BREAK:          return "break";
    case T_CONTINUE:       return "continue";
    case T_RETURN:         return "return";
    case T_MAIS:           return "+";
    case T_MENOS:          return "-";
    case T_VEZES:          return "*";
    case T_DIVIDIDO:       return "/";
    case T_RESTO:          return "%";
    case T_INCREMENTO:     return "++";
    case T_DECREMENTO:     return "--";
    case T_ATRIBUICAO:     return "=";
    case T_IGUAL:          return "==";
    case T_DIFERENTE:      return "!=";
    case T_MENOR:          return "<";
    case T_MAIOR:          return ">";
    case T_MENOR_IGUAL:    return "<=";
    case T_MAIOR_IGUAL:    return ">=";
    case T_E:              return "&&";
    case T_OU:             return "||";
    case T_NAO:            return "!";
    case T_ENDERECO:       return "&";
    case T_PONTO:          return ".";
    case T_SETA:           return "->";
    case T_ABRE_PAR:       return "(";
    case T_FECHA_PAR:      return ")";
    case T_ABRE_COLCHETE:  return "[";
    case T_FECHA_COLCHETE: return "]";
    case T_ABRE_CHAVE:     return "{";
    case T_FECHA_CHAVE:    return "}";
    case T_PONTO_VIRGULA:  return ";";
    case T_VIRGULA:        return ",";
    case T_DOIS_PONTOS:    return ":";
    case T_COMENTARIO:     return "comentário";
    case T_DIRETIVA:       return "diretiva";
    }
    return "?";
}

/* Usa a ordem do enum TipoToken: os intervalos dependem dela. */
static const char *categoria(TipoToken tipo)
{
    if (tipo == T_ID) return "IDENTIFICADOR";
    if (tipo == T_NUM_INT || tipo == T_NUM_REAL) return "NUMERO";
    if (tipo == T_CARACTERE) return "CARACTERE";
    if (tipo == T_TEXTO) return "TEXTO";
    if (tipo >= T_INT && tipo <= T_RETURN) return "PALAVRA_CHAVE";
    if (tipo >= T_MAIS && tipo <= T_SETA) return "OPERADOR";
    if (tipo >= T_ABRE_PAR && tipo <= T_DOIS_PONTOS) return "DELIMITADOR";
    if (tipo == T_COMENTARIO) return "COMENTARIO";
    if (tipo == T_DIRETIVA) return "DIRETIVA";
    if (tipo == T_FIM) return "FIM";
    return "ERRO";
}

void imprimir_tokens(const ListaTokens *l)
{
    int i;
    printf("  %-8s %-15s %s\n", "Lin:Col", "Categoria", "Lexema");
    printf("  -------- --------------- ------------------------------\n");
    for (i = 0; i < l->quantidade; i++) {
        const Token *t = &l->itens[i];
        char posicao[32];
        char lexema[48];
        int j;

        snprintf(posicao, sizeof posicao, "%d:%d", t->linha, t->coluna);
        /* lexemas longos (comentários) aparecem cortados e numa linha só */
        snprintf(lexema, sizeof lexema, "%.47s", t->lexema);
        for (j = 0; lexema[j]; j++)
            if (lexema[j] == '\n' || lexema[j] == '\r') lexema[j] = ' ';
        printf("  %-8s %-15s %s%s\n", posicao, categoria(t->tipo),
               t->tipo == T_FIM ? "<EOF>" : lexema,
               strlen(t->lexema) >= sizeof lexema ? "..." : "");
    }
}

void imprimir_tabela_inicial(void)
{
    int i;
    if (qtd_identificadores == 0) {
        printf("  (nenhum identificador)\n");
        return;
    }
    printf("  %-20s %-15s %s\n", "Identificador", "Primeira linha", "Ocorrências");
    printf("  -------------------- --------------- -----------\n");
    for (i = 0; i < qtd_identificadores; i++)
        printf("  %-20s %-15d %d\n", tabela_inicial[i].nome,
               tabela_inicial[i].linha, tabela_inicial[i].ocorrencias);
}

void liberar_tokens(ListaTokens *l)
{
    free(l->itens);
    l->itens = NULL;
    l->quantidade = l->capacidade = 0;

    free(tabela_inicial);
    tabela_inicial = NULL;
    qtd_identificadores = cap_identificadores = 0;
}
