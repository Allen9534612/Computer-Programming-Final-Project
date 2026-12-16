#pragma once

#include "Console.hpp"
#include "InvoiceCsvFile.hpp"

// 報帳系統的 CLI 選單（新增發票紀錄／查看所有紀錄／離開）。
class ExpenseTrackerApp {
public:
    ExpenseTrackerApp();

    void run();

private:
    void printMenu() const;
    void addInvoiceFlow();
    void viewInvoicesFlow() const;

    Console console_;
    InvoiceCsvFile csvFile_;
};
