#include "robo.h"
#include <stdio.h>
#include <string.h>
static int ruins;
#define CONFERE(c) do { if (!(c)) { ruins++; printf("FALHOU %d: %s\n", __LINE__, #c); } } while (0)

static void campo(Jogo *j, const char **l, int n) { // desenha as ultimas n linhas
    memset(j->campo, 0, sizeof j->campo);
    for (int y = 0; y < n; y++) for (int x = 0; x < COLS; x++) j->campo[LINS - n + y][x] = l[y][x] == '#' ? O : 0;
}
static void espera(Jogo *j) { for (int i = 0; i < 20; i++) jogo_passo(j, 0.01); }

int main(void) {
    Jogo j;
    // saco: a cada 7 pecas, cada tipo aparece uma vez
    jogo_novo(&j, MARATONA, 42);
    int v[8] = {0}; v[j.atual.tipo]++;
    for (int i = 0; i < 6; i++) v[j.fila[i]]++;
    for (int t = I; t <= L; t++) CONFERE(v[t] == 1);
    // guardar: uma vez por peca, e devolve a mesma
    int a = j.atual.tipo, b = j.fila[0];
    CONFERE(jogo_acao(&j, GUARDAR) && j.guardada == a && j.atual.tipo == b);
    CONFERE(!jogo_acao(&j, GUARDAR));
    jogo_acao(&j, DERRUBAR);
    CONFERE(jogo_acao(&j, GUARDAR) && j.atual.tipo == a);
    // a sombra e onde a peca trava
    for (int s = 1; s < 200; s++) {
        jogo_novo(&j, MARATONA, s);
        for (int i = 0; i < s % 5; i++) jogo_acao(&j, s % 2 ? ESQUERDA : GIRAR);
        int c[4][2]; Peca p = jogo_sombra(&j); peca_celulas(p, c);
        jogo_acao(&j, DERRUBAR);
        for (int i = 0; i < 4; i++) CONFERE(j.campo[c[i][1]][c[i][0]] == p.tipo);
    }
    // quatro linhas com o I = 800, e a segunda seguida vale 1,5x
    const char *poco[] = {"#########.", "#########.", "#########.", "#########."};
    for (int vez = 0; vez < 2; vez++) {
        if (!vez) jogo_novo(&j, MARATONA, 7);
        campo(&j, poco, 4); j.campo[LINS - 5][0] = O;
        j.atual = (Peca){I, 1, 7, 10}; j.pontos = 0;
        CONFERE(jogo_sombra(&j).y == LINS - 4);
        jogo_acao(&j, DERRUBAR);
        CONFERE(j.ev_linhas == 4 && j.ev_pontos == (vez ? 1250 : 800) && j.ev_seguida == vez);
        espera(&j);
        CONFERE(j.linhas == 4 * (vez + 1) && j.campo[LINS - 1][0] == O && !j.campo[LINS - 1][1]);
    }
    // campo limpo
    jogo_novo(&j, MARATONA, 7); campo(&j, poco, 4); j.atual = (Peca){I, 1, 7, 10}; jogo_acao(&j, DERRUBAR);
    CONFERE(j.ev_limpou_tudo && j.ev_pontos == 2800);
    // T-spin duplo: T deitado gira para dentro do buraco
    const char *ts[] = {"##........", "#...######", "##.#######"};
    jogo_novo(&j, MARATONA, 7); campo(&j, ts, 3);
    j.atual = (Peca){T, 1, 1, LINS - 3};
    CONFERE(jogo_cabe(&j, j.atual) && jogo_acao(&j, GIRAR));
    CONFERE(j.atual.rot == 2 && j.atual.x == 1 && j.atual.y == LINS - 3);
    jogo_acao(&j, DERRUBAR);
    CONFERE(j.ev_tspin == 2 && j.ev_linhas == 2 && j.ev_pontos == 1200);
    // T largado sem girar nao e T-spin
    jogo_novo(&j, MARATONA, 7); j.atual.tipo = T; jogo_acao(&j, DERRUBAR); CONFERE(!j.ev_tspin);
    // giro na parede: I em pe encostado gira com correcao
    jogo_novo(&j, MARATONA, 7); j.atual = (Peca){I, 1, -2, 12};
    CONFERE(jogo_cabe(&j, j.atual) && jogo_acao(&j, GIRAR) && jogo_cabe(&j, j.atual));
    // parada no chao trava em meio segundo; mexer adia, mas nao para sempre
    jogo_novo(&j, MARATONA, 7); j.atual = jogo_sombra(&j);
    for (int i = 0; i < 45; i++) jogo_passo(&j, 0.01);
    CONFERE(j.ev == 0);
    for (int i = 0; i < 10; i++) jogo_passo(&j, 0.01);
    CONFERE(j.ev == 1);
    j.atual = jogo_sombra(&j); int passos = 0;
    while (j.ev == 1 && passos < 5000) { jogo_passo(&j, 0.01); if (passos++ % 10 == 0) jogo_acao(&j, passos % 20 < 10 ? ESQUERDA : DIREITA); }
    CONFERE(passos < 1000);
    // fim do jogo, e 40 linhas com o robo em varias partidas
    jogo_novo(&j, MARATONA, 3); for (int i = 0; i < 100 && !j.fim; i++) jogo_acao(&j, DERRUBAR);
    CONFERE(j.fim && !j.venceu);
    int ganhas = 0;
    for (int s = 1; s <= 20; s++) {
        jogo_novo(&j, LINHAS_40, s * 977);
        for (int i = 0; i < 20000 && !j.fim; i++) { robo_joga(&j); jogo_passo(&j, 0.02); }
        ganhas += j.venceu && j.linhas >= 40;
    }
    CONFERE(ganhas >= 19);
    jogo_novo(&j, MINUTOS_2, 5); for (int i = 0; i < 7000; i++) { if (i % 4 == 0) robo_joga(&j); jogo_passo(&j, 0.02); }
    CONFERE(j.fim && j.venceu && j.tempo == 120);
    printf(ruins ? "%d falhas\n" : "tudo certo\n", ruins);
    return ruins != 0;
}
