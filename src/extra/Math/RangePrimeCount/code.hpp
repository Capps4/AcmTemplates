#pragma once
#include "../../../../Headers/Headers.hpp"

inline long long cntPrimeLessEqual(long long n) {
    if (n <= 1)
        return 0;
    if (n == 2)
        return 1;
    long long m = static_cast<long long>(std::sqrt(static_cast<long double>(n)));
    while (m + 1 <= n / (m + 1))
        ++m;
    while (m > n / m)
        --m;
    assert(m < std::numeric_limits<int>::max());
    int s = int(m), h = (s + 1) >> 1;
    std::vector<int> sml(h);
    std::vector<long long> lrg(h);
    std::vector<char> skip(h, 0);
    for (int k = 0; k < h; ++k) {
        sml[k] = k;
        lrg[k] = (n / (2 * k + 1) - 1) >> 1;
    }
    int pc = 0;
    for (int p = 3; 1LL * p * p <= s; p += 2) {
        if (skip[p >> 1])
            continue;
        long long sq = 1LL * p * p, t = n / p;
        int u = int(std::min(m, n / sq)), d = std::min(u, s / p);
        int limD = (d + 1) >> 1, limU = (u + 1) >> 1;
        for (int k = 0; k < limD; ++k) {
            if (!skip[k])
                lrg[k] -= lrg[((2 * k + 1) * p) >> 1] - pc;
        }
        for (int k = limD; k < limU; ++k) {
            if (!skip[k])
                lrg[k] -= sml[int((t / (2 * k + 1) - 1) >> 1)] - pc;
        }
        for (int x = p; x <= s; x += 2 * p)
            skip[x >> 1] = 1;
        for (int q = (s / p - 1) | 1, end = h; q >= p; q -= 2) {
            int beg = (q * p) >> 1, val = sml[q >> 1] - pc;
            for (int k = beg; k < end; ++k)
                sml[k] -= val;
            end = beg;
        }
        ++pc;
    }
    std::vector<int> pr;
    for (int k = 1; k < h; ++k) {
        if (!skip[k])
            pr.push_back(2 * k + 1);
    }
    long long ans = lrg[0] + 1;
    int cnt = int(pr.size());
    for (int i = 0; i < cnt; ++i) {
        int p = pr[i], cur = pc + i;
        ans -= lrg[p >> 1] - cur;
        long long sq = 1LL * p * p;
        if (sq > n / p)
            continue;
        long long t = n / p;
        int lim = int(n / sq);
        for (int j = i + 1; j < cnt and pr[j] <= lim; ++j)
            ans += sml[int((t / pr[j] - 1) >> 1)] - cur;
    }
    return ans;
}
