#include "Console.hpp"

#include <iostream>
#include <regex>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>

namespace {

// Windows 的 std::cout、std::cin 無法可靠地處理 UTF-8 中文，
// 因此終端機的輸出入都直接呼叫 Unicode API（UTF-16），程式內部則統一使用 UTF-8。

bool isTerminal(HANDLE handle) {
    DWORD mode = 0;
    return GetConsoleMode(handle, &mode) != 0;
}

std::wstring toUtf16(const std::string& text) {
    int length = static_cast<int>(text.size());
    std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, text.c_str(), length, nullptr, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), length, &wide[0],
                        static_cast<int>(wide.size()));
    return wide;
}

std::string toUtf8(const std::wstring& wide) {
    int length = static_cast<int>(wide.size());
    std::string text(WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), length, nullptr, 0,
                                         nullptr, nullptr), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), length, &text[0],
                        static_cast<int>(text.size()), nullptr, nullptr);
    return text;
}

// 先累積輸出內容，等到 flush 時再一次轉成 UTF-16 寫到終端機，避免中文字被切成兩半。
class TerminalBuffer : public std::streambuf {
public:
    explicit TerminalBuffer(HANDLE handle) : handle_(handle) {}

protected:
    int_type overflow(int_type ch) override {
        if (ch != traits_type::eof()) {
            pending_ += static_cast<char>(ch);
        }
        return traits_type::not_eof(ch);
    }

    std::streamsize xsputn(const char* data, std::streamsize count) override {
        pending_.append(data, static_cast<size_t>(count));
        return count;
    }

    int sync() override {
        std::wstring wide = toUtf16(pending_);
        pending_.clear();
        size_t offset = 0;
        while (offset < wide.size()) {
            DWORD chunk = static_cast<DWORD>(std::min<size_t>(wide.size() - offset, 8192));
            DWORD written = 0;
            if (!WriteConsoleW(handle_, wide.data() + offset, chunk, &written, nullptr) ||
                written == 0) {
                return -1;
            }
            offset += written;
        }
        return 0;
    }

private:
    HANDLE handle_;
    std::string pending_;
};

// 從終端機讀取一行，輸入結束（Ctrl+Z）時回傳 false。
bool readTerminalLine(HANDLE input, std::string& line) {
    std::wstring wide;
    wchar_t buffer[256];
    while (wide.empty() || wide.back() != L'\n') {
        DWORD count = 0;
        if (!ReadConsoleW(input, buffer, 256, &count, nullptr) || count == 0) {
            return false;
        }
        wide.append(buffer, count);
    }
    if (wide[0] == 0x1A) {  // Ctrl+Z
        return false;
    }
    while (!wide.empty() && (wide.back() == L'\n' || wide.back() == L'\r')) {
        wide.pop_back();
    }
    line = toUtf8(wide);
    return true;
}

}  // namespace

Console::Console() {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (isTerminal(out)) {
        outBuffer_ = std::make_unique<TerminalBuffer>(out);
        originalOut_ = std::cout.rdbuf(outBuffer_.get());
    }
    HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
    if (isTerminal(err)) {
        errBuffer_ = std::make_unique<TerminalBuffer>(err);
        originalErr_ = std::cerr.rdbuf(errBuffer_.get());
    }
}

Console::~Console() {
    if (originalOut_) {
        std::cout.flush();
        std::cout.rdbuf(originalOut_);
    }
    if (originalErr_) {
        std::cerr.flush();
        std::cerr.rdbuf(originalErr_);
    }
}

#else

Console::Console() = default;
Console::~Console() = default;

#endif

std::string Console::readLine(const std::string& prompt) const {
    std::cout << prompt << std::flush;
    std::string line;

#ifdef _WIN32
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    if (isTerminal(input)) {  // 輸入來自真正的終端機，而不是檔案或管線
        if (!readTerminalLine(input, line)) {
            throw InputClosedError();
        }
        return line;
    }
#endif

    if (!std::getline(std::cin, line)) {
        throw InputClosedError();
    }
    return line;
}

std::string Console::readNonEmpty(const std::string& prompt) const {
    while (true) {
        std::string value = readLine(prompt);
        if (!value.empty()) {
            return value;
        }
        std::cout << "不可以空白，請重新輸入。\n";
    }
}

std::string Console::readDate() const {
    while (true) {
        std::string date = readLine("日期 (格式 YYYY/MM/DD)：");
        if (isValidDate(date)) {
            return date;
        }
        std::cout << "日期格式不正確，請重新輸入，例如 2026/12/11。\n";
    }
}

double Console::readAmount() const {
    while (true) {
        std::string input = readLine("金額：");
        try {
            size_t pos = 0;
            double amount = std::stod(input, &pos);
            if (pos != input.size() || amount <= 0) {
                throw std::invalid_argument("invalid");
            }
            return amount;
        } catch (const std::exception&) {
            std::cout << "金額不正確，請輸入一個大於 0 的數字。\n";
        }
    }
}

bool Console::isValidDate(const std::string& date) {
    static const std::regex datePattern(R"(^\d{4}/\d{2}/\d{2}$)");
    return std::regex_match(date, datePattern);
}
