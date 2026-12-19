#pragma once
#include "Include.hpp"

template <class T, class G = long double>
G closestPair(std::vector<Point<T>> ps) {
    std::sort(ps.begin(), ps.end());
    int n = int(ps.size());
    std::vector<Point<T>> buf(n);
    G ans = std::numeric_limits<G>::max();
    auto cmp = [](const auto& a, const auto& b) {
        return a.y < b.y;
    };
    auto work = [&](auto&& self, int l, int r) -> void {
        if (r - l <= 16) {
            for (int i = l; i < r; ++i) {
                G px = G(ps[i].x), py = G(ps[i].y);
                for (int j = i + 1; j < r; ++j) {
                    G dx = px - G(ps[j].x), dy = py - G(ps[j].y);
                    ans = std::min(ans, dx * dx + dy * dy);
                }
            }
            std::sort(ps.begin() + l, ps.begin() + r, cmp);
            return;
        }
        int mid = l + (r - l) / 2;
        G mx = G(ps[mid].x);
        self(self, l, mid);
        if (ans == G(0))
            return;
        self(self, mid, r);
        if (ans == G(0))
            return;
        // Each child returns its points sorted by y; save the split x beforehand.
        std::merge(ps.begin() + l, ps.begin() + mid, ps.begin() + mid, ps.begin() + r,
                   buf.begin() + l, cmp);
        std::copy(buf.begin() + l, buf.begin() + r, ps.begin() + l);
        int cnt = 0;
        for (int i = l; i < r; ++i) {
            G px = G(ps[i].x), dx0 = px - mx;
            if (dx0 * dx0 >= ans)
                continue;
            G py = G(ps[i].y);
            for (int j = cnt - 1; j >= 0; --j) {
                G dy = py - G(buf[j].y), dy2 = dy * dy;
                if (dy2 >= ans)
                    break;
                G dx = px - G(buf[j].x);
                G d2 = dx * dx + dy2;
                if (d2 < ans)
                    ans = d2;
            }
            buf[cnt++] = ps[i];
        }
    };
    work(work, 0, n);
    return ans;
}
