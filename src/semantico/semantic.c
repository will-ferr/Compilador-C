/*
 * semantic.c - Análise semântica: percorre a AST com a tabela de símbolos.
 *
 * Regras de tipo (simplificadas):
 *   - int, float e char são numéricos e se misturam em contas; com algum
 *     float o resultado é float, senão int.
 *   - float guardado em int é permitido, mas gera aviso.
 *   - em expressões, um vetor de uma dimensão vira ponteiro para o 1º
 *     elemento (por isso "int *p = v;" e "f(v)" funcionam).
 *   - ponteiro + inteiro é ponteiro; ponteiro - ponteiro é int.
 *   - void* combina com qualquer ponteiro; o literal 0 serve como ponteiro nulo.
 *   - texto ("...") pode ir para char* e para o printf.
 *   - função void não produz valor.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "semantic.h"
#include "tabela_simbolos.h"
#include "erros.h"

static int erros;
static TipoDado retorno_esperado;
static char funcao_atual[64];
static int achou_return;
static int profundidade_laco;     /* > 0: dentro de while/do/for   */
static int profundidade_switch;   /* > 0: dentro de switch         */

static void erro_semantico(int linha, const char *formato, ...)
{
    va_list args;
    va_start(args, formato);
    registrar_erro_va("Semântico", linha, 0, formato, args);
    va_end(args);
    erros++;
}

/* Texto de um tipo para as mensagens. Os buffers se revezam para que a
 * mesma mensagem possa mostrar mais de um tipo. */
static const char *nome(TipoDado t)
{
    static char buffers[4][96];
    static int proximo = 0;
    char *b = buffers[proximo];
    proximo = (proximo + 1) % 4;
    descrever_tipo(&t, b, sizeof buffers[0]);
    return b;
}

static TipoDado tipo_erro(void) { return tipo_simples(TIPO_ERRO); }

static int eh_erro(TipoDado t)     { return t.base == TIPO_ERRO; }
static int eh_vetor(TipoDado t)    { return t.qtd_dims > 0; }
static int eh_ponteiro(TipoDado t) { return t.ponteiros > 0 && t.qtd_dims == 0; }
static int eh_struct(TipoDado t)   { return t.base == TIPO_STRUCT && t.ponteiros == 0 && t.qtd_dims == 0; }

static int eh_numerico(TipoDado t)
{
    return t.ponteiros == 0 && t.qtd_dims == 0 &&
           (t.base == TIPO_INT || t.base == TIPO_FLOAT || t.base == TIPO_CHAR);
}

static int eh_inteiro(TipoDado t)       { return eh_numerico(t) && t.base != TIPO_FLOAT; }
static int eh_escalar(TipoDado t)       { return eh_numerico(t) || eh_ponteiro(t); }
static int eh_void_valor(TipoDado t)    { return t.base == TIPO_VOID && t.ponteiros == 0 && t.qtd_dims == 0; }
static int eh_ponteiro_void(TipoDado t) { return t.base == TIPO_VOID && t.ponteiros == 1 && t.qtd_dims == 0; }
static int eh_ponteiro_struct(TipoDado t)
{
    return t.base == TIPO_STRUCT && t.ponteiros == 1 && t.qtd_dims == 0;
}

static int mesmo_tipo(TipoDado a, TipoDado b)
{
    int i;
    if (a.base != b.base || a.ponteiros != b.ponteiros || a.qtd_dims != b.qtd_dims)
        return 0;
    for (i = 0; i < a.qtd_dims; i++)
        if (a.dims[i] != b.dims[i]) return 0;
    return a.base != TIPO_STRUCT || strcmp(a.estrutura, b.estrutura) == 0;
}

/* Em expressões, um vetor de uma dimensão vira ponteiro para o 1º elemento. */
static TipoDado decair(TipoDado t)
{
    if (t.qtd_dims == 1) {
        t.qtd_dims = 0;
        t.dims[0] = 0;
        t.ponteiros++;
    }
    return t;
}

/* O literal 0 pode ser usado como ponteiro nulo. */
static int eh_zero(const No *no)
{
    return no && no->tipo == NO_INTEIRO && atoi(no->texto) == 0;
}

/* Valor de um rótulo 'case': "-3", "10", "'a'" ou "'\n'". */
static long valor_constante(const char *texto)
{
    int negativo = texto[0] == '-';
    const char *p = texto + negativo;
    long v;

    if (*p == '\'') {
        if (p[1] != '\\') {
            v = (unsigned char)p[1];
        } else {
            switch (p[2]) {
            case 'n': v = '\n'; break;
            case 't': v = '\t'; break;
            case 'r': v = '\r'; break;
            case '0': v = 0;    break;
            default:  v = (unsigned char)p[2]; break;
            }
        }
    } else {
        v = strtol(p, NULL, 10);
    }
    return negativo ? -v : v;
}

