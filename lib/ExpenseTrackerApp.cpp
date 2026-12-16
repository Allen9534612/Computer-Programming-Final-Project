#include "ExpenseTrackerApp.hpp"

#include <iostream>

#include "Invoice.hpp"

ExpenseTrackerApp::ExpenseTrackerApp() : csvFile_("data/invoices.csv") {}

void ExpenseTrackerApp::printMenu() const {
    std::cout << "\n==== 報帳系統 ====\n"
                 "1. 新增發票紀錄\n"
                 "2. 查看所有紀錄\n"
                 "3. 離開\n";
}

void ExpenseTrackerApp::addInvoiceFlow() {
    std::cout << "\n== 新增發票紀錄 ==\n";
    std::string item = console_.readNonEmpty("品項：");
    std::string payer = console_.readNonEmpty("墊付人：");
    std::string date = console_.readDate();
    double amount = console_.readAmount();

    Invoice invoice(item, payer, date, amount);
    csvFile_.append(invoice);
    std::cout << "已存入 " << csvFile_.path().string() << "\n";
}

void ExpenseTrackerApp::viewInvoicesFlow() const {
    std::cout << "\n== 所有發票紀錄 ==\n";
    if (!csvFile_.exists()) {
        std::cout << "目前還沒有任何紀錄。\n";
        return;
    }

    auto rows = csvFile_.readDataRows();
    int count = 0;
    for (const auto& fields : rows) {
        if (fields.size() < 4) {
            continue;
        }
        ++count;
        std::cout << count << ". 品項:" << fields[0]
                   << "  墊付人:" << fields[1]
                   << "  日期:" << fields[2]
                   << "  金額:" << fields[3] << "\n";
    }
    if (count == 0) {
        std::cout << "目前還沒有任何紀錄。\n";
    }
}

void ExpenseTrackerApp::run() {
    try {
        while (true) {
            printMenu();
            std::string choice = console_.readLine("請選擇：");

            if (choice == "1") {
                addInvoiceFlow();
            } else if (choice == "2") {
                viewInvoicesFlow();
            } else if (choice == "3") {
                std::cout << "再見。\n";
                break;
            } else {
                std::cout << "請輸入 1、2 或 3。\n";
            }
        }
    } catch (const InputClosedError&) {
        std::cout << "\n輸入已結束，程式關閉。\n";
    }
}
