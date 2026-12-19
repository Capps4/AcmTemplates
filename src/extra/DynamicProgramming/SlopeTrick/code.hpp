#pragma once
#include "../../../../Headers/Headers.hpp"

template <class T = long long>
class SlopeTrick {
    std::priority_queue<T> l{};
    std::priority_queue<T, std::vector<T>, std::greater<T>> r{};
    T dl{}, dr{}, mn{};

public:
    void addConstant(T x) {
        mn += x;
    }

    // f(x) += max(a - x, 0).
    void addLeft(T a) {
        if (r.empty() or a <= r.top() + dr) {
            l.push(a - dl);
            return;
        }
        T x = r.top() + dr;
        mn += a - x;
        r.pop();
        r.push(a - dr);
        l.push(x - dl);
    }

    // f(x) += max(x - a, 0).
    void addRight(T a) {
        if (l.empty() or a >= l.top() + dl) {
            r.push(a - dr);
            return;
        }
        T x = l.top() + dl;
        mn += x - a;
        l.pop();
        l.push(a - dl);
        r.push(x - dr);
    }

    void addAbs(T a) {
        addLeft(a);
        addRight(a);
    }

    void merge(SlopeTrick &b) {
        if (this == &b) {
            SlopeTrick cp = b;
            merge(cp);
            return;
        }
        if (l.size() + r.size() < b.l.size() + b.r.size()) {
            std::swap(l, b.l);
            std::swap(r, b.r);
            std::swap(dl, b.dl);
            std::swap(dr, b.dr);
            std::swap(mn, b.mn);
        }
        mn += b.mn;
        while (not b.l.empty()) {
            addLeft(b.l.top() + b.dl);
            b.l.pop();
        }
        while (not b.r.empty()) {
            addRight(b.r.top() + b.dr);
            b.r.pop();
        }
        b.dl = b.dr = b.mn = T{};
    }

    // f(x) <- min f(y), x - b <= y <= x - a.
    void shift(T a, T b) {
        assert(a <= b);
        if (not l.empty())
            dl += a;
        if (not r.empty())
            dr += b;
    }

    void shift(T a) {
        shift(a, a);
    }

    // f(x) <- min_{y <= x} f(y).
    void prefixMin() {
        r = {};
        dr = T{};
    }

    // f(x) <- min_{y >= x} f(y).
    void suffixMin() {
        l = {};
        dl = T{};
    }

    // One minimizer and the minimum value; the zero function chooses x = 0.
    std::pair<T, T> minimum() const {
        T x = not l.empty() ? l.top() + dl : not r.empty() ? r.top() + dr : T{};
        return {x, mn};
    }
};
