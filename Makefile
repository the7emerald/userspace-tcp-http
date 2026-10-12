CXX      = g++
CXXFLAGS = -std=c++17 -O2 -Wall
BUILD    = build

NET_SRCS    = $(wildcard src/tcp/*.cpp) $(wildcard src/ipv4/*.cpp)
CLIENT_SRCS = src/httpClient/cli.cpp src/httpClient/httpClient.cpp $(NET_SRCS)
SERVER_SRCS = src/httpServer/main.cpp src/httpServer/httpServer.cpp $(NET_SRCS)
TEST_SRCS   = src/httpClient/main.cpp src/httpClient/httpClient.cpp $(NET_SRCS)

CLIENT_BIN = build/cli
SERVER_BIN = build/server
TEST_BIN   = build/testclient

objs = $(patsubst %.cpp,$(BUILD)/%.o,$(1))

.PHONY: all client server test clean

all: client server
client: $(CLIENT_BIN)
server: $(SERVER_BIN)
test: $(TEST_BIN)

$(CLIENT_BIN): $(call objs,$(CLIENT_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(SERVER_BIN): $(call objs,$(SERVER_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(TEST_BIN): $(call objs,$(TEST_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(BUILD)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

clean:
	rm -rf $(BUILD) $(CLIENT_BIN) $(SERVER_BIN) $(TEST_BIN)

-include $(wildcard $(BUILD)/src/*/*.d)
