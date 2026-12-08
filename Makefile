CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic
LDLIBS = -lsqlite3 -lcurl -lmosquitto

ifeq ($(OS),Windows_NT)
OBJETIVO = audioplan.exe
else
OBJETIVO = audioplan
endif

FUENTES = $(wildcard src/*.c)
CABECERAS = $(wildcard src/*.h)

.PHONY: all clean
all: $(OBJETIVO)

$(OBJETIVO): $(FUENTES) $(CABECERAS)
	$(CC) $(CFLAGS) $(FUENTES) $(LDFLAGS) $(LDLIBS) -o $@

clean:
	rm -f audioplan audioplan.exe
