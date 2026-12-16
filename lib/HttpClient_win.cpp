// Windows 版的 HttpClient 實作，用系統內建的 WinHTTP 取代 libcurl，
// 這樣交叉編譯出來的 sync_to_sheets.exe 不需要額外攜帶 libcurl 的 DLL。
// postJson/fetchClean 的行為（關閉自動轉址、自己讀 Location、改用乾淨請求重新抓取）
// 跟 Linux 版的 HttpClient.cpp 完全對應，理由同樣寫在 HttpClient.hpp 裡。
#include "HttpClient.hpp"

#include <windows.h>
#include <winhttp.h>

namespace {

std::wstring toWide(const std::string& narrow) {
    if (narrow.empty()) {
        return std::wstring();
    }
    int len = MultiByteToWideChar(CP_UTF8, 0, narrow.c_str(), -1, nullptr, 0);
    std::wstring wide(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, narrow.c_str(), -1, &wide[0], len);
    wide.resize(len - 1);
    return wide;
}

std::string toNarrow(const std::wstring& wide) {
    if (wide.empty()) {
        return std::string();
    }
    int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string narrow(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, &narrow[0], len, nullptr, nullptr);
    narrow.resize(len - 1);
    return narrow;
}

struct CrackedUrl {
    bool ok = false;
    bool secure = false;
    std::wstring host;
    INTERNET_PORT port = 0;
    std::wstring path;
};

CrackedUrl crackUrl(const std::string& url) {
    CrackedUrl result;
    std::wstring wideUrl = toWide(url);

    wchar_t hostBuf[256] = {0};
    wchar_t pathBuf[4096] = {0};

    URL_COMPONENTS comps;
    ZeroMemory(&comps, sizeof(comps));
    comps.dwStructSize = sizeof(comps);
    comps.lpszHostName = hostBuf;
    comps.dwHostNameLength = 256;
    comps.lpszUrlPath = pathBuf;
    comps.dwUrlPathLength = 4096;

    if (!WinHttpCrackUrl(wideUrl.c_str(), static_cast<DWORD>(wideUrl.size()), 0, &comps)) {
        return result;
    }

    result.ok = true;
    result.secure = (comps.nScheme == INTERNET_SCHEME_HTTPS);
    result.host = hostBuf;
    result.port = comps.nPort;
    result.path = pathBuf;
    return result;
}

// 發一個不帶任何自訂 header 的乾淨請求；用於一開始的 GET，
// 以及（在 HttpClient::fetchClean 裡）抓 Apps Script 轉址後的真正內容。
bool rawRequest(const std::string& url, const std::string& method, const std::string& body,
                 bool followRedirects, std::string& response, long* statusCodeOut,
                 std::string* locationOut) {
    CrackedUrl cracked = crackUrl(url);
    if (!cracked.ok) {
        return false;
    }

    HINTERNET hSession = WinHttpOpen(L"InvoiceSyncer/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        return false;
    }

    HINTERNET hConnect = WinHttpConnect(hSession, cracked.host.c_str(), cracked.port, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD flags = cracked.secure ? WINHTTP_FLAG_SECURE : 0;
    std::wstring wideMethod = toWide(method);
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, wideMethod.c_str(), cracked.path.c_str(),
                                             nullptr, WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    if (!followRedirects) {
        DWORD disableRedirects = WINHTTP_DISABLE_REDIRECTS;
        WinHttpSetOption(hRequest, WINHTTP_OPTION_DISABLE_FEATURE, &disableRedirects,
                          sizeof(disableRedirects));
    }

    std::wstring headers;
    if (!body.empty()) {
        headers = L"Content-Type: application/json\r\n";
    }

    bool sent;
    if (body.empty()) {
        sent = WinHttpSendRequest(hRequest, headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(),
                                   headers.empty() ? 0 : -1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    } else {
        sent = WinHttpSendRequest(hRequest, headers.c_str(), -1L,
                                   const_cast<char*>(body.data()), static_cast<DWORD>(body.size()),
                                   static_cast<DWORD>(body.size()), 0);
    }

    bool ok = sent && WinHttpReceiveResponse(hRequest, nullptr);

    if (ok) {
        DWORD statusCode = 0;
        DWORD statusSize = sizeof(statusCode);
        WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_FLAG_NUMBER | WINHTTP_QUERY_STATUS_CODE,
                             WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
        if (statusCodeOut) {
            *statusCodeOut = static_cast<long>(statusCode);
        }

        if (locationOut) {
            wchar_t locationBuf[2048] = {0};
            DWORD locationSize = sizeof(locationBuf);
            if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                                     locationBuf, &locationSize, WINHTTP_NO_HEADER_INDEX)) {
                *locationOut = toNarrow(std::wstring(locationBuf));
            }
        }

        char buffer[4096];
        DWORD bytesRead = 0;
        while (WinHttpReadData(hRequest, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
            response.append(buffer, bytesRead);
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return ok;
}

}  // namespace

HttpClient::HttpClient() {}

HttpClient::~HttpClient() {}

bool HttpClient::fetchClean(const std::string& url, std::string& response) const {
    return rawRequest(url, "GET", "", true, response, nullptr, nullptr);
}

bool HttpClient::postJson(const std::string& url, const std::string& payload, std::string& response) const {
    long statusCode = 0;
    std::string location;
    bool ok = rawRequest(url, "POST", payload, false, response, &statusCode, &location);
    if (!ok) {
        return false;
    }

    if (statusCode >= 300 && statusCode < 400 && !location.empty()) {
        response.clear();
        return fetchClean(location, response);
    }

    return true;
}