/* Quantos caracteres o literal "..." tem (uma sequência como \n conta 1). */
static int tamanho_texto(const char *lexema)
{
    int n = 0;
    const char *c = lexema + 1;
    while (*c && *c != '"') {
        if (*c == '\\' && c[1]) c++;
        c++;
        n++;
    }
    return n;
}

/* STRUCTS */

static const No *buscar_struct(const char *nome_struct)
{
    char chave[80];
    Simbolo *s;
    snprintf(chave, sizeof chave, "struct %.63s", nome_struct);
    s = buscar_simbolo(chave);
    return s ? s->definicao : NULL;
}

static const No *buscar_campo(const No *def, const char *campo)
{
    int i;
    for (i = 0; i < def->qtd_filhos; i++)
        if (strcmp(def->filhos[i]->texto, campo) == 0) return def->filhos[i];
    return NULL;
}

/* Confere um tipo declarado: a struct precisa existir e cada dimensão do
 * vetor precisa ser maior que zero. 'descricao' entra na mensagem. */
static int validar_tipo(TipoDado t, int linha, const char *descricao)
{
    int i;
    if (t.base == TIPO_STRUCT && !buscar_struct(t.estrutura)) {
        erro_semantico(linha, "struct '%s' não foi declarada (%s)", t.estrutura, descricao);
        return 0;
    }
    for (i = 0; i < t.qtd_dims; i++) {
        if (t.dims[i] <= 0) {
            erro_semantico(linha, "%s: o tamanho do vetor deve ser maior que zero", descricao);
            return 0;
        }
    }
    return 1;
}

/* Verifica se um valor 'origem' pode ser guardado em 'destino'. 'valor' é a
 * expressão de origem (para reconhecer o 0 como ponteiro nulo) e 'contexto'
 * entra na mensagem: "atribuição a 'x'", "argumento 2 de 'f'"... */
static void verificar_atribuicao(TipoDado destino, TipoDado origem, const No *valor,
                                 int linha, const char *contexto)
{
    if (eh_erro(destino) || eh_erro(origem)) return;   /* já reportado */

    if (eh_vetor(destino)) {
        erro_semantico(linha, "%s: não é possível atribuir a um vetor inteiro", contexto);
        return;
    }
    origem = decair(origem);

    if (eh_void_valor(origem)) {
        erro_semantico(linha, "%s: a função chamada é void e não devolve valor", contexto);
    } else if (eh_vetor(origem)) {
        erro_semantico(linha, "%s: um vetor de várias dimensões não pode ser usado como valor", contexto);
    } else if (mesmo_tipo(destino, origem)) {
        return;
    } else if (eh_numerico(destino) && eh_numerico(origem)) {
        if (origem.base == TIPO_FLOAT)
            registrar_aviso("Semântico", linha, 0,
                            "%s: valor float guardado em %s perde a parte decimal",
                            contexto, nome(destino));
    } else if (origem.base == TIPO_TEXTO &&
               (destino.base == TIPO_TEXTO || (destino.base == TIPO_CHAR && eh_ponteiro(destino) &&
                                               destino.ponteiros == 1))) {
        return;
    } else if (destino.base == TIPO_TEXTO && origem.base == TIPO_CHAR && origem.ponteiros == 1) {
        return;
    } else if (eh_ponteiro(destino) && eh_ponteiro(origem) &&
               (eh_ponteiro_void(destino) || eh_ponteiro_void(origem))) {
        return;
    } else if (eh_ponteiro(destino) && eh_zero(valor)) {
        return;
    } else {
        erro_semantico(linha, "%s: tipo incompatível (esperado %s, recebido %s)",
                       contexto, nome(destino), nome(origem));
    }
}

/* EXPRESSÕES: cada função devolve o tipo da expressão */

static TipoDado analisar_expressao(No *no);

/* Pode receber valor: x, v[i], s.c, p->c ou *p. */
static int eh_lvalue(const No *no)
{
    switch (no->tipo) {
    case NO_VARIAVEL:
    case NO_INDICE:
    case NO_MEMBRO:
    case NO_MEMBRO_PONTEIRO:
        return 1;
    case NO_OP_UNARIA:
        return strcmp(no->texto, "*") == 0;
    default:
        return 0;
    }
}

