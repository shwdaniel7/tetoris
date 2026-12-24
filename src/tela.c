#define _DEFAULT_SOURCE
#include "tela.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

typedef struct { char s[5]; uint8_t estilo; uint32_t cor, fundo; } Celula;
int tela_l, tela_a;
static Celula *agora, *antes;
static struct termios original;
static volatile sig_atomic_t aberta;
static char *saida;
static size_t n_saida, cap_saida;

static void manda(const char *s, size_t n) {
    while (n) { ssize_t k = write(1, s, n); if (k <= 0) return; s += k; n -= k; }
}

void tela_abre(void) {
    tcgetattr(0, &original);
    struct termios t = original;
    cfmakeraw(&t);
    t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0;
    tcsetattr(0, TCSAFLUSH, &t);
    aberta = 1;
    // tela alternativa, sem cursor, aviso de foco e teclado do kitty (avisa quando a tecla e solta)
    static const char s[] = "\033[?1049h\033[?25l\033[?1004h\033[>11u\033[?u";
    manda(s, sizeof s - 1);
    tela_mede();
}

void tela_fecha(void) {
    if (!aberta) return;
    aberta = 0;
    static const char s[] = "\033[<u\033[?1004l\033[0m\033[?25h\033[?1049l";
    manda(s, sizeof s - 1);
    tcsetattr(0, TCSAFLUSH, &original);
}

void tela_mede(void) {
    struct winsize w = {0};
    ioctl(1, TIOCGWINSZ, &w);
    tela_l = w.ws_col ? w.ws_col : 80;
    tela_a = w.ws_row ? w.ws_row : 24;
    free(agora); free(antes);
    agora = calloc(tela_l * tela_a, sizeof *agora);
    antes = calloc(tela_l * tela_a, sizeof *antes);
    if (!agora || !antes) { tela_fecha(); exit(1); }
}

void tela_limpa(uint32_t fundo) {
    for (int i = 0; i < tela_l * tela_a; i++) agora[i] = (Celula){" ", 0, fundo, fundo};
}

static Celula *cel(int x, int y) {
    return x < 0 || y < 0 || x >= tela_l || y >= tela_a ? NULL : &agora[y * tela_l + x];
}

int tela_txt(int x, int y, uint32_t cor, int estilo, const char *s) {
    int n = 0;
    while (*s) {
        int b = 1;
        while ((s[b] & 0xC0) == 0x80 && b < 4) b++;
        Celula *c = cel(x + n, y);
        if (c) { memset(c->s, 0, 5); memcpy(c->s, s, b); c->cor = cor; c->estilo = estilo; }
        s += b; n++;
    }
    return n;
}

void tela_fundo(int x, int y, int l, int a, uint32_t cor) {
    for (int i = y; i < y + a; i++) for (int k = x; k < x + l; k++) {
        Celula *c = cel(k, i);
        if (c) *c = (Celula){" ", 0, cor, cor};
    }
}

void tela_pixel(int x, int y2, uint32_t cor) {
    Celula *c = y2 < 0 ? NULL : cel(x, y2 / 2);
    if (!c) return;
    if (strcmp(c->s, "▀")) { memset(c->s, 0, 5); memcpy(c->s, "▀", 3); c->cor = c->fundo; c->estilo = 0; }
    if (y2 % 2) c->fundo = cor; else c->cor = cor;
}

static void poe(const char *s, size_t n) {
    if (n_saida + n > cap_saida) {
        cap_saida = (n_saida + n) * 2;
        saida = realloc(saida, cap_saida);
        if (!saida) { tela_fecha(); exit(1); }
    }
    memcpy(saida + n_saida, s, n);
    n_saida += n;
}

void tela_mostra(void) {
    char b[96];
    uint32_t cor = 0xFFFFFFFF, fundo = 0xFFFFFFFF;
    int estilo = -1;
    n_saida = 0;
    for (int y = 0; y < tela_a; y++) {
        int cursor = -1;
        for (int x = 0; x < tela_l; x++) {
            Celula *c = &agora[y * tela_l + x], *v = &antes[y * tela_l + x];
            if (!strcmp(c->s, v->s) && c->cor == v->cor && c->fundo == v->fundo && c->estilo == v->estilo) continue;
            if (!n_saida) poe("\033[?2026h", 8); // o terminal so desenha quando o quadro estiver completo
            if (cursor != x) poe(b, sprintf(b, "\033[%d;%dH", y + 1, x + 1));
            if (c->estilo != estilo) { estilo = c->estilo; poe(b, sprintf(b, "\033[%dm", estilo & NEGRITO ? 1 : 22)); }
            if (c->cor != cor) { cor = c->cor; poe(b, sprintf(b, "\033[38;2;%d;%d;%dm", cor >> 16, cor >> 8 & 255, cor & 255)); }
            if (c->fundo != fundo) { fundo = c->fundo; poe(b, sprintf(b, "\033[48;2;%d;%d;%dm", fundo >> 16, fundo >> 8 & 255, fundo & 255)); }
            poe(c->s, strlen(c->s));
            cursor = x + 1;
            *v = *c;
        }
    }
    if (n_saida) { poe("\033[?2026l", 8); manda(saida, n_saida); }
}

uint32_t mistura(uint32_t a, uint32_t b, double t) {
    uint32_t r = 0;
    for (int d = 0; d <= 16; d += 8) {
        int x = a >> d & 255, y = b >> d & 255;
        r |= (uint32_t)(x + (y - x) * t + 0.5) << d;
    }
    return r;
}
