# tetoris

[Português](README.pt-BR.md)

Tetris in the terminal with Kasane Teto watching you play. Written in C, with no libraries.

![Teto reacting to a game](docs/demo.webp)

## What's in it

- A see-through copy of the piece shows where it will land.
- You can hold one piece and see the next three.
- Three modes: marathon, 40 lines and 2 minutes. It saves your best result in each one.
- Rotation with wall kicks (SRS), pieces in bags of 7, combos, T-spins, back-to-back and perfect clears.
- Teto cheers when you clear four lines, panics when the stack gets high, sleeps when you pause and gets dizzy when you lose. On December 24 and 25 she wears a Santa hat.
- The game pauses by itself when you switch windows.
- It's in English and Brazilian Portuguese, following your system language. `--en` and `--pt` force one.

![Menu](docs/menu.png)

## Install

With Nix:

```sh
git clone https://github.com/shwdaniel7/tetoris
cd tetoris
nix-build
./result/bin/tetoris
```

Without Nix, you need `make` and a C compiler:

```sh
make
./tetoris
sudo make install   # optional
```

It needs a terminal with true color and at least 69x22 characters. I play it in kitty, which tells the game when a key is released, so holding the arrows feels right. In terminals that don't do that, your system's key repeat is used.

## Keys

| Key | Action |
|---|---|
| `←` `→` | move |
| `↓` | soft drop |
| `Space` | hard drop |
| `↑` or `X` / `Z` | rotate right / left |
| `A` | rotate 180° |
| `C` or `Shift` | hold |
| `P` or `Esc` | pause |
| `R` / `Q` | restart / quit |

`tetoris marathon`, `tetoris 40` and `tetoris 2min` skip the menu. `tetoris --demo` plays by itself.

Your best results are in `~/.local/share/tetoris/recordes`.

## Code

The comments and names are in Portuguese. `src/jogo.c` has the rules, `src/tela.c` draws on the terminal, `src/main.c` puts it all together and `src/robo.c` is the demo player. `make teste` runs the tests.

## Credits

- Kasane Teto belongs to TWINDRILL. This is an unofficial fan project.
- Sprites: [tetoOS](https://github.com/saxxumm/tetoOS) by saxxumm, MIT license (`LICENSE-tetoOS`).
- Tetris is a trademark of Tetris Holding. This project isn't affiliated with them.

It goes well with my [teto-rice](https://github.com/shwdaniel7/teto-rice). The code is under the [MIT](LICENSE) license.
