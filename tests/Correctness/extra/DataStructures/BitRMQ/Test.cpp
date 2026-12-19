#include "../../../../../src/extra/DataStructures/BitRMQ/code.hpp"
#include "../../../../Support/CaseSupport.hpp"

int main() {
    runCase("BitRMQ/oracle", [] {
        BitRMQ<int> empty({});
        (void)empty;
        auto checkAll = [](const std::vector<int>& a) {
            int n = int(a.size());
            BitRMQ<int> mn(a);
            BitRMQ<int, std::greater<int>> mx(a);
            for (int l = 0; l < n; ++l) {
                int lo = a[l], hi = a[l];
                for (int r = l + 1; r <= n; ++r) {
                    lo = std::min(lo, a[r - 1]);
                    hi = std::max(hi, a[r - 1]);
                    CHECK(mn(l, r) == lo and mx(l, r) == hi);
                }
            }
        };
        checkAll({INT_MIN, -1, 0, 1, INT_MAX, INT_MIN, INT_MAX});
        checkAll(std::vector<int>(70, 42));
        for (int n : {1, 2, 3, 7, 8, 63, 64, 65, 127, 128, 129}) {
            std::vector<int> a(n);
            for (auto& x : a) x = randomInt(-5, 5);
            checkAll(a);
        }
        // Multi-block sparse table (> 8 blocks of 64) with sampled queries.
        constexpr int n = 513;
        std::vector<int> big(n);
        for (auto& x : big) x = randomInt(-1000000, 1000000);
        BitRMQ<int> mn(big);
        BitRMQ<int, std::greater<int>> mx(big);
        for (int q = 0; q < 200; ++q) {
            int l = randomInt(0, n - 1), r = randomInt(l + 1, n);
            int lo = big[l], hi = big[l];
            for (int i = l + 1; i < r; ++i) {
                lo = std::min(lo, big[i]);
                hi = std::max(hi, big[i]);
            }
            CHECK(mn(l, r) == lo and mx(l, r) == hi);
        }
    });
    return 0;
}
