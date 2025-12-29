CC=gcc
CFLAGS=-std=c11 -Wall -Wextra -Werror

SRC=s21_grep.c
TARGET=s21_grep

all:
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET)

re: clean all
