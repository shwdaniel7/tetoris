CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra
PREFIX ?= /usr/local

tetoris: src/main.c src/jogo.c src/robo.c src/tela.c src/jogo.h src/robo.h src/tela.h src/sprites.h
	$(CC) $(CFLAGS) -o $@ src/main.c src/jogo.c src/robo.c src/tela.c -lm $(LDFLAGS)

teste: src/teste.c src/jogo.c src/robo.c src/jogo.h src/robo.h
	$(CC) $(CFLAGS) -o $@ src/teste.c src/jogo.c src/robo.c -lm && ./teste

install: tetoris
	install -Dm755 tetoris $(DESTDIR)$(PREFIX)/bin/tetoris

clean:
	rm -f tetoris teste

.PHONY: install clean
