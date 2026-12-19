#pragma once
#include "../../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
class VertexBC {
    std::vector<int> q{};
    int top = 0, cur = 0, sqid = 0;

    void dfs(const std::vector<std::vector<int>> &adj, int x) {
        dfn[x] = low[x] = cur++;
        q[top++] = x;
        for (int y : adj[x]) {
            if (dfn[y] == -1) {
                dfs(adj, y);
                low[x] = std::min(low[x], low[y]);
                if (low[y] == dfn[x]) {
                    csqt.emplace_back();
                    int z;
                    do {
                        z = q[--top];
                        csqt[z].push_back(sqid);
                        csqt[sqid].push_back(z);
                    } while (z != y);
                    csqt[x].push_back(sqid);
                    csqt[sqid++].push_back(x);
                }
            } else {
                low[x] = std::min(low[x], dfn[y]);
            }
        }
    }

public:
    // original graph
    std::vector<int> dfn, low;
    std::vector<std::vector<int>> csqt; // 圆方树
    int componentNum = 0;

    explicit VertexBC(const std::vector<std::vector<int>> &adj)
        : q(adj.size()), sqid(int(adj.size())), dfn(adj.size(), -1), low(adj.size()),
          csqt(adj.size()) {
        int n = int(adj.size());
        csqt.reserve(std::size_t(n) * 2);
        for (int i = 0; i < n; ++i)
            if (dfn[i] == -1) {
                ++componentNum;
                dfs(adj, i);
                --top;
            }
        std::vector<int>{}.swap(q);
    }
};

