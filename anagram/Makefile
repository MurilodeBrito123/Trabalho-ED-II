CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -O2
SRC      = bloom.c anagram.c

all: anagram_demo test_anagram experiment

anagram_demo: main.c $(SRC) bloom.h anagram.h
	$(CC) $(CFLAGS) -o $@ main.c $(SRC) -lm

test_anagram: test_anagram.c $(SRC) bloom.h anagram.h
	$(CC) $(CFLAGS) -o $@ test_anagram.c $(SRC) -lm

experiment: experiment.c bloom.c bloom.h
	$(CC) $(CFLAGS) -o $@ experiment.c bloom.c -lm

# Roda os testes com AddressSanitizer + UBSan (detecta vazamento, estouro de buffer, UB)
test:
	$(CC) -std=c11 -Wall -Wextra -g -fsanitize=address,undefined -o test_anagram_asan test_anagram.c $(SRC) -lm
	./test_anagram_asan

clean:
	rm -f anagram_demo test_anagram test_anagram_asan experiment
