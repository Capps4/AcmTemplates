#pragma once
#include "../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
template <class T, class G = std::common_type_t<T, long long>>
class Dijkstra {
    const std::vector<std::vector<std::pair<int, T>>> &adj;
    std::vector<std::vector<G>> dis;

    std::vector<G> get(int s) {
        int n = int(adj.size());
        std::vector<G> res(n, Inf);
        struct Item {
            G d;
            int u;
        };
        std::vector<Item> hp;
        hp.reserve(std::size_t(n) * 2 + 16);
        auto push = [&](Item val) {
            int i = int(hp.size());
            hp.push_back(val);
            while (i > 0) {
                int p = (i - 1) >> 2;
                if (hp[p].d <= val.d)
                    break;
                hp[i] = hp[p];
                i = p;
            }
            hp[i] = val;
        };
        auto pop = [&]() {
            Item top = hp[0], last = hp.back();
            hp.pop_back();
            int sz = int(hp.size());
            if (sz > 0) {
                int i = 0;
                for (;;) {
                    int c = (i << 2) + 1;
                    if (c >= sz)
                        break;
                    int best = c, end = std::min(sz, c + 4);
                    for (int k = c + 1; k < end; ++k)
                        if (hp[k].d < hp[best].d)
                            best = k;
                    if (last.d <= hp[best].d)
                        break;
                    hp[i] = hp[best];
                    i = best;
                }
                hp[i] = last;
            }
            return top;
        };
        res[s] = G();
        push({res[s], s});
        while (!hp.empty()) {
            auto [d, x] = pop();
            if (d > res[x])
                continue;
            for (const auto &[y, w] : adj[x]) {
                assert(w >= 0);
                if (w > Inf - d)
                    continue;
                G nd = d + w;
                if (nd < res[y]) {
                    res[y] = nd;
                    push({nd, y});
                }
            }
        }
        return res;
    }

public:
    static constexpr G Inf = std::numeric_limits<G>::max();

    Dijkstra(const std::vector<std::vector<std::pair<int, T>>> &g)
        : adj(g), dis(g.size()) {}

    Dijkstra(const std::vector<std::vector<std::pair<int, T>>> &&) = delete;

    G operator()(int x, int y) {
        assert(0 <= x and x < int(adj.size()) and 0 <= y and y < int(adj.size()));
        if (dis[x].empty())
            dis[x] = get(x);
        return dis[x][y];
    }
};

