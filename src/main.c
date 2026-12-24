// tetoris: Tetris de terminal com a Kasane Teto torcendo do lado
#define _DEFAULT_SOURCE
#include "jogo.h"
#include "robo.h"
#include "sprites.h"
#include "tela.h"
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define VERSAO "1.0"
enum { FUNDO = 0x12121A, POCO = 0x0B0B10, POCO2 = 0x0F0F16, OSSO = 0xD8D0D4, CINZA = 0x948697, APAGADO = 0x4A4250,
       VERMELHO = 0xD9201F, OURO = 0xD6B978, PRETO = 0x0B0B10 };
static const uint32_t COR[8] = {0, 0xE9E1E4, 0xD6B257, 0xD9201F, 0x7FA06A, 0xE56A9B, 0x5F7FA8, 0xE07A3F};
enum { LARG = 69, ALT = 22 };
enum { DAS_MS = 150, ARR_MS = 30, DESCE_MS = 28 };

static bool pt = true;
#define TR(p, e) (pt ? (p) : (e))
static const char *nome_modo(int m) {
    return m == MARATONA ? TR("maratona", "marathon") : m == LINHAS_40 ? TR("40 linhas", "40 lines") : TR("2 minutos", "2 minutes");
}

static double agora_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

// ---- recordes: pontos, ou milissegundos no modo 40 linhas ----
static long recorde[N_MODOS];
static bool caminho(char *b, size_t n, bool cria) {
    const char *x = getenv("XDG_DATA_HOME"), *h = getenv("HOME");
    char d[3072];
    int k = x && *x ? snprintf(d, sizeof d, "%s/tetoris", x) : snprintf(d, sizeof d, "%s/.local/share/tetoris", h ? h : ".");
    if (k < 0 || k >= (int)sizeof d) return false;
    if (cria) for (char *p = d + 1; ; p++) if (*p == '/' || !*p) { char c = *p; *p = 0; mkdir(d, 0755); *p = c; if (!c) break; }
    return snprintf(b, n, "%s/recordes", d) < (int)n;
}
static void le_recordes(void) {
    char c[4096];
    if (!caminho(c, sizeof c, false)) return;
    FILE *f = fopen(c, "r");
    if (!f) return;
    for (int i = 0; i < N_MODOS; i++) if (fscanf(f, "%ld", &recorde[i]) != 1 || recorde[i] < 0) recorde[i] = 0;
    fclose(f);
}
static void grava_recordes(void) {
    char c[4096], t[4200];
    if (!caminho(c, sizeof c, true)) return;
    snprintf(t, sizeof t, "%s.novo", c);
    FILE *f = fopen(t, "w");
    if (!f) return;
    for (int i = 0; i < N_MODOS; i++) fprintf(f, "%ld\n", recorde[i]);
    if (fclose(f) == 0) rename(t, c);
}

// ---- teclado ----
enum { T_ESQ = 256, T_DIR, T_CIMA, T_BAIXO, T_SHIFT, T_FOCO, T_SEM_FOCO, T_NADA };
typedef struct { int tecla; bool ctrl, repete, solta; } Tecla;
static bool solta_ok;                  // o terminal avisa quando a tecla e solta
static unsigned char ent[512];
static int n_ent;

