#pragma once
#include "../../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
class EdgeBC {
    std::vector<int> q{};
    int top = 0, cur = 0;

    void dfs(const std::vector<std::vector<int>> &adj, int x, int fa) {
        dfn[x] = low[x] = cur++;
        q[top++] = x;
        for (int y : adj[x]) {
            if (y == fa) {
                fa = ~fa; // Skip one parent edge; parallel edges are back edges.
                continue;
            }
            if (dfn[y] == -1) {
                dfs(adj, y, x);
                low[x] = std::min(low[x], low[y]);
            } else {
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
    std::vector<int> dfn, low, bel, cutDeg;

    // shrinking graph
    std::vector<std::vector<int>> g{};
    int cntBlock = 0, componentNum = 0;

    explicit EdgeBC(const std::vector<std::vector<int>> &adj)
        : q(adj.size()), dfn(adj.size(), -1), low(adj.size()), bel(adj.size(), -1),
          cutDeg(adj.size()) {
        int n = int(adj.size());
        for (int i = 0; i < n; ++i)
            if (dfn[i] == -1) {
                ++componentNum;
                dfs(adj, i, -1);
            }
        std::vector<int>{}.swap(q);
        g.resize(cntBlock);
        for (int x = 0; x < n; ++x)
            for (int y : adj[x])
                if (bel[x] != bel[y]) {
                    ++cutDeg[x];
                    g[bel[x]].push_back(bel[y]);
                }
    }
};

