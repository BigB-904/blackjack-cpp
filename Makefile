# make         build the game
# make test    build and run the unit tests
# make clean   remove build output

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -pedantic -O2

GAME    := blackjack
CORE    := src/Cards.cpp
HEADERS := $(wildcard src/*.h)

.PHONY: all test clean

all: $(GAME)

$(GAME): src/main.cpp src/Terminal.cpp $(CORE) $(HEADERS)
	$(CXX) $(CXXFLAGS) src/main.cpp src/Terminal.cpp $(CORE) -o $@

tests/run_tests: tests/tests.cpp $(CORE) $(HEADERS)
	$(CXX) $(CXXFLAGS) -Isrc tests/tests.cpp $(CORE) -o $@

test: tests/run_tests
	./tests/run_tests

clean:
	rm -f $(GAME) $(GAME).exe tests/run_tests tests/run_tests.exe
