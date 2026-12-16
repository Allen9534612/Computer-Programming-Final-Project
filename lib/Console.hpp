#pragma once

#include <memory>
#include <stdexcept>
#include <streambuf>
#include <string>

// 輸入來源已結束（例如按下 Ctrl+Z），沒有辦法再讀到任何資料。
class InputClosedError : public std::runtime_error {
public:
    InputClosedError() : std::runtime_error("input closed") {}
};

// 終端機輸入輸出：負責讀取並驗證使用者輸入。
// 在 Windows 上，建構時會接管 std::cout 與 std::cerr 以正確顯示中文，解構時還原。
class Console {
public:
    Console();
    ~Console();
    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    // 輸入來源結束時會丟出 InputClosedError。
    std::string readLine(const std::string& prompt) const;
    std::string readNonEmpty(const std::string& prompt) const;
    std::string readDate() const;
    double readAmount() const;

private:
    // 以下成員只有 Windows 會用到，其他平台維持空指標。
    std::unique_ptr<std::streambuf> outBuffer_;
    std::unique_ptr<std::streambuf> errBuffer_;
    std::streambuf* originalOut_ = nullptr;
    std::streambuf* originalErr_ = nullptr;

    static bool isValidDate(const std::string& date);
};