/* Texto curto do alvo de uma atribuição, para as mensagens: x, v[], p->c */
static void descrever_alvo(const No *no, char *destino, size_t tamanho)
{
    char dentro[64];
    switch (no->tipo) {
    case NO_VARIAVEL:
        snprintf(destino, tamanho, "%s", no->texto);
        break;
    case NO_INDICE:
        descrever_alvo(no->filhos[0], dentro, sizeof dentro);
        snprintf(destino, tamanho, "%s[]", dentro);
        break;
    case NO_MEMBRO:
    case NO_MEMBRO_PONTEIRO:
        descrever_alvo(no->filhos[0], dentro, sizeof dentro);
        snprintf(destino, tamanho, "%s%s%s", dentro,
                 no->tipo == NO_MEMBRO ? "." : "->", no->texto);
        break;
    case NO_OP_UNARIA:
        descrever_alvo(no->filhos[0], dentro, sizeof dentro);
        snprintf(destino, tamanho, "%s%s", no->texto, dentro);
        break;
    default:
        snprintf(destino, tamanho, "expressão");
        break;
    }
}

static TipoDado analisar_chamada(No *no)
{
    Simbolo *f = buscar_simbolo(no->texto);
    TipoDado tipos_args[64];
    int i, qtd_args = no->qtd_filhos;
    char contexto[128];

    for (i = 0; i < qtd_args; i++) {
        TipoDado t = analisar_expressao(no->filhos[i]);
        if (i < 64) tipos_args[i] = t;
    }

    if (!f) {
        erro_semantico(no->linha, "função '%s' não foi declarada", no->texto);
        return tipo_erro();
    }
    if (f->categoria != FUNCAO) {
        erro_semantico(no->linha, "'%s' é uma %s, não uma função", no->texto,
                       f->categoria == VARIAVEL ? "variável" : "parâmetro");
        return tipo_erro();
    }

    if (qtd_args < f->qtd_parametros ||
        (qtd_args > f->qtd_parametros && !f->aceita_mais_argumentos)) {
        erro_semantico(no->linha, "função '%s' espera %d argumento(s), mas recebeu %d",
                       no->texto, f->qtd_parametros, qtd_args);
    }

    for (i = 0; i < qtd_args && i < f->qtd_parametros && i < 64; i++) {
        snprintf(contexto, sizeof contexto, "argumento %d de '%.60s'", i + 1, no->texto);
        verificar_atribuicao(f->parametros[i], tipos_args[i], no->filhos[i], no->linha, contexto);
    }
    return f->tipo;
}

static int eh_aritmetico(const char *op)
{
    return strcmp(op, "+") == 0 || strcmp(op, "-") == 0 || strcmp(op, "*") == 0 ||
           strcmp(op, "/") == 0 || strcmp(op, "%") == 0;
}

static int eh_comparacao(const char *op)
{
    return strcmp(op, "<") == 0 || strcmp(op, ">") == 0 || strcmp(op, "<=") == 0 ||
           strcmp(op, ">=") == 0 || strcmp(op, "==") == 0 || strcmp(op, "!=") == 0;
}

static TipoDado analisar_operacao(No *no)
{
    TipoDado esq = decair(analisar_expressao(no->filhos[0]));
    TipoDado dir = decair(analisar_expressao(no->filhos[1]));
    const char *op = no->texto;

    if (eh_erro(esq) || eh_erro(dir)) return tipo_erro();

    if (eh_numerico(esq) && eh_numerico(dir)) {
        if (strcmp(op, "%") == 0 && (esq.base == TIPO_FLOAT || dir.base == TIPO_FLOAT)) {
            erro_semantico(no->linha, "operador '%%' só aceita inteiros (recebeu %s e %s)",
                           nome(esq), nome(dir));
            return tipo_erro();
        }
        if (!eh_aritmetico(op)) return tipo_simples(TIPO_INT);   /* comparações e lógicos */
        if (esq.base == TIPO_FLOAT || dir.base == TIPO_FLOAT) return tipo_simples(TIPO_FLOAT);
        return tipo_simples(TIPO_INT);
    }

    /* pelo menos um dos lados não é número */
    if (strcmp(op, "+") == 0) {
        if (eh_ponteiro(esq) && eh_inteiro(dir)) return esq;
        if (eh_inteiro(esq) && eh_ponteiro(dir)) return dir;
    } else if (strcmp(op, "-") == 0) {
        if (eh_ponteiro(esq) && eh_inteiro(dir)) return esq;
        if (eh_ponteiro(esq) && eh_ponteiro(dir) && mesmo_tipo(esq, dir)) return tipo_simples(TIPO_INT);
    } else if (eh_comparacao(op)) {
        if (eh_ponteiro(esq) && eh_ponteiro(dir) &&
            (mesmo_tipo(esq, dir) || eh_ponteiro_void(esq) || eh_ponteiro_void(dir)))
            return tipo_simples(TIPO_INT);
        if ((strcmp(op, "==") == 0 || strcmp(op, "!=") == 0) &&
            ((eh_ponteiro(esq) && eh_zero(no->filhos[1])) || (eh_ponteiro(dir) && eh_zero(no->filhos[0]))))
            return tipo_simples(TIPO_INT);
    } else if (strcmp(op, "&&") == 0 || strcmp(op, "||") == 0) {
        if (eh_escalar(esq) && eh_escalar(dir)) return tipo_simples(TIPO_INT);
    }

    erro_semantico(no->linha, "operador '%s' não pode ser usado com %s e %s", op, nome(esq), nome(dir));
    return tipo_erro();
}

