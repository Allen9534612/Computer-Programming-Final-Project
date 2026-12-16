#include "InvoiceSyncer.hpp"

#include <iostream>
#include <sstream>
#include <vector>

#include "HttpClient.hpp"
#include "InvoiceCsvFile.hpp"
#include "SyncConfig.hpp"
#include "SyncStateStore.hpp"

namespace {

std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                out += c;
        }
    }
    return out;
}

std::string buildPayload(const SyncConfig& config,
                          const std::vector<std::vector<std::string>>& rows) {
    std::ostringstream oss;
    oss << "{\"token\":\"" << jsonEscape(config.token()) << "\",\"rows\":[";
    for (size_t r = 0; r < rows.size(); ++r) {
        if (r > 0) oss << ",";
        oss << "[";
        for (size_t c = 0; c < rows[r].size(); ++c) {
            if (c > 0) oss << ",";
            oss << "\"" << jsonEscape(rows[r][c]) << "\"";
        }
        oss << "]";
    }
    oss << "]}";
    return oss.str();
}

}  // namespace

InvoiceSyncer::InvoiceSyncer()
    : csvPath_("data/invoices.csv"),
      configPath_("config/sync_config.txt"),
      statePath_("data/.sync_state") {}

int InvoiceSyncer::run() {
    InvoiceCsvFile csvFile(csvPath_);
    if (!csvFile.exists()) {
        std::cerr << "找不到 " << csvPath_.string() << "，請先用主程式新增至少一筆發票紀錄。\n";
        return 1;
    }

    SyncConfig config;
    try {
        config = SyncConfig::loadFrom(configPath_);
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n"
                   << "請複製 config/sync_config.example.txt 為 " << configPath_.string()
                   << " 並填好內容。\n";
        return 1;
    }

    auto rows = csvFile.readDataRows();
    SyncStateStore stateStore(statePath_);
    size_t syncedCount = stateStore.readSyncedCount();
    if (syncedCount > rows.size()) {
        // CSV 被手動刪減過，已同步筆數比現有資料還多，保守起見重新從頭同步。
        syncedCount = 0;
    }

    std::vector<std::vector<std::string>> newRows(rows.begin() + syncedCount, rows.end());
    if (newRows.empty()) {
        std::cout << "沒有新增的發票紀錄，不需要同步。\n";
        return 0;
    }

    std::string payload = buildPayload(config, newRows);

    HttpClient httpClient;
    std::string response;
    bool ok = httpClient.postJson(config.webappUrl(), payload, response);

    if (!ok) {
        std::cerr << "連線失敗，請確認網路連線與 WEBAPP_URL 是否正確。\n";
        return 1;
    }

    std::cout << "伺服器回應：" << response << "\n";
    if (response.find("\"status\":\"ok\"") != std::string::npos) {
        stateStore.writeSyncedCount(rows.size());
    }
    return 0;
}