static bool le_tecla(Tecla *t) {
    *t = (Tecla){T_NADA, false, false, false};
    if (!n_ent) return false;
    int usa = 1;
    if (ent[0] == 27 && n_ent > 1 && (ent[1] == '[' || ent[1] == 'O')) {
        int i = 2, par[3][3] = {{0}}, a = 0, b = 0;
        bool priv = false;
        for (; i < n_ent && !(ent[i] >= 0x40 && ent[i] <= 0x7E); i++) {
            if (ent[i] == '?') priv = true;
            else if (ent[i] == ';') { a++; b = 0; }
            else if (ent[i] == ':') b++;
            else if (ent[i] >= '0' && ent[i] <= '9' && a < 3 && b < 3 && par[a][b] < 1000000) par[a][b] = par[a][b] * 10 + ent[i] - '0';
        }
        if (i == n_ent) { if (n_ent < 64) return false; n_ent = 0; return false; } // sequencia incompleta
        usa = i + 1;
        int mod = par[1][0] ? par[1][0] - 1 : 0;
        t->ctrl = mod & 4;
        t->repete = par[1][1] == 2;
        t->solta = par[1][1] == 3;
        switch (ent[i]) {
        case 'A': t->tecla = T_CIMA; break;
        case 'B': t->tecla = T_BAIXO; break;
        case 'C': t->tecla = T_DIR; break;
        case 'D': t->tecla = T_ESQ; break;
        case 'I': t->tecla = T_FOCO; break;
        case 'O': t->tecla = T_SEM_FOCO; break;
        case 'u':
            if (priv) { solta_ok = par[0][0] & 2; break; }
            t->tecla = par[0][0] == 57441 || par[0][0] == 57447 ? T_SHIFT : par[0][0] == 57414 ? 13 : par[0][0] < 256 ? par[0][0] : T_NADA;
        }
    } else if (ent[0] < 27 && ent[0] != 13 && ent[0] != 10 && ent[0] != 9) { t->tecla = ent[0] + 96; t->ctrl = true; }
    else t->tecla = ent[0];
    if (t->tecla == 10) t->tecla = 13;
    if (t->tecla >= 'A' && t->tecla <= 'Z') t->tecla += 32;
    n_ent -= usa;
    memmove(ent, ent + usa, n_ent);
    return true;
}

// ---- a Teto ----
static const uint8_t *cara = sp_idle;
static double cara_ate, prox_pisca, pula_ate;
static bool natal;
static void reage(const uint8_t *c, double dur, bool pula) { double t = agora_s(); cara = c; cara_ate = t + dur; pula_ate = pula ? t + dur : 0; }
static void teto(int x, int y, const uint8_t *normal, double t) {
    const uint8_t *s = t < cara_ate ? cara : normal;
    if (s == sp_eat && (int)(t * 5) % 2) s = sp_chew;
    if (s == sp_idle) {
        if (t > prox_pisca + 0.13) prox_pisca = t + 2 + rand() % 4;
        else if (t > prox_pisca) s = sp_blink;
    }
    int dy = t < pula_ate && (int)(t * 8) % 2 ? 0 : 1;
    for (int k = 0; k < (natal ? 2 : 1); k++) {
        const uint8_t *q = k ? sp_gorro : s;
        for (int i = 0; i < SP_A; i++) for (int j = 0; j < SP_L; j++)
            if (q[i * SP_L + j]) tela_pixel(x + j, y * 2 + i + dy, sp_cor[q[i * SP_L + j]]);
    }
}

// ---- desenho ----
static void bloco(int x, int y, uint32_t c) {
    tela_fundo(x, y, 2, 1, c);
    tela_txt(x, y, mistura(c, 0xFFFFFF, 0.38), 0, "▔▔");
}
static void amostra(int x, int y, int tipo, bool apagada) { // peca parada, 8 colunas por 2 linhas
    if (!tipo) return;
    int c[4][2];
    peca_celulas((Peca){tipo, 0, 0, tipo == I ? -1 : 0}, c);
    int off = tipo == O ? 2 : tipo == I ? 0 : 1;
    for (int i = 0; i < 4; i++) bloco(x + off + c[i][0] * 2, y + c[i][1], apagada ? mistura(COR[tipo], FUNDO, 0.7) : COR[tipo]);
}
static void centro(int x, int l, int y, uint32_t cor, int e, const char *s) {
    int n = 0;
    for (const char *p = s; *p; p++) n += (*p & 0xC0) != 0x80;
    tela_txt(x + (l - n) / 2, y, cor, e, s);
}
static void milhar(char *b, long v) {
    char s[24]; int n = sprintf(s, "%ld", v), k = 0;
    for (int i = 0; i < n; i++) { if (i && (n - i) % 3 == 0) b[k++] = pt ? '.' : ','; b[k++] = s[i]; }
    b[k] = 0;
}
static void relogio(char *b, long ms) { sprintf(b, "%ld:%02ld.%02ld", ms / 60000, ms / 1000 % 60, ms / 10 % 100); }
static void valor(char *b, int modo, long v) { if (!v) strcpy(b, "-"); else if (modo == LINHAS_40) relogio(b, v); else milhar(b, v); }

