#include "SyncStateStore.hpp"

#include <fstream>
#include <utility>

SyncStateStore::SyncStateStore(std::filesystem::path path) : path_(std::move(path)) {}

std::size_t SyncStateStore::readSyncedCount() const {
    std::ifstream file(path_);
    if (!file) {
        return 0;
    }
    std::size_t count = 0;
    file >> count;
    return count;
}

void SyncStateStore::writeSyncedCount(std::size_t count) const {
    std::ofstream file(path_);
    file << count;
}
