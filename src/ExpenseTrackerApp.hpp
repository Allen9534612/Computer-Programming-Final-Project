#pragma once

#include <string>

#include "InvoiceCsvFile.hpp"

// 報帳系統的 CLI 選單（新增發票紀錄／查看所有紀錄／離開）。
class ExpenseTrackerApp {
public:
    ExpenseTrackerApp();

    void run();

private:
    static std::string readLine(const std::string& prompt);
    static bool isValidDate(const std::string& date);
    static std::string readDate();
    static double readAmount();
    static std::string readNonEmpty(const std::string& prompt);

    void printMenu() const;
    void addInvoiceFlow();
    void viewInvoicesFlow() const;

    InvoiceCsvFile csvFile_;
};
