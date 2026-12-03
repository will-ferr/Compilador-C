/* Teste 6 - ERROS SEMÂNTICOS com vetores, ponteiros, struct, switch, break e continue. */
struct Ponto {
    int x;
    int y;
    int x;                   // erro: campo repetido
};

int main()
{
    int v[3] = {1, 2, 3, 4}; // erro: mais valores do que posições
    int n = 5;
    int *p;
    float f = 1.5;
    struct Ponto pt;
    struct Circulo c;        // erro: struct não declarada

    v = p;                   // erro: não se atribui a um vetor inteiro
    p = &n;
    n = *n;                  // erro: '*' precisa de um ponteiro
    n = v[f];                // erro: índice float
    n = v[3];                // erro: índice fora dos limites
    n = pt.z;                // erro: campo inexistente
    n = pt->x;               // erro: '->' em uma struct (use '.')
    p = f;                   // erro: float em ponteiro
    &n = p;                  // erro: o lado esquerdo não recebe valor

    switch (f) {             // erro: switch com float
    case 1:
        break;
    case 1:                  // erro: case repetido
        break;
    }
    continue;                // erro: continue fora de laço
    break;                   // erro: break fora de laço ou switch
    return 0;
}
