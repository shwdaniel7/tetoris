#include "jogo.h"
#include <math.h>
#include <string.h>

static const double TRAVA = 0.5, ANIMACAO = 0.13;
enum { MAX_ADIAMENTOS = 15 };

static const int8_t FORMA[8][4][2] = {
    [I] = {{0, 1}, {1, 1}, {2, 1}, {3, 1}}, [O] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
    [T] = {{1, 0}, {0, 1}, {1, 1}, {2, 1}}, [S] = {{1, 0}, {2, 0}, {0, 1}, {1, 1}},
    [Z] = {{0, 0}, {1, 0}, {1, 1}, {2, 1}}, [J] = {{0, 0}, {0, 1}, {1, 1}, {2, 1}},
    [L] = {{2, 0}, {0, 1}, {1, 1}, {2, 1}},
};
static const int LADO[8] = {0, 4, 2, 3, 3, 3, 3, 3};

// Correcoes de giro do SRS (y para cima). Linha: rotacao de saida * 2 + (1 se anti-horario)
static const int8_t CHUTE[8][5][2] = {
    {{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}}, {{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}},
    {{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}},     {{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}},
    {{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}},    {{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}},
    {{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}},  {{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}},
};
static const int8_t CHUTE_I[8][5][2] = {
    {{0, 0}, {-2, 0}, {1, 0}, {-2, -1}, {1, 2}}, {{0, 0}, {-1, 0}, {2, 0}, {-1, 2}, {2, -1}},
    {{0, 0}, {-1, 0}, {2, 0}, {-1, 2}, {2, -1}}, {{0, 0}, {2, 0}, {-1, 0}, {2, 1}, {-1, -2}},
    {{0, 0}, {2, 0}, {-1, 0}, {2, 1}, {-1, -2}}, {{0, 0}, {1, 0}, {-2, 0}, {1, -2}, {-2, 1}},
    {{0, 0}, {1, 0}, {-2, 0}, {1, -2}, {-2, 1}}, {{0, 0}, {-2, 0}, {1, 0}, {-2, -1}, {1, 2}},
};
static const int8_t CHUTE_180[5][2] = {{0, 0}, {0, 1}, {1, 0}, {-1, 0}, {0, -1}};

void peca_celulas(Peca p, int cel[4][2]) {
    int n = LADO[p.tipo];
    for (int i = 0; i < 4; i++) {
        int x = FORMA[p.tipo][i][0], y = FORMA[p.tipo][i][1];
        for (int r = 0; r < p.rot; r++) { int t = x; x = n - 1 - y; y = t; }
        cel[i][0] = p.x + x;
        cel[i][1] = p.y + y;
    }
}

static bool ocupado(const Jogo *j, int x, int y) {
    return x < 0 || x >= COLS || y < 0 || y >= LINS || j->campo[y][x];
}

bool jogo_cabe(const Jogo *j, Peca p) {
    int c[4][2];
    peca_celulas(p, c);
    for (int i = 0; i < 4; i++) if (ocupado(j, c[i][0], c[i][1])) return false;
    return true;
}

Peca jogo_sombra(const Jogo *j) {
    Peca p = j->atual;
    while (p.y++, jogo_cabe(j, p)) {}
    p.y--;
    return p;
}

int jogo_altura(const Jogo *j) {
    for (int y = 0; y < LINS; y++)
        for (int x = 0; x < COLS; x++) if (j->campo[y][x]) return LINS - y;
    return 0;
}

static uint64_t sorteia(Jogo *j) { // xorshift64*
    j->sorte ^= j->sorte >> 12; j->sorte ^= j->sorte << 25; j->sorte ^= j->sorte >> 27;
    return (j->sorte * 0x2545F4914F6CDD1DULL) >> 32;
}

