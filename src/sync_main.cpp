#include <curl/curl.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Invoice.hpp"

namespace fs = std::filesystem;

const fs::path kCsvPath = "data/invoices.csv";
const fs::path kConfigPath = "config/sync_config.txt";
const fs::path kStatePath = "data/.sync_state";

struct SyncConfig {
    std::string webappUrl;
    std::string token;
};

SyncConfig loadConfig(const fs::path& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("找不到設定檔：" + path.string());
    }

    SyncConfig config;
    std::string line;
    while (std::getline(file, line)) {
        auto pos = line.find('=');
        if (pos == std::string::npos) {
            continue;
        }
        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);
        if (key == "WEBAPP_URL") {
            config.webappUrl = value;
        } else if (key == "TOKEN") {
            config.token = value;
        }
    }

    if (config.webappUrl.empty() || config.token.empty()) {
        throw std::runtime_error("設定檔缺少 WEBAPP_URL 或 TOKEN：" + path.string());
    }
    return config;
}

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

// 只讀資料列，跳過第一列的 CSV 表頭。
std::vector<std::vector<std::string>> readCsvDataRows(const fs::path& path) {
    std::vector<std::vector<std::string>> rows;
    std::ifstream file(path);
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
        rows.push_back(parseCsvLine(line));
    }
    return rows;
}

// 讀取上次已經同步到試算表的資料列數（不含表頭），檔案不存在視為 0。
size_t readSyncedCount(const fs::path& path) {
    std::ifstream file(path);
    if (!file) {
        return 0;
    }
    size_t count = 0;
    file >> count;
    return count;
}

void writeSyncedCount(const fs::path& path, size_t count) {
    std::ofstream file(path);
    file << count;
}

std::string buildPayload(const SyncConfig& config,
                          const std::vector<std::vector<std::string>>& rows) {
    std::ostringstream oss;
    oss << "{\"token\":\"" << jsonEscape(config.token) << "\",\"rows\":[";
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

size_t writeCallback(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* out = static_cast<std::string*>(userdata);
    out->append(ptr, size * nmemb);
    return size * nmemb;
}

// 單獨發一個乾淨的 GET（不帶任何自訂 header）去抓內容。
// Apps Script 執行完 doPost 後，實際內容會放在一個 googleusercontent.com 的轉址網址，
// 如果延用原本 POST 請求的 header（例如 Content-Type: application/json）去抓那個網址會失敗，
// 必須用全新、乾淨的請求才抓得到正確內容（已實測確認）。
bool fetchClean(const std::string& url, std::string& response) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        return false;
    }
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    return res == CURLE_OK;
}

bool postToWebApp(const std::string& url, const std::string& payload, std::string& response) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        return false;
    }

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);

    CURLcode res = curl_easy_perform(curl);
    bool ok = (res == CURLE_OK);

    long httpCode = 0;
    char* redirectUrlRaw = nullptr;
    if (ok) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
        curl_easy_getinfo(curl, CURLINFO_REDIRECT_URL, &redirectUrlRaw);
    }
    std::string redirectUrl = redirectUrlRaw ? redirectUrlRaw : "";

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (!ok) {
        return false;
    }

    if (httpCode >= 300 && httpCode < 400 && !redirectUrl.empty()) {
        response.clear();
        return fetchClean(redirectUrl, response);
    }

    return true;
}

int main() {
    if (!fs::exists(kCsvPath)) {
        std::cerr << "找不到 " << kCsvPath.string() << "，請先用主程式新增至少一筆發票紀錄。\n";
        return 1;
    }

    SyncConfig config;
    try {
        config = loadConfig(kConfigPath);
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n"
                   << "請複製 config/sync_config.example.txt 為 " << kConfigPath.string()
                   << " 並填好內容。\n";
        return 1;
    }

    auto rows = readCsvDataRows(kCsvPath);
    size_t syncedCount = readSyncedCount(kStatePath);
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

    curl_global_init(CURL_GLOBAL_DEFAULT);
    std::string response;
    bool ok = postToWebApp(config.webappUrl, payload, response);
    curl_global_cleanup();

    if (!ok) {
        std::cerr << "連線失敗，請確認網路連線與 WEBAPP_URL 是否正確。\n";
        return 1;
    }

    std::cout << "伺服器回應：" << response << "\n";
    if (response.find("\"status\":\"ok\"") != std::string::npos) {
        writeSyncedCount(kStatePath, rows.size());
    }
    return 0;
}
