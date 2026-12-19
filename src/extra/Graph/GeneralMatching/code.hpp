#pragma once
#include "../../../../Headers/Headers.hpp"

class GeneralMatching {
    int n, tim = 0;
    std::vector<std::vector<int>> g;
    std::vector<int> pre{}, base{}, q{}, vis{}, bls{};
    std::vector<char> typ{};

    int find(int x) {
        while (base[x] != x) {
            base[x] = base[base[x]];
            x = base[x];
        }
        return x;
    }

    int lca(int x, int y) {
        ++tim;
        for (;;) {
            if (x != -1) {
                x = find(x);
                if (vis[x] == tim)
                    return x;
                vis[x] = tim;
                x = mate[x] == -1 ? -1 : pre[mate[x]];
            }
            std::swap(x, y);
        }
    }

    void walk(int x, int b, int y) {
        while (find(x) != b) {
            bls.push_back(find(x));
            pre[x] = y;
            y = mate[x];
            if (typ[y] == 2) {
                typ[y] = 1;
                q.push_back(y);
            }
            bls.push_back(find(y));
            x = pre[y];
        }
    }

    bool aug(int s) {
        pre.assign(n, -1);
        typ.assign(n, 0);
        base.resize(n);
        std::iota(base.begin(), base.end(), 0);
        q.assign(1, s);
        typ[s] = 1;
        for (int i = 0; i < int(q.size()); ++i) {
            int x = q[i];
            for (int y : g[x]) {
                if (find(x) == find(y) or typ[y] == 2)
                    continue;
                if (typ[y] == 1) {
                    int b = lca(x, y);
                    bls.clear();
                    walk(x, b, y);
                    walk(y, b, x);
                    for (int u : bls)
                        base[find(u)] = b;
                } else {
                    pre[y] = x;
                    typ[y] = 2;
                    if (mate[y] == -1) {
                        while (y != -1) {
                            int z = pre[y], t = mate[z];
                            mate[y] = z;
                            mate[z] = y;
                            y = t;
                        }
                        return true;
                    }
                    int z = mate[y];
                    typ[z] = 1;
                    q.push_back(z);
                }
            }
        }
        return false;
    }

public:
    std::vector<int> mate;

    explicit GeneralMatching(int n) : n(n), g(std::max(0, n)), mate(std::max(0, n), -1) {
        assert(n >= 0);
    }

    void add(int x, int y) {
        assert(0 <= x and x < n and 0 <= y and y < n);
        if (x != y) {
            g[x].push_back(y);
            g[y].push_back(x);
        }
    }

    int work() {
        vis.assign(n, 0);
        tim = 0;
        q.reserve(n);
        bls.reserve(n);
        int cnt = (n - int(std::count(mate.begin(), mate.end(), -1))) / 2;
        for (int x = 0; x < n; ++x) {
            if (mate[x] != -1)
                continue;
            for (int y : g[x]) {
                if (mate[y] == -1) {
                    mate[x] = y;
                    mate[y] = x;
                    ++cnt;
                    break;
                }
            }
        }
        for (int x = 0; x < n; ++x) {
            if (mate[x] == -1 and aug(x))
                ++cnt;
        }
        return cnt;
    }
};
