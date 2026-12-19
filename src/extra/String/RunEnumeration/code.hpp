#pragma once
#include "Include.hpp"

inline std::vector<std::tuple<int, int, int>> runEnumeration(std::string_view s) {
    assert(s.size() <= std::size_t(INT_MAX / 2));
    int n = int(s.size());
    // Every maximal repetition has this same interval at its least period.
    std::vector<std::tuple<int, int, int>> raw;
    raw.reserve(std::size_t(n) * 2);
    std::string buf;
    buf.reserve(std::size_t(n) * 2);
    auto put = [&](int p, int l, int r) {
        if (r - l < 2 * p)
            return;
        if (l > 0 and s[l - 1] == s[l - 1 + p])
            return;
        if (r < n and s[r] == s[r - p])
            return;
        raw.emplace_back(l, r, p);
    };
    auto dfs = [&](auto &self, int l, int r) -> void {
        if (r - l <= 1)
            return;
        int m = l + (r - l) / 2;
        self(self, l, m);
        self(self, m, r);
        int la = m - l, lb = r - m;
        // Forward: a = s[l..m), b = s[m..r).
        buf.resize(la);
        for (int i = 0; i < la; ++i)
            buf[i] = s[m - 1 - i];
        auto x = zFunction(buf);
        buf.resize(lb + la + lb);
        std::copy(s.data() + m, s.data() + r, buf.data());
        std::copy(s.data() + l, s.data() + r, buf.data() + lb);
        auto y = zFunction(buf);
        for (int p = 1; p <= la; ++p) {
            int u = p == la ? la : std::min(p + x[p], la);
            int v = std::min(y[la + lb - p], lb);
            put(p, m - u, m + v);
        }
        // Reverse: a' = rev(s[m..r)), b' = rev(s[l..m)); rev(a') is s[m..r).
        x = zFunction(s.substr(m, lb));
        buf.resize(la + lb + la);
        for (int i = 0; i < la; ++i)
            buf[i] = s[m - 1 - i];
        for (int i = 0; i < la + lb; ++i)
            buf[la + i] = s[r - 1 - i];
        y = zFunction(buf);
        for (int p = 1; p <= lb; ++p) {
            int u = p == lb ? lb : std::min(p + x[p], lb);
            int v = std::min(y[lb + la - p], la);
            put(p, m - v, m + u);
        }
    };
    dfs(dfs, 0, n);
    std::sort(raw.begin(), raw.end());
    std::vector<std::tuple<int, int, int>> res;
    res.reserve(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (i == 0 or std::get<0>(raw[i]) != std::get<0>(raw[i - 1])
            or std::get<1>(raw[i]) != std::get<1>(raw[i - 1]))
            res.emplace_back(std::get<2>(raw[i]), std::get<0>(raw[i]), std::get<1>(raw[i]));
    }
    std::sort(res.begin(), res.end());
    return res;
}
