#pragma once
#include "Include.hpp"

namespace _delaunay {
using ld = long double;
using P = Point<ld>;
using PS = std::vector<P>;
// 对四个不同的点判断四点共圆（行列式法）
// d在abc外接圆外return 1, 内return -1, 圆上return 0
inline int inc(P a, P b, P c, P d) {
    ld ax = a.x - d.x, ay = a.y - d.y;
    ld bx = b.x - d.x, by = b.y - d.y;
    ld cx = c.x - d.x, cy = c.y - d.y;
    ld ori = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    ld a2 = ax * ax + ay * ay;
    ld b2 = bx * bx + by * by;
    ld c2 = cx * cx + cy * cy;
    ld det = a2 * (bx * cy - by * cx) - b2 * (ax * cy - ay * cx) + c2 * (ax * by - ay * bx);
    ld err = a2 * (std::abs(bx * cy) + std::abs(by * cx))
           + b2 * (std::abs(ax * cy) + std::abs(ay * cx))
           + c2 * (std::abs(ax * by) + std::abs(ay * bx));
    if (std::abs(det) <= err * (16 * std::numeric_limits<ld>::epsilon())) {
        return 0;
    }
    return (det > 0) == (ori > 0) ? -1 : 1;
}

struct Delaunay {
    struct Edge {
        Edge *l, *r, *inv;
        int face, from;

        Edge() : l(nullptr), r(nullptr), inv(nullptr), face(0), from(-1) {}
        Edge(const Edge&) = delete;
        Edge& operator=(const Edge&) = delete;
    };

    void join(Edge *e0, Edge *e1, Edge *e2, int fid) {
        e0->r = e1;
        e2->l = e1;
        e1->r = e2;
        e0->l = e2;
        e2->r = e0;
        e1->l = e0;
        e0->face = fid;
        e1->face = fid;
        e2->face = fid;
        face[fid] = e0;
    }

    void init() {
        vertex.resize(n + 3);
        pool = std::make_unique<Edge[]>(6 * std::size_t(n) + 6);
        used = 0;

        // 加三个点构造全局三角形
        ps.emplace_back(Inf * 10, Inf);
        ps.emplace_back(-Inf, Inf);
        ps.emplace_back(-Inf, -Inf * 10);

        Edge *e[6];
        for (int i = 0; i < 6; ++i)
            e[i] = &pool[used++];

        e[0]->from = n;
        e[5]->from = n;
        e[1]->from = n + 1;
        e[3]->from = n + 1;
        e[2]->from = n + 2;
        e[4]->from = n + 2;

        for (int i = 0; i < 3; i++) {
            e[i]->inv = e[i + 3];
            e[i + 3]->inv = e[i];
        }

        face.reserve(2 * std::size_t(n) + 2);
        face.resize(2);
        join(e[0], e[1], e[2], 0);
        join(e[5], e[4], e[3], 1);

        for (int i = 0; i < 3; i++)
            vertex[i + n] = e[i];
    }

    std::vector<Edge *> vertex, face;
    PS ps;
    const int n;
    std::unique_ptr<Edge[]> pool{};
    int used = 0;

    Delaunay(const Delaunay&) = delete;
    Delaunay& operator=(const Delaunay&) = delete;

