#pragma once
#include "../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
class CentroidDecomposition {
public:
    std::vector<int> dfsOrder{};

    explicit CentroidDecomposition(const std::vector<std::vector<int>> &adj,
                                   std::vector<std::vector<int>> *cdt = nullptr) {
        int n = int(adj.size());
        assert(cdt != &adj);
        if (cdt != nullptr)
            cdt->assign(n, {});
        std::vector<char> ban(n);
        std::vector<int> fa(n), siz(n), mx(n), vs;
        std::vector<std::pair<int, int>> q;
        vs.reserve(n);
        q.reserve(n);
        dfsOrder.reserve(n);
        for (int root = 0; root < n; ++root) {
            if (ban[root])
                continue;
            q.emplace_back(root, -1);
            while (!q.empty()) {
                auto [s, p] = q.back();
                q.pop_back();
                vs.clear();
                vs.push_back(s);
                fa[s] = -1;
                for (int i = 0; i < int(vs.size()); ++i) {
                    int x = vs[i];
                    siz[x] = 1;
                    mx[x] = 0;
                    for (int y : adj[x]) {
                        assert(0 <= y and y < n);
                        if (ban[y] or y == fa[x])
                            continue;
                        assert(vs.size() < adj.size()); // Input must be a forest.
                        fa[y] = x;
                        vs.push_back(y);
                    }
                }
                int tot = int(vs.size()), rt = s;
                if (tot > 2) {
                    int half = tot >> 1;
                    for (int i = tot - 1; i >= 0; --i) {
                        int x = vs[i];
                        if (mx[x] <= half and tot - siz[x] <= half)
                            rt = x;
                        int f = fa[x];
                        if (f != -1) {
                            siz[f] += siz[x];
                            if (siz[x] > mx[f])
                                mx[f] = siz[x];
                        }
                    }
                }
                ban[rt] = 1;
                dfsOrder.push_back(rt);
                if (cdt != nullptr and p != -1)
                    (*cdt)[p].push_back(rt);
                for (auto it = adj[rt].rbegin(); it != adj[rt].rend(); ++it)
                    if (!ban[*it])
                        q.emplace_back(*it, rt);
            }
        }
    }
};
