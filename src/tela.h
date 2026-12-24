// Desenho no terminal: monta o quadro na memoria e manda so o que mudou
#pragma once
#include <stdbool.h>
#include <stdint.h>
enum { NEGRITO = 1 };
extern int tela_l, tela_a;           // tamanho do terminal
void tela_abre(void);
void tela_fecha(void);               // pode ser chamada de um sinal
void tela_mede(void);
void tela_limpa(uint32_t fundo);
void tela_mostra(void);
int  tela_txt(int x, int y, uint32_t cor, int estilo, const char *s); // mantem o fundo; devolve a largura
void tela_fundo(int x, int y, int l, int a, uint32_t cor);
void tela_pixel(int x, int y2, uint32_t cor);  // dois pixels por linha
uint32_t mistura(uint32_t a, uint32_t b, double t);
