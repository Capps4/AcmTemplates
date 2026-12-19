#include "../../../../../src/extra/Tree/TreeDiameter/code.hpp"
#include "../../../../Support/CaseSupport.hpp"

int main() {
    runCase("TreeDiameter/oracle", [] {
        std::vector<std::vector<int>> empty;
        TreeDiameter<int> z(empty);
        CHECK(z.diameter == 0 and z.v1 == -1 and z.v2 == -1);
        std::vector<std::vector<int>> single(1);
        TreeDiameter<int> s1(single);
        CHECK(s1.diameter == 0 and s1.v1 == 0 and s1.v2 == 0);
        std::vector<std::vector<int>> star{{1, 2, 3, 4}, {0}, {0}, {0}, {0}};
        TreeDiameter<int> st(star);
        CHECK(st.diameter == 2 and st.v1 != st.v2 and st.v1 != 0 and st.v2 != 0);
        std::vector<std::vector<std::pair<int, int>>> zeroW{
            {{1, 0}}, {{0, 0}, {2, 0}}, {{1, 0}}};
        TreeDiameter<std::pair<int, int>> zw(zeroW);
        CHECK(zw.diameter == 0 and 0 <= zw.v1 and zw.v1 < 3 and 0 <= zw.v2 and zw.v2 < 3);
        for (int it = 0; it < 30; ++it) {
            int n = randomInt(1, 25);
            std::vector<std::vector<std::pair<int, int>>> g(n);
            std::vector<std::vector<long long>> d(n, std::vector<long long>(n, 1000000));
            for (int x = 0; x < n; ++x) d[x][x] = 0;
            for (int x = 1; x < n; ++x) {
                int p = randomInt(0, x - 1), w = randomInt(0, 20);
                g[x].emplace_back(p, w);
                g[p].emplace_back(x, w);
                d[x][p] = d[p][x] = w;
            }
            for (int k = 0; k < n; ++k)
                for (int x = 0; x < n; ++x)
                    for (int y = 0; y < n; ++y)
                        d[x][y] = std::min(d[x][y], d[x][k] + d[k][y]);
            long long want = 0;
            for (const auto& row : d)
                for (auto v : row) want = std::max(want, v);
            TreeDiameter<std::pair<int, int>> t(g);
            CHECK(t.diameter == want and d[t.v1][t.v2] == want);
        }
        // Large 64-bit weights and deep chain (non-recursive safety).
        constexpr int n = 4000;
        constexpr long long w = 1000000000000LL;
        std::vector<std::vector<std::pair<int, long long>>> chain(n);
        for (int i = 1; i < n; ++i) {
            chain[i - 1].emplace_back(i, w);
            chain[i].emplace_back(i - 1, w);
        }
        TreeDiameter<std::pair<int, long long>> big(chain);
        CHECK(big.diameter == (n - 1) * w);
        CHECK((big.v1 == 0 and big.v2 == n - 1) or (big.v1 == n - 1 and big.v2 == 0));
    });
    return 0;
}
