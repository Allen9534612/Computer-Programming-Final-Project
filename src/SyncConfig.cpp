#include "SyncConfig.hpp"

#include <fstream>
#include <stdexcept>

SyncConfig SyncConfig::loadFrom(const std::filesystem::path& path) {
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
            config.webappUrl_ = value;
        } else if (key == "TOKEN") {
            config.token_ = value;
        }
    }

    if (config.webappUrl_.empty() || config.token_.empty()) {
        throw std::runtime_error("設定檔缺少 WEBAPP_URL 或 TOKEN：" + path.string());
    }
    return config;
}
