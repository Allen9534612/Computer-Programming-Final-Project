CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2
CURL_CFLAGS := $(shell pkg-config --cflags libcurl)
CURL_LIBS := $(shell pkg-config --libs libcurl)

BIN_MAIN = bin/expense_tracker
BIN_SYNC = bin/sync_to_sheets

all: $(BIN_MAIN) $(BIN_SYNC)

$(BIN_MAIN): src/main.cpp src/Invoice.hpp
	mkdir -p bin
	$(CXX) $(CXXFLAGS) src/main.cpp -o $(BIN_MAIN)

$(BIN_SYNC): src/sync_main.cpp src/Invoice.hpp
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(CURL_CFLAGS) src/sync_main.cpp -o $(BIN_SYNC) $(CURL_LIBS)

clean:
	rm -rf bin

.PHONY: all clean