static char aviso1[48], aviso2[48];
static double aviso_ate, tranco_ate;

static void desenha_jogo(const Jogo *j, bool pausa, bool demo, bool novo, double t) {
    int x0 = (tela_l - LARG) / 2, y0 = (tela_a - ALT) / 2, xc = x0 + 16, xd = xc + 24;
    int altura = jogo_altura(j);
    bool perigo = altura > 14 && !j->fim;
    char b[64];

    // esquerda
    tela_txt(x0, y0, VERMELHO, NEGRITO, TR("guardada", "hold"));
    if (j->guardada) amostra(x0, y0 + 2, j->guardada, j->ja_guardou);
    else tela_txt(x0, y0 + 2, APAGADO, 0, TR("tecla c", "press c"));
    const char *rot[5]; char val[5][32]; int n = 0;
    rot[n] = TR("pontos", "score"); milhar(val[n++], j->pontos);
    if (j->modo == MARATONA) { rot[n] = TR("nível", "level"); sprintf(val[n++], "%d", j->nivel); }
    rot[n] = TR("linhas", "lines"); sprintf(val[n++], j->modo == LINHAS_40 ? "%d/40" : "%d", j->linhas);
    rot[n] = TR("tempo", "time"); relogio(val[n++], (long)((j->modo == MINUTOS_2 ? 120 - j->tempo : j->tempo) * 1000));
    rot[n] = TR("recorde", "best"); valor(val[n++], j->modo, recorde[j->modo]);
    for (int i = 0; i < n; i++) {
        bool pressa = j->modo == MINUTOS_2 && i == 2 && j->tempo > 110;
        tela_txt(x0, y0 + 6 + i * 3, CINZA, 0, rot[i]);
        tela_txt(x0, y0 + 7 + i * 3, pressa ? VERMELHO : OSSO, NEGRITO, val[i]);
    }
    if (demo) tela_txt(x0, y0 + 21, OURO, 0, "demo");

    // campo
    uint32_t borda = j->fim ? APAGADO : perigo && (int)(t * 3) % 2 ? OSSO : VERMELHO;
    for (int y = 0; y < VISIVEIS; y++) {
        tela_txt(xc, y0 + 1 + y, borda, 0, "│");
        tela_txt(xc + 21, y0 + 1 + y, borda, 0, "│");
        for (int x = 0; x < COLS; x++) tela_fundo(xc + 1 + x * 2, y0 + 1 + y, 2, 1, x % 2 ? POCO : POCO2);
    }
    for (int x = 1; x < 21; x++) { tela_txt(xc + x, y0, borda, 0, "─"); tela_txt(xc + x, y0 + 21, t < tranco_ate ? OSSO : borda, 0, "─"); }
    tela_txt(xc, y0, borda, 0, "┌"); tela_txt(xc + 21, y0, borda, 0, "┐");
    tela_txt(xc, y0 + 21, borda, 0, "└"); tela_txt(xc + 21, y0 + 21, borda, 0, "┘");
    if (!pausa) {
        for (int y = 0; y < VISIVEIS; y++) for (int x = 0; x < COLS; x++) {
            int v = j->campo[y + ESCONDIDAS][x];
            if (!v) continue;
            uint32_t cor = j->fim && !j->venceu ? mistura(COR[v], POCO, 0.65) : COR[v];
            if (j->cheia[y + ESCONDIDAS] && j->limpando > 0) { // a linha some do meio para as pontas
                double f = 1 - j->limpando / 0.13;
                int d = x < 5 ? 4 - x : x - 5;
                if (d < f * 5) continue;
                cor = 0xFFFFFF;
            }
            bloco(xc + 1 + x * 2, y0 + 1 + y, cor);
        }
        if (!j->fim && j->limpando <= 0) {
            int q[4][2];
            Peca s = jogo_sombra(j);
            peca_celulas(s, q);
            for (int i = 0; i < 4; i++) if (q[i][1] >= ESCONDIDAS) { // sombra: a peca transparente onde vai cair
                int px = xc + 1 + q[i][0] * 2, py = y0 + 1 + q[i][1] - ESCONDIDAS;
                uint32_t f = mistura(POCO, COR[s.tipo], 0.36);
                tela_fundo(px, py, 2, 1, f);
                tela_txt(px, py, mistura(POCO, COR[s.tipo], 0.7), 0, "▔▔");
            }
            peca_celulas(j->atual, q);
            for (int i = 0; i < 4; i++) if (q[i][1] >= ESCONDIDAS)
                bloco(xc + 1 + q[i][0] * 2, y0 + 1 + q[i][1] - ESCONDIDAS, mistura(COR[j->atual.tipo], POCO, j->chao < 0.5 ? (0.5 - j->chao) * 0.5 : 0));
        }
    }

    // direita
    tela_txt(xd, y0, VERMELHO, NEGRITO, TR("próximas", "next"));
    if (!pausa) for (int i = 0; i < 3; i++) amostra(xd + i * 10, y0 + 2, j->fila[i], false);
    if (t < aviso_ate) {
        centro(xd, SP_L, y0 + 4, OURO, NEGRITO, aviso1);
        centro(xd, SP_L, y0 + 5, OSSO, 0, aviso2);
    }
    teto(xd, y0 + 6, pausa ? sp_sleep : j->fim ? (j->venceu ? sp_cheer : sp_dizzy) : perigo ? sp_shock : sp_idle, t);
    // o rosto muda pouco num sprite tao pequeno, entao ela ganha uns sinais em volta
    if (pausa) for (int i = 0, n = (int)(t * 1.5) % 4; i < n; i++) tela_txt(xd + 25 + i, y0 + 8 - i, i == 2 ? OSSO : CINZA, NEGRITO, i == 2 ? "Z" : "z");
    else if (j->fim && !j->venceu) for (int i = 0; i < 3; i++) { // estrelas girando na cabeca
        static const int8_t volta[8][2] = {{5, 7}, {10, 6}, {15, 5}, {20, 6}, {24, 7}, {20, 6}, {15, 5}, {10, 6}};
        const int8_t *v = volta[((int)(t * 6) + i * 3) % 8];
        tela_txt(xd + v[0], y0 + v[1], OURO, 0, "✦");
    } else if (perigo && (int)(t * 3) % 2) tela_txt(xd + 26, y0 + 8, OURO, NEGRITO, "!!");

    // recado por cima do campo
    if (pausa || j->fim) {
        const char *tit = pausa ? TR("pausa", "paused") : j->venceu ? (j->modo == LINHAS_40 ? TR("40 linhas!", "40 lines!") : TR("tempo!", "time's up!")) : TR("fim de jogo", "game over");
        int yb = y0 + 6;
        tela_fundo(xc + 1, yb, 20, 9, FUNDO);
        tela_fundo(xc + 1, yb, 20, 1, VERMELHO);
        centro(xc + 1, 20, yb, PRETO, NEGRITO, tit);
        if (j->fim) {
            if (j->modo == LINHAS_40) { if (j->venceu) relogio(b, (long)(j->tempo * 1000)); else sprintf(b, "%d/40", j->linhas); }
            else milhar(b, j->pontos);
            centro(xc + 1, 20, yb + 2, OSSO, NEGRITO, b);
            if (novo) centro(xc + 1, 20, yb + 3, OURO, NEGRITO, TR("novo recorde!", "new best!"));
            centro(xc + 1, 20, yb + 5, CINZA, 0, TR("enter  de novo", "enter  again"));
        } else {
            centro(xc + 1, 20, yb + 2, CINZA, 0, TR("p  continuar", "p  resume"));
            centro(xc + 1, 20, yb + 4, CINZA, 0, TR("r  recomeçar", "r  restart"));
        }
        centro(xc + 1, 20, yb + 6, CINZA, 0, TR("m  menu", "m  menu"));
        centro(xc + 1, 20, yb + 7, CINZA, 0, TR("q  sair", "q  quit"));
    }
}

