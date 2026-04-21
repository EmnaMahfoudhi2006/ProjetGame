CC = gcc
CFLAGS = -Wall -Wextra
LIBS = -lSDL2 -lSDL2_image -lSDL2_ttf -lSDL2_mixer -lm

all: game

game: main.c engimemenu.c engimemenu.h
	$(CC) $(CFLAGS) -o game main.c engimemenu.c $(LIBS)

run: game
	./game

clean:
	rm -f game
