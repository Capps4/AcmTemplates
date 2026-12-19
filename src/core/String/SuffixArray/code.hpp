#pragma once
#include "../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
class SuffixArray {
    template <class Vec>
    static std::vector<int> sais(const Vec &s, int m) {
        int n = int(s.size());
        if (n == 0)
            return {};
        if (n == 1)
            return {0};
        if (n == 2)
            return s[0] < s[1] ? std::vector<int>{0, 1} : std::vector<int>{1, 0};
        std::vector<int> sa(n), sumL(m), endS(m), buf(m);
        std::vector<char> ls(n);
        for (int i = n - 2; i >= 0; --i)
            ls[i] = s[i] == s[i + 1] ? ls[i + 1] : char(s[i] < s[i + 1]);
        for (int i = 0; i < n; ++i)
            ++(ls[i] ? endS[s[i]] : sumL[s[i]]);
        for (int i = 0, acc = 0; i < m; ++i) {
            int cL = sumL[i], cS = endS[i];
            sumL[i] = acc;
            acc += cL + cS;
            endS[i] = acc;
        }
        auto ind = [&](const std::vector<int> &ord) {
            std::fill(sa.begin(), sa.end(), -1);
            buf = endS;
            for (int i = int(ord.size()) - 1; i >= 0; --i)
                sa[--buf[s[ord[i]]]] = ord[i];
            buf = sumL;
            sa[buf[s[n - 1]]++] = n - 1;
            for (int i = 0; i < n; ++i) {
                int v = sa[i] - 1;
                if (v >= 0 and !ls[v])
                    sa[buf[s[v]]++] = v;
            }
            buf = endS;
            for (int i = n - 1; i >= 0; --i) {
                int v = sa[i] - 1;
                if (v >= 0 and ls[v])
                    sa[--buf[s[v]]] = v;
            }
        };
        std::vector<int> mp(n, -1), lms;
        lms.reserve(n / 2);
        int k = 0;
        for (int i = 1; i < n; ++i)
            if (!ls[i - 1] and ls[i]) {
                mp[i] = k++;
                lms.push_back(i);
            }
        ind(lms);
        if (k) {
            std::vector<int> ord;
            ord.reserve(k);
            for (int v : sa)
                if (mp[v] != -1)
                    ord.push_back(v);
            std::vector<int> recS(k);
            int recM = 0;
            recS[mp[ord[0]]] = 0;
            for (int i = 1; i < k; ++i) {
                int l = ord[i - 1], r = ord[i];
                int endL = mp[l] + 1 < k ? lms[mp[l] + 1] : n;
                int endR = mp[r] + 1 < k ? lms[mp[r] + 1] : n;
                bool same = (endL - l == endR - r);
                if (same) {
                    while (l < endL and s[l] == s[r]) {
                        ++l;
                        ++r;
                    }
                    if (l == n or r == n or s[l] != s[r])
                        same = false;
                }
                if (!same)
                    ++recM;
                recS[mp[ord[i]]] = recM;
            }
            if (recM + 1 < k) {
                auto sa1 = sais(recS, recM + 1);
                for (int i = 0; i < k; ++i)
                    ord[i] = lms[sa1[i]];
            }
            ind(ord);
        }
        return sa;
    }

public:
    const int n;
    std::vector<int> sa, rk, h;

    explicit SuffixArray(const char *s) : SuffixArray(std::string_view(s)) {}

    template <class T>
    explicit SuffixArray(const T &s) : n(int(s.size())), sa(), rk(n), h(n) {
        if (n == 0)
            return;
        auto lcp = [&](const auto &a) {
            for (int i = 0; i < n; ++i)
                rk[sa[i]] = i;
            for (int i = 0, k = 0; i < n; ++i) {
                if (rk[i] == 0) {
                    k = 0;
                    continue;
                }
                k -= bool(k);
                int j = sa[rk[i] - 1];
                while (k < n - i and k < n - j and a[i + k] == a[j + k])
                    ++k;
                h[rk[i]] = k;
            }
        };
        using Val = std::decay_t<decltype(s[0])>;
        if constexpr (std::is_same_v<Val, char> or std::is_same_v<Val, unsigned char>) {
            struct B8 {
                const T &s;
                std::size_t size() const {
                    return s.size();
                }
                unsigned char operator[](int i) const {
                    return static_cast<unsigned char>(s[i]);
                }
            };
            B8 b{s};
            sa = sais(b, 256);
            lcp(b);
        } else if constexpr (std::is_same_v<Val, signed char>) {
            struct S8 {
                const T &s;
                std::size_t size() const {
                    return s.size();
                }
                int operator[](int i) const {
                    return int(s[i]) + 128;
                }
            };
            S8 b{s};
            sa = sais(b, 256);
            lcp(b);
        } else {
            std::vector<int> a(n), ord(n);
            std::iota(ord.begin(), ord.end(), 0);
            std::sort(ord.begin(), ord.end(), [&](int x, int y) {
                return s[x] < s[y];
            });
            int m = 1;
            a[ord[0]] = 0;
            for (int i = 1; i < n; ++i) {
                m += !(s[ord[i]] == s[ord[i - 1]]);
                a[ord[i]] = m - 1;
            }
            sa = sais(a, m);
            lcp(a);
        }
    }
};