static int tira_da_fila(Jogo *j) {
    int p = j->fila[0];
    if (p) memmove(j->fila, j->fila + 1, sizeof(int) * --j->n_fila);
    if (j->n_fila < 7) {
        int *saco = j->fila + j->n_fila;
        for (int i = 0; i < 7; i++) saco[i] = I + i;
        for (int i = 6; i > 0; i--) { int k = sorteia(j) % (i + 1), t = saco[i]; saco[i] = saco[k]; saco[k] = t; }
        j->n_fila += 7;
    }
    return p ? p : tira_da_fila(j);
}

static double tempo_queda(const Jogo *j) {
    int n = j->nivel < 20 ? j->nivel - 1 : 19;
    return pow(0.8 - n * 0.007, n);
}

static void coloca(Jogo *j, int tipo) {
    j->atual = (Peca){tipo, 0, tipo == O ? 4 : 3, ESCONDIDAS - 2};
    j->queda = tempo_queda(j);
    j->chao = TRAVA;
    j->adiamentos = 0;
    j->girou = false;
    if (!jogo_cabe(j, j->atual)) { j->fim = true; return; }
    Peca p = j->atual;
    p.y++;
    if (jogo_cabe(j, p)) j->atual = p;
}

static void proxima(Jogo *j) {
    j->ja_guardou = false;
    coloca(j, tira_da_fila(j));
    int a = j->espera;
    j->espera = -1;
    if (a >= 0) jogo_acao(j, a);
}

void jogo_novo(Jogo *j, Modo m, uint64_t semente) {
    memset(j, 0, sizeof *j);
    j->modo = m;
    j->sorte = semente ? semente : 1;
    j->nivel = 1;
    j->combo = j->espera = -1;
    proxima(j);
}

static int tspin(const Jogo *j) {
    if (j->atual.tipo != T || !j->girou) return 0;
    static const int8_t canto[4][2] = {{0, 0}, {2, 0}, {2, 2}, {0, 2}}; // em volta, a partir do lado da ponta
    int frente = 0, tras = 0;
    for (int i = 0; i < 4; i++) {
        const int8_t *c = canto[(i + j->atual.rot) % 4];
        if (ocupado(j, j->atual.x + c[0], j->atual.y + c[1])) { if (i < 2) frente++; else tras++; }
    }
    if (frente + tras < 3) return 0;
    return frente == 2 || j->chute == 4 ? 2 : 1;
}

static void trava(Jogo *j) {
    int ts = tspin(j), c[4][2], n = 0;
    bool visivel = false;
    peca_celulas(j->atual, c);
    for (int i = 0; i < 4; i++) {
        j->campo[c[i][1]][c[i][0]] = j->atual.tipo;
        if (c[i][1] >= ESCONDIDAS) visivel = true;
    }
    bool vazio = true;
    for (int y = 0; y < LINS; y++) {
        int q = 0;
        for (int x = 0; x < COLS; x++) q += j->campo[y][x] != 0;
        j->cheia[y] = q == COLS;
        n += j->cheia[y];
        if (q && q < COLS) vazio = false;
    }
    static const int normal[] = {0, 100, 300, 500, 800}, mini[] = {100, 200, 400, 400}, cheio[] = {400, 800, 1200, 1600},
                     tudo[] = {0, 800, 1200, 1800, 2000};
    long p = ts == 2 ? cheio[n] : ts == 1 ? mini[n] : normal[n];
    j->ev_seguida = false;
    if (n) {
        bool dificil = n == 4 || ts;
        if (dificil && j->seguida) { p += p / 2; j->ev_seguida = true; }
        j->seguida = dificil;
        if (++j->combo > 0) p += 50 * j->combo;
        if (vazio) p += tudo[n];
    } else j->combo = -1;
    p *= j->nivel;
    j->pontos += p;
    j->ev++;
    j->ev_linhas = n; j->ev_tspin = ts; j->ev_pontos = p; j->ev_limpou_tudo = n && vazio;
    if (!visivel && !n) { j->fim = true; return; }
    if (n) j->limpando = ANIMACAO; else proxima(j);
}

