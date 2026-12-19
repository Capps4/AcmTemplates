#pragma once
#include "../../../../Headers/Headers.hpp"

template <class T, class F = std::plus<T>>
class SWAG {
    F f;
    std::vector<T> a{}, b{};
    std::optional<T> aSum{};

public:
    explicit SWAG(F op = {}) : f(std::move(op)) {}

    bool empty() const {
        return a.empty() and b.empty();
    }

    std::size_t size() const {
        return a.size() + b.size();
    }

    void push(T val) {
        aSum = aSum ? f(*aSum, val) : val;
        a.push_back(std::move(val));
    }

    void pop() {
        assert(not empty());
        if (not b.empty()) {
            b.pop_back();
            return;
        }
        if (a.size() > 1) {
            b.reserve(a.size() - 1);
            b.push_back(std::move(a.back()));
            for (std::size_t i = a.size() - 1; i > 1; --i)
                b.push_back(f(a[i - 1], b.back()));
        }
        a.clear();
        aSum.reset();
    }

    T query() const {
        assert(not empty());
        if (not aSum)
            return b.back();
        if (b.empty())
            return *aSum;
        return f(b.back(), *aSum);
    }
};
