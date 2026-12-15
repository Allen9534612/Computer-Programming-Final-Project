#pragma once

#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

struct Invoice {
    std::string date;    // 日期，格式 YYYY-MM-DD
    std::string item;    // 品項
    double amount = 0.0; // 金額
};

// 若欄位包含逗號、雙引號或換行，依 CSV 規則用雙引號包起來並轉義內部的雙引號。
inline std::string csvEscape(const std::string& field) {
    bool needsQuoting = field.find(',') != std::string::npos ||
                         field.find('"') != std::string::npos ||
                         field.find('\n') != std::string::npos;
    if (!needsQuoting) {
        return field;
    }
    std::string escaped = "\"";
    for (char c : field) {
        if (c == '"') {
            escaped += "\"\"";
        } else {
            escaped += c;
        }
    }
    escaped += "\"";
    return escaped;
}

inline std::string formatAmount(double amount) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << amount;
    return oss.str();
}

inline std::string toCsvLine(const Invoice& inv) {
    return csvEscape(inv.date) + "," + csvEscape(inv.item) + "," + formatAmount(inv.amount);
}

// 簡易 CSV 單行解析，支援雙引號包起來的欄位（含逗號、轉義雙引號）。
inline std::vector<std::string> parseCsvLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    bool inQuotes = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                current += c;
            }
        } else {
            if (c == '"') {
                inQuotes = true;
            } else if (c == ',') {
                fields.push_back(current);
                current.clear();
            } else {
                current += c;
            }
        }
    }
    fields.push_back(current);
    return fields;
}
