#include "../../../../../src/extra/Sequence/PartialOrder3D/code.hpp"
#include "../../../../Support/CaseSupport.hpp"

int main() {
    runCase("PartialOrder3D/oracle", [] {
        CHECK((partialOrder<3, long long>({}, {}).empty()));
        auto verify = [](const std::vector<std::array<int, 3>>& a, const std::vector<int>& w) {
            auto got = partialOrder<3, long long>(a, w);
            int n = int(a.size());
            CHECK(int(got.size()) == n);
            for (int i = 0; i < n; ++i) {
                long long want = 0;
                for (int j = 0; j < n; ++j)
                    if (a[j][0] <= a[i][0] and a[j][1] <= a[i][1] and a[j][2] <= a[i][2])
                        want += w[j];
                CHECK(got[i] == want);
            }
        };
        verify({{0, 0, 0}}, {42});
        verify({{5, 5, 5}, {5, 5, 5}, {5, 5, 5}}, {1000000000, 1000000000, -2000000000});
        verify({{INT_MIN, INT_MIN, INT_MIN}, {INT_MIN, INT_MAX, 0}, {0, 0, INT_MAX},
                {INT_MAX, INT_MIN, 0}, {INT_MAX, INT_MAX, INT_MAX}},
               {1000000000, -500000000, 700000000, -300000000, 900000000});
        // Degenerate planes with 1D/2D ties.
        verify({{0, 1, 2}, {0, 1, 1}, {0, 2, 1}, {0, 2, 2}, {0, 1, 2}}, {1, 2, 4, 8, 16});
        verify({{1, 0, 2}, {2, 0, 1}, {1, 0, 1}, {2, 0, 2}}, {3, 5, 7, 11});
        for (int it = 0; it < 30; ++it) {
            int n = randomInt(1, 40);
            std::vector<std::array<int, 3>> a(n);
            std::vector<int> w(n);
            for (int i = 0; i < n; ++i) {
                for (auto& x : a[i]) x = randomInt(-2, 2);
                w[i] = randomInt(-4, 4);
            }
            verify(a, w);
        }
        // Monotone chain of 1000 points with wide 64-bit sums.
        constexpr int n = 1000;
        std::vector<std::array<int, 3>> chain(n);
        std::vector<int> cw(n, 1000000000);
        for (int i = 0; i < n; ++i) chain[i] = {i, i, i};
        auto res = partialOrder<3, long long>(chain, cw);
        for (int i = 0; i < n; ++i)
            CHECK(res[i] == 1000000000LL * (i + 1));
    });
    return 0;
}
