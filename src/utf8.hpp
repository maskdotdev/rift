#pragma once
#include <cstdint>
#include <string_view>

namespace rift::detail {

// Consume one Unicode scalar. Zero denotes an invalid sequence or NUL, both
// disallowed in labels. The caller checks !empty() before every read.
inline uint32_t next(std::string_view& bytes) {
    const auto first = uint8_t(bytes.front());
    bytes.remove_prefix(1);
    if (first < 0x80) {
        return first;
    }
    if (first < 0xc2 || first > 0xf4) {
        return 0;
    }
    const size_t extra = first <= 0xdf ? 1 : first <= 0xef ? 2 : 3;
    if (bytes.size() < extra) {
        return 0;
    }
    uint32_t scalar = first & (0x7fu >> (extra + 1));
    for (size_t i = 0; i < extra; ++i) {
        const auto continuation = uint8_t(bytes[i]);
        if ((continuation & 0xc0) != 0x80) {
            return 0;
        }
        scalar = (scalar << 6) | (continuation & 63u);
    }
    bytes.remove_prefix(extra);
    if ((extra == 2 && scalar < 0x800) || (extra == 3 && scalar < 0x10000) ||
        (scalar >= 0xd800 && scalar <= 0xdfff) || scalar > 0x10ffff) {
        return 0;
    }
    return scalar;
}
inline bool printable(uint32_t cp) {
    return cp >= 32 && !(cp >= 127 && cp < 160);
}
inline bool single_line(std::string_view text) {
    const char* p = text.data();
    const char* const end = p + text.size();
    while (p < end) {
        const auto c = uint8_t(*p);
        if (c < 0x80) {
            if (c < 32 || c == 127) {
                return false;
            }
            ++p;
            continue;
        }
        std::string_view rest(p, size_t(end - p));
        if (!printable(next(rest))) {
            return false;
        }
        p = rest.data();
    }
    return true;
}
} // namespace rift::detail
