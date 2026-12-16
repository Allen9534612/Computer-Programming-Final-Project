CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2
CURL_CFLAGS := $(shell pkg-config --cflags libcurl)
CURL_LIBS := $(shell pkg-config --libs libcurl)

BIN_MAIN = bin/expense_tracker
BIN_SYNC = bin/sync_to_sheets

MAIN_SRCS = src/main.cpp src/ExpenseTrackerApp.cpp src/InvoiceCsvFile.cpp src/Invoice.cpp src/CsvCodec.cpp
SYNC_SRCS = src/sync_main.cpp src/InvoiceSyncer.cpp src/SyncConfig.cpp src/SyncStateStore.cpp src/HttpClient.cpp src/InvoiceCsvFile.cpp src/Invoice.cpp src/CsvCodec.cpp

all: linux

linux: $(BIN_MAIN) $(BIN_SYNC)

$(BIN_MAIN): $(MAIN_SRCS)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(MAIN_SRCS) -o $(BIN_MAIN)

$(BIN_SYNC): $(SYNC_SRCS)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(CURL_CFLAGS) $(SYNC_SRCS) -o $(BIN_SYNC) $(CURL_LIBS)

clean:
	rm -rf bin

.PHONY: all linux clean
