#pragma once

#include <string>
#include <vector>

// CSV 欄位的逃脫/解析與金額格式化，供 Invoice 與同步工具共用。
class CsvCodec {
public:
    // 若欄位包含逗號、雙引號或換行，依 CSV 規則用雙引號包起來並轉義內部的雙引號。
    static std::string escape(const std::string& field);

    static std::string formatAmount(double amount);

    // 簡易 CSV 單行解析，支援雙引號包起來的欄位（含逗號、轉義雙引號）。
    static std::vector<std::string> parseLine(const std::string& line);
};
