#pragma once
#include "../../../../Headers/Headers.hpp"

inline long long discreteLog(long long a, long long b, int m) {
    using i64 = long long;
    assert(m >= 1);
    a %= m;
    b %= m;
    if (a < 0)
        a += m;
    if (b < 0)
        b += m;
    i64 cur = 1 % m;
    int add = 0;
    while (true) {
        if (b == cur)
            return add;
        i64 g = std::gcd(a, i64(m));
        if (g == 1)
            break;
        if (b % g != 0)
            return -1;
        b /= g;
        m /= int(g);
        cur = cur * (a / g) % m;
        ++add;
    }
    int n = int(std::sqrt(m)) + 1;
    std::uint32_t sz = 4;
    while (sz < std::uint32_t(2 * (n + 1)))
        sz <<= 1;
    std::uint32_t mask = sz - 1;
    std::vector<int> key(sz, -1), val(sz);
    auto slot = [&](int k) {
        return (std::uint32_t(k) * 2654435761u) & mask;
    };
    i64 mul = 1, baby = b;
    for (int j = 0; j <= n; ++j) {
        // Keeping the largest j minimizes i*n-j at the first matching block.
        int k = int(baby);
        std::uint32_t h = slot(k);
        while (key[h] != -1 and key[h] != k)
            h = (h + 1) & mask;
        key[h] = k;
        val[h] = j;
        baby = baby * a % m;
        if (j < n)
            mul = mul * a % m;
    }
    for (int i = 1; i <= n; ++i) {
        cur = cur * mul % m;
        int k = int(cur);
        std::uint32_t h = slot(k);
        while (key[h] != -1) {
            if (key[h] == k)
                return i64(i) * n - val[h] + add;
            h = (h + 1) & mask;
        }
    }
    return -1;
}
