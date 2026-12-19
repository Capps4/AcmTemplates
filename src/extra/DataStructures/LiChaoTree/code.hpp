#pragma once
#include "../../../../Headers/Headers.hpp"

template <class Line, class Cmp = std::greater<typename Line::Value>>
class LiChaoTree {
    using Key = typename Line::Key;
    std::vector<Key> keys;
    std::vector<Line> a{};
    std::vector<int> t;
    Cmp cmp;

    auto val(int id, int x) const { return a[id - 1][keys[x]]; }

    void put(int p, int l, int r, int id) {
        if (t[p] == 0) {
            t[p] = id;
            return;
        }
        int mid = l + (r - l) / 2;
        if (cmp(val(id, mid), val(t[p], mid)))
            std::swap(t[p], id);
        if (l == r)
            return;
        if (cmp(val(id, l), val(t[p], l)))
            put(p * 2, l, mid, id);
        else if (cmp(val(id, r), val(t[p], r)))
            put(p * 2 + 1, mid + 1, r, id);
    }

    void insert(int p, int l, int r, int u, int v, int id) {
        if (u <= l and r <= v) {
            put(p, l, r, id);
            return;
        }
        int mid = l + (r - l) / 2;
        if (u <= mid)
            insert(p * 2, l, mid, u, v, id);
        if (v > mid)
            insert(p * 2 + 1, mid + 1, r, u, v, id);
    }

    void ask(int p, int l, int r, int x, int &ans, typename Line::Value &best) const {
        int id = t[p];
        if (id != 0) {
            auto v = val(id, x);
            if (ans == 0 or cmp(v, best)) {
                ans = id;
                best = v;
            }
        }
        if (l == r)
            return;
        int mid = l + (r - l) / 2;
        if (x <= mid)
            ask(p * 2, l, mid, x, ans, best);
        else
            ask(p * 2 + 1, mid + 1, r, x, ans, best);
    }

public:
    explicit LiChaoTree(const std::vector<Key>& xs, Cmp c = {})
        : keys(xs), t(4 * std::max(std::size_t(1), xs.size()), 0), cmp(std::move(c)) {
        for (std::size_t i = 1; i < keys.size(); ++i)
            assert(keys[i - 1] < keys[i]);
    }

    // Half-open indices [l, r) in the registered key set.
    void insert(int l, int r, Line line) {
        assert(0 <= l and l <= r and r <= int(keys.size()));
        if (l == r)
            return;
        a.push_back(std::move(line));
        insert(1, 0, int(keys.size()) - 1, l, r - 1, int(a.size()));
    }

    Line queryLine(Key key) const {
        auto it = std::lower_bound(keys.begin(), keys.end(), key);
        assert(it != keys.end() and *it == key);
        int ans = 0;
        typename Line::Value best{};
        ask(1, 0, int(keys.size()) - 1, int(it - keys.begin()), ans, best);
        assert(ans != 0);
        return a[ans - 1];
    }

    typename Line::Value query(Key key) const { return queryLine(key)[key]; }
};
