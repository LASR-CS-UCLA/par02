NP = 3

CFLAGS = -I/usr/include/SDL

all: player.c
	mpiCC ${CFLAGS} player.c

run: a.out
	mpirun -c ${NP} a.out
