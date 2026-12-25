#pragma once
#include "../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
class CentroidDecomposition {
    struct Run {
        const std::vector<std::vector<int>> &adj;
        std::vector<std::vector<int>> *cdt;
        std::vector<int> &ord;
        std::vector<char> seen, ban;
        std::vector<int> siz;

        Run(const std::vector<std::vector<int>> &g,
            std::vector<std::vector<int>> *t,
            std::vector<int> &out)
            : adj(g), cdt(t), ord(out), seen(g.size()), ban(g.size()), siz(g.size()) {}

        Run(const Run &) = delete;
        Run &operator=(const Run &) = delete;

        int size(int u, int p) {
            seen[u] = 1;
            int s = 1;
            for (int v : adj[u]) {
                assert(0 <= v and v < int(adj.size()));
                if (v == p)
                    continue;
                assert(!seen[v]); // Input must be a forest.
                s += size(v, u);
            }
            return s;
        }

        // First post-order node with s > tot / 2 is strictly a true centroid.
        int dfs(int u, int tot, int fa, int p) {
            int s = 1;
            for (int v : adj[u]) {
                if (v == p or ban[v])
                    continue;
                int res = dfs(v, tot, fa, u);
                if (res == 0)
                    return 0;
                s += res;
            }
            if (s <= tot / 2) {
                siz[u] = s;
                return s;
            }
            ban[u] = 1;
            ord.push_back(u);
            if (cdt != nullptr and fa != -1)
                (*cdt)[fa].push_back(u);
            for (int v : adj[u]) {
                if (ban[v])
                    continue;
                int nsz = v == p ? tot - s : siz[v];
                if (nsz == 1) {
                    ban[v] = 1;
                    ord.push_back(v);
                    if (cdt != nullptr)
                        (*cdt)[u].push_back(v);
                } else {
                    dfs(v, nsz, u, -1);
                }
            }
            return 0;
        }
    };

public:
    std::vector<int> dfsOrder{};

    explicit CentroidDecomposition(const std::vector<std::vector<int>> &adj,
                                   std::vector<std::vector<int>> *cdt = nullptr) {
        int n = int(adj.size());
        assert(cdt != &adj);
        if (cdt != nullptr)
            cdt->assign(n, {});
        dfsOrder.reserve(n);
        Run run(adj, cdt, dfsOrder);
        for (int rt = 0; rt < n; ++rt) {
            if (run.ban[rt])
                continue;
            int tot = run.size(rt, -1);
            run.dfs(rt, tot, -1, -1);
        }
    }
};
