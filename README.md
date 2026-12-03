# Analisador de C

Trabalho de **Compiladores** — Ciência da Computação, FUMEC.
Professora: Amanda Danielle Lima de Oliveira.

**Integrantes:** Bernardo Simões Melo, Bruno Soares Jordão Lopes,
Franco Couto Alves Pinto, William Ferreira de Brito.

Este programa, escrito em C, lê um arquivo de código C e executa as **três
primeiras fases de um compilador**: análise léxica, sintática e semântica.
Ele não gera código executável: verifica se o programa está correto e
mostra o que encontrou.

---

## 1. Visão geral: o caminho do código

```
 arquivo.c ──► [ LÉXICO ] ──► tokens ──► [ SINTÁTICO ] ──► árvore ──► [ SEMÂNTICO ] ──► ok / erros
               lexer.c                   parser.c          (AST)       semantic.c
```

Cada fase só roda se a anterior não teve erros.

### Exemplo acompanhado passo a passo

Vamos seguir esta linha pelas três fases:

```c
int total = preco * 2;
```

**Fase 1 — Léxica** (`lexer.c`): separa o texto em *tokens*, as "palavras" da linguagem.

| Lexema | Categoria |
|--------|-----------|
| `int` | PALAVRA_CHAVE |
| `total` | IDENTIFICADOR |
| `=` | OPERADOR |
| `preco` | IDENTIFICADOR |
| `*` | OPERADOR |
| `2` | NUMERO |
| `;` | DELIMITADOR |

O léxico só olha caracteres. Ele não sabe se `preco` existe, apenas que é um
nome válido. Um caractere como `@` seria **erro léxico**.

**Fase 2 — Sintática** (`parser.c`): confere se os tokens estão numa ordem
permitida pela gramática e monta a **árvore sintática (AST)**:

```
Declaração int total
|-- Operação *
|   |-- Variável preco
|   |-- Inteiro 2
```

Se faltasse o `;` (`int total = preco * 2`), seria **erro sintático**: as
palavras existem, mas a frase está mal formada.

**Fase 3 — Semântica** (`semantic.c`): percorre a árvore e verifica se o
programa faz sentido, usando a **tabela de símbolos**:

- `preco` foi declarado antes? Se não foi, **erro semântico**.
- `preco * 2` dá um número e pode ir para um `int`? Se `preco` fosse um texto, seria erro de tipo.
- `total` já existe neste mesmo escopo? Se sim, é redeclaração.

---

## 2. Como compilar e executar

### Windows (PowerShell)

```powershell
# 1. entrar na pasta do projeto
cd <pasta-do-projeto>

# 2. o gcc precisa estar no PATH (ex.: MinGW, que vem junto com o CLion)
$env:Path = "<pasta-do-mingw>\bin;" + $env:Path

# 3. compilar
mingw32-make

# 4. executar sobre um arquivo
.\compilador.exe testes\valido\1_valido.c
```

Sem `make`, também funciona:

```sh
gcc -std=c99 -Wall -Isrc/lexico -Isrc/sintatico -Isrc/semantico -Isrc/erros -o compilador src/main.c src/*/*.c
```

### Linux / macOS

```sh
make
./compilador testes/valido/1_valido.c
```

### Outros comandos

| Comando | O que faz |
|---------|-----------|
| `make testes` (`mingw32-make testes`) | roda todos os testes de `testes/*/` |
| `make limpar` (`mingw32-make limpar`) | apaga os arquivos gerados |

---

## 3. O que o programa imprime

1. **Lista de tokens:** posição (linha:coluna), categoria e texto de cada token.
2. **Tabela de símbolos inicial:** cada identificador encontrado pelo léxico.
3. **Resultado sintático:** se o programa segue ou não a gramática.
4. **Árvore sintática (AST):** com o tipo calculado de cada expressão.
5. **Tabela de símbolos final:** nome, categoria, tipo, escopo e linha.
6. **Tabela de erros:** fase, posição e mensagem de cada erro ou aviso.

---

## 4. Organização dos arquivos

```
src/
├── main.c                     lê o arquivo e chama as três fases em ordem
├── lexico/
│   └── lexer.c / .h           análise léxica: transforma texto em tokens
├── sintatico/
│   ├── parser.c / .h          análise sintática: transforma tokens em árvore
│   └── ast.c / .h             estrutura da árvore (criar, imprimir e liberar nós)
├── semantico/
│   ├── semantic.c / .h        análise semântica: verifica o significado
│   └── tabela_simbolos.c / .h tabela hash + pilha de escopos
└── erros/
    └── erros.c / .h           guarda e imprime a tabela de erros
testes/
├── valido/                    programas que devem passar nas 3 fases
├── lexico/                    programas com erros léxicos
├── sintatico/                 programas com erros sintáticos
└── semantico/                 programas com erros semânticos
```

### Divisão do trabalho no git (sem conflitos)

Cada pessoa cuida de **uma pasta** e só altera arquivos dentro dela:

| Parte | Pasta do código | Pasta dos testes |
|-------|-----------------|------------------|
| Análise léxica | `src/lexico/` | `testes/lexico/` |
| Análise sintática (+ AST) | `src/sintatico/` | `testes/sintatico/` |
| Análise semântica (+ tabela de símbolos) | `src/semantico/` | `testes/semantico/` |
| Erros + programa principal (`main.c`, Makefile, README) | `src/erros/`, `src/main.c` | `testes/valido/` |

Regras para evitar conflitos:

1. Cada pessoa trabalha em uma *branch* própria (`git switch -c lexico`, `sintatico`...)
   e abre um *pull request* para a `main`.
2. Antes de começar, atualize: `git pull origin main`.
3. Os arquivos `.h` são a "interface" entre as fases. Se precisar mudar a
   assinatura de uma função usada por outra fase, combine com o grupo antes.
4. O Makefile encontra os `.c` sozinho: criar um arquivo novo na sua pasta não
   exige editar o Makefile. Para criar um teste, basta colocar o `.c` na pasta
   de testes da sua fase.
5. Arquivos gerados (`*.o`, `compilador`, `compilador.exe`) estão no
   `.gitignore` e nunca devem ser enviados.

### Estruturas de dados usadas (todas feitas à mão)

- **Vetor dinâmico** (`realloc`): lista de tokens e filhos de cada nó da árvore.
- **Árvore**: a AST. Cada nó tem uma lista de filhos.
- **Tabela hash** com encadeamento: cada escopo da tabela de símbolos.
  A função `hash()` transforma o nome em um número, que indica a "gaveta"
  onde o símbolo fica.
- **Pilha** (lista encadeada): os escopos. Entrar em `{` empilha e sair de `}` desempilha.

---

## 5. A linguagem aceita (subconjunto de C)

- Tipos: `int`, `float`, `char`, `void` e `struct Nome`, com qualquer número de `*` (`int *p`, `char **m`).
- **Vetores** de até 4 dimensões com tamanho fixo (`int v[5]`, `int m[2][3]`).
  Inicialização com `{ 1, 2, 3 }` (vetores de uma dimensão) e `char s[8] = "Ana"`.
- **Ponteiros:** `&x`, `*p`, `p + 1`, `p - q`, comparação com `0`, `void *` compatível com qualquer ponteiro.
  Um vetor de uma dimensão vira ponteiro quando usado como valor (`p = v;`).
- **Structs** definidas fora das funções, com acesso por `.` e `->` (inclusive `struct No *proximo`).
- Variáveis globais e locais, com uma variável por declaração (`int x = 5;`).
- Funções com parâmetros (inclusive `int v[]` e `int *p`) e recursão.
- Comandos: `if`/`else`, `while`, `do-while`, `for`, `switch`/`case`/`default`,
  `break`, `continue`, `return`, blocos `{ }`.
- Expressões: `+ - * / %`, `< > <= >= == !=`, `&& || !`, `x++`, `x--`, `=`,
  `v[i]`, `s.campo`, `p->campo`, `&x`, `*p`.
- Literais: números inteiros e reais, caracteres `'a'` e textos `"..."`.
- Comentários `//` e `/* */`. Diretivas `#include` são reconhecidas e ignoradas.
- `printf` já vem declarada, como se o `#include <stdio.h>` funcionasse.

### Gramática (EBNF)

`{ X }` significa repetir zero ou mais vezes; `[ X ]` significa opcional.

```ebnf
programa       ::= { def_struct | funcao | declaracao } FIM

def_struct     ::= "struct" ID "{" { tipo ID dimensoes ";" } "}" ";"
tipo           ::= ( "int" | "float" | "char" | "void" | "struct" ID ) { "*" }
dimensoes      ::= { "[" NUM_INT "]" }

funcao         ::= tipo ID "(" [ parametros ] ")" bloco
parametros     ::= "void" | parametro { "," parametro }
parametro      ::= tipo ID [ "[" [ NUM_INT ] "]" ]

declaracao     ::= tipo ID dimensoes [ "=" ( expressao | lista_inicial ) ] ";"
lista_inicial  ::= "{" [ expressao { "," expressao } ] "}"
bloco          ::= "{" { comando } "}"

comando        ::= declaracao | bloco | comando_if | comando_while | comando_do
                 | comando_for | comando_switch | comando_return
                 | "break" ";" | "continue" ";" | expressao ";"
comando_if     ::= "if" "(" expressao ")" comando [ "else" comando ]
comando_while  ::= "while" "(" expressao ")" comando
comando_do     ::= "do" comando "while" "(" expressao ")" ";"
comando_for    ::= "for" "(" ( declaracao | expressao ";" ) expressao ";" expressao ")" comando
comando_switch ::= "switch" "(" expressao ")" "{" { rotulo { comando } } "}"
rotulo         ::= "case" [ "-" ] ( NUM_INT | CARACTERE ) ":" | "default" ":"
comando_return ::= "return" [ expressao ] ";"

expressao      ::= ou_logico [ "=" expressao ]
ou_logico      ::= e_logico   { "||" e_logico }
e_logico       ::= igualdade  { "&&" igualdade }
igualdade      ::= relacional { ( "==" | "!=" ) relacional }
relacional     ::= soma       { ( "<" | ">" | "<=" | ">=" ) soma }
soma           ::= termo      { ( "+" | "-" ) termo }
termo          ::= unaria     { ( "*" | "/" | "%" ) unaria }
unaria         ::= ( "-" | "!" | "*" | "&" ) unaria | posfixa
posfixa        ::= primaria { "[" expressao "]" | "." ID | "->" ID } [ "++" | "--" ]
primaria       ::= NUM_INT | NUM_REAL | CARACTERE | TEXTO
                 | ID | ID "(" [ expressao { "," expressao } ] ")"
                 | "(" expressao ")"
```