/* -x  !x  *p  &x */
static TipoDado analisar_unaria(No *no)
{
    const char *op = no->texto;
    No *operando = no->filhos[0];
    TipoDado t = analisar_expressao(operando);

    if (eh_erro(t)) return t;

    if (strcmp(op, "&") == 0) {
        if (!eh_lvalue(operando)) {
            erro_semantico(no->linha, "o operador '&' precisa de uma variável");
            return tipo_erro();
        }
        if (eh_vetor(t)) {
            erro_semantico(no->linha, "não é possível obter o endereço de um vetor inteiro; use o próprio nome do vetor");
            return tipo_erro();
        }
        t.ponteiros++;
        return t;
    }

    t = decair(t);
    if (strcmp(op, "*") == 0) {
        if (!eh_ponteiro(t)) {
            erro_semantico(no->linha, "o operador '*' precisa de um ponteiro, mas recebeu %s", nome(t));
            return tipo_erro();
        }
        t.ponteiros--;
        if (eh_void_valor(t)) {
            erro_semantico(no->linha, "não é possível acessar o valor de um ponteiro void");
            return tipo_erro();
        }
        return t;
    }
    if (strcmp(op, "!") == 0) {
        if (!eh_escalar(t)) {
            erro_semantico(no->linha, "operador '!' não pode ser usado com %s", nome(t));
            return tipo_erro();
        }
        return tipo_simples(TIPO_INT);
    }
    if (!eh_numerico(t)) {   /* '-' */
        erro_semantico(no->linha, "operador '%s' não pode ser usado com %s", op, nome(t));
        return tipo_erro();
    }
    return t.base == TIPO_CHAR ? tipo_simples(TIPO_INT) : t;
}

/* v[i]: remove uma dimensão do vetor, ou um nível do ponteiro. */
static TipoDado analisar_indice(No *no)
{
    TipoDado base = analisar_expressao(no->filhos[0]);
    TipoDado indice = analisar_expressao(no->filhos[1]);
    const No *literal = no->filhos[1];

    if (eh_erro(base) || eh_erro(indice)) return tipo_erro();

    if (!eh_inteiro(indice)) {
        erro_semantico(no->linha, "o índice deve ser um número inteiro, mas é %s", nome(indice));
        return tipo_erro();
    }
    if (eh_vetor(base)) {
        if (literal->tipo == NO_INTEIRO && atoi(literal->texto) >= base.dims[0])
            erro_semantico(no->linha, "índice %s fora dos limites (o vetor tem %d posições)",
                           literal->texto, base.dims[0]);
        memmove(base.dims, base.dims + 1, (MAX_DIMENSOES - 1) * sizeof base.dims[0]);
        base.dims[MAX_DIMENSOES - 1] = 0;
        base.qtd_dims--;
        return base;
    }
    if (eh_ponteiro(base)) {
        base.ponteiros--;
        if (eh_void_valor(base)) {
            erro_semantico(no->linha, "não é possível acessar o valor de um ponteiro void");
            return tipo_erro();
        }
        return base;
    }
    erro_semantico(no->linha, "não é possível usar '[ ]' em um valor do tipo %s", nome(base));
    return tipo_erro();
}

