#include "InvoiceCsvFile.hpp"

#include <fstream>
#include <utility>

#include "CsvCodec.hpp"

const std::string InvoiceCsvFile::kHeader = "品項,墊付人,日期,金額";

InvoiceCsvFile::InvoiceCsvFile(std::filesystem::path path) : path_(std::move(path)) {}

bool InvoiceCsvFile::exists() const {
    return std::filesystem::exists(path_);
}

void InvoiceCsvFile::ensureExists() const {
    std::filesystem::create_directories(path_.parent_path());
    if (!std::filesystem::exists(path_)) {
        std::ofstream file(path_);
        file << kHeader << "\n";
    }
}

void InvoiceCsvFile::append(const Invoice& invoice) const {
    ensureExists();
    std::ofstream file(path_, std::ios::app);
    file << invoice.toCsvLine() << "\n";
}

std::vector<std::vector<std::string>> InvoiceCsvFile::readDataRows() const {
    std::vector<std::vector<std::string>> rows;
    std::ifstream file(path_);
    std::string line;
    bool isHeader = true;
    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }
        if (isHeader) {
            isHeader = false;
            continue;
        }
        rows.push_back(CsvCodec::parseLine(line));
    }
    return rows;
}
