// Regras do tetoris, sem nada de tela
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { COLS = 10, LINS = 26, ESCONDIDAS = 6, VISIVEIS = LINS - ESCONDIDAS, PROXIMAS = 5 };
enum { VAZIO, I, O, T, S, Z, J, L };
typedef enum { ESQUERDA, DIREITA, DESCER, GIRAR, GIRAR_ANTI, GIRAR_180, DERRUBAR, GUARDAR } Acao;
typedef enum { MARATONA, LINHAS_40, MINUTOS_2, N_MODOS } Modo;

typedef struct { int tipo, rot, x, y; } Peca;

typedef struct {
    Modo modo;
    uint8_t campo[LINS][COLS];
    Peca atual;
    int guardada;                  // VAZIO se ainda nao guardou
    bool ja_guardou;               // so uma troca por peca
    int fila[14], n_fila;          // sacos de 7 pecas embaralhadas
    uint64_t sorte;
    long pontos;
    int linhas, nivel, combo;      // combo = -1 sem sequencia
    bool seguida;                  // back-to-back
    double tempo, queda, chao;     // segundos
    int adiamentos;                // quantas vezes mexer ja segurou a peca no chao
    bool girou;                    // ultima acao foi giro (para o T-spin)
    int chute;                     // qual correcao de giro foi usada
    double limpando;               // tempo que falta da animacao
    bool cheia[LINS];
    int espera;                    // acao apertada durante a animacao, ou -1
    bool fim, venceu;
    // o que aconteceu na ultima peca, para a tela reagir
    int ev, ev_linhas, ev_tspin;   // ev aumenta a cada peca travada; tspin: 0 nao, 1 mini, 2 completo
    long ev_pontos;
    bool ev_seguida, ev_limpou_tudo;
} Jogo;

void jogo_novo(Jogo *j, Modo m, uint64_t semente);
bool jogo_acao(Jogo *j, Acao a);
void jogo_passo(Jogo *j, double dt);
void peca_celulas(Peca p, int cel[4][2]);
bool jogo_cabe(const Jogo *j, Peca p);
Peca jogo_sombra(const Jogo *j);   // onde a peca vai cair
int jogo_altura(const Jogo *j);
