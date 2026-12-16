#pragma once

#include <string>

// 一筆發票紀錄：日期（格式 YYYY/MM/DD）、品項、金額。
class Invoice {
public:
    Invoice() = default;
    Invoice(std::string date, std::string item, double amount);

    const std::string& date() const { return date_; }
    const std::string& item() const { return item_; }
    double amount() const { return amount_; }

    std::string toCsvLine() const;

private:
    std::string date_;
    std::string item_;
    double amount_ = 0.0;
};
