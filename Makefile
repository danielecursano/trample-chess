CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17
GAMES ?= 1000
SEED ?= 42

START = rnbqkbnrpppppppp................................PPPPPPPPRNBQKBNR w 1111 -1

.PHONY: all verify perft

all: trample_engine

trample_engine: trample_engine.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

# Compare the game's rules with the C++ engine on random games.
verify: trample_engine
	node verify.js $(GAMES) $(SEED) > positions.txt
	./trample_engine check < positions.txt

# With no tramples allowed the count must match normal chess: 4865609.
perft: trample_engine
	test "$$(./trample_engine perft '$(START) 0 0 0' 5)" = 4865609