/* s.campo  e  p->campo */
static TipoDado analisar_membro(No *no)
{
    int seta = no->tipo == NO_MEMBRO_PONTEIRO;
    TipoDado t = analisar_expressao(no->filhos[0]);
    const No *def, *campo;
    char quem[64];

    if (eh_erro(t)) return t;
    descrever_alvo(no->filhos[0], quem, sizeof quem);

    if (seta) {
        t = decair(t);
        if (!eh_ponteiro_struct(t)) {
            if (eh_struct(t))
                erro_semantico(no->linha, "'%s' é uma struct, não um ponteiro; use '%s.%s'",
                               quem, quem, no->texto);
            else
                erro_semantico(no->linha, "o operador '->' precisa de um ponteiro para struct, mas recebeu %s",
                               nome(t));
            return tipo_erro();
        }
    } else if (!eh_struct(t)) {
        if (eh_ponteiro_struct(t))
            erro_semantico(no->linha, "'%s' é um ponteiro para struct; use '%s->%s'",
                           quem, quem, no->texto);
        else
            erro_semantico(no->linha, "o operador '.' precisa de uma struct, mas recebeu %s", nome(t));
        return tipo_erro();
    }

    def = buscar_struct(t.estrutura);
    if (!def) return tipo_erro();   /* já reportado na declaração */
    campo = buscar_campo(def, no->texto);
    if (!campo) {
        erro_semantico(no->linha, "a struct '%s' não tem o campo '%s'", t.estrutura, no->texto);
        return tipo_erro();
    }
    return campo->tipo_declarado;
}

static TipoDado analisar_atribuicao(No *no)
{
    No *alvo = no->filhos[0];
    No *valor = no->filhos[1];
    TipoDado tv = analisar_expressao(valor);
    TipoDado ta;
    char contexto[128], descricao[64];

    if (alvo->tipo == NO_VARIAVEL) {
        Simbolo *s = buscar_simbolo(alvo->texto);
        if (!s) {
            erro_semantico(no->linha, "variável '%s' não foi declarada", alvo->texto);
            return tipo_erro();
        }
        if (s->categoria == FUNCAO) {
            erro_semantico(no->linha, "não é possível atribuir valor à função '%s'", alvo->texto);
            return tipo_erro();
        }
        ta = s->tipo;
        alvo->tipo_calculado = ta;
    } else {
        ta = analisar_expressao(alvo);
        if (eh_erro(ta)) return ta;
        if (!eh_lvalue(alvo)) {
            erro_semantico(no->linha, "o lado esquerdo do '=' não pode receber um valor");
            return tipo_erro();
        }
    }

    descrever_alvo(alvo, descricao, sizeof descricao);
    snprintf(contexto, sizeof contexto, "atribuição a '%s'", descricao);
    verificar_atribuicao(ta, tv, valor, no->linha, contexto);
    return ta;
}

static TipoDado analisar_expressao(No *no)
{
    TipoDado t = tipo_erro();
    Simbolo *s;

    switch (no->tipo) {
    case NO_INTEIRO:   t = tipo_simples(TIPO_INT); break;
    case NO_REAL:      t = tipo_simples(TIPO_FLOAT); break;
    case NO_CARACTERE: t = tipo_simples(TIPO_CHAR); break;
    case NO_TEXTO:     t = tipo_simples(TIPO_TEXTO); break;

    case NO_VARIAVEL:
        s = buscar_simbolo(no->texto);
        if (!s)
            erro_semantico(no->linha, "variável '%s' não foi declarada", no->texto);
        else if (s->categoria == FUNCAO)
            erro_semantico(no->linha, "'%s' é uma função; para chamá-la use %s(...)", no->texto, no->texto);
        else
            t = s->tipo;
        break;

    case NO_ATRIBUICAO:      t = analisar_atribuicao(no); break;
    case NO_OPERACAO:        t = analisar_operacao(no); break;
    case NO_OP_UNARIA:       t = analisar_unaria(no); break;
    case NO_INDICE:          t = analisar_indice(no); break;
    case NO_MEMBRO:
    case NO_MEMBRO_PONTEIRO: t = analisar_membro(no); break;
    case NO_CHAMADA:         t = analisar_chamada(no); break;

    case NO_INCREMENTO:
        t = analisar_expressao(no->filhos[0]);
        if (eh_erro(t)) break;
        if (!eh_lvalue(no->filhos[0])) {
            erro_semantico(no->linha, "'%s' só pode ser aplicado a uma variável", no->texto);
            t = tipo_erro();
        } else if (!eh_numerico(t) && !eh_ponteiro(t)) {
            erro_semantico(no->linha, "'%s' não pode ser usado com %s", no->texto, nome(t));
            t = tipo_erro();
        }
        break;

    default:
        break;
    }

    no->tipo_calculado = t;   /* aparece na impressão da árvore */
    return t;
}

/* COMANDOS */

static void analisar_comando(No *no);

