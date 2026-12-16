CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -Ilib
CURL_CFLAGS := $(shell pkg-config --cflags libcurl)
CURL_LIBS := $(shell pkg-config --libs libcurl)

WIN_CXX = x86_64-w64-mingw32-g++
WIN_CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -Ilib -static -static-libgcc -static-libstdc++
WIN_LIBS = -lwinhttp

BIN_MAIN = bin/expense_tracker
BIN_SYNC = bin/sync_to_sheets
WIN_BIN_MAIN = bin/windows/expense_tracker.exe
WIN_BIN_SYNC = bin/windows/sync_to_sheets.exe

MAIN_SRCS = src/main.cpp lib/ExpenseTrackerApp.cpp lib/InvoiceCsvFile.cpp lib/Invoice.cpp lib/CsvCodec.cpp lib/Console.cpp
SYNC_SRCS = src/sync_main.cpp lib/InvoiceSyncer.cpp lib/SyncConfig.cpp lib/SyncStateStore.cpp lib/HttpClient.cpp lib/InvoiceCsvFile.cpp lib/Invoice.cpp lib/CsvCodec.cpp lib/Console.cpp
WIN_SYNC_SRCS = src/sync_main.cpp lib/InvoiceSyncer.cpp lib/SyncConfig.cpp lib/SyncStateStore.cpp lib/HttpClient_win.cpp lib/InvoiceCsvFile.cpp lib/Invoice.cpp lib/CsvCodec.cpp lib/Console.cpp

all: linux

linux: $(BIN_MAIN) $(BIN_SYNC)

# 交叉編譯 Windows 版執行檔（.exe），需要先裝 mingw-w64：
#   sudo apt-get install g++-mingw-w64-x86-64
# sync_to_sheets.exe 改用 WinHTTP（Windows 內建）取代 libcurl，
# 理由見 lib/HttpClient_win.cpp 開頭註解；兩邊都加 -static 系列旗標，
# 讓產出的 .exe 不需要在目標機器上額外安裝 mingw runtime DLL 就能跑。
windows: $(WIN_BIN_MAIN) $(WIN_BIN_SYNC)

$(BIN_MAIN): $(MAIN_SRCS)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(MAIN_SRCS) -o $(BIN_MAIN)

$(BIN_SYNC): $(SYNC_SRCS)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(CURL_CFLAGS) $(SYNC_SRCS) -o $(BIN_SYNC) $(CURL_LIBS)

$(WIN_BIN_MAIN): $(MAIN_SRCS)
	mkdir -p bin/windows
	$(WIN_CXX) $(WIN_CXXFLAGS) $(MAIN_SRCS) -o $(WIN_BIN_MAIN)

$(WIN_BIN_SYNC): $(WIN_SYNC_SRCS)
	mkdir -p bin/windows
	$(WIN_CXX) $(WIN_CXXFLAGS) $(WIN_SYNC_SRCS) -o $(WIN_BIN_SYNC) $(WIN_LIBS)

clean:
	rm -rf bin

.PHONY: all linux windows clean
