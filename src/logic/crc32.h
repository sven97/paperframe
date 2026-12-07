#pragma once
#include <cstddef>
#include <cstdint>
// CRC-32 (IEEE 802.3, reflected, poly 0xEDB88320) -- the same CRC as
// zlib's crc32(), so the host tool can check with Python's zlib.crc32.
// Bitwise (no table): it runs once per !capture over ~1 MB, where the
// USB transfer, not this loop, is the bottleneck. Pure logic.
// Incremental: crc32Update(crc32Update(0, a), b) == crc32 of a+b.

inline uint32_t crc32Update(uint32_t crc, const uint8_t *data, size_t len) {
    crc = ~crc;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}
