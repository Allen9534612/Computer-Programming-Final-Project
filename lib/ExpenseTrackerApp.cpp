#include "ExpenseTrackerApp.hpp"

#include <iostream>
#include <regex>
#include <stdexcept>

#include "Invoice.hpp"

ExpenseTrackerApp::ExpenseTrackerApp() : csvFile_("data/invoices.csv") {}

std::string ExpenseTrackerApp::readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return line;
}

bool ExpenseTrackerApp::isValidDate(const std::string& date) {
    static const std::regex datePattern(R"(^\d{4}/\d{2}/\d{2}$)");
    return std::regex_match(date, datePattern);
}

std::string ExpenseTrackerApp::readDate() {
    std::string date;
    while (true) {
        date = readLine("日期 (格式 YYYY/MM/DD)：");
        if (isValidDate(date)) {
            return date;
        }
        std::cout << "日期格式不正確，請重新輸入，例如 2026/12/11。\n";
    }
}

double ExpenseTrackerApp::readAmount() {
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

std::string ExpenseTrackerApp::readNonEmpty(const std::string& prompt) {
    while (true) {
        std::string value = readLine(prompt);
        if (!value.empty()) {
            return value;
        }
        std::cout << "不可以空白，請重新輸入。\n";
    }
}

void ExpenseTrackerApp::printMenu() const {
    std::cout << "\n==== 報帳系統 ====\n"
                 "1. 新增發票紀錄\n"
                 "2. 查看所有紀錄\n"
                 "3. 離開\n"
                 "請選擇：";
}

void ExpenseTrackerApp::addInvoiceFlow() {
    std::cout << "\n== 新增發票紀錄 ==\n";
    std::string item = readNonEmpty("品項：");
    std::string payer = readNonEmpty("墊付人：");
    std::string date = readDate();
    double amount = readAmount();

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
    while (true) {
        printMenu();
        std::string choice;
        std::getline(std::cin, choice);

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
}
