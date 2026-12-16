#include "HttpClient.hpp"

#include <cstddef>

#include <curl/curl.h>

namespace {
std::size_t writeCallback(char* ptr, std::size_t size, std::size_t nmemb, void* userdata) {
    auto* out = static_cast<std::string*>(userdata);
    out->append(ptr, size * nmemb);
    return size * nmemb;
}
}  // namespace

HttpClient::HttpClient() {
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

HttpClient::~HttpClient() {
    curl_global_cleanup();
}

bool HttpClient::fetchClean(const std::string& url, std::string& response) const {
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

bool HttpClient::postJson(const std::string& url, const std::string& payload, std::string& response) const {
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
