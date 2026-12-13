#pragma once
#include <nn/svc.h>

namespace nn::sm {
    void Initialize();
    void GetServiceHandle(nn::svc::Handle* p_outHandle, char const* service_name, unsigned long service_name_len);
}