static void apaga_linhas(Jogo *j) {
    int para = LINS - 1, n = 0;
    for (int y = LINS - 1; y >= 0; y--) {
        if (j->cheia[y]) { n++; continue; }
        if (para != y) memcpy(j->campo[para], j->campo[y], COLS);
        para--;
    }
    while (para >= 0) memset(j->campo[para--], 0, COLS);
    memset(j->cheia, 0, sizeof j->cheia);
    j->linhas += n;
    if (j->modo == MARATONA) j->nivel = 1 + j->linhas / 10;
    if (j->modo == LINHAS_40 && j->linhas >= 40) { j->fim = j->venceu = true; return; }
    proxima(j);
}

static bool no_chao(const Jogo *j) {
    Peca p = j->atual;
    p.y++;
    return !jogo_cabe(j, p);
}

static void mexeu(Jogo *j, bool giro) { // mexer no chao da mais tempo, com limite
    j->girou = giro;
    if (j->chao < TRAVA && j->adiamentos < MAX_ADIAMENTOS) { j->chao = TRAVA; j->adiamentos++; }
}

static bool gira(Jogo *j, int quanto) {
    if (j->atual.tipo == O) return false;
    const int8_t (*k)[2] = quanto == 2 ? CHUTE_180
                         : (j->atual.tipo == I ? CHUTE_I : CHUTE)[j->atual.rot * 2 + (quanto == 3)];
    for (int i = 0; i < 5; i++) {
        Peca p = j->atual;
        p.rot = (p.rot + quanto) % 4;
        p.x += k[i][0];
        p.y -= k[i][1];
        if (jogo_cabe(j, p)) { j->atual = p; j->chute = quanto == 2 ? 0 : i; mexeu(j, true); return true; }
    }
    return false;
}

bool jogo_acao(Jogo *j, Acao a) {
    if (j->fim) return false;
    if (j->limpando > 0) { if (a == GUARDAR || (a >= GIRAR && a <= GIRAR_180)) j->espera = a; return false; }
    Peca p = j->atual;
    switch (a) {
    case ESQUERDA: case DIREITA:
        p.x += a == ESQUERDA ? -1 : 1;
        if (!jogo_cabe(j, p)) return false;
        j->atual = p;
        mexeu(j, false);
        return true;
    case DESCER:
        p.y++;
        if (!jogo_cabe(j, p)) return false;
        j->atual = p; j->pontos++; j->queda = tempo_queda(j); j->girou = false;
        return true;
    case GIRAR: return gira(j, 1);
    case GIRAR_ANTI: return gira(j, 3);
    case GIRAR_180: return gira(j, 2);
    case DERRUBAR:
        p = jogo_sombra(j);
        if (p.y != j->atual.y) j->girou = false;
        j->pontos += 2 * (p.y - j->atual.y);
        j->atual = p;
        trava(j);
        return true;
    case GUARDAR: {
        if (j->ja_guardou) return false;
        int antes = j->guardada;
        j->guardada = j->atual.tipo;
        coloca(j, antes ? antes : tira_da_fila(j));
        j->ja_guardou = true;
        return true;
    }
    }
    return false;
}

void jogo_passo(Jogo *j, double dt) {
    if (j->fim) return;
    j->tempo += dt;
    if (j->modo == MINUTOS_2 && j->tempo >= 120) { j->tempo = 120; j->fim = j->venceu = true; return; }
    if (j->limpando > 0) {
        if ((j->limpando -= dt) <= 0) { j->limpando = 0; apaga_linhas(j); }
        return;
    }
    if (no_chao(j)) {
        if ((j->chao -= dt) <= 0) trava(j);
        return;
    }
    j->queda -= dt;
    while (j->queda <= 0 && !no_chao(j)) { j->atual.y++; j->girou = false; j->queda += tempo_queda(j); }
}