O lado esquerdo do `=` é lido como uma expressão qualquer (`v[i] = 1`,
`p->x = 2`, `*p = 3`). Quem confere se ele realmente pode receber um valor é
o semântico.

**Como a precedência funciona:** cada nível da gramática chama o nível de
baixo. Em `2 + 3 * 4`, a regra `soma` chama `termo`, e `termo` consome
`3 * 4` inteiro antes de a soma continuar. Por isso a multiplicação fica mais
funda na árvore e é calculada primeiro.

### Por que análise descendente (LL)?

- Cada regra da gramática vira **uma função em C** com o mesmo nome
  (`comando_if()`, `soma()`, `termo()`...), o que torna o código fácil de
  ler e de comparar com a gramática.
- A gramática não tem recursão à esquerda (usa `{ }` no lugar), então basta
  olhar o token atual para decidir qual regra usar. Só há dois pontos em que
  olhamos à frente:
  - `int soma (` → é uma função; `int soma =` → é uma variável.
  - `struct Ponto {` → é a definição da struct; `struct Ponto p` → é uma variável.
- Não precisa de ferramenta geradora: é escrito à mão, como pede o trabalho.

### Recuperação de erros sintáticos (modo pânico)

Ao achar um erro, o parser registra a mensagem e passa a ignorar novos erros.
Depois descarta tokens até um ponto seguro (`;`, `{`, `}` ou o início de um
comando) e volta ao normal. Assim ele encontra vários erros numa execução
só, sem gerar uma avalanche de mensagens repetidas.

---

## 6. Verificações semânticas

| Verificação | Exemplo de erro |
|-------------|-----------------|
| Declaração antes do uso | `y = 5;` sem declarar `y` |
| Compatibilidade de tipos | `int x = "texto";`, `int *p = 1.5;` |
| Redeclaração no mesmo escopo | `int x; int x;` |
| Escopos aninhados | usar fora do bloco uma variável declarada dentro dele |
| Quantidade de argumentos | `soma(1)` quando `soma` tem 2 parâmetros |
| Tipo dos argumentos | `soma(1, "dois")` |
| Retorno da função | `return 5;` em função `void`, ou `return;` em função `int` |
| Uso de `%` | `2.5 % 2` (só aceita inteiros) |
| Lado esquerdo do `=` | `&n = p;`, `5++;`, `v = p;` (vetor inteiro) |
| Índice de vetor | `v[1.5]`, `v[3]` num vetor de 3 posições, `n[0]` com `n` inteiro |
| Inicialização de vetor | `int v[3] = {1, 2, 3, 4};`, `char s[3] = "abcd";` |
| Ponteiros | `*n` com `n` inteiro, `*g` com `g` do tipo `void *`, `p * 2`, `p + 1.5` |
| Acesso a campo | campo inexistente, `.` num ponteiro, `->` numa struct |
| Definição de struct | campo repetido, campo `void`, struct que contém a si mesma, struct não declarada |
| `switch` | expressão não inteira, `case` repetido, mais de um `default` |
| `break` / `continue` | fora de um laço (ou fora de um `switch`, no caso do `break`) |

Avisos (não impedem a compilação): guardar `float` em `int` e função não-void sem `return`.

---

## 7. Testes

| Arquivo | Resultado esperado |
|---------|--------------------|
| `testes/valido/1_valido.c` | passa nas 3 fases |
| `testes/valido/5_recursos.c` | passa nas 3 fases (vetores, ponteiros, struct, switch, do-while) |
| `testes/lexico/2_erro_lexico.c` | 6 erros léxicos |
| `testes/sintatico/3_erro_sintatico.c` | 5 erros sintáticos |
| `testes/sintatico/7_erro_sintatico_recursos.c` | 5 erros sintáticos |
| `testes/semantico/4_erro_semantico.c` | 11 erros semânticos e 1 aviso |
| `testes/semantico/6_erro_recursos.c` | 15 erros semânticos |

## 8. Limitações

- Não há várias variáveis na mesma declaração (`int a, b;`) nem protótipos de
  função: uma função precisa ser definida antes de ser chamada.
- Structs só podem ser definidas fora das funções e não podem ser inicializadas com `{ }`.
- Vetores têm no máximo 4 dimensões; `{ }` só inicializa vetores de uma dimensão.
- Só vetores de uma dimensão viram ponteiro: uma matriz não pode ser passada como argumento.
- Não há `sizeof`, `malloc`, `typedef`, `enum`, `union`, `const`, cast nem os operadores `+=`, `-=`, `?:`.