static void analisar_inicializacao(No *no)
{
    TipoDado t = no->tipo_declarado;
    No *valor = no->filhos[0];
    TipoDado tv;
    char contexto[128];
    int i;

    if (valor->tipo == NO_LISTA_INICIAL) {   /* int v[3] = {1, 2, 3}; */
        TipoDado elemento = t;
        valor->tipo_calculado = t;
        if (t.qtd_dims != 1) {
            erro_semantico(no->linha, "'%s': a inicialização com { } só é permitida em vetores de uma dimensão",
                           no->texto);
            return;
        }
        if (t.dims[0] > 0 && valor->qtd_filhos > t.dims[0])
            erro_semantico(no->linha, "excesso de valores na inicialização de '%s' (o vetor tem %d posições, recebeu %d)",
                           no->texto, t.dims[0], valor->qtd_filhos);
        elemento.qtd_dims = 0;
        elemento.dims[0] = 0;
        for (i = 0; i < valor->qtd_filhos; i++) {
            tv = analisar_expressao(valor->filhos[i]);
            snprintf(contexto, sizeof contexto, "elemento %d de '%.60s'", i + 1, no->texto);
            verificar_atribuicao(elemento, tv, valor->filhos[i], no->linha, contexto);
        }
        return;
    }

    tv = analisar_expressao(valor);
    if (eh_vetor(t)) {   /* char nome[10] = "Ana"; */
        if (t.qtd_dims == 1 && t.base == TIPO_CHAR && t.ponteiros == 0 && tv.base == TIPO_TEXTO) {
            int necessario = tamanho_texto(valor->texto) + 1;   /* + o '\0' */
            if (t.dims[0] > 0 && necessario > t.dims[0])
                erro_semantico(no->linha, "o texto não cabe em '%s' (precisa de %d posições, o vetor tem %d)",
                               no->texto, necessario, t.dims[0]);
        } else if (!eh_erro(tv)) {
            erro_semantico(no->linha, "'%s' é um vetor: inicialize com { ... }", no->texto);
        }
        return;
    }
    snprintf(contexto, sizeof contexto, "inicialização de '%.60s'", no->texto);
    verificar_atribuicao(t, tv, valor, no->linha, contexto);
}

static void analisar_declaracao(No *no)
{
    Simbolo *anterior;
    char descricao[96];

    snprintf(descricao, sizeof descricao, "variável '%.60s'", no->texto);
    if (no->tipo_declarado.base == TIPO_VOID && no->tipo_declarado.ponteiros == 0)
        erro_semantico(no->linha, "variável '%s' não pode ser do tipo void", no->texto);
    else
        validar_tipo(no->tipo_declarado, no->linha, descricao);

    if (no->qtd_filhos > 0)
        analisar_inicializacao(no);

    anterior = buscar_no_escopo_atual(no->texto);
    if (anterior) {
        erro_semantico(no->linha, "'%s' já foi declarado neste escopo (na linha %d)",
                       no->texto, anterior->linha);
        return;
    }
    inserir_simbolo(no->texto, VARIAVEL, no->tipo_declarado, no->linha);
}

static void analisar_condicao(No *cond, const char *comando)
{
    TipoDado t = decair(analisar_expressao(cond));
    if (!eh_erro(t) && !eh_escalar(t))
        erro_semantico(cond->linha, "a condição do '%s' deve ser um número ou ponteiro, mas é %s",
                       comando, nome(t));
}

/* Nome legível para o escopo, ex.: "main/bloco L12" */
static void entrar_escopo_bloco(const char *tipo, int linha)
{
    char nome_escopo[64];
    snprintf(nome_escopo, sizeof nome_escopo, "%.30s/%s L%d", funcao_atual, tipo, linha);
    entrar_escopo(nome_escopo);
}

static void analisar_switch(No *no)
{
    TipoDado t = analisar_expressao(no->filhos[0]);
    int i, j, k, defaults = 0;

    if (!eh_erro(t) && !eh_inteiro(t))
        erro_semantico(no->linha, "a expressão do 'switch' deve ser inteira (int ou char), mas é %s", nome(t));

    /* todos os 'case' compartilham o mesmo escopo, como em C */
    entrar_escopo_bloco("switch", no->linha);
    profundidade_switch++;

    for (i = 1; i < no->qtd_filhos; i++) {
        No *caso = no->filhos[i];

        if (caso->tipo == NO_DEFAULT) {
            if (++defaults == 2)
                erro_semantico(caso->linha, "o 'switch' tem mais de um 'default'");
        } else {
            long valor = valor_constante(caso->texto);
            caso->tipo_calculado = tipo_simples(strchr(caso->texto, '\'') ? TIPO_CHAR : TIPO_INT);
            for (j = 1; j < i; j++) {
                No *outro = no->filhos[j];
                if (outro->tipo == NO_CASO && valor_constante(outro->texto) == valor) {
                    erro_semantico(caso->linha, "valor %s repetido em 'case' (já usado na linha %d)",
                                   caso->texto, outro->linha);
                    break;
                }
            }
        }
        for (k = 0; k < caso->qtd_filhos; k++)
            analisar_comando(caso->filhos[k]);
    }

    profundidade_switch--;
    sair_escopo();
}

