#pragma once
#include "Include.hpp"

class OfflineDynamicConnectivity {
    struct Event {
        int l, r, x, y;
    };
    int n, q, b = 1;
    std::vector<Event> ev{};

public:
    OfflineDynamicConnectivity(int n, int q) : n(n), q(q) {
        assert(n >= 0 and 0 <= q and q <= std::numeric_limits<int>::max() / 2);
        while (b < q)
            b <<= 1;
    }

    void add(int l, int r, int x, int y) {
        assert(0 <= l and l <= r and r <= q);
        assert(0 <= x and x < n and 0 <= y and y < n);
        if (l < r and x != y)
            ev.push_back({l, r, x, y});
    }

    template <class F>
    void work(F f) const {
        if (q == 0)
            return;
        int sz = b << 1;
        std::vector<int> off(sz + 1, 0);
        for (const auto &e : ev) {
            for (int l = e.l + b, r = e.r + b; l < r; l >>= 1, r >>= 1) {
                if (l & 1)
                    ++off[l++ + 1];
                if (r & 1)
                    ++off[--r + 1];
            }
        }
        for (int i = 1; i < sz; ++i)
            off[i + 1] += off[i];
        std::vector<std::pair<int, int>> ed(off[sz]);
        std::vector<int> cur(off.begin(), off.begin() + sz);
        for (const auto &e : ev) {
            for (int l = e.l + b, r = e.r + b; l < r; l >>= 1, r >>= 1) {
                if (l & 1)
                    ed[cur[l++]++] = {e.x, e.y};
                if (r & 1)
                    ed[cur[--r]++] = {e.x, e.y};
            }
        }
        RollbackDSU dsu(n);
        auto dfs = [&](auto &self, int x, int l, int r) -> void {
            if (l >= q)
                return;
            auto s = dsu.snapshot();
            for (int i = off[x]; i < off[x + 1]; ++i) {
                auto [u, v] = ed[i];
                dsu.Union(u, v);
            }
            if (r - l == 1) {
                f(l, std::as_const(dsu));
            } else {
                int m = (l + r) >> 1;
                self(self, x << 1, l, m);
                if (m < q)
                    self(self, (x << 1) | 1, m, r);
            }
            dsu.rollback(s);
        };
        dfs(dfs, 1, 0, b);
    }
};
