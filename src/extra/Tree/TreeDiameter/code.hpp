#pragma once
#include "../../../../Headers/Headers.hpp"

template <class T>
class TreeDiameter {
    static std::pair<int, long long> edge(int x) { return {x, 1}; }

    template <class W>
    static std::pair<int, long long> edge(const std::pair<int, W>& p) {
        return {p.first, static_cast<long long>(p.second)};
    }

    int far = -1;
    long long best = -1;

    void dfs(const std::vector<std::vector<T>>& adj, int x, int p, long long d) {
        if (d > best) {
            best = d;
            far = x;
        }
        for (const auto& v : adj[x]) {
            auto [y, w] = edge(v);
            assert(w >= 0);
            if (y != p) {
                assert(d <= std::numeric_limits<long long>::max() - w);
                dfs(adj, y, x, d + w);
            }
        }
    }

public:
    int v1 = -1, v2 = -1;
    long long diameter = 0;

    explicit TreeDiameter(const std::vector<std::vector<T>>& adj) {
        if (adj.empty())
            return;
        best = -1;
        dfs(adj, 0, -1, 0);
        v1 = far;
        best = -1;
        dfs(adj, v1, -1, 0);
        v2 = far;
        diameter = best;
    }
};
