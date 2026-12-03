/* Teste 5 - programa VÁLIDO com vetores, ponteiros, struct, switch, do-while, break e continue. */
#include <stdio.h>

struct Ponto {
    int x;
    int y;
};

struct No {
    int valor;
    struct No *proximo;
};

int soma_vetor(int v[], int n)
{
    int total = 0;
    for (int i = 0; i < n; i++) {
        total = total + v[i];
    }
    return total;
}

void troca(int *a, int *b)
{
    int aux = *a;
    *a = *b;
    *b = aux;
}

int soma_xy(struct Ponto *p)
{
    return p->x + p->y;
}

int main()
{
    int v[5] = {3, 1, 4, 1, 5};
    int m[2][3];
    char nome[8] = "Ana";
    int a = 1;
    int b = 2;
    int *p = &a;
    struct Ponto pt;
    struct No n1;
    struct No n2;
    int i = 0;

    m[1][2] = v[0] * 2;
    troca(&a, &b);
    *p = *p + 10;
    p = v;
    p = p + 1;

    pt.x = 3;
    pt.y = 4;
    n1.valor = 10;
    n1.proximo = &n2;
    n1.proximo->valor = 20;
    n2.proximo = 0;

    do {
        i++;
        if (i == 2) {
            continue;
        }
        if (i > 4) {
            break;
        }
    } while (i < 10);

    switch (v[0]) {
    case 1:
        printf("um\n");
        break;
    case 3:
        printf("tres\n");
    default:
        printf("outro\n");
    }

    switch (nome[0]) {
    case 'A':
        printf("comeca com A\n");
        break;
    }

    printf("%d %d %d %d\n", soma_vetor(v, 5), soma_xy(&pt), m[1][2], *p);
    return 0;
}
