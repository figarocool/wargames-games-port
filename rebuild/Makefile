CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Wpedantic -std=c11 $(shell pkg-config --cflags sdl2 SDL2_mixer x11)
LDLIBS := $(shell pkg-config --libs sdl2 SDL2_mixer x11) -lm
SOURCES := src/main.c src/media.c src/monitor.c $(wildcard src/classica/*.c) $(wildcard src/extended/*.c)

all: wargame-c

wargame-c: $(SOURCES) $(wildcard src/*.h src/*/*.h)
	$(CC) $(CFLAGS) -o $@ $(SOURCES) $(LDLIBS)

clean:
	rm -f wargame-c

.PHONY: all clean
