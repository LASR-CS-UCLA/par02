NP = 3

CFLAGS = -I/usr/include/SDL -lpthread /usr/local/lib/libkyra.a -lSDL

all: player.cc
	mpiCC player.cc ${CFLAGS}

run: a.out
	mpirun -c ${NP} a.out
