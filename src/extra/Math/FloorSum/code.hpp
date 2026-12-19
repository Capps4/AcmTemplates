#pragma once
#include "../../../../Headers/Headers.hpp"

inline unsigned __int128 floorSum(std::uint64_t n, std::uint64_t m,
                                  std::uint64_t a, std::uint64_t b) {
    assert(m > 0);
    using U = unsigned __int128;
    U res = 0;
    auto add = [&](U x, std::uint64_t y) {
        U lo = U(std::uint64_t(x)) * y;
        U hi = U(std::uint64_t(x >> 64)) * y + (lo >> 64);
        if ((hi >> 64) != 0)
            throw std::overflow_error("FloorSum exceeds 128 bits");
        U prod = (hi << 64) | std::uint64_t(lo);
        if (prod > U(-1) - res)
            throw std::overflow_error("FloorSum exceeds 128 bits");
        res += prod;
    };
    while (n != 0) {
        if (a >= m) {
            add(U(n) * (n - 1) / 2, a / m);
            a %= m;
        }
        if (b >= m) {
            add(n, b / m);
            b %= m;
        }
        U y = U(a) * n + b;
        if (y < m)
            break;
        if ((y >> 64) == 0) {
            std::uint64_t y64 = std::uint64_t(y);
            n = y64 / m;
            b = y64 % m;
        } else {
            n = std::uint64_t(y / m);
            b = std::uint64_t(y % m);
        }
        std::swap(a, m);
    }
    return res;
}
