#pragma once
#include <stdint.h>
#include <string_view>
#include <span>

#define INDEX_TYPE uint16_t
#define INDEX_INVALID ((INDEX_TYPE)-1)

#define ENTRY_TYPE_FILE 0
#define ENTRY_TYPE_DIRECTORY 1
#define ENTRY_TYPE_INVALID 0xFF



struct MPHFEntry {
    uint32_t size;
    uint8_t type;
    void* data;
};

class MPHFStorage {
    uint32_t size;
    uint32_t seed;
    float slackFactor;

public:
    INDEX_TYPE GetIndex(const char* path);

    MPHFEntry Get(const char* path);
    MPHFEntry Get(INDEX_TYPE index);

    template <typename T>
    std::string_view Read(T path) {
        auto entry = Get(path);
        if (entry.type == ENTRY_TYPE_FILE) {
            return {(const char*)entry.data, entry.size};
        }
        return "";
    };

    template <typename T>
    std::span<INDEX_TYPE> List(T path) {
        auto entry = Get(path);
        if (entry.type == ENTRY_TYPE_DIRECTORY) {
            return {(INDEX_TYPE*)entry.data, entry.size / sizeof(INDEX_TYPE)};
        }
        return {(INDEX_TYPE*)entry.data, 0};
    }
};
