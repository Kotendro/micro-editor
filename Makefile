CC = gcc

build: main.c
	@ $(CC) main.c -Wall -Wextra -g -o main

build-run: main.c
	@ $(CC) main.c -Wall -Wextra -g -o main
	@ ./main
