NP = 3

CFLAGS = -L/usr/include/SDL

all: player.c
	mpiCC player.c

run: a.out
	mpirun -c ${NP} a.out
