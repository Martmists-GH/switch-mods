
#include <cstdarg>
#include <format>
#include <ostream>
#include <hk/types.h>
#include <hk/diag/diag.h>
#include "hk/svc/api.h"
#include "hk/svc/types.h"
#include <logger/logger.h>
#include <util/MessageUtil.h>

#include "hk/ro/RoModule.h"
#include "hk/ro/RoUtil.h"
#include "util/FixedBuffer.h"
#include "util/formatting.h"

namespace hk::diag {
    hk_noreturn void abortImpl(svc::BreakReason reason, Result result, const char* file, u32 line, u16 column, const char* msgFmt, std::va_list arg) {
        va_list argCopy;
        va_copy(argCopy, arg);
        auto len = std::vsnprintf(nullptr, 0, msgFmt, argCopy);
        va_end(argCopy);

        ::util::FixedBuffer<0x2000> outBuffer;
        std::ostream os(&outBuffer);

        char buffer[std::max(len + 1, 19)];
        memset(buffer, 0, len + 1);
        if (len > 0) {
            std::vsnprintf(buffer, len + 1, msgFmt, arg);
            svc::OutputDebugString(buffer, len + 1);
            buffer[len + 1] = '\0';
        } else {
            strcpy(buffer, "(formatting error)");
            buffer[18] = '\0';
        }

        os << std::format("Aborted at line {} in {}:\n", line, file);
        os << buffer << '\n';

        if (strstr(buffer, "UnresolvedSymbol") != nullptr) {
            auto game = hk::ro::getModuleByIndex(1);
            os << std::format("Build ID: {}\n", ::util::formatBuildId(game));
            os << std::format("Version: {}\n", game->getVersionIndex());
            // os << std::format("Version code: {}\n", game->getVersionName());

            MessageUtil::abort("Wrong Version!", outBuffer.get().c_str());
        } else {
#if HK_RESULT_ADVANCED
            auto info = result.getInfo();
            while (info != nullptr) {
                os << std::format("{}\n  line {} column {}\n    {}\n", info->sourceFile, info->sourceLine, info->sourceColumn, info->expr);
                info = info->getParent();
            }
#endif
            MessageUtil::abort(buffer, outBuffer.get().c_str());
        }
    }

    hk_noreturn void abortImpl(svc::BreakReason reason, Result result, const char* file, u32 line, u16 column, const char* msgFmt, ...) {
        std::va_list arg;
        va_start(arg, msgFmt);
        abortImpl(reason, result, file, line, column, msgFmt, arg);
        va_end(arg);
    }

#if not defined(HK_RELEASE) or defined(HK_RELEASE_DEBINFO)
    void hkLogSink(char const* msg, size_t len) {
        Logger::log(msg);
    }
#endif
}
