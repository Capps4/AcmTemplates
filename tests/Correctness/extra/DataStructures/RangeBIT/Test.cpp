#include "../../../../../src/extra/DataStructures/RangeBIT/code.hpp"
#include "../../../../Support/CaseSupport.hpp"

int main() {
    runCase("RangeBIT/oracle", [] {
        RangeBIT<long long> empty(0);
        empty.rangeModify(0, 0, 5);
        CHECK(empty.rangeQuery(0, 0) == 0);
        RangeBIT<long long> one(1);
        one.rangeModify(0, 1, 9);
        CHECK(one.rangeQuery(0, 1) == 9 and one.rangeQuery(1, 1) == 0);
        for (int it = 0; it < 10; ++it) {
            std::vector<long long> a(40);
            for (auto& x : a) x = randomInt(-10, 10);
            RangeBIT<long long> t(a);
            for (int k = 0; k < 100; ++k) {
                int l = randomInt(0, 40), r = randomInt(l, 40), v = randomInt(-5, 5);
                t.rangeModify(l, r, v);
                for (int i = l; i < r; ++i) a[i] += v;
                l = randomInt(0, 40);
                r = randomInt(l, 40);
                CHECK(t.rangeQuery(l, r) == std::accumulate(a.begin() + l, a.begin() + r, 0LL));
            }
        }
        // Large-value range query near signed 64-bit boundary (exercises subtraction order).
        const long long big = 1'000'000'000'000'000LL;
        RangeBIT<long long> hi(std::vector<long long>{big, -big, big, big});
        hi.rangeModify(1, 4, big);
        CHECK(hi.rangeQuery(2, 4) == 4 * big);
        CHECK(hi.rangeQuery(0, 4) == 5 * big);
    });
    return 0;
}
