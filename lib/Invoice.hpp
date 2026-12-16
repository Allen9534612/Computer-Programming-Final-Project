#pragma once

#include <string>

// 一筆發票紀錄：品項、墊付人（自由輸入文字）、日期（格式 YYYY/MM/DD）、金額。
class Invoice {
public:
    Invoice() = default;
    Invoice(std::string item, std::string payer, std::string date, double amount);

    const std::string& item() const { return item_; }
    const std::string& payer() const { return payer_; }
    const std::string& date() const { return date_; }
    double amount() const { return amount_; }

    std::string toCsvLine() const;

private:
    std::string item_;
    std::string payer_;
    std::string date_;
    double amount_ = 0.0;
};
