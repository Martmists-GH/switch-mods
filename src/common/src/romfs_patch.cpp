#include <format>

#include "logger/logger.h"
#include "nn/fs.h"
#include "util/mphf_storage.h"

// FIXME: Remove once Kaihen can read romfs correctly

extern "C" extern MPHFStorage g_romfsCopy;

#define WRAP(ret, sym, ...) \
extern "C" ret __real_##sym(__VA_ARGS__); \
extern "C" ret __wrap_##sym(__VA_ARGS__)

#define FAKE_HANDLE_MARKER 0x7100000000

static bool isFakeHandle(nn::fs::FileHandle handle) {
    return (handle._internal & 0xFFFFFFFF00000000) == FAKE_HANDLE_MARKER;
}
static INDEX_TYPE getHandleIndex(nn::fs::FileHandle handle) {
    return handle._internal;
}
inline INDEX_TYPE GetEmbeddedIndex(const char* path) {
    // attempt to parse as int first
    auto view = std::string_view(path);
    auto idx = view.find_last_of('/');

    char* end;
    auto entry = strtol(view.substr(idx+1).data(), &end, 10);
    if (end != view.end()) {
        return g_romfsCopy.GetIndex(path);
    }
    return entry;
}
inline MPHFEntry GetEmbedded(const char* path) {
    auto index = GetEmbeddedIndex(path);

    if (index == INDEX_INVALID) {
        return { 0, ENTRY_TYPE_INVALID, nullptr };
    }

    return g_romfsCopy.Get(index);
}

WRAP(uint32_t, _ZN2nn2fs12GetEntryTypeEPNS0_18DirectoryEntryTypeEPKc, int* out, const char* path) {
    uint32_t r = __real__ZN2nn2fs12GetEntryTypeEPNS0_18DirectoryEntryTypeEPKc(out, path);
    if (r == 0) return 0;

    auto entry = GetEmbedded(path);

    if (entry.type == ENTRY_TYPE_FILE) {
        *out = nn::fs::DirectoryEntryType::DirectoryEntryType_File;
    } else if (entry.type == ENTRY_TYPE_DIRECTORY) {
        *out = nn::fs::DirectoryEntryType::DirectoryEntryType_Directory;
    } else {
        return r;
    }
    return 0;
}

WRAP(uint32_t, _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci, nn::fs::FileHandle* out, const char* path, int mode) {
    uint32_t r = __real__ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(out, path, mode);
    if (r == 0 || mode != 1) return r;

    auto entry = GetEmbedded(path);

    if (entry.type == ENTRY_TYPE_FILE) {
        out->_internal = FAKE_HANDLE_MARKER | GetEmbeddedIndex(path);
        return 0;
    }

    return r;
}

WRAP(uint32_t, _ZN2nn2fs11GetFileSizeEPlNS0_10FileHandleE, int64_t* out, nn::fs::FileHandle h) {
    if (!isFakeHandle(h)) return __real__ZN2nn2fs11GetFileSizeEPlNS0_10FileHandleE(out, h);
    auto entry = g_romfsCopy.Get(getHandleIndex(h));

    if (entry.type == ENTRY_TYPE_FILE) {
        *out = entry.size - strlen((const char*)entry.data) - 1;
    }

    return 0;
}

WRAP(uint32_t, _ZN2nn2fs8ReadFileENS0_10FileHandleElPvm, nn::fs::FileHandle h, int64_t off, void* buf, uint64_t size) {
    if (!isFakeHandle(h)) return __real__ZN2nn2fs8ReadFileENS0_10FileHandleElPvm(h, off, buf, size);
    auto f = g_romfsCopy.Get(getHandleIndex(h));
    if (f.type == ENTRY_TYPE_FILE) {
        auto filename = strlen((const char*)f.data);
        memcpy(buf, (void*)((uintptr_t)f.data + off + filename + 1), size);
        return 0;
    }
    return 0x201;
}

WRAP(void, _ZN2nn2fs9CloseFileENS0_10FileHandleE, nn::fs::FileHandle h) {
    if (!isFakeHandle(h)) __real__ZN2nn2fs9CloseFileENS0_10FileHandleE(h);
}

WRAP(uint32_t, _ZN2nn2fs13OpenDirectoryEPNS0_15DirectoryHandleEPKci, nn::fs::FileHandle* out, const char* path, int mode) {
    uint32_t r = __real__ZN2nn2fs13OpenDirectoryEPNS0_15DirectoryHandleEPKci(out, path, mode);
    if (r == 0) return 0;

    auto entry = GetEmbedded(path);
    if (entry.type == ENTRY_TYPE_DIRECTORY) {
        out->_internal = FAKE_HANDLE_MARKER | GetEmbeddedIndex(path);
        return 0;
    }

    return r;
}

WRAP(uint32_t, _ZN2nn2fs22GetDirectoryEntryCountEPlNS0_15DirectoryHandleE, int64_t* out, nn::fs::FileHandle h) {
    if (!isFakeHandle(h)) return __real__ZN2nn2fs22GetDirectoryEntryCountEPlNS0_15DirectoryHandleE(out, h);
    *out = 0;

    auto entry = g_romfsCopy.List(getHandleIndex(h));
    *out = entry.size();

    return 0;
}

WRAP(uint32_t, _ZN2nn2fs13ReadDirectoryEPlPNS0_14DirectoryEntryENS0_15DirectoryHandleEl, int64_t* out, nn::fs::DirectoryEntry* entries, nn::fs::FileHandle h, int64_t max) {
    if (!isFakeHandle(h)) return __real__ZN2nn2fs13ReadDirectoryEPlPNS0_14DirectoryEntryENS0_15DirectoryHandleEl(out, entries, h, max);

    auto entry = g_romfsCopy.List(getHandleIndex(h));
    *out = entry.size();

    auto index = 0;
    for (auto e : entry) {
        auto nested = g_romfsCopy.Get(e);
        auto& toWrite = entries[index++];
        toWrite.mType = (nested.type == ENTRY_TYPE_DIRECTORY) ? nn::fs::DirectoryEntryType_Directory : nn::fs::DirectoryEntryType_File;
        if (nested.type == ENTRY_TYPE_DIRECTORY) {
            auto len = sprintf(toWrite.mName, "%d", e);
            toWrite.mName[len] = 0;
        } else {
            toWrite.mFileSize = nested.size - strlen((const char*)nested.data) - 1;
            strcpy(toWrite.mName, (const char*)nested.data);
        }
    }

    return 0;
}

WRAP(void, _ZN2nn2fs14CloseDirectoryENS0_15DirectoryHandleE, nn::fs::FileHandle h) {
    if (!isFakeHandle(h)) __real__ZN2nn2fs14CloseDirectoryENS0_15DirectoryHandleE(h);
}
