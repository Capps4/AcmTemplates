#pragma once
#include "../../../../Headers/Headers.hpp"

template <class T, class Key = int>
class SparseMatBIT {
    std::vector<Key> xs{}, ys{};
    std::vector<int> off{};
    std::vector<T> t{};

    T diff(int i, Key yl, Key yr) const {
        int b = off[i], e = off[i + 1];
        auto beg = ys.begin() + b, end = ys.begin() + e;
        int ly = int(std::lower_bound(beg, end, yl) - beg);
        int ry = int(std::lower_bound(beg + ly, end, yr) - beg);
        T sum{};
        while (ry > ly) {
            sum = sum + t[b + ry - 1];
            ry &= ry - 1;
        }
        while (ly > ry) {
            sum = sum - t[b + ly - 1];
            ly &= ly - 1;
        }
        return sum;
    }

public:
    explicit SparseMatBIT(const std::vector<std::pair<Key, Key>>& pts) {
        xs.reserve(pts.size());
        for (const auto& p : pts)
            xs.push_back(p.first);
        std::sort(xs.begin(), xs.end());
        xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
        int m = int(xs.size());
        std::vector<std::pair<Key, int>> ord;
        ord.reserve(pts.size());
        for (const auto& [x, y] : pts) {
            int ix = int(std::lower_bound(xs.begin(), xs.end(), x) - xs.begin()) + 1;
            ord.emplace_back(y, ix);
        }
        std::sort(ord.begin(), ord.end(), [](const auto& a, const auto& b) {
            return a.first < b.first;
        });
        off.assign(m + 2, 0);
        std::vector<int> last(m + 1, -1);
        for (int k = 0; k < int(ord.size()); ++k) {
            const auto& [y, ix] = ord[k];
            for (int i = ix; i <= m; i += i & -i) {
                if (last[i] == -1 or ord[last[i]].first < y) {
                    last[i] = k;
                    ++off[i + 1];
                }
            }
        }
        for (int i = 1; i <= m; ++i)
            off[i + 1] += off[i];
        ys.resize(off[m + 1]);
        t.resize(off[m + 1]);
        std::vector<int> cur(off.begin(), off.begin() + m + 1);
        for (const auto& [y, ix] : ord) {
            for (int i = ix; i <= m; i += i & -i) {
                if (cur[i] == off[i] or ys[cur[i] - 1] < y)
                    ys[cur[i]++] = y;
            }
        }
    }

    void modify(Key x, Key y, const T& v) {
        auto at = std::lower_bound(xs.begin(), xs.end(), x);
        assert(at != xs.end() and *at == x);
        int m = int(xs.size());
        for (int i = int(at - xs.begin()) + 1; i <= m; i += i & -i) {
            int b = off[i], e = off[i + 1];
            auto it = std::lower_bound(ys.begin() + b, ys.begin() + e, y);
            assert(it != ys.begin() + e and *it == y);
            int len = e - b;
            for (int j = int(it - (ys.begin() + b)); j < len; j |= j + 1)
                t[b + j] = t[b + j] + v;
        }
    }

    T prefixQuery(Key x, Key y) const {
        T sum{};
        int at = int(std::lower_bound(xs.begin(), xs.end(), x) - xs.begin());
        for (int i = at; i > 0; i &= i - 1) {
            int b = off[i], e = off[i + 1];
            int j = int(std::lower_bound(ys.begin() + b, ys.begin() + e, y) - (ys.begin() + b));
            for (; j > 0; j &= j - 1)
                sum = sum + t[b + j - 1];
        }
        return sum;
    }

    T rangeQuery(Key xl, Key yl, Key xr, Key yr) const {
        assert(not (xr < xl) and not (yr < yl));
        if (!(xl < xr) or !(yl < yr))
            return T{};
        int lx = int(std::lower_bound(xs.begin(), xs.end(), xl) - xs.begin());
        int rx = int(std::lower_bound(xs.begin() + lx, xs.end(), xr) - xs.begin());
        T sum{};
        while (rx > lx) {
            sum = sum + diff(rx, yl, yr);
            rx &= rx - 1;
        }
        while (lx > rx) {
            sum = sum - diff(lx, yl, yr);
            lx &= lx - 1;
        }
        return sum;
    }
};
