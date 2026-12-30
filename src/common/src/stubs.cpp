#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <hk/diag/diag.h>

extern "C" {
    void* hk_malloc(size_t size);
    void hk_free(void* ptr);

    void* __libc_malloc(size_t size) {
        return hk_malloc(size);
    }

    void __libc_free(void* ptr) {
        hk_free(ptr);
    }

    void __wrap___assert_fail(const char *assertion, const char *file, unsigned int line, const char *function) {
        ::hk::diag::abortImpl(
            ::hk::svc::BreakReason_User,
            ::hk::diag::ResultAbort(),
            file,
            line,
            0,
            "Assertion '%s' failed in function %s",
            assertion,
            function
        );
    }

    void _ZNSt3__122__libcpp_verbose_abortEPKcz(const char* __format, ...) {
        va_list args;
        va_start(args, __format);
        ::hk::diag::abortImpl(
            ::hk::svc::BreakReason_User,
            ::hk::diag::ResultAbort(),
            __FILE__,
            __LINE__,
            ::hk::diag::SourceLocation::current().column(),
            __format,
            args
        );
        va_end(args);
    }
}
