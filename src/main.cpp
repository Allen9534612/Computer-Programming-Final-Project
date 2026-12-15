#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <regex>
#include <string>

#include "Invoice.hpp"

namespace fs = std::filesystem;

const fs::path kCsvPath = "data/invoices.csv";
const std::string kCsvHeader = "日期,品項,金額";

std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return line;
}

bool isValidDate(const std::string& date) {
    static const std::regex datePattern(R"(^\d{4}/\d{2}/\d{2}$)");
    return std::regex_match(date, datePattern);
}

std::string readDate() {
    std::string date;
    while (true) {
        date = readLine("日期 (格式 YYYY/MM/DD)：");
        if (isValidDate(date)) {
            return date;
        }
        std::cout << "日期格式不正確，請重新輸入，例如 2026/12/11。\n";
    }
}

double readAmount() {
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

std::string readNonEmpty(const std::string& prompt) {
    while (true) {
        std::string value = readLine(prompt);
        if (!value.empty()) {
            return value;
        }
        std::cout << "不可以空白，請重新輸入。\n";
    }
}

void ensureCsvFile() {
    fs::create_directories(kCsvPath.parent_path());
    if (!fs::exists(kCsvPath)) {
        std::ofstream file(kCsvPath);
        file << kCsvHeader << "\n";
    }
}

void appendInvoice(const Invoice& invoice) {
    ensureCsvFile();
    std::ofstream file(kCsvPath, std::ios::app);
    file << toCsvLine(invoice) << "\n";
}

void addInvoiceFlow() {
    std::cout << "\n== 新增發票紀錄 ==\n";
    Invoice invoice;
    invoice.item = readNonEmpty("品項：");
    invoice.date = readDate();
    invoice.amount = readAmount();

    appendInvoice(invoice);
    std::cout << "已存入 " << kCsvPath.string() << "\n";
}

void viewInvoicesFlow() {
    std::cout << "\n== 所有發票紀錄 ==\n";
    if (!fs::exists(kCsvPath)) {
        std::cout << "目前還沒有任何紀錄。\n";
        return;
    }

    std::ifstream file(kCsvPath);
    std::string line;
    bool isHeader = true;
    int count = 0;
    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }
        if (isHeader) {
            isHeader = false;
            continue;
        }
        auto fields = parseCsvLine(line);
        if (fields.size() < 3) {
            continue;
        }
        ++count;
        std::cout << count << ". 日期:" << fields[0]
                   << "  品項:" << fields[1]
                   << "  金額:" << fields[2] << "\n";
    }
    if (count == 0) {
        std::cout << "目前還沒有任何紀錄。\n";
    }
}

void printMenu() {
    std::cout << "\n==== 報帳系統 ====\n"
                 "1. 新增發票紀錄\n"
                 "2. 查看所有紀錄\n"
                 "3. 離開\n"
                 "請選擇：";
}

int main() {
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
    return 0;
}
