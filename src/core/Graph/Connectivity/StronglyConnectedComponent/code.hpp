#pragma once
#include "../../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
class SCC {
    std::vector<int> q{};
    int top = 0, cur = 0;

    void dfs(const std::vector<std::vector<int>> &adj, int x) {
        dfn[x] = low[x] = cur++;
        q[top++] = x;
        for (int y : adj[x]) {
            if (dfn[y] == -1) {
                dfs(adj, y);
                low[x] = std::min(low[x], low[y]);
            } else if (bel[y] == -1) {
                low[x] = std::min(low[x], dfn[y]);
            }
        }
        if (dfn[x] == low[x]) {
            int y;
            do {
                y = q[--top];
                bel[y] = cntBlock;
            } while (y != x);
            ++cntBlock;
        }
    }

public:
    // original graph
    std::vector<int> dfn, low, bel;

    // shrinking graph
    std::vector<std::vector<int>> g{};
    int cntBlock = 0;

    explicit SCC(const std::vector<std::vector<int>> &adj, bool dag = true)
        : q(adj.size()), dfn(adj.size(), -1), low(adj.size()), bel(adj.size(), -1) {
        int n = int(adj.size());
        for (int i = 0; i < n; ++i)
            if (dfn[i] == -1)
                dfs(adj, i);
        std::vector<int>{}.swap(q);
        if (!dag)
            return;
        g.resize(cntBlock);
        for (int x = 0; x < n; ++x)
            for (int y : adj[x])
                if (bel[x] != bel[y])
                    g[bel[x]].push_back(bel[y]);
    }
};