    static constexpr int Inf = int(1e8);
    explicit Delaunay(const PS &pts)
        : vertex(), face(), ps(pts), n(int(pts.size())) {
        for (const auto& p : ps) {
            assert(std::isfinite(p.x) and std::isfinite(p.y));
            assert(std::abs(p.x) < Inf and std::abs(p.y) < Inf);
        }
        if (n < 3)
            return;
        init();

        // BRIO: doubling random rounds with local serpentine spatial order.
        std::vector<int> ord(n);
        std::iota(ord.begin(), ord.end(), 0);
        std::uint64_t rng = 0x243f6a8885a308d3ULL ^ std::uint64_t(n);
        for (int i = n - 1; i > 0; --i) {
            rng += 0x9e3779b97f4a7c15ULL;
            std::uint64_t z = rng;
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
            z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
            z ^= z >> 31;
            std::swap(ord[i], ord[z % std::uint64_t(i + 1)]);
        }
        std::vector<int> cuts;
        for (int end = n; end > 32; end >>= 1)
            cuts.push_back(end);
        cuts.push_back(0);
        std::reverse(cuts.begin(), cuts.end());
        for (std::size_t r = 1; r < cuts.size(); ++r) {
            int l = cuts[r - 1], hi = cuts[r], len = hi - l;
            if (len <= 1)
                continue;
            std::sort(ord.begin() + l, ord.begin() + hi,
                      [&](int u, int v) { return ps[u].x < ps[v].x; });
            int step = std::max(1, int(std::sqrt(double(len))));
            for (int s = l, par = 0; s < hi; s += step, par ^= 1) {
                int e = std::min(hi, s + step);
                std::sort(ord.begin() + s, ord.begin() + e, [&](int u, int v) {
                    return par ? ps[u].y > ps[v].y : ps[u].y < ps[v].y;
                });
            }
        }

        int cur = 1;
        for (int pid : ord) {
            int fid = find(ps[pid], cur);
            put(pid, fid);

            Edge *e = vertex[pid];
            for (int j = 0; j < 3; j++) {
                if (flip(pid, e->r->inv)) {
                    e = e->l->inv;
                    j -= 2;
                } else {
                    e = e->inv->r;
                }
            }
            cur = vertex[pid]->face;
        }
    }

    static ld ori(const P &a, const P &b, const P &p) {
        return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
    }

    bool has(const P &p, int fid) const {
        Edge *e = face[fid];
        return ori(ps[e->from], ps[e->r->from], p) <= 0
           and ori(ps[e->r->from], ps[e->r->r->from], p) <= 0
           and ori(ps[e->r->r->from], ps[e->from], p) <= 0;
    }

    int find(const P &p, int s) const {
        Edge *cur = face[s];
        int lim = int(face.size()) * 2 + 4;
        for (int step = 0; step < lim; ++step) {
            Edge *e0 = cur, *e1 = cur->r, *e2 = e1->r;
            if (e0->inv->face != 0 and ori(ps[e0->from], ps[e1->from], p) > 0) {
                cur = e0->inv;
            } else if (e1->inv->face != 0 and ori(ps[e1->from], ps[e2->from], p) > 0) {
                cur = e1->inv;
            } else if (e2->inv->face != 0 and ori(ps[e2->from], ps[e0->from], p) > 0) {
                cur = e2->inv;
            } else {
                if (has(p, cur->face))
                    return cur->face;
                break;
            }
        }
        for (int fid = 1; fid < int(face.size()); ++fid) {
            if (has(p, fid))
                return fid;
        }
        throw std::domain_error("Delaunay: degenerate or numerically unstable point");
    }

    void put(int pid, int f0) {
        int fid[3] = {f0, int(face.size()), int(face.size()) + 1};
        face.resize(face.size() + 2);

        Edge *e[6];
        for (int i = 0; i < 6; i++)
            e[i] = &pool[used++];
        for (int i = 0; i < 6; i++)
            e[i]->inv = e[i ^ 1];

        e[1]->from = pid;
        e[3]->from = pid;
        e[5]->from = pid;
        Edge *tmpe = face[fid[0]];
        int r = 0, l = 5;
        for (int j = 0; j < 3; j++) {
            Edge *tmpr = tmpe->r;
            e[r]->from = tmpr->from;
            join(e[l], tmpe, e[r], fid[j]);
            r = (r + 2) % 6;
            l = (l + 2) % 6;
            tmpe = tmpr;
        }
        vertex[pid] = e[1];
    }

    bool flip(int pid, Edge *e) {
        if (e->face == 0)
            return false;

        auto fir = e->inv->l;
        int res = inc(ps[pid], ps[fir->r->from], ps[fir->l->from], ps[e->l->from]);
        if (res >= 0)
            return false;

        int fid[2] = {fir->face, e->face};
        auto ev = e->inv;
        auto sec = e->r, thir = e->l, four = fir->l;
        int u = e->from, v = ev->from;

        join(fir, sec, ev, fid[0]);
        join(e, thir, four, fid[1]);
        e->from = pid;
        ev->from = thir->from;
        if (vertex[u] == e)
            vertex[u] = four;
        if (vertex[v] == ev)
            vertex[v] = sec;
        return true;
    }
};
} // namespace _delaunay

using Delaunay = _delaunay::Delaunay;
