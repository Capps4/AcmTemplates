#pragma once
#include "Include.hpp"

template <int D = 3, class T = long long>
std::vector<T> partialOrder(const std::vector<std::array<int, D>>& a, const std::vector<int>& w) {
    static_assert(D == 3);
    assert(a.size() == w.size());
    int n = int(a.size());
    if (n == 0)
        return {};
    std::vector<int> ord(n);
    std::iota(ord.begin(), ord.end(), 0);
    std::sort(ord.begin(), ord.end(), [&](int u, int v) { return a[u] < a[v]; });
    struct Node {
        int y, z, id;
        T w;
    };
    std::vector<Node> nd;
    nd.reserve(n);
    std::vector<int> grp(n), keys;
    keys.reserve(n);
    for (int k = 0; k < n; ++k) {
        int u = ord[k];
        if (k == 0 or a[u] != a[ord[k - 1]]) {
            int id = int(nd.size());
            nd.push_back({a[u][1], a[u][2], id, T(w[u])});
            keys.push_back(a[u][2]);
        } else {
            nd.back().w += T(w[u]);
        }
        grp[u] = int(nd.size()) - 1;
    }
    int m = int(nd.size());
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    std::vector<T> ans(m);
    for (int i = 0; i < m; ++i) {
        nd[i].z = int(std::lower_bound(keys.begin(), keys.end(), nd[i].z) - keys.begin());
        ans[i] = nd[i].w;
    }
    std::vector<Node> tmp(m);
    Fenwick<T> tr(int(keys.size()));
    auto work = [&](auto&& self, int l, int r) -> void {
        if (r - l <= 1)
            return;
        int mid = l + (r - l) / 2;
        self(self, l, mid);
        self(self, mid, r);
        int i = l, j = mid, k = l;
        while (i < mid and j < r) {
            if (nd[i].y <= nd[j].y) {
                tr.modify(nd[i].z, nd[i].w);
                tmp[k++] = nd[i++];
            } else {
                ans[nd[j].id] += tr.query(nd[j].z);
                tmp[k++] = nd[j++];
            }
        }
        int used = i;
        while (i < mid)
            tmp[k++] = nd[i++];
        while (j < r) {
            ans[nd[j].id] += tr.query(nd[j].z);
            tmp[k++] = nd[j++];
        }
        for (int p = l; p < used; ++p)
            tr.modify(nd[p].z, T{} - nd[p].w);
        std::copy(tmp.begin() + l, tmp.begin() + r, nd.begin() + l);
    };
    work(work, 0, m);
    std::vector<T> res(n);
    for (int i = 0; i < n; ++i)
        res[i] = ans[grp[i]];
    return res;
}
