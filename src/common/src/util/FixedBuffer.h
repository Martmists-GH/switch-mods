#pragma once
#include <string>

namespace util {
    template <int bufferSize>
    class FixedBuffer : public std::streambuf {
    public:
        FixedBuffer() : std::streambuf() {
            std::memset(buffer, 0, sizeof(buffer));
            setp(buffer, &buffer[bufferSize-1]);
            setg(buffer, buffer, &buffer[bufferSize-1]);
        }

        std::string get() const
        {
            return buffer;
        }

    private:
        char buffer[bufferSize];
    };
}