static const char *LETRA[7][5] = { // T E T O R I S
    {"###", ".#.", ".#.", ".#.", ".#."}, {"###", "#..", "##.", "#..", "###"}, {"###", ".#.", ".#.", ".#.", ".#."},
    {"###", "#.#", "#.#", "#.#", "###"}, {"##.", "#.#", "##.", "#.#", "#.#"}, {"###", ".#.", ".#.", ".#.", "###"}, {"###", "#..", "###", "..#", "###"}};

static void desenha_menu(int sel, double t) {
    int x0 = (tela_l - LARG) / 2, y0 = (tela_a - ALT) / 2;
    for (int k = 0; k < 7; k++) for (int y = 0; y < 5; y++) for (int x = 0; x < 3; x++)
        if (LETRA[k][y][x] == '#') { // cada letra com a cor de uma peca
            uint32_t c = k == 0 || k == 2 ? COR[T] : k == 4 ? COR[Z] : OSSO;
            tela_pixel(x0 + k * 5 + x, y0 * 2 + 2 + y, c);
        }
    for (int i = 0; i < N_MODOS; i++) {
        char v[32];
        valor(v, i, recorde[i]);
        if (i == sel) tela_fundo(x0, y0 + 6 + i, 33, 1, VERMELHO);
        tela_txt(x0 + 1, y0 + 6 + i, i == sel ? PRETO : OSSO, i == sel ? NEGRITO : 0, nome_modo(i));
        tela_txt(x0 + 32 - (int)strlen(v), y0 + 6 + i, i == sel ? PRETO : CINZA, 0, v);
    }
    static const char *obj[N_MODOS][2] = {
        {"sem fim, cada vez mais rápido", "endless, faster and faster"},
        {"limpe 40 linhas no menor tempo", "clear 40 lines as fast as you can"},
        {"o máximo de pontos em 2 minutos", "as many points as you can"}};
    tela_txt(x0 + 1, y0 + 10, CINZA, 0, obj[sel][!pt]);
    const char *aj[][2] = {
        {TR("← →", "← →"), TR("mover", "move")}, {"↓", TR("descer", "soft drop")}, {TR("espaço", "space"), TR("derrubar", "hard drop")},
        {"↑ x  z", TR("girar, girar ao contrario", "rotate right, left")}, {"a", TR("meia volta", "rotate 180")},
        {"c shift", TR("guardar a peça", "hold")}, {"p r q", TR("pausa, recomeçar, sair", "pause, restart, quit")}};
    for (int i = 0; i < 7; i++) {
        tela_txt(x0 + 1, y0 + 13 + i, OURO, 0, aj[i][0]);
        tela_txt(x0 + 10, y0 + 13 + i, OSSO, 0, aj[i][1]);
    }
    tela_txt(x0 + 1, y0 + 21, CINZA, 0, TR("setas escolhem, enter joga", "arrows choose, enter plays"));
    teto(x0 + 40, y0 + 4, sp_idle, t);
}

