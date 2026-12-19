#pragma once
#include "../../../../Headers/Headers.hpp"

template <class T>
class BellmanFord {
    static_assert(std::is_integral_v<T> and std::is_signed_v<T> and sizeof(T) <= 8);
    struct Edge {
        int x, y;
        T w;
    };
    int n;
    std::vector<Edge> ed{};

public:
    enum State { Unreachable, Finite, NegativeInfinity };
    struct Result {
        std::vector<State> state{};
        std::vector<__int128_t> dis{};
        std::vector<int> pre{}, cycle{};
    };

    explicit BellmanFord(int n) : n(n) {
        assert(n >= 0);
    }

    int add(int x, int y, T w) {
        assert(0 <= x and x < n and 0 <= y and y < n);
        assert(ed.size() < std::size_t(std::numeric_limits<int>::max()));
        int id = int(ed.size());
        ed.push_back({x, y, w});
        return id;
    }

    Result work(int s) const {
        assert(0 <= s and s < n);
        Result res;
        res.state.assign(n, Unreachable);
        res.dis.assign(n, 0);
        res.pre.assign(n, -1);
        int m = int(ed.size());
        std::vector<int> head(n + 1, 0);
        for (const auto &e : ed)
            ++head[e.x + 1];
        for (int i = 0; i < n; ++i)
            head[i + 1] += head[i];
        std::vector<int> to(m), eid(m), pos(head.begin(), head.begin() + n);
        std::vector<T> wt(m);
        for (int id = 0; id < m; ++id) {
            int k = pos[ed[id].x]++;
            to[k] = ed[id].y;
            wt[k] = ed[id].w;
            eid[k] = id;
        }
        res.state[s] = Finite;
        std::vector<int> cur{s}, nxt;
        std::vector<char> in(n, 0);
        nxt.reserve(n);
        for (int k = 0; k < n and !cur.empty(); ++k) {
            for (int x : cur) {
                __int128_t dx = res.dis[x];
                for (int e = head[x]; e < head[x + 1]; ++e) {
                    int y = to[e];
                    __int128_t d = dx + wt[e];
                    if (res.state[y] == Unreachable or d < res.dis[y]) {
                        res.dis[y] = d;
                        res.pre[y] = eid[e];
                        res.state[y] = Finite;
                        if (!in[y]) {
                            in[y] = 1;
                            nxt.push_back(y);
                        }
                    }
                }
            }
            for (int y : nxt)
                in[y] = 0;
            cur.swap(nxt);
            nxt.clear();
        }
        if (cur.empty())
            return res;
        int last = cur.back();
        for (int k = 0; k < n; ++k)
            last = ed[res.pre[last]].x;
        int x = last;
        do {
            res.cycle.push_back(res.pre[x]);
            x = ed[res.pre[x]].x;
        } while (x != last);
        std::reverse(res.cycle.begin(), res.cycle.end());
        for (int y : cur)
            res.state[y] = NegativeInfinity;
        for (std::size_t i = 0; i < cur.size(); ++i) {
            int u = cur[i];
            for (int e = head[u]; e < head[u + 1]; ++e) {
                int y = to[e];
                if (res.state[y] != NegativeInfinity) {
                    res.state[y] = NegativeInfinity;
                    cur.push_back(y);
                }
            }
        }
        return res;
    }
};
