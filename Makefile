CXX ?= g++
FLAGS = -O3 -march=native -std=c++17 -Wall

all: test results

test: tests.cpp leduc.hpp
	$(CXX) $(FLAGS) tests.cpp -o tests && ./tests

results: experiments.cpp leduc.hpp
	mkdir -p results
	$(CXX) $(FLAGS) experiments.cpp -o leduc && ./leduc
	python3 analyse.py

.PHONY: all test results
