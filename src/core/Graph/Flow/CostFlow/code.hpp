#pragma once
#include "../../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
enum CostFlowMode {
    MAX_FLOW_MIN_COST, // 优先流量最大，然后费用最小
    MIN_COST_MAX_FLOW, // 优先费用最小，然后流量最大
    MIN_COST_MIN_FLOW  // 优先费用最小，然后流量最小
};

template <class Cap, class Fee>
class CostFlow {
    static_assert(std::is_integral_v<Cap> and !std::is_same_v<Cap, bool> and sizeof(Cap) <= 8);
    static_assert(std::is_integral_v<Fee> and std::is_signed_v<Fee> and sizeof(Fee) <= 8);
    struct Edge {
        int to;
        Cap cap;
        Fee fee;

        Edge(int to, Cap cap, Fee fee)
            : to{to}, cap{cap}, fee{fee} {}
    };

    using Wide = std::conditional_t<(sizeof(Fee) <= 4), long long, __int128_t>;
    struct Item {
        Wide d;
        int u;
    };
    static constexpr Wide Inf = sizeof(Fee) <= 4 ? Wide(1LL << 60) : (Wide(1) << 126);
    std::vector<Item> hp{};
    std::vector<int> cur{};
    std::vector<char> vis{};
    bool chg = false;

    void push(Item val) {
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
    }

    Item pop() {
        Item res = hp[0], last = hp.back();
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
        return res;
    }

    // Rebuild potentials when negative edges or prior mutations exist.
    void init(int s) {
        pot.assign(n, 0);
        if (!chg)
            return;
        bool neg = false;
        for (const auto &arc : edge)
            if (arc.cap > 0 and arc.fee < 0) {
                neg = true;
                break;
            }
        if (!neg)
            return;
        dist.assign(n, Inf);
        dist[s] = 0;
        std::deque<int> q{s};
        std::vector<char> inq(n, 0);
        std::vector<int> len(n, 0);
        inq[s] = 1;
        while (!q.empty()) {
            int x = q.front();
            q.pop_front();
            inq[x] = 0;
            for (int i : adj[x]) {
                const auto &arc = edge[i];
                int y = arc.to;
                if (arc.cap == 0 or dist[y] <= dist[x] + arc.fee)
                    continue;
                dist[y] = dist[x] + arc.fee;
                len[y] = len[x] + 1;
                if (len[y] >= n)
                    throw std::domain_error("CostFlow: reachable neg cycle");
                if (!inq[y]) {
                    if (!q.empty() and dist[y] < dist[q.front()])
                        q.push_front(y);
                    else
                        q.push_back(y);
                    inq[y] = 1;
                }
            }
        }
        for (int x = 0; x < n; ++x)
            if (dist[x] != Inf)
                pot[x] = dist[x];
    }

    bool dijkstra(int s, int t) {
        dist.assign(n, Inf);
        pre.assign(n, -1);
        hp.clear();
        dist[s] = 0;
        push({0, s});
        while (!hp.empty()) {
            auto [d, x] = pop();
            if (dist[x] < d)
                continue;
            Wide px = pot[x];
            for (int i : adj[x]) {
                const auto &arc = edge[i];
                if (arc.cap == 0)
                    continue;
                int y = arc.to;
                Wide nd = d + px - pot[y] + arc.fee;
                if (nd < dist[y]) {
                    dist[y] = nd;
                    pre[y] = i;
                    push({nd, y});
                }
            }
        }
        return dist[t] != Inf;
    }

    Cap dfs(int u, int t, Cap f) {
        if (u == t)
            return f;
        vis[u] = 1;
        Cap rem = f;
        Wide pu = pot[u];
        for (int &i = cur[u]; i < int(adj[u].size()); ++i) {
            int id = adj[u][i], v = edge[id].to;
            if (edge[id].cap > 0 and !vis[v] and pu + edge[id].fee == pot[v]) {
                Cap out = dfs(v, t, std::min(rem, edge[id].cap));
                if (out > 0) {
                    edge[id].cap -= out;
                    edge[id ^ 1].cap += out;
                    rem -= out;
                    if (rem == 0)
                        break;
                }
            }
        }
        if (rem == 0)
            vis[u] = 0;
        return f - rem;
    }

public:
    const int n;

    std::vector<Edge> edge{};
    std::vector<std::vector<int>> adj;

    std::vector<Wide> pot{}, dist{};
    std::vector<int> pre{};

    explicit CostFlow(int n)
        : n(n), adj(n) {}

    void add(int x, int y, Cap cap, Fee fee) {
        assert(0 <= x and x < n and 0 <= y and y < n);
        assert(cap >= 0 and fee != std::numeric_limits<Fee>::min());
        if (cap > 0 and fee < 0)
            chg = true;
        adj[x].push_back(int(edge.size()));
        edge.emplace_back(y, cap, fee);
        adj[y].push_back(int(edge.size()));
        edge.emplace_back(x, 0, -fee);
    }

    // Additional flow/cost only. Capacities remain in the residual network.
    template <CostFlowMode mode = MAX_FLOW_MIN_COST>
    std::pair<Cap, Fee> work(int s, int t, Cap lim = std::numeric_limits<Cap>::max()) {
        static_assert(mode == MAX_FLOW_MIN_COST or mode == MIN_COST_MAX_FLOW or
                      mode == MIN_COST_MIN_FLOW);
        assert(0 <= s and s < n and 0 <= t and t < n);
        assert(lim >= 0);
        if (s == t or lim == 0)
            return {0, 0};
        Cap flow = 0;
        Fee cost = 0;
        hp.reserve(edge.size() + 16);
        init(s);
        chg = true;
        while (flow < lim and dijkstra(s, t)) {
            for (int x = 0; x < n; ++x)
                if (dist[x] != Inf)
                    pot[x] += dist[x];
            __int128_t fee = __int128_t(pot[t]) - __int128_t(pot[s]);
            if constexpr (mode == MIN_COST_MAX_FLOW) {
                if (fee > 0)
                    break;
            }
            if constexpr (mode == MIN_COST_MIN_FLOW) {
                if (fee >= 0)
                    break;
            }
            Cap want = lim - flow;
            bool safe = (fee == 0);
            if (!safe) {
                __int128_t room = fee > 0 ? __int128_t(std::numeric_limits<Fee>::max()) - cost
                                          : __int128_t(cost) - std::numeric_limits<Fee>::min();
                __int128_t capL = room / (fee > 0 ? fee : -fee);
                safe = (capL >= __int128_t(want));
            }
            Cap aug = 0;
            if (safe) {
                cur.assign(n, 0);
                vis.assign(n, 0);
                aug = dfs(s, t, want);
            } else {
                // Strong exception safety: verify single-path overflow before mutating capacities.
                aug = want;
                for (int x = t; x != s; x = edge[pre[x] ^ 1].to)
                    aug = std::min(aug, edge[pre[x]].cap);
                __int128_t dc, sum;
                if (__builtin_mul_overflow(__int128_t(aug), fee, &dc) or
                    __builtin_add_overflow(__int128_t(cost), dc, &sum) or
                    sum < std::numeric_limits<Fee>::min() or
                    sum > std::numeric_limits<Fee>::max())
                    throw std::overflow_error("CostFlow: result cost does not fit Fee");
                for (int x = t; x != s; x = edge[pre[x] ^ 1].to) {
                    edge[pre[x]].cap -= aug;
                    edge[pre[x] ^ 1].cap += aug;
                }
            }
            flow += aug;
            cost = Fee(__int128_t(cost) + __int128_t(aug) * fee);
        }
        return {flow, cost};
    }
};
