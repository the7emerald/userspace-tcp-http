CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall

# CLI used by client/run-client
cli: cli.cpp httpClient.cpp httpClient.h
	$(CXX) $(CXXFLAGS) -o $@ cli.cpp httpClient.cpp

# local test harness (runs the rawServer.py paths)
test: main.cpp httpClient.cpp httpClient.h
	$(CXX) $(CXXFLAGS) -o $@ main.cpp httpClient.cpp

clean:
	rm -f cli test

.PHONY: clean
