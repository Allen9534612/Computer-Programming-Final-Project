CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -Ilib
CURL_CFLAGS := $(shell pkg-config --cflags libcurl)
CURL_LIBS := $(shell pkg-config --libs libcurl)

BIN_MAIN = bin/expense_tracker
BIN_SYNC = bin/sync_to_sheets

MAIN_SRCS = src/main.cpp lib/ExpenseTrackerApp.cpp lib/InvoiceCsvFile.cpp lib/Invoice.cpp lib/CsvCodec.cpp
SYNC_SRCS = src/sync_main.cpp lib/InvoiceSyncer.cpp lib/SyncConfig.cpp lib/SyncStateStore.cpp lib/HttpClient.cpp lib/InvoiceCsvFile.cpp lib/Invoice.cpp lib/CsvCodec.cpp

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