static void avisa(const Jogo *j) { // o que a tela e a Teto fazem depois de cada peca
    static const char *lp[] = {"", "simples", "dupla", "tripla", "TETORIS!"}, *le[] = {"", "single", "double", "triple", "TETORIS!"};
    int n = j->ev_linhas;
    if (!n && !j->ev_tspin) return;
    const char *q = pt ? lp[n] : le[n];
    if (j->ev_limpou_tudo) snprintf(aviso1, sizeof aviso1, "%s", TR("CAMPO LIMPO!", "PERFECT CLEAR!"));
    else if (j->ev_tspin) snprintf(aviso1, sizeof aviso1, "T-SPIN%s%s%s", j->ev_tspin == 1 ? " MINI" : "", n ? " " : "", q);
    else snprintf(aviso1, sizeof aviso1, "%s", q);
    char p[32];
    milhar(p, j->ev_pontos);
    int k = snprintf(aviso2, sizeof aviso2, "+%s", p);
    if (j->combo > 0 && n) k += snprintf(aviso2 + k, sizeof aviso2 - k, "  combo %d", j->combo);
    if (j->ev_seguida) snprintf(aviso2 + k, sizeof aviso2 - k, "  x1%s5", pt ? "," : ".");
    aviso_ate = agora_s() + (n == 4 || j->ev_tspin ? 2 : 1.2);
    if (j->ev_limpou_tudo || n == 4) reage(sp_cheer, 1.8, true);
    else if (j->ev_tspin == 2 && n) reage(sp_eat, 1.8, false);
    else if (n) reage(sp_happy, 0.8, n > 1 || j->combo > 1);
}

