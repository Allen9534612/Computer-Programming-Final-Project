#pragma once

#include <cstddef>
#include <filesystem>

// 讀寫 data/.sync_state：記錄目前已經同步到 CSV 第幾筆資料列（不含表頭）。
class SyncStateStore {
public:
    explicit SyncStateStore(std::filesystem::path path);

    // 檔案不存在視為 0。
    std::size_t readSyncedCount() const;
    void writeSyncedCount(std::size_t count) const;

private:
    std::filesystem::path path_;
};
