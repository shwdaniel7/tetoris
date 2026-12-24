#include "robo.h"

static double nota(const Jogo *j, Peca p) {
    Jogo t = *j;
    int c[4][2], alt[COLS] = {0}, buracos = 0, linhas = 0, soma = 0, degraus = 0;
    peca_celulas(p, c);
    for (int i = 0; i < 4; i++) t.campo[c[i][1]][c[i][0]] = p.tipo;
    for (int y = 0; y < LINS; y++) {
        int q = 0;
        for (int x = 0; x < COLS; x++) q += t.campo[y][x] != 0;
        linhas += q == COLS;
    }
    for (int x = 0; x < COLS; x++) {
        for (int y = 0; y < LINS; y++) {
            if (t.campo[y][x]) { if (!alt[x]) alt[x] = LINS - y; }
            else if (alt[x]) buracos++;
        }
        soma += alt[x];
        if (x) degraus += alt[x] > alt[x - 1] ? alt[x] - alt[x - 1] : alt[x - 1] - alt[x];
    }
    return linhas * 0.76 - soma * 0.51 - buracos * 0.36 * 2 - degraus * 0.18;
}

static double melhor(const Jogo *j, int tipo, Peca *alvo) {
    double m = -1e9;
    for (int r = 0; r < (tipo == O ? 1 : 4); r++)
        for (int x = -2; x < COLS; x++) {
            Jogo t = *j;
            t.atual = (Peca){tipo, r, x, j->atual.y};
            if (!jogo_cabe(&t, t.atual)) continue;
            Peca p = jogo_sombra(&t);
            double n = nota(j, p);
            if (n > m) { m = n; *alvo = p; }
        }
    return m;
}

void robo_joga(Jogo *j) {
    if (j->fim || j->limpando > 0) return;
    Peca a = j->atual, g = a;
    double n = melhor(j, j->atual.tipo, &a);
    int outra = j->guardada ? j->guardada : j->fila[0];
    if (!j->ja_guardou && melhor(j, outra, &g) > n + 0.4) { jogo_acao(j, GUARDAR); return; }
    if (a.rot != j->atual.rot) { if (jogo_acao(j, (a.rot - j->atual.rot + 4) % 4 == 3 ? GIRAR_ANTI : GIRAR)) return; }
    else if (a.x != j->atual.x && jogo_acao(j, a.x < j->atual.x ? ESQUERDA : DIREITA)) return;
    jogo_acao(j, DERRUBAR);
}