static void analisar_comando(No *no)
{
    int i;
    if (!no) return;

    switch (no->tipo) {
    case NO_DECLARACAO:
        analisar_declaracao(no);
        break;

    case NO_BLOCO:
        entrar_escopo_bloco("bloco", no->linha);
        for (i = 0; i < no->qtd_filhos; i++)
            analisar_comando(no->filhos[i]);
        sair_escopo();
        break;

    case NO_IF:
        analisar_condicao(no->filhos[0], "if");
        analisar_comando(no->filhos[1]);
        if (no->qtd_filhos > 2) analisar_comando(no->filhos[2]);
        break;

    case NO_WHILE:
        analisar_condicao(no->filhos[0], "while");
        profundidade_laco++;
        analisar_comando(no->filhos[1]);
        profundidade_laco--;
        break;

    case NO_DO_WHILE:
        profundidade_laco++;
        analisar_comando(no->filhos[0]);
        profundidade_laco--;
        analisar_condicao(no->filhos[1], "do-while");
        break;

    case NO_FOR:   /* variável declarada no for só existe dentro dele */
        entrar_escopo_bloco("for", no->linha);
        if (no->filhos[0]->tipo == NO_DECLARACAO)
            analisar_declaracao(no->filhos[0]);
        else
            analisar_expressao(no->filhos[0]);
        analisar_condicao(no->filhos[1], "for");
        analisar_expressao(no->filhos[2]);
        profundidade_laco++;
        analisar_comando(no->filhos[3]);
        profundidade_laco--;
        sair_escopo();
        break;

    case NO_SWITCH:
        analisar_switch(no);
        break;

    case NO_BREAK:
        if (profundidade_laco == 0 && profundidade_switch == 0)
            erro_semantico(no->linha, "'break' só pode ser usado dentro de um laço ou 'switch'");
        break;

    case NO_CONTINUE:
        if (profundidade_laco == 0)
            erro_semantico(no->linha, "'continue' só pode ser usado dentro de um laço");
        break;

    case NO_RETURN:
        achou_return = 1;
        if (no->qtd_filhos > 0) {
            TipoDado t = analisar_expressao(no->filhos[0]);
            if (eh_void_valor(retorno_esperado)) {
                erro_semantico(no->linha, "a função '%s' é void e não pode retornar valor", funcao_atual);
            } else {
                char contexto[128];
                snprintf(contexto, sizeof contexto, "retorno da função '%s'", funcao_atual);
                verificar_atribuicao(retorno_esperado, t, no->filhos[0], no->linha, contexto);
            }
        } else if (!eh_void_valor(retorno_esperado)) {
            erro_semantico(no->linha, "a função '%s' deve retornar um valor do tipo %s",
                           funcao_atual, nome(retorno_esperado));
        }
        break;

    case NO_COMANDO_EXPR:
        analisar_expressao(no->filhos[0]);
        break;

    default:
        break;
    }
}

/* STRUCTS E FUNÇÕES */

static void analisar_struct(No *no)
{
    char chave[80], descricao[96];
    Simbolo *s, *anterior;
    TipoDado t = tipo_simples(TIPO_STRUCT);
    int i, j;

    snprintf(chave, sizeof chave, "struct %.63s", no->texto);
    anterior = buscar_no_escopo_atual(chave);
    if (anterior) {
        erro_semantico(no->linha, "a struct '%s' já foi declarada (na linha %d)", no->texto, anterior->linha);
        return;
    }
    /* registrada antes dos campos, para permitir "struct No *proximo;" */
    snprintf(t.estrutura, sizeof t.estrutura, "%.63s", no->texto);
    s = inserir_simbolo(chave, ESTRUTURA, t, no->linha);
    s->definicao = no;

    for (i = 0; i < no->qtd_filhos; i++) {
        No *campo = no->filhos[i];
        TipoDado tc = campo->tipo_declarado;

        for (j = 0; j < i; j++) {
            if (strcmp(no->filhos[j]->texto, campo->texto) == 0) {
                erro_semantico(campo->linha, "campo '%s' repetido na struct '%s'", campo->texto, no->texto);
                break;
            }
        }
        snprintf(descricao, sizeof descricao, "campo '%.60s'", campo->texto);
        if (tc.base == TIPO_VOID && tc.ponteiros == 0)
            erro_semantico(campo->linha, "campo '%s' não pode ser do tipo void", campo->texto);
        else if (eh_struct(tc) && strcmp(tc.estrutura, no->texto) == 0)
            erro_semantico(campo->linha, "a struct '%s' não pode conter a si mesma; use um ponteiro (struct %s *)",
                           no->texto, no->texto);
        else
            validar_tipo(tc, campo->linha, descricao);
    }
}

