/* Teste 7 - ERROS SINTÁTICOS com vetores, struct, switch e do-while. */
struct Ponto {
    int x                    // erro: falta ';' após o campo
};

int main()
{
    int v[];                 // erro: falta o tamanho do vetor
    int n = 0;

    do {
        n++;
    } while (n < 3)          // erro: falta ';' após o do-while

    switch (n) {
        n = 1;               // erro: comando antes de 'case' ou 'default'
    case 2:
        break;
    }

    case 3:                  // erro: 'case' fora de um switch
    return 0;
}
