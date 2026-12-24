# tetoris

[English](README.md)

Tetris no terminal com a Kasane Teto assistindo você jogar. Feito em C, sem nenhuma biblioteca.

![A Teto reagindo a uma partida](docs/demo.webp)

## O que tem

- Uma cópia transparente da peça mostra onde ela vai cair.
- Dá para guardar uma peça e ver as três próximas.
- Três modos: maratona, 40 linhas e 2 minutos. Ele salva seu melhor resultado em cada um.
- Giro com correção na parede (SRS), peças em sacos de 7, combos, T-spins, back-to-back e campo limpo.
- A Teto comemora quando você limpa quatro linhas, se assusta quando a pilha sobe, dorme no pause e fica tonta quando você perde. Em 24 e 25 de dezembro ela usa gorro.
- O jogo pausa sozinho quando você troca de janela.
- Está em português e inglês, conforme o idioma do sistema. `--pt` e `--en` forçam um deles.

![Menu](docs/menu.png)

## Instalar

Com Nix:

```sh
git clone https://github.com/shwdaniel7/tetoris
cd tetoris
nix-build
./result/bin/tetoris
```

Sem Nix, você precisa do `make` e de um compilador C:

```sh
make
./tetoris
sudo make install   # opcional
```

Precisa de um terminal com true color e pelo menos 69x22 caracteres. Eu jogo no kitty, que avisa o jogo quando a tecla é solta, então segurar as setas funciona direito. Nos terminais que não avisam, vale a repetição de teclas do sistema.

## Teclas

| Tecla | Ação |
|---|---|
| `←` `→` | mover |
| `↓` | descer |
| `Espaço` | derrubar |
| `↑` ou `X` / `Z` | girar para a direita / esquerda |
| `A` | meia volta |
| `C` ou `Shift` | guardar a peça |
| `P` ou `Esc` | pausar |
| `R` / `Q` | recomeçar / sair |

`tetoris maratona`, `tetoris 40` e `tetoris 2min` pulam o menu. `tetoris --demo` joga sozinho.

Seus recordes ficam em `~/.local/share/tetoris/recordes`.

## Código

`src/jogo.c` tem as regras, `src/tela.c` desenha no terminal, `src/main.c` junta tudo e `src/robo.c` é quem joga na demo. `make teste` roda os testes.

## Créditos

- Kasane Teto pertence à TWINDRILL. Este é um projeto de fã, sem vínculo oficial.
- Sprites: [tetoOS](https://github.com/saxxumm/tetoOS), de saxxumm, licença MIT (`LICENSE-tetoOS`).
- Tetris é marca da Tetris Holding. Este projeto não tem vínculo com ela.

Combina com o meu [teto-rice](https://github.com/shwdaniel7/teto-rice). O código está sob a licença [MIT](LICENSE).