static void analisar_funcao(No *no)
{
    Simbolo *f, *anterior;
    No *corpo = no->filhos[no->qtd_filhos - 1];   /* corpo = último filho */
    int qtd_params = no->qtd_filhos - 1;
    char descricao[96];
    int i;

    snprintf(descricao, sizeof descricao, "retorno da função '%.60s'", no->texto);
    validar_tipo(no->tipo_declarado, no->linha, descricao);

    if (qtd_params > MAX_PARAMETROS) {
        erro_semantico(no->linha, "a função '%s' tem %d parâmetros (o máximo é %d)",
                       no->texto, qtd_params, MAX_PARAMETROS);
    }

    /* registrada antes do corpo, para permitir recursão */
    anterior = buscar_no_escopo_atual(no->texto);
    if (anterior) {
        erro_semantico(no->linha, "'%s' já foi declarado (na linha %d)", no->texto, anterior->linha);
    } else {
        f = inserir_simbolo(no->texto, FUNCAO, no->tipo_declarado, no->linha);
        for (i = 0; i < qtd_params && i < MAX_PARAMETROS; i++)
            f->parametros[i] = no->filhos[i]->tipo_declarado;
        f->qtd_parametros = qtd_params < MAX_PARAMETROS ? qtd_params : MAX_PARAMETROS;
    }

    snprintf(funcao_atual, sizeof funcao_atual, "%.63s", no->texto);
    retorno_esperado = no->tipo_declarado;
    achou_return = 0;

    entrar_escopo(no->texto);
    for (i = 0; i < qtd_params; i++) {
        No *p = no->filhos[i];
        snprintf(descricao, sizeof descricao, "parâmetro '%.60s'", p->texto);
        if (p->tipo_declarado.base == TIPO_VOID && p->tipo_declarado.ponteiros == 0)
            erro_semantico(p->linha, "parâmetro '%s' não pode ser do tipo void", p->texto);
        else
            validar_tipo(p->tipo_declarado, p->linha, descricao);
        if (buscar_no_escopo_atual(p->texto))
            erro_semantico(p->linha, "parâmetro '%s' repetido", p->texto);
        else
            inserir_simbolo(p->texto, PARAMETRO, p->tipo_declarado, p->linha);
    }
    /* Como em C, o corpo fica no MESMO escopo dos parâmetros: os comandos
     * são analisados direto, sem abrir outro escopo para o bloco. */
    for (i = 0; i < corpo->qtd_filhos; i++)
        analisar_comando(corpo->filhos[i]);
    sair_escopo();

    if (!eh_void_valor(retorno_esperado) && !achou_return && strcmp(no->texto, "main") != 0)
        registrar_aviso("Semântico", no->linha, 0, "a função '%s' não tem comando return", no->texto);
}

int analisar_semantico(No *programa)
{
    Simbolo *printf_sim;
    int i;

    erros = 0;
    profundidade_laco = 0;
    profundidade_switch = 0;
    snprintf(funcao_atual, sizeof funcao_atual, "global");
    entrar_escopo("global");

    /* printf vem do #include <stdio.h>: registrado como int printf(texto, ...) */
    printf_sim = inserir_simbolo("printf", FUNCAO, tipo_simples(TIPO_INT), 0);
    printf_sim->parametros[0] = tipo_simples(TIPO_TEXTO);
    printf_sim->qtd_parametros = 1;
    printf_sim->aceita_mais_argumentos = 1;
    printf_sim->predefinida = 1;

    for (i = 0; i < programa->qtd_filhos; i++) {
        No *item = programa->filhos[i];
        if (item->tipo == NO_FUNCAO)
            analisar_funcao(item);
        else if (item->tipo == NO_STRUCT)
            analisar_struct(item);
        else
            analisar_declaracao(item);
    }

    sair_escopo();
    return erros;
}
