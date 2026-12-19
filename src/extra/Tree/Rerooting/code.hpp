#pragma once
#include "../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
template <class T>
class Rerooting {
public:
    std::vector<T> ans;

    template <class M, class L, class F>
    Rerooting(const std::vector<std::vector<int>> &adj, const T &e, M op, L lift, F put)
        : ans(adj.size(), e) {
        int n = int(adj.size());
        std::vector<int> fa(n, -2), q;
        q.reserve(n);
        for (int rt = 0; rt < n; ++rt) {
            if (fa[rt] != -2)
                continue;
            fa[rt] = -1;
            q.push_back(rt);
            for (int i = int(q.size()) - 1; i < int(q.size()); ++i) {
                int x = q[i];
                for (int y : adj[x]) {
                    assert(0 <= y and y < n);
                    if (y == fa[x])
                        continue;
                    assert(fa[y] == -2); // Input must be an undirected forest.
                    fa[y] = x;
                    q.push_back(y);
                }
            }
        }
        std::vector<T> down(n, e), up(n, e), pre;
        for (int i = n - 1; i >= 0; --i) {
            int x = q[i];
            T val = e;
            bool has = false;
            for (int y : adj[x]) {
                if (y != fa[x]) {
                    val = has ? op(val, down[y]) : down[y];
                    has = true;
                }
            }
            if (fa[x] != -1)
                down[x] = lift(put(val, x), x, fa[x]);
        }
        for (int x : q) {
            int d = int(adj[x].size());
            if (d == 0) {
                ans[x] = put(e, x);
                continue;
            }
            pre.assign(1, e);
            pre.reserve(d + 1);
            for (int i = 0; i < d; ++i) {
                int y = adj[x][i];
                const T &v = y == fa[x] ? up[x] : down[y];
                pre.push_back(i == 0 ? v : op(pre.back(), v));
            }
            ans[x] = put(pre[d], x);
            T suf = e;
            for (int i = d - 1; i >= 0; --i) {
                int y = adj[x][i];
                if (y != fa[x]) {
                    T ex = i == d - 1 ? pre[i] : (i == 0 ? suf : op(pre[i], suf));
                    up[y] = lift(put(ex, x), x, y);
                }
                if (i > 0) {
                    const T &v = y == fa[x] ? up[x] : down[y];
                    suf = i == d - 1 ? v : op(v, suf);
                }
            }
        }
    }
};
