CC = gcc

build: main.c
	@ $(CC) main.c -o main

build-run: main.c
	@ $(CC) main.c -o main
	@ ./main