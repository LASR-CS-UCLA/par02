NP = 3

all: player.c
	mpiCC player.c

run: a.out
	mpirun -c ${NP} a.out
