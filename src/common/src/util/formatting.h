#pragma once
#include "hk/ro/RoModule.h"
#include <string>

namespace util {
    inline std::string formatBuildId(hk::Span<const u8> buildId) {
        static constexpr char hexDigits[] = "0123456789ABCDEF";

        auto bidSize = buildId.size();
        std::string bidBuffer;
        bidBuffer.reserve(bidSize*2);

        for (auto i = 0; i < bidSize; i++) {
            auto b = buildId[i];
            bidBuffer.push_back(hexDigits[b >> 4]);
            bidBuffer.push_back(hexDigits[b & 0x0F]);
        }

        return bidBuffer;
    }

    inline std::string formatBuildId(hk::ro::RoModule* module) {
        return formatBuildId(module->getBuildId());
    }

    inline std::string formatModuleName(const char* moduleName) {
        if (moduleName == nullptr) return "(null)";
        auto match = std::strstr(moduleName, "MOD0");
        if (match != nullptr) {
            return {moduleName, size_t(match - moduleName)};
        }
        return moduleName;
    }

    inline std::string formatModuleName(hk::ro::RoModule* module) {
        return formatModuleName(module->getModuleName());
    }
}
