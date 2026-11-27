# Makefile
#
#   make          compila (gera o executável "compilador")
#   make testes   roda todos os arquivos de teste em testes/*/
#   make limpar   apaga os arquivos gerados
#
# No Windows use "mingw32-make" no lugar de "make".
#
# Os arquivos .c são encontrados automaticamente (wildcard): quem criar um
# novo .c dentro da pasta da sua fase NÃO precisa editar este Makefile.

CC     = gcc
CFLAGS = -std=c99 -Wall -Wextra

# uma pasta por fase do compilador
PASTAS   = src/lexico src/sintatico src/semantico src/erros
FONTES   = src/main.c $(foreach p,$(PASTAS),$(wildcard $(p)/*.c))
HEADERS  = $(foreach p,$(PASTAS),$(wildcard $(p)/*.h))
INCLUDES = $(addprefix -I,$(PASTAS))

TESTES = $(wildcard testes/valido/*.c) $(wildcard testes/lexico/*.c) \
         $(wildcard testes/sintatico/*.c) $(wildcard testes/semantico/*.c)

ifeq ($(OS),Windows_NT)
  EXECUTAVEL = compilador.exe
  APAGAR     = del /Q compilador.exe 2>nul
  RODAR      = .\compilador.exe
  # se estiver usando o Git Bash (sh), os comandos são os do Linux
  ifneq ($(shell echo "x"),"x")
    APAGAR = rm -f compilador.exe
    RODAR  = ./compilador.exe
  endif
else
  EXECUTAVEL = compilador
  APAGAR     = rm -f compilador
  RODAR      = ./compilador
endif

$(EXECUTAVEL): $(FONTES) $(HEADERS)
	$(CC) $(CFLAGS) $(INCLUDES) -o $(EXECUTAVEL) $(FONTES)

# o "-" na frente ignora o código de saída 1 (esperado nos testes com erro)
define RODAR_TESTE
-$(RODAR) $(1)

endef

testes: $(EXECUTAVEL)
	$(foreach t,$(TESTES),$(call RODAR_TESTE,$(t)))

limpar:
	-$(APAGAR)

.PHONY: testes limpar
