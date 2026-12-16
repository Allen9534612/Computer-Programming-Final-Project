#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Invoice.hpp"

// 管理 data/invoices.csv：確保檔案存在（含表頭）、附加新紀錄、讀出資料列（不含表頭）。
class InvoiceCsvFile {
public:
    explicit InvoiceCsvFile(std::filesystem::path path);

    bool exists() const;
    void ensureExists() const;
    void append(const Invoice& invoice) const;

    // 跳過表頭與空白列，回傳每一列已解析好的欄位。
    std::vector<std::vector<std::string>> readDataRows() const;

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
    static const std::string kHeader;
};
