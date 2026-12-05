CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17 -Wall -Wextra

all: ctxpack

ctxpack: ctxpack.cpp
	$(CXX) $(CXXFLAGS) ctxpack.cpp -o ctxpack

install: ctxpack
	install -m 755 ctxpack /usr/local/bin/ctxpack

clean:
	rm -f ctxpack
