CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17
PORT ?= 8080
GAMES ?= 700
SEED ?= 42

START = rnbqkbnrpppppppp................................PPPPPPPPRNBQKBNR w 1111 -1

.PHONY: all run test verify perft

all: trample

# Build if needed, then open http://localhost:8080
run: trample
	PORT=$(PORT) node server/server.js

trample: engine/main.cpp engine/engine.hpp
	$(CXX) $(CXXFLAGS) -pthread engine/main.cpp -o $@

reference: tests/reference.cpp
	$(CXX) $(CXXFLAGS) tests/reference.cpp -o $@

# Research tool behind the results in analysis/
simulate: analysis/simulate.cpp engine/engine.hpp
	$(CXX) $(CXXFLAGS) analysis/simulate.cpp -o $@

test: verify perft
	node --test tests/server.test.js

# The page's rules, the engine and the reference must agree on every position of random games.
verify: trample reference
	node tests/positions.js $(GAMES) $(SEED) > positions.txt
	./trample check < positions.txt
	./reference check < positions.txt

# With no tramples allowed the count must match normal chess: 4865609.
perft: trample reference
	test "$$(./trample perft '$(START) 0 0 0 0' 5)" = 4865609
	test "$$(./reference perft '$(START) 0 0 0 0' 5)" = 4865609
