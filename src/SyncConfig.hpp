#pragma once

#include <filesystem>
#include <string>

// 讀取 config/sync_config.txt 裡的 WEBAPP_URL 與 TOKEN。
class SyncConfig {
public:
    SyncConfig() = default;

    static SyncConfig loadFrom(const std::filesystem::path& path);

    const std::string& webappUrl() const { return webappUrl_; }
    const std::string& token() const { return token_; }

private:
    std::string webappUrl_;
    std::string token_;
};
