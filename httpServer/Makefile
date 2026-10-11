CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall

server: main.cpp httpServer.cpp httpServer.h lowLayer.cpp lowLayer.h
	$(CXX) $(CXXFLAGS) -o $@ main.cpp httpServer.cpp lowLayer.cpp

clean:
	rm -f server

.PHONY: clean
