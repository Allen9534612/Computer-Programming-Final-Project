#pragma once

#include <filesystem>

// 把 data/invoices.csv 裡尚未同步過的新紀錄附加到 Google 試算表。
class InvoiceSyncer {
public:
    InvoiceSyncer();

    // 回傳值即為程式的 exit code。
    int run();

private:
    std::filesystem::path csvPath_;
    std::filesystem::path configPath_;
    std::filesystem::path statePath_;
};
