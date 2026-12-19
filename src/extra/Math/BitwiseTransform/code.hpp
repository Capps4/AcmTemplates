#pragma once
#include "../../../../Headers/Headers.hpp"

enum class BitwiseOp { Xor, And, Or };

template <BitwiseOp Op, class T>
void bitwiseTransform(std::vector<T> &a, bool inv = false) {
    std::size_t n = a.size();
    assert(n == 0 or (n & (n - 1)) == 0);
    if constexpr (Op == BitwiseOp::Xor) {
        for (std::size_t k = 1; k < n; k <<= 1)
            for (std::size_t i = 0; i < n; i += k << 1)
                for (std::size_t j = 0; j < k; ++j) {
                    T u = a[i + j], v = a[i + j + k];
                    a[i + j] = u + v;
                    a[i + j + k] = u - v;
                }
        if (inv and n != 0) {
            if constexpr (std::is_unsigned_v<T>) {
                int lg = __builtin_ctzll(n);
                for (auto &x : a)
                    x >>= lg;
            } else if constexpr (std::is_integral_v<T>) {
                for (auto &x : a)
                    x /= T(n);
            } else {
                T iv = T(1) / T(n);
                for (auto &x : a)
                    x *= iv;
            }
        }
    } else if constexpr (Op == BitwiseOp::And) {
        if (inv) {
            for (std::size_t k = 1; k < n; k <<= 1)
                for (std::size_t i = 0; i < n; i += k << 1)
                    for (std::size_t j = 0; j < k; ++j)
                        a[i + j] -= a[i + j + k];
        } else {
            for (std::size_t k = 1; k < n; k <<= 1)
                for (std::size_t i = 0; i < n; i += k << 1)
                    for (std::size_t j = 0; j < k; ++j)
                        a[i + j] += a[i + j + k];
        }
    } else {
        if (inv) {
            for (std::size_t k = 1; k < n; k <<= 1)
                for (std::size_t i = 0; i < n; i += k << 1)
                    for (std::size_t j = 0; j < k; ++j)
                        a[i + j + k] -= a[i + j];
        } else {
            for (std::size_t k = 1; k < n; k <<= 1)
                for (std::size_t i = 0; i < n; i += k << 1)
                    for (std::size_t j = 0; j < k; ++j)
                        a[i + j + k] += a[i + j];
        }
    }
}

template <BitwiseOp Op, class T>
std::vector<T> bitwiseConvolution(std::vector<T> a, std::vector<T> b) {
    assert(a.size() == b.size());
    bitwiseTransform<Op>(a);
    bitwiseTransform<Op>(b);
    for (std::size_t i = 0; i < a.size(); ++i)
        a[i] *= b[i];
    bitwiseTransform<Op>(a, true);
    return a;
}