static volatile sig_atomic_t mudou, sair;
static void sinal(int s) { if (s == SIGWINCH) mudou = 1; else sair = 1; }

int main(int argc, char **argv) {
    const char *l = getenv("LC_ALL");
    if (!l || !*l) l = getenv("LC_MESSAGES");
    if (!l || !*l) l = getenv("LANG");
    pt = l && !strncmp(l, "pt", 2);
    int modo = 0;
    bool demo = false, direto = false;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--pt")) pt = true;
        else if (!strcmp(a, "--en")) pt = false;
        else if (!strcmp(a, "--demo")) demo = direto = true;
        else if (!strcmp(a, "maratona") || !strcmp(a, "marathon")) { modo = MARATONA; direto = true; }
        else if (!strcmp(a, "40")) { modo = LINHAS_40; direto = true; }
        else if (!strcmp(a, "2min")) { modo = MINUTOS_2; direto = true; }
        else if (!strcmp(a, "--version") || !strcmp(a, "--versao")) { puts("tetoris " VERSAO); return 0; }
        else {
            bool ok = !strcmp(a, "--help") || !strcmp(a, "--ajuda") || !strcmp(a, "-h");
            fputs(TR("uso: tetoris [maratona | 40 | 2min] [--demo] [--pt | --en]\n", "usage: tetoris [marathon | 40 | 2min] [--demo] [--pt | --en]\n"), ok ? stdout : stderr);
            return ok ? 0 : 2;
        }
    }
    if (!isatty(0) || !isatty(1)) { fputs(TR("tetoris precisa de um terminal\n", "tetoris needs a terminal\n"), stderr); return 1; }
    time_t hoje = time(NULL);
    struct tm *d = localtime(&hoje);
    natal = d && d->tm_mon == 11 && (d->tm_mday == 24 || d->tm_mday == 25);
    srand((unsigned)hoje);
    le_recordes();

    struct sigaction sa = {.sa_handler = sinal};
    sigaction(SIGWINCH, &sa, NULL); sigaction(SIGTERM, &sa, NULL); sigaction(SIGHUP, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    tela_abre();
    atexit(tela_fecha);

    Jogo j;
    bool menu = !direto, pausa = false, novo = false, contou = false, desce = false;
    int lado = 0, ev = 0;                 // lado: -1, 0, 1 enquanto a seta esta apertada
    bool seg_esq = false, seg_dir = false;
    double t = agora_s(), prox_lado = 0, prox_desce = 0, prox_robo = 0, fim_em = 0;
#define COMECA() (jogo_novo(&j, modo, ((uint64_t)time(NULL) << 20) ^ (uint64_t)(agora_s() * 1e6) ^ (uint64_t)getpid()), \
                  menu = pausa = novo = contou = desce = seg_esq = seg_dir = false, lado = ev = 0, aviso_ate = cara_ate = 0)
    COMECA();
    menu = !direto;

    while (!sair) {
        // jogando: 60 quadros por segundo. Parado: quase nada, para poupar bateria
        bool jogando = !menu && !pausa && !j.fim;
        struct pollfd pf = {0, POLLIN, 0};
        int r = poll(&pf, 1, jogando ? 16 : agora_s() < cara_ate ? 60 : 130);
        if (r < 0 && errno != EINTR) break;
        if (r > 0) {
            if (pf.revents & (POLLHUP | POLLERR)) break;
            ssize_t k = read(0, ent + n_ent, sizeof ent - n_ent);
            if (k > 0) n_ent += k;
        }
        if (mudou) { mudou = 0; tela_mede(); }
        double antes = t;
        t = agora_s();
        double dt = t - antes > 0.1 ? 0.1 : t - antes;

        for (Tecla k; le_tecla(&k); ) {
            int c = k.tecla;
            if (c == T_ESQ) seg_esq = !k.solta;
            if (c == T_DIR) seg_dir = !k.solta;
            if (c == T_BAIXO && k.solta) desce = false;
            if ((c == T_ESQ || c == T_DIR) && k.solta) { int n = seg_esq ? -1 : seg_dir ? 1 : 0; if (n != lado) { lado = n; prox_lado = t + DAS_MS / 1e3; } }
            if (k.solta || c == T_NADA || c == T_FOCO) continue;
            if (k.ctrl) { if (c == 'c') sair = 1; continue; }
            if (c == T_SEM_FOCO) { if (jogando && !demo) pausa = true; seg_esq = seg_dir = desce = false; lado = 0; continue; }
            if (menu) {
                if (c == 'q' || c == 27) sair = 1;
                else if (c == T_CIMA || c == 'k') modo = (modo + N_MODOS - 1) % N_MODOS;
                else if (c == T_BAIXO || c == 'j') modo = (modo + 1) % N_MODOS;
                else if ((c == 13 || c == ' ') && !k.repete) { COMECA(); }
                continue;
            }
            if (demo) { sair = 1; continue; }
            if (k.repete && solta_ok) continue; // a repeticao das setas e por nossa conta
            if (c == 'q') sair = 1;
            else if (c == 'r') { COMECA(); }
            else if (j.fim) { // espera um pouco, para o espaco do jogo nao pular o resultado
                if (t - fim_em < 0.6) continue;
                if (c == 13 || c == ' ') { COMECA(); } else if (c == 'm' || c == 27) menu = true;
            }
            else if (c == 'p' || c == 27) pausa = !pausa;
            else if (pausa) { if (c == 'm') menu = true; else if (c == 13) pausa = false; }
            else switch (c) {
                case T_ESQ: case T_DIR:
                    jogo_acao(&j, c == T_ESQ ? ESQUERDA : DIREITA);
                    if (solta_ok) { lado = c == T_ESQ ? -1 : 1; prox_lado = t + DAS_MS / 1e3; }
                    break;
                case T_BAIXO: jogo_acao(&j, DESCER); if (solta_ok) { desce = true; prox_desce = t + DESCE_MS / 1e3; } break;
                case T_CIMA: case 'x': jogo_acao(&j, GIRAR); break;
                case 'z': jogo_acao(&j, GIRAR_ANTI); break;
                case 'a': jogo_acao(&j, GIRAR_180); break;
                case ' ': if (j.limpando <= 0 && jogo_acao(&j, DERRUBAR)) tranco_ate = t + 0.06; break;
                case 'c': case T_SHIFT: if (jogo_acao(&j, GUARDAR) && t > cara_ate) reage(sp_wink, 0.5, false); break;
            }
        }
        if (n_ent == 1 && ent[0] == 27) n_ent = 0;

        bool cabe = tela_l >= LARG && tela_a >= ALT;
        if (!menu && !pausa && !j.fim && cabe) {
            if (lado) while (t >= prox_lado) { jogo_acao(&j, lado < 0 ? ESQUERDA : DIREITA); prox_lado += ARR_MS / 1e3; }
            if (desce) while (t >= prox_desce) { jogo_acao(&j, DESCER); prox_desce += DESCE_MS / 1e3; }
            if (demo && t >= prox_robo) { robo_joga(&j); prox_robo = t + 0.07; }
            jogo_passo(&j, dt);
        }
        if (j.ev != ev) { ev = j.ev; avisa(&j); }
        if (j.fim && !contou) {
            contou = true;
            fim_em = t;
            long v = modo == LINHAS_40 ? (long)(j.tempo * 1000) : j.pontos;
            bool vale = modo == LINHAS_40 ? j.venceu && (!recorde[modo] || v < recorde[modo]) : v > recorde[modo];
            if (vale && !demo) { novo = true; recorde[modo] = v; grava_recordes(); }
            cara_ate = 0;
            if (demo) sair = 1;
        }

        tela_limpa(FUNDO);
        if (!cabe) {
            if (!menu && !j.fim && !demo && j.tempo > 1) pausa = true; // no comeco a janela ainda pode estar abrindo
            char b[64];
            snprintf(b, sizeof b, TR("aumente a janela: %dx%d", "make the window bigger: %dx%d"), LARG, ALT);
            centro(0, tela_l, tela_a / 2, OSSO, 0, b);
        } else if (menu) desenha_menu(modo, t);
        else desenha_jogo(&j, pausa, demo, novo, t);
        tela_mostra();
    }
    return 0;
}
