#pragma once
#include "../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
using VecGood = std::vector<std::array<int, 3>>; // {value, w, cnt}

inline std::vector<long long> multiBag(const VecGood &gs, int cap) {
    assert(cap >= 0);
    std::vector<long long> best(cap + 1), pre, suf;
    std::vector<int> q;
    for (const auto &[val, w, num] : gs) {
        assert(w >= 0 and num >= 0);
        if (num == 0 or val <= 0)
            continue;
        if (w == 0) {
            long long add = 1LL * val * num;
            for (auto &res : best)
                res += add;
            continue;
        }
        if (w > cap)
            continue;
        int cnt = std::min(num, cap / w);
        if (cnt == cap / w) {
            for (int j = w; j <= cap; ++j)
                best[j] = std::max(best[j], best[j - w] + val);
        } else if (cnt <= 2) {
            for (int t = 0; t < cnt; ++t)
                for (int j = cap; j >= w; --j)
                    best[j] = std::max(best[j], best[j - w] + val);
        } else if (w < 4) {
            if (int(q.size()) <= cap) {
                q.resize(cap + 1);
                pre.resize(cap + 1);
            }
            for (int c = 0; c < w; ++c) {
                int l = 0, r = 0;
                long long bs = 0;
                for (int x = c, p = 0; x <= cap; x += w, ++p, bs += val) {
                    if (l < r and q[l] < p - cnt)
                        ++l;
                    long long cur = best[x] - bs;
                    while (l < r and pre[r - 1] <= cur)
                        --r;
                    q[r] = p;
                    pre[r++] = cur;
                    best[x] = pre[l] + bs;
                }
            }
        } else {
            // Van Herk block prefix-suffix sliding max: contiguous stride-1 passes.
            if (int(pre.size()) <= cap)
                pre.resize(cap + 1);
            if (int(suf.size()) <= cap)
                suf.resize(cap + 1);
            int span = cnt * w;
            long long add = 1LL * cnt * val;
            for (int lo = 0; lo <= cap; lo += span) {
                int hi = std::min(cap + 1, lo + span);
                int cut = std::min(hi, lo + w);
                for (int j = lo; j < cut; ++j)
                    pre[j] = best[j];
                for (int j = cut; j < hi; ++j)
                    pre[j] = std::max(best[j], pre[j - w] + val);
                if (lo + span <= cap) {
                    int tail = hi - w;
                    for (int j = tail; j < hi; ++j)
                        suf[j] = best[j];
                    for (int j = tail - 1; j >= lo; --j)
                        suf[j] = std::max(best[j], suf[j + w] - val);
                }
            }
            for (int j = 0; j < span; ++j)
                best[j] = pre[j];
            for (int j = span; j <= cap; ++j)
                best[j] = std::max(pre[j], suf[j - span] + add);
        }
    }
    return best;
}
