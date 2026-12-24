#include "mphf_storage.h"

inline uint32_t fnv1a(const char* str, uint32_t tweak = 0) {
    uint32_t hash = 0x811c9dc5;
    while (char c = *(str++)) {
        hash = (hash ^ (uint8_t)c) + tweak;
        hash *= 0x01000193;
    }
    return hash;
}

uint32_t slack(uint32_t size, float slackFactor) {
    uint32_t slack = (float)size * slackFactor;
    if (slack <= size) {
        slack = size + 1;
    }
    return slack;
}


struct MPHFDataEntry {
    uint32_t size;
    uint32_t offset;
    uint8_t type;
    uint8_t pad[7];
};

INDEX_TYPE MPHFStorage::GetIndex(const char* path) {
    auto bucket = fnv1a(path, seed) % size;
    auto displacements = (INDEX_TYPE*)((uintptr_t)this + 12);
    auto tweak = displacements[bucket];
    if (tweak == (INDEX_TYPE)-1) return INDEX_INVALID;

    auto slackSize = slack(size, slackFactor);
    auto slot = fnv1a(path, tweak) % slackSize;
    auto ranksPtr = ((uintptr_t)this + 12 + size * sizeof(INDEX_TYPE));

    if constexpr (alignof(INDEX_TYPE) != 1) {
        while ((ranksPtr & (alignof(INDEX_TYPE) - 1)) != 0) {
            ranksPtr += 1;
        }
    }
    auto ranks = (INDEX_TYPE*)ranksPtr;

    auto index = ranks[slot];
    return index;
}

MPHFEntry MPHFStorage::Get(const char* path) {
    auto index = GetIndex(path);

    if (index == INDEX_INVALID) {
        return {0, ENTRY_TYPE_INVALID, nullptr};
    }

    return Get(index);
}

MPHFEntry MPHFStorage::Get(INDEX_TYPE index) {
    auto slackSize = slack(size, slackFactor);
    auto entriesPtr = ((uintptr_t)this + 12 + (size + slackSize) * sizeof(INDEX_TYPE));
    while ((entriesPtr & 3) != 0) {
        entriesPtr += 1;
    }

    auto entries = (MPHFDataEntry*)entriesPtr;
    auto entry = entries[index];
    auto ptr = (void*)((uintptr_t)this + entry.offset);

    return { entry.size, entry.type, ptr };
}
