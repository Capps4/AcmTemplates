#pragma once
#include "../../../../Headers/Headers.hpp"

inline int modSqrt(long long a, int p) {
    using i64 = long long;
    assert(p >= 2);
    a %= p;
    if (a < 0)
        a += p;
    if (a == 0 or p == 2)
        return int(a);
    auto pow = [&](i64 x, i64 k) {
        i64 res = 1;
        for (; k > 0; k >>= 1, x = x * x % p) {
            if (k & 1)
                res = res * x % p;
        }
        return res;
    };
    if (pow(a, (p - 1) / 2) != 1)
        return -1;
    i64 x = 0;
    if (p % 4 == 3) {
        x = pow(a, (i64(p) + 1) / 4);
    } else {
        std::uint64_t rng = std::uint64_t(a) ^ (std::uint64_t(p) << 32) ^ 0x9e3779b97f4a7c15ULL;
        i64 t = 0, w = 0;
        while (true) {
            rng = rng * 6364136223846793005ULL + 1442695040888963407ULL;
            t = i64((rng >> 32) % std::uint64_t(p));
            w = (t * t - a) % p;
            if (w < 0)
                w += p;
            if (w == 0) {
                x = t;
                break;
            }
            if (pow(w, (p - 1) / 2) == p - 1) {
                i64 r0 = 1, r1 = 0, b0 = t, b1 = 1;
                for (i64 k = (i64(p) + 1) >> 1; k > 0; k >>= 1) {
                    if (k & 1) {
                        i64 n0 = (r0 * b0 + r1 * b1 % p * w) % p;
                        r1 = (r0 * b1 + r1 * b0) % p;
                        r0 = n0;
                    }
                    i64 n0 = (b0 * b0 + b1 * b1 % p * w) % p;
                    b1 = 2 * b0 * b1 % p;
                    b0 = n0;
                }
                x = r0;
                break;
            }
        }
    }
    return int(std::min(x, p - x));
}
