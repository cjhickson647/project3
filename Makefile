CC = gcc
CFLAGS = -Wall -Wextra -g

all: overlay

overlay: main.c config.c config.h cs3516sock_patched.h
	$(CC) $(CFLAGS) -o overlay main.c config.c

clean:
	rm -f overlay

.PHONY: all clean