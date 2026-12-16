#pragma once

#include <cstddef>
#include <string>

// 包裝 libcurl 的 HTTP POST/GET，負責 curl_global_init/cleanup 的生命週期。
class HttpClient {
public:
    HttpClient();
    ~HttpClient();

    HttpClient(const HttpClient&) = delete;
    HttpClient& operator=(const HttpClient&) = delete;

    // 送出 JSON payload；若伺服器回傳 3xx 轉址，會自動用乾淨的請求（不帶自訂 header）
    // 再抓一次轉址網址的內容，回傳的 response 即為最終內容。
    bool postJson(const std::string& url, const std::string& payload, std::string& response) const;

private:
    // 單獨發一個乾淨的 GET（不帶任何自訂 header）去抓內容。
    // Apps Script 執行完 doPost 後，實際內容會放在一個 googleusercontent.com 的轉址網址，
    // 如果延用原本 POST 請求的 header（例如 Content-Type: application/json）去抓那個網址會失敗，
    // 必須用全新、乾淨的請求才抓得到正確內容（已實測確認）。
    bool fetchClean(const std::string& url, std::string& response) const;

    static std::size_t writeCallback(char* ptr, std::size_t size, std::size_t nmemb, void* userdata);
};
