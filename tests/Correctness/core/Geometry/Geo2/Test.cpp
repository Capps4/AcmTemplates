#include "../../../../Support/CaseSupport.hpp"
#include "../../../../../src/core/Geometry/Geo2/Circle.hpp"
#include "../../../../Support/TestSupport.hpp"
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <tuple>
#define GEO2_TEST_LAYER 4
#define GEO2_LAYER_CHECK_EMBEDDED
#include "LayerCheck.hpp"

using namespace _geo2;
using i64 = long long;
using Wrapped = FloatPointNumber<double>;
const char *stage = "edges";
int iteration = 0;

template <class T> double value(T x) { return double(x); }
template <> double value(Wrapped x) { return x.val(); }
bool approx(double a, double b, double tol = 1E-8) { return std::abs(a - b) <= tol * (1 + std::abs(a) + std::abs(b)); }
template <class T> bool close(Point<T> a, Point<T> b) { return approx(value(a.x), value(b.x)) && approx(value(a.y), value(b.y)); }

// Independent test accessors and scalar metric oracles, outside the public API.
template <class T> const auto &testVertices(const Convex<T> &h) { return h.vertices(); }
template <class T> const auto &testVertices(const Polygon<T> &p) { return p.ps; }
template <class Shape> auto testVertex(const Shape &s, int i) {
    int n = s.size(); return testVertices(s)[(i % n + n) % n];
}
template <class Shape> auto testEdge(const Shape &s, int i) {
    using P = std::decay_t<decltype(testVertex(s, i))>;
    using T = std::decay_t<decltype(P{}.x)>;
    return Seg<T>{testVertex(s, i), testVertex(s, i + 1)};
}
template <class T> double metricDistance(const Seg<T> &s, Point<T> p) {
    double dx = value(s.b.x) - value(s.a.x), dy = value(s.b.y) - value(s.a.y);
    double x = value(p.x) - value(s.a.x), y = value(p.y) - value(s.a.y);
    double d = dx * dx + dy * dy, t = d == 0 ? 0 : std::clamp((x * dx + y * dy) / d, 0., 1.);
    return std::hypot(x - dx * t, y - dy * t);
}
template <class T> double metricDistance(const Line<T> &l, Point<T> p) {
    double dx = value(l.v.x), dy = value(l.v.y);
    return std::abs(dx * (value(p.y) - value(l.p.y)) - dy * (value(p.x) - value(l.p.x))) / std::hypot(dx, dy);
}
template <class T> double metricDistance(const Seg<T> &a, const Seg<T> &b) {
    if (inter(a, b, nullptr)) return 0;
    return std::min({metricDistance(a, b.a), metricDistance(a, b.b), metricDistance(b, a.a), metricDistance(b, a.b)});
}
template <class A, class B> auto witnessDistance(const A &a, const B &b) {
    auto q = _geo2::near(a, b); return q.first.dist(q.second);
}

// Independent gift wrapping oracle, O(nh).
template <class T>
std::vector<Point<T>> jarvis(std::vector<Point<T>> p) {
    std::sort(p.begin(), p.end());
    p.erase(std::unique(p.begin(), p.end()), p.end());
    if (p.size() <= 2) return p;
    std::vector<Point<T>> h;
    int i = 0;
    do {
        h.push_back(p[i]);
        int j = (i + 1) % p.size();
        for (int k = 0; k < int(p.size()); ++k) {
            T c = p[i].cross(p[j], p[k]);
            if (c < 0 || (c == 0 && p[i].dist2(p[j]) < p[i].dist2(p[k]))) j = k;
        }
        i = j;
    } while (i);
    return h;
}

template <class T>
Convex<T> slowCut(const Convex<T> &h, const Line<T> &l) {
    std::vector<Point<T>> ps;
    if (h.size() <= 2) {
        for (auto p : h.vertices()) if (l.side(p) >= 0) ps.push_back(p);
        if (h.size() == 2) {
            T x = l.eval(h[0]), y = l.eval(h[1]);
            if (l.side(h[0]) * l.side(h[1]) < 0) ps.push_back(h[0] + (h[1] - h[0]) * (x / (x - y)));
        }
        return convexHull(std::move(ps));
    }
    for (int i = 0; i < h.size(); ++i) {
        auto a = h[i], b = testVertex(h, i + 1);
        T x = l.eval(a), y = l.eval(b);
        if (l.side(a) >= 0) ps.push_back(a);
        if (l.side(a) * l.side(b) < 0) ps.push_back(a + (b - a) * (x / (x - y)));
    }
    return convexHull(std::move(ps));
}

template <class T>
void sameHull(const Convex<T> &a, const Convex<T> &b) {
    if constexpr (std::is_integral_v<T>) CHECK(a.size() == b.size());
    if (a.empty() != b.empty()) {
        std::cerr << "empty mismatch stage=" << stage << " rep=" << iteration << " actual:";
        for (auto p : a.vertices()) std::cerr << p;
        std::cerr << " expected:";
        for (auto p : b.vertices()) std::cerr << p;
        std::cerr << "\n";
    }
    CHECK(a.empty() == b.empty());
    if (!approx(value(a.area()), value(b.area()))) {
        std::cerr << "area stage=" << stage << " rep=" << iteration << " actual=" << value(a.area()) << " expected=" << value(b.area()) << "\n";
    }
    CHECK(approx(value(a.area()), value(b.area())));
    // A corner may be slightly reordered by floating roundoff.
    for (auto p : a.vertices()) {
        bool found = false;
        for (auto q : b.vertices()) found |= close(p, q);
        for (int i = 0; i < b.size(); ++i) found |= approx(value(metricDistance(testEdge(b, i), p)), 0);
        if (!found) {
            std::cerr << "stage=" << stage << " rep=" << iteration << " unmatched=" << p << " actual:";
            for (auto q : a.vertices()) std::cerr << q;
            std::cerr << " expected:";
            for (auto q : b.vertices()) std::cerr << q;
            std::cerr << "\n";
        }
        CHECK(found);
    }
    for (auto p : b.vertices()) {
        bool found = false;
        for (auto q : a.vertices()) found |= close(p, q);
        for (int i = 0; i < a.size(); ++i) found |= approx(value(metricDistance(testEdge(a, i), p)), 0);
        if (!found) {
            std::cerr << "stage=" << stage << " rep=" << iteration << " expected vertex=" << p << " actual:";
            for (auto q : a.vertices()) std::cerr << q;
            std::cerr << " expected:";
            for (auto q : b.vertices()) std::cerr << q;
            std::cerr << "\n";
        }
        CHECK(found);
    }
}

template <class T>
void predicates(int rounds) {
    for (int rep = 0; rep < rounds; ++rep) {
        std::vector<Point<T>> ps;
        for (int i = randomInt(0, 40); i--;) ps.emplace_back(T(randomInt(-20, 20)), T(randomInt(-20, 20)));
        auto h = convexHull(ps);
        CHECK(h.vertices() == jarvis(ps));
        if (h.empty()) { CHECK(h.loc({0, 0}) == Location::OUT); continue; }
        auto reversed = h.vertices();
        std::reverse(reversed.begin(), reversed.end());
        sameHull(h, Convex<T>::fromBoundary(reversed));
        T maxd = 0;
        for (auto a : h.vertices()) for (auto b : h.vertices()) maxd = std::max(maxd, a.dist2(b));
        auto pair = farthestPair(h);
        CHECK(pair && h[(*pair)[0]].dist2(h[(*pair)[1]]) == maxd);
        for (int k = 0; k < 30; ++k) {
            Point<T> p(T(randomInt(-30, 30)), T(randomInt(-30, 30)));
            CHECK(h.loc(p) == h.polygon().loc(p));
            Vec<T> v(T(randomInt(-20, 20)), T(randomInt(-20, 20)));
            if (v == Vec<T>::O) v.x = 1;
            auto l = Line<T>::fromVec(p, v);
            bool brute = false;
            for (int i = 0; i < h.size(); ++i) brute |= inter(l, testEdge(h, i), nullptr);
            CHECK(inter(h, l, nullptr) == brute);
            Seg<T> s{p, p + v};
            bool bs = h.loc(s.a) != Location::OUT || h.loc(s.b) != Location::OUT;
            for (int i = 0; i < h.size(); ++i) bs |= inter(s, testEdge(h, i), nullptr);
            CHECK(inter(h, s, nullptr) == bs);
            if (h.loc(p) == Location::OUT) {
                auto ts = h.tangents(p);
                for (int i : ts) {
                    bool pos = false, neg = false;
                    for (auto q : h.vertices()) { int c = orient(p, h[i], q); pos |= c > 0; neg |= c < 0; }
                    if (pos && neg) {
                        std::cerr << "tangent failure p=" << p << " index=" << i << " hull:";
                        for (auto q : h.vertices()) std::cerr << q;
                        std::cerr << '\n';
                    }
                    CHECK(!(pos && neg));
                }
            }
        }
        std::vector<Point<T>> other;
        for (int i = randomInt(1, 15); i--;) other.emplace_back(T(randomInt(-20, 20)), T(randomInt(-20, 20)));
        auto b = convexHull(other);
        std::vector<Point<T>> sums;
        for (auto p : h.vertices()) for (auto q : b.vertices()) sums.push_back(p + q.toVec());
        stage = "minkowski"; iteration = rep;
        sameHull(minkowskiSum(h, b), convexHull(sums));
        bool brute = false;
        for (auto p : h.vertices()) brute |= b.loc(p) != Location::OUT;
        for (auto p : b.vertices()) brute |= h.loc(p) != Location::OUT;
        for (int i = 0; i < h.size(); ++i) for (int j = 0; j < b.size(); ++j) brute |= inter(testEdge(h, i), testEdge(b, j), nullptr);
        CHECK(inter(h, b, nullptr) == brute);
        if constexpr (!std::is_integral_v<T>) {
        auto witnesses = _geo2::near(h, b);
        auto belongs = [](const Convex<T> &h, Point<T> p) {
            if (h.loc(p) != Location::OUT) return true;
            for (int i = 0; i < h.size(); ++i) if (metricDistance(testEdge(h, i), p) < 1E-8) return true;
            return false;
        };
        CHECK(belongs(h, witnesses.first) && belongs(b, witnesses.second));
        if (!brute) {
            double d = value(h[0].dist(b[0]));
            for (int i = 0; i < h.size(); ++i) for (int j = 0; j < b.size(); ++j) d = std::min(d, metricDistance(testEdge(h, i), testEdge(b, j)));
            CHECK(approx(value(witnessDistance(h, b)), value(d)));
        } else CHECK(approx(value(witnessDistance(h, b)), 0));
        }
    }
}

template <class T>
void constructions(int rounds) {
    auto domain = convexHull<T>({{-100, -100}, {100, -100}, {100, 100}, {-100, 100}});
    for (int rep = 0; rep < rounds; ++rep) {
        std::vector<Point<T>> ps;
        for (int i = randomInt(1, 25); i--;) ps.emplace_back(T(randomInt(-30, 30)), T(randomInt(-30, 30)));
        auto h = convexHull(ps);
        auto rect = minBoundingRect(h);
        CHECK(rect.has_value());
        if (h.size() > 2) {
            double width = 1E100, area = 1E100;
            for (int i = 0; i < h.size(); ++i) {
                auto v = testEdge(h, i).vec();
                double lo = 1E100, hi = -1E100, top = 0;
                for (auto p : h.vertices()) {
                    double dot = value(v.dot(p - h[i]));
                    lo = std::min(lo, dot); hi = std::max(hi, dot);
                    top = std::max(top, value(v.cross(p - h[i])));
                }
                width = std::min(width, top / value(v.len()));
                area = std::min(area, (hi - lo) * top / value(v.len2()));
            }
            CHECK(approx(value(minWidth(h)), width));
            CHECK(approx(value(rect->area), area));
            CHECK(approx(value(Polygon<T>{{rect->ps.begin(), rect->ps.end()}}.area()), area));
        }
        std::vector<Line<T>> lines;
        for (int k = 0; k < 15; ++k) {
            Point<T> p(T(randomInt(-40, 40)), T(randomInt(-40, 40)));
            Vec<T> v(T(randomInt(-30, 30)), T(randomInt(-30, 30)));
            if (v == Vec<T>::O) v.x = 1;
            auto l = Line<T>::fromVec(p, v);
            stage = "cut"; iteration = rep;
            auto fast = cutLeft(h, l), slow = slowCut(h, l);
            if (!approx(value(fast.area()), value(slow.area()))) {
                std::cerr << "line=" << l.p << " dir=" << l.v << " hull:";
                for (auto q : h.vertices()) std::cerr << q;
                std::cerr << "\n";
            }
            sameHull(fast, slow);
            auto hit = inter(h, l);
            auto pieces = inter(h.polygon(), l);
            CHECK(bool(hit) == !pieces.empty());
            if (hit) {
                CHECK(pieces.size() == 1);
                CHECK(close(hit.ps[0], pieces[0].a));
                CHECK(close(hit.size() == 1 ? hit.ps[0] : hit.ps[1], pieces[0].b));
            }
            lines.push_back(l);
        }
        auto slow = domain;
        for (auto l : lines) slow = slowCut(slow, l);
        stage = "halfPlane"; iteration = rep;
        auto hp = halfPlaneIntersection(lines, domain);
        bool roundedDegeneracy = false;
        if constexpr (std::is_floating_point_v<T>) {
            if (hp.empty() != slow.empty()) {
                const auto &candidate = hp.empty() ? slow : hp;
                CHECK(candidate.size() <= 2);
                for (auto p : candidate.vertices()) {
                    for (auto l : lines) CHECK(value(l.eval(p)) >= -1E-8);
                    for (int i = 0; i < domain.size(); ++i) CHECK(value(testEdge(domain, i).line().eval(p)) >= -1E-8);
                }
                roundedDegeneracy = true;
            }
        }
        if (!roundedDegeneracy) sameHull(hp, slow);
        auto b = convexHull<T>({{-10, -10}, {20, -10}, {20, 15}, {-10, 15}});
        auto clipped = h;
        for (int i = 0; i < b.size(); ++i) clipped = slowCut(clipped, testEdge(b, i).line());
        stage = "convex intersect"; iteration = rep;
        sameHull(inter(h, b), clipped);
        Circle<T> a({T(randomInt(-10, 10)), T(randomInt(-10, 10))}, T(randomInt(0, 15)));
        Circle<T> c({T(randomInt(-10, 10)), T(randomInt(-10, 10))}, T(randomInt(0, 15)));
        auto hit = inter(a, c);
        for (int i = 0; i < hit.size(); ++i) {
            CHECK(approx(value(hit.ps[i].dist2(a.o)), value(a.r * a.r)));
            CHECK(approx(value(hit.ps[i].dist2(c.o)), value(c.r * c.r)));
        }
        auto ts = commonTangents(a, c);
        for (auto l : ts.lines) {
            CHECK(approx(value(metricDistance(l, a.o)), value(a.r)));
            CHECK(approx(value(metricDistance(l, c.o)), value(c.r)));
        }
        T ia = intersectionArea(a, c);
        CHECK(approx(value(ia), value(intersectionArea(c, a))));
        CHECK(value(ia) >= -1E-9 && value(ia) <= std::min(value(a.area()), value(c.area())) + 1E-8);
        T pa = intersectionArea(a, h.polygon());
        CHECK(value(pa) >= 0 && value(pa) <= std::min(value(a.area()), value(h.area())) + 1E-7);
        auto rev = h.polygon();
        std::reverse(rev.ps.begin(), rev.ps.end());
        CHECK(approx(value(pa), value(intersectionArea(a, rev))));
        auto contacts = tangents(Point<T>(30, 40), a);
        for (auto l : contacts.lines) {
            CHECK(approx(value(metricDistance(l, a.o)), value(a.r)));
            CHECK(approx(value(metricDistance(l, {30, 40})), 0));
        }
    }
}

template <class T>
void edges() {
    CHECK(approx(value(Polygon<T>{{{0, 0}, {1, 0}, {0, 1}}}.area()), .5));
    auto h = convexHull<T>({{0, 0}, {4, 0}, {4, 4}, {0, 4}, {0, 0}, {2, 0}});
    CHECK(h.size() == 4);
    auto degen = Convex<T>::fromBoundary({{3, 0}, {2, 0}, {1, 0}, {3, 0}});
    CHECK(degen.size() == 2 && degen[0] == Point<T>(1, 0));
    for (int x = -2; x <= 6; ++x) for (int y = -2; y <= 6; ++y) {
        Point<T> p{T(x), T(y)};
        if (h.loc(p) == Location::OUT) {
            for (int t : h.tangents(p)) {
                bool pos = false, neg = false;
                for (auto q : h.vertices()) { auto c = orient(p, h[t], q); pos |= c > 0; neg |= c < 0; }
                CHECK(!pos || !neg);
            }
        }
        for (int u = -2; u <= 6; ++u) for (int v = -2; v <= 6; ++v) {
            if (x == u && y == v) continue;
            Line<T> l(p, {T(u), T(v)});
            bool brute = false;
            for (int i = 0; i < 4; ++i) brute |= inter(l, testEdge(h, i), nullptr);
            CHECK(inter(h, l, nullptr) == brute);
        }
    }
    CHECK(approx(metricDistance(Seg<T>{{0, 0}, {3, 0}}, Point<T>{1, 2}), 2));
    CHECK(approx(metricDistance(Seg<T>{{0, 0}, {0, 0}}, Point<T>{3, 4}), 5));
    CHECK(!farthestPair(Convex<T>{}));
    if constexpr (!std::is_integral_v<T>) {
        auto vertexHull = convexHull<T>({{-27, 13}, {-6, -19}, {3, -30}, {9, -28}, {29, 0}, {17, 14}, {5, 21}, {-16, 26}, {-19, 23}});
        Line<T> vertexLine({-12, 21}, {-24, 21});
        sameHull(cutLeft(vertexHull, vertexLine), slowCut(vertexHull, vertexLine));
        CHECK(inter(vertexLine, Seg<T>{{5, 21}, {-16, 26}}).ps[0] == Point<T>(5, 21));
        Polygon<T> concave{{{0, 0}, {6, 0}, {6, 6}, {4, 6}, {4, 2}, {2, 2}, {2, 6}, {0, 6}}};
        CHECK(!concave.isConvex());
        auto pieces = inter(concave, Line<T>({-1, 3}, {7, 3}));
        CHECK(pieces.size() == 2 && close(pieces[0].a, Point<T>(0, 3)) && close(pieces[0].b, Point<T>(2, 3)));
        CHECK(close(pieces[1].a, Point<T>(4, 3)) && close(pieces[1].b, Point<T>(6, 3)));
        CHECK(close(h.polygon().centroid(), Point<T>(2, 2)));
        auto segment = halfPlaneIntersection<T>({Line<T>({0, 0}, {0, 1}), Line<T>({0, 1}, {0, 0})}, h);
        sameHull(segment, convexHull<T>({{0, 0}, {0, 4}}));
        auto point = halfPlaneIntersection<T>({Line<T>({0, 0}, {0, 1}), Line<T>({1, 0}, {0, 0})}, h);
        CHECK(point.size() == 1 && close(point[0], Point<T>(0, 0)));
        CHECK(halfPlaneIntersection<T>({Line<T>({-1, 0}, {-1, 1})}, h).empty());
        Circle<T> c({0, 0}, 1);
        CHECK(inter(c, Line<T>({0, 1}, {1, 1})).kind == HitKind::ONE);
        CHECK(inter(c, Seg<T>{{0, 1}, {0, 1}}).kind == HitKind::ONE);
        CHECK(inter(c, Circle<T>({0, 0}, 1)).kind == HitKind::CO);
        CHECK(inter(Circle<T>({0, 0}, 0), Circle<T>({0, 0}, 0)).kind == HitKind::ONE);
        CHECK(commonTangents(c, c).infinite);
        CHECK(tangents(Point<T>{0, 0}, Circle<T>({0, 0}, 0)).infinite);
        CHECK(commonTangents(c, Circle<T>({2, 0}, 1)).lines.size() == 3);
        CHECK(commonTangents(c, Circle<T>({3, 0}, 1)).lines.size() == 4);
        CHECK(commonTangents(c, Circle<T>({0, 0}, 2)).lines.empty());
        auto full = convexHull<T>({{-2, -2}, {2, -2}, {2, 2}, {-2, 2}}).polygon();
        CHECK(approx(value(intersectionArea(c, full)), std::acos(-1.)));
        CHECK(approx(value(intersectionArea(c, h.polygon())), std::acos(-1.) / 4));
        CHECK(approx(value(intersectionArea(Circle<T>({2, 2}, 100), h.polygon())), 16));
        CHECK(inter(c, Seg<T>{{-2, 0}, {0, 0}}).size() == 1);
        CHECK(inter(c, Seg<T>{{-2, 0}, {2, 0}}).size() == 2);
        CHECK(inter(c, Seg<T>{{2, 0}, {3, 0}}).size() == 0);
        for (int i = 0; i < h.size(); ++i) {
            auto l = testEdge(h, i).line();
            sameHull(cutLeft(h, l), h);
            CHECK(cutLeft(h, l.reversed()).size() == 2);
        }
    }
}

// Analytic disk/axis-aligned rectangle oracle, independent of edge sectors.
double diskCorner(double x, double y, double r) {
    if (!r) return 0;
    double sign = x * y < 0 ? -1 : 1;
    x = std::min(std::abs(x), r); y = std::min(std::abs(y), r);
    double t = std::min(x, std::sqrt(std::max(0., r * r - y * y)));
    auto primitive = [&](double q) { return (q * std::sqrt(std::max(0., r * r - q * q)) + r * r * std::asin(q / r)) / 2; };
    return sign * (t * y + primitive(x) - primitive(t));
}

template <class T>
void areaOracle() {
    for (int rep = 0; rep < 8; ++rep) {
        double x0 = randomInt(-30, 30), x1 = randomInt(-30, 30);
        double y0 = randomInt(-30, 30), y1 = randomInt(-30, 30), r = randomInt(0, 25);
        if (x0 > x1) std::swap(x0, x1);
        if (y0 > y1) std::swap(y0, y1);
        Polygon<T> p{{{T(x0), T(y0)}, {T(x1), T(y0)}, {T(x1), T(y1)}, {T(x0), T(y1)}}};
        double expected = diskCorner(x1, y1, r) - diskCorner(x0, y1, r) - diskCorner(x1, y0, r) + diskCorner(x0, y0, r);
        CHECK(approx(value(intersectionArea(Circle<T>({0, 0}, T(r)), p)), expected));
    }
}

template <class T>
void boundedHalfPlanes() {
    auto domain = convexHull<T>({{-100, -100}, {100, -100}, {100, 100}, {-100, 100}});
    for (int rep = 0; rep < 8; ++rep) {
        std::vector<Line<T>> lines;
        for (int i = 0; i < 30; ++i) {
            Vec<T> v{T(randomInt(-10, 10)), T(randomInt(-10, 10))};
            if (v == Vec<T>::O) v.x = 1;
            lines.push_back(Line<T>::fromVec(Point<T>::O - v.rot90() * T(randomInt(1, 5)), v));
        }
        auto expected = domain;
        for (auto l : lines) expected = slowCut(expected, l);
        stage = "bounded halfplanes"; iteration = rep;
        auto actual = halfPlaneIntersection(lines, domain);
        if (!approx(value(actual.area()), value(expected.area()))) {
            std::cerr << "wrapped=" << !std::is_floating_point_v<T> << " lines:";
            for (auto l : lines) std::cerr << l.p << l.v;
            std::cerr << " actual:"; for (auto q : actual.vertices()) std::cerr << q;
            std::cerr << " expected:"; for (auto q : expected.vertices()) std::cerr << q;
            std::cerr << "\n";
        }
        sameHull(actual, expected);
    }
}

void segmentOracle() {
    std::vector<Point<i64>> points;
    for (i64 x = -1; x <= 1; ++x) for (i64 y = -1; y <= 1; ++y) points.emplace_back(x, y);
    for (auto a : points) for (auto b : points) for (auto c : points) for (auto d : points) {
        auto contains = [](Point<i64> a, Point<i64> b, Point<i64> p) {
            return a.cross(b, p) == 0 && std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x)
                 && std::min(a.y, b.y) <= p.y && p.y <= std::max(a.y, b.y);
        };
        i64 x = a.cross(b, c), y = a.cross(b, d), u = c.cross(d, a), v = c.cross(d, b);
        bool expected = (x * y < 0 && u * v < 0) || contains(a, b, c) || contains(a, b, d) || contains(c, d, a) || contains(c, d, b);
        CHECK(inter(Seg<i64>{a, b}, Seg<i64>{c, d}, nullptr) == expected);
        auto p = [](Point<i64> a) { return Point<Wrapped>(double(a.x), double(a.y)); };
        auto hit = inter(Seg<Wrapped>{p(a), p(b)}, Seg<Wrapped>{p(c), p(d)});
        CHECK(bool(hit) == expected);
        for (int i = 0; i < hit.size(); ++i) {
            CHECK(Seg<Wrapped>{p(a), p(b)}.loc(hit.ps[i]) == Location::ON);
            CHECK(Seg<Wrapped>{p(c), p(d)}.loc(hit.ps[i]) == Location::ON);
        }
    }
    using W = Wrapped;
    CHECK(Line<W>({0, 0}, {1, 0}).side({0, W(5E-13)}) == 0);
    CHECK(Line<double>({0, 0}, {1, 0}).side({0, 5E-13}) == 1);
    auto l = Line<double>::fromVec({1E20, 1E20}, {1, 0});
    CHECK(l.v == Vec<double>(1, 0));
    static_assert(sizeof(Point<W>) == 2 * sizeof(W));
    static_assert(sizeof(Vec<i64>) == 2 * sizeof(i64));
    static_assert(std::is_same_v<decltype(Circle<W>({0, 0}, 1).area()), W>);
    static_assert(!std::is_convertible_v<W, double>);
}

void largeHull() {
    constexpr int n = 65536;
    std::vector<Point<double>> ps;
    for (int i = 0; i < n; ++i) {
        double a = 2 * std::acos(-1.) * i / n;
        ps.emplace_back(100 * std::cos(a), 100 * std::sin(a));
    }
    auto h = Convex<double>::fromBoundary(ps);
    CHECK(h.size() == n);
    CHECK(approx(diameter(h), 200));
    CHECK(approx(minWidth(h), 200, 1E-7));
    CHECK(approx(minBoundingRect(h)->area, 40000, 1E-7));
    CHECK(approx(minkowskiSum(h, h).area(), 4 * h.area()));
    for (int i = 0; i < 80; ++i) {
        double a = i * 2.399963229728653;
        Vec<double> v{std::cos(a), std::sin(a)};
        auto hit = inter(h, Line<double>::fromVec({0, 0}, v));
        CHECK(hit.kind == HitKind::SEG);
        CHECK(approx(hit.ps[0].dist(Point<double>::O), 100, 1E-7));
        CHECK(approx(hit.ps[1].dist(Point<double>::O), 100, 1E-7));
        Point<double> p = Point<double>::O + v * 200;
        for (int t : h.tangents(p)) {
            double lo = 1E100, hi = -1E100;
            for (auto q : h.vertices()) {
                double c = p.cross(h[t], q);
                lo = std::min(lo, c); hi = std::max(hi, c);
            }
            CHECK(lo >= -1E-8 || hi <= 1E-8);
        }
    }
    double circleArea = intersectionArea(Circle<double>({0, 0}, 100), Circle<double>({30, 20}, 100));
    // Equal-direction dense edges are intentionally tested with tolerant scalars.
    std::vector<Point<Wrapped>> wp, shifted;
    for (auto p : ps) {
        wp.emplace_back(p.x, p.y);
        shifted.emplace_back(p.x + 30, p.y + 20);
    }
    auto wh = Convex<Wrapped>::fromBoundary(wp), wb = Convex<Wrapped>::fromBoundary(shifted);
    CHECK(approx(value(inter(wh, wb).area()), circleArea, 1E-7));
    // Native double uses separated edge directions in this conditioning test.
    for (int i = 0; i < n; ++i) {
        double a = 2 * std::acos(-1.) * (i + .37) / n;
        ps[i] = {100 * std::cos(a) + 30, 100 * std::sin(a) + 20};
    }
    auto b = Convex<double>::fromBoundary(ps);
    CHECK(approx(inter(h, b).area(), circleArea, 1E-7));
    // Many cyclic vertices with an integral, asymmetric boundary.
    std::vector<Point<i64>> parabola;
    for (i64 i = -4096; i <= 4096; ++i) parabola.emplace_back(i, i * i);
    auto integerHull = convexHull(parabola);
    CHECK(integerHull.size() == 8193);
    for (i64 x = -12; x <= 12; ++x) for (i64 y = -12; y <= 12; ++y) {
        if (!x && !y) continue;
        Vec<i64> v{x, y};
        auto line = Line<i64>::fromVec({0, 0}, v);
        bool expected = false;
        for (int i = 0; i < integerHull.size(); ++i) expected |= inter(testEdge(integerHull, i), line, nullptr);
        CHECK(inter(integerHull, line, nullptr) == expected);
    }
}

// The distance from a circle to a connected set is its radius's distance
// to the set's minimum/maximum radial interval; this oracle constructs no hits.
double radialGap(double radius, double low, double high) {
    return std::max({low - radius, radius - high, 0.});
}
template <class T, class Shape>
void verifyWitness(const Shape &shape, const Circle<T> &c, double expected) {
    auto [p, q] = _geo2::near(shape, c);
    auto reverse = _geo2::near(c, shape);
    if (!approx(value(p.dist(q)), expected)) {
        std::cerr << "nearest expected=" << expected << " actual=" << value(p.dist(q)) << " c=" << c.o << " r=" << c.r << " points=" << p << q << " segment=" << std::is_same_v<Shape, Seg<T>> << " line=" << std::is_same_v<Shape, Line<T>> << "\n";
        if constexpr (std::is_same_v<Shape, Seg<T>>) std::cerr << "segment=" << shape.a << shape.b << "\n";
    }
    CHECK(approx(value(p.dist(q)), expected));
    CHECK(approx(value(reverse.first.dist(reverse.second)), expected));
    CHECK(approx(value(c.o.dist2(q)), value(c.r * c.r)));
    CHECK(approx(value(c.o.dist2(reverse.first)), value(c.r * c.r)));
    CHECK(inter(shape, c, nullptr) == (expected < 1E-9));
}

template <class T>
void nearestOracles(int rounds) {
    for (int rep = 0; rep < rounds; ++rep) {
        auto point = [] { return Point<T>{T(randomInt(-20, 20)), T(randomInt(-20, 20))}; };
        Circle<T> c(point(), T(randomInt(0, 12))), d(point(), T(randomInt(0, 12)));
        Seg<T> s{point(), point()}, t{point(), point()};
        double lo = metricDistance(s, c.o), hi = std::max(value(s.a.dist(c.o)), value(s.b.dist(c.o)));
        verifyWitness(s, c, radialGap(value(c.r), lo, hi));
        auto ns = _geo2::near(s, c);
        CHECK(metricDistance(s, ns.first) < 1E-7);
        double centerDistance = value(c.o.dist(d.o));
        double circleDistance = std::max({centerDistance - value(c.r + d.r), value(std::abs(c.r - d.r)) - centerDistance, 0.});
        verifyWitness(d, c, circleDistance);
        CHECK(approx(value(_geo2::near(d, c).first.dist2(d.o)), value(d.r * d.r)));
        auto ss = _geo2::near(s, t);
        CHECK(approx(value(ss.first.dist(ss.second)), metricDistance(s, t)));
        CHECK(metricDistance(s, ss.first) < 1E-7 && metricDistance(t, ss.second) < 1E-7);
        CHECK(approx(value(witnessDistance(t, s)), metricDistance(s, t)));
        auto p = point();
        auto sp = _geo2::near(p, s);
        CHECK(sp.first == p && metricDistance(s, sp.second) < 1E-7);
        CHECK(approx(value(sp.first.dist(sp.second)), metricDistance(s, p)));
        if (t.a != t.b) {
            auto l = t.line();
            auto lp = _geo2::near(p, l);
            CHECK(lp.first == p && metricDistance(l, lp.second) < 1E-7);
            CHECK(approx(value(lp.first.dist(lp.second)), metricDistance(l, p)));
            verifyWitness(l, c, std::max(metricDistance(l, c.o) - value(c.r), 0.));
            double expected = inter(l, s, nullptr) ? 0 : std::min(metricDistance(l, s.a), metricDistance(l, s.b));
            auto ls = _geo2::near(l, s);
            CHECK(approx(value(ls.first.dist(ls.second)), expected));
            CHECK(metricDistance(l, ls.first) < 1E-7 && metricDistance(s, ls.second) < 1E-7);
        }
        // Both convex and concave regions, including point/segment hulls.
        std::vector<Point<T>> ps;
        for (int i = randomInt(1, 15); i--;) ps.push_back(point());
        auto h = convexHull(ps);
        Polygon<T> concave{{{0, 0}, {6, 0}, {6, 6}, {4, 6}, {4, 2}, {2, 2}, {2, 6}, {0, 6}}};
        auto region = [&](const auto &shape) {
            double low = shape.loc(c.o) == Location::OUT ? 1E100 : 0, high = 0;
            for (auto p : testVertices(shape)) high = std::max(high, value(c.o.dist(p)));
            for (int i = 0; i < shape.size(); ++i) low = std::min(low, metricDistance(testEdge(shape, i), c.o));
            double expected = radialGap(value(c.r), low, high);
            verifyWitness(shape, c, expected);
            auto q = _geo2::near(shape, c);
            bool valid = shape.loc(q.first) != Location::OUT;
            for (int i = 0; i < shape.size(); ++i) valid |= metricDistance(testEdge(shape, i), q.first) < 1E-7;
            CHECK(valid);
        };
        region(h); region(concave);
        auto hc = _geo2::near(h, concave);
        double expected = h.loc(concave.ps[0]) != Location::OUT || concave.loc(h[0]) != Location::OUT ? 0 : 1E100;
        for (int i = 0; i < h.size(); ++i) for (int j = 0; j < concave.size(); ++j)
            expected = std::min(expected, metricDistance(testEdge(h, i), testEdge(concave, j)));
        CHECK(approx(value(hc.first.dist(hc.second)), expected));
    }
}

void circlePredicateOracle() {
    for (int rep = 0; rep < 16; ++rep) {
        auto point = [] { return Point<i64>{randomInt(-10, 10), randomInt(-10, 10)}; };
        Circle<i64> c(point(), randomInt(0, 10)), d(point(), randomInt(0, 10));
        Seg<i64> s{point(), point()};
        double low = metricDistance(s, c.o), high = std::max(s.a.dist(c.o), s.b.dist(c.o));
        CHECK(inter(c, s, nullptr) == (radialGap(c.r, low, high) < 1E-9));
        double distance = c.o.dist(d.o);
        CHECK(inter(c, d, nullptr) == (std::abs(c.r - d.r) <= distance && distance <= c.r + d.r));
    }
}

// Regression: nearly duplicate intersections must retain a half-plane corner.
template <class T>
void halfPlaneCornerRegression() {
    const std::array<int, 4> data[] = {
        {36,-24,6,9}, {-16,0,0,-8}, {40,35,-7,8}, {-25,20,-4,-5}, {-30,30,-6,-6},
        {0,-50,10,0}, {-1,9,-9,-1}, {50,-50,10,10}, {5,45,-9,1}, {25,15,-3,5},
        {8,-28,7,2}, {-27,-30,10,-9}, {30,-25,5,6}, {-25,-10,2,-5}, {-15,9,-3,-5},
        {30,-3,1,10}, {-4,-8,4,-2}, {-10,1,-1,-10}, {0,12,-6,0}, {12,-20,5,3},
        {-15,12,-4,-5}, {10,-1,1,10}, {-4,-8,8,-4}, {-10,0,0,-5}, {21,21,-7,7},
        {-8,4,-4,-8}, {4,-12,6,2}, {-9,3,-3,-9}, {16,18,-9,8}, {0,4,-4,0}
    };
    std::vector<Line<T>> lines;
    for (auto d : data) lines.push_back(Line<T>::fromVec({T(d[0]), T(d[1])}, {T(d[2]), T(d[3])}));
    auto domain = convexHull<T>({{-100,-100}, {100,-100}, {100,100}, {-100,100}});
    auto expected = domain;
    for (auto l : lines) expected = slowCut(expected, l);
    auto actual = halfPlaneIntersection(lines, domain);
    sameHull(actual, expected);
    CHECK(actual.loc({-10, 0}) == Location::ON);
}



#include "../../../../../src/core/Geometry/Geo2/Circle.hpp"
#include "../../../../Support/CaseSupport.hpp"

namespace boundary_Circle {
bool closeAdded(double a, double b) {
    return std::abs(a - b) <= 1e-8 * (1 + std::abs(a) + std::abs(b));
}
using P = Point<double>;
using V = Vec<double>;

int run() {
    runCase("Geo2/Circle/zero-circle", [] {
        Circle<double> c{{1, 2}, 0};
        CHECK(c.loc(P(1, 2)) == Location::ON);
        CHECK(inter(c, c).kind == HitKind::ONE);
    });
    runCase("Geo2/Circle/point-location", [] {
        Circle<double> c{{0, 0}, 5};
        CHECK(c.loc(P(0, 0)) == Location::IN);
        CHECK(c.loc(P(3, 4)) == Location::ON);
        CHECK(c.loc(P(6, 0)) == Location::OUT);
    });
    runCase("Geo2/Circle/line-tangent", [] {
        auto h = inter(Circle<double>{{0, 0}, 2}, Line<double>{{-3, 2}, {3, 2}});
        CHECK(h.kind == HitKind::ONE);
        CHECK(h.ps[0] == P(0, 2));
    });
    runCase("Geo2/Circle/line-secant", [] {
        auto h = inter(Circle<double>{{0, 0}, 2}, Line<double>{{-3, 0}, {3, 0}});
        CHECK(h.kind == HitKind::TWO);
        for (int i = 0; i < 2; ++i)
            CHECK(h.ps[i].dist2(P(0, 0)) == 4);
    });
    runCase("Geo2/Circle/external-tangent", [] {
        Circle<double> a{{0, 0}, 2}, b{{4, 0}, 2};
        CHECK(relation(a, b) == CircleRelation::EXTERNAL_TANGENT);
        CHECK(inter(a, b).ps[0] == P(2, 0));
    });
    runCase("Geo2/Circle/internal-tangent", [] {
        Circle<double> a{{0, 0}, 3}, b{{2, 0}, 1};
        CHECK(relation(a, b) == CircleRelation::INTERNAL_TANGENT);
        CHECK(inter(a, b).ps[0] == P(3, 0));
    });
    runCase("Geo2/Circle/contained", [] {
        Circle<double> a{{0, 0}, 3}, b{{0, 0}, 1};
        CHECK(relation(a, b) == CircleRelation::CONTAINED);
        CHECK(!inter(a, b));
        CHECK(closeAdded(intersectionArea(a, b), std::acos(-1.)));
    });
    runCase("Geo2/Circle/circumcircle", [] {
        auto c = Circle<double>::circum(P(0, 0), P(2, 0), P(0, 2));
        CHECK(c.o == P(1, 1));
        CHECK(closeAdded(c.r, std::sqrt(2.)));
    });
    runCase("Geo2/Circle/segment-rim", [] {
        Circle<double> c{{0, 0}, 1};
        CHECK(!inter(c, Seg<double>{{0, 0}, {0.5, 0}}));
        CHECK(inter(c, Seg<double>{{0, 0}, {2, 0}}).kind == HitKind::ONE);
    });
    runCase("Geo2/Circle/point-tangents", [] {
        Circle<double> c{{0, 0}, 1};
        auto t = tangents(P(2, 0), c);
        CHECK(t.lines.size() == 2);
        for (auto &l : t.lines)
            CHECK(closeAdded(near(c.o, l).first.dist(near(c.o, l).second), 1));
    });
    return 0;
}
}

#include "../../../../../src/core/Geometry/Geo2/PointVec.hpp"
#include "../../../../Support/CaseSupport.hpp"

namespace boundary_PointVec {
bool closeAdded(double a, double b) {
    return std::abs(a - b) <= 1e-8 * (1 + std::abs(a) + std::abs(b));
}
using P = Point<double>;
using V = Vec<double>;

int run() {
    runCase("Geo2/PointVec/origin", [] {
        CHECK(P::O == P(0, 0));
        CHECK(V::O == V(0, 0));
    });
    runCase("Geo2/PointVec/point-vector-types", [] {
        static_assert(!std::is_same_v<P, V>);
        P p(1, 2);
        V v(3, -5);
        CHECK(p + v == P(4, -3));
        CHECK((p + v) - p == v);
    });
    runCase("Geo2/PointVec/negative-dot", [] {
        V a(-3, 4), b(7, -2);
        CHECK(a.dot(b) == -29);
        CHECK(a.cross(b) == -22);
    });
    runCase("Geo2/PointVec/integer-orientation", [] {
        CHECK(orient(Point<long long>(-1000000000, 0), Point<long long>(1000000000, 0),
                     Point<long long>(0, 1000000000)) == 1);
    });
    runCase("Geo2/PointVec/distance", [] {
        P a(-1, -2), b(2, 2);
        CHECK(a.dist2(b) == 25);
        CHECK(closeAdded(a.dist(b), 5));
    });
    runCase("Geo2/PointVec/rotate-90", [] {
        V a(3, 4);
        CHECK(a.rot90() == V(-4, 3));
        CHECK(a.dot(a.rot90()) == 0);
    });
    runCase("Geo2/PointVec/rotate-angle", [] {
        auto v = V(2, 0).rot(std::acos(-1.) / 2);
        CHECK(closeAdded(v.x, 0));
        CHECK(closeAdded(v.y, 2));
    });
    runCase("Geo2/PointVec/signed-angle", [] {
        CHECK(closeAdded(V(1, 0).angle(V(0, -1)), -std::acos(-1.) / 2));
    });
    runCase("Geo2/PointVec/polar-half", [] {
        CHECK(V(1, 0).half() == 0);
        CHECK(V(-1, 0).half() == 1);
        CHECK(V(0, 1).half() == 0);
        CHECK(V(0, -1).half() == 1);
    });
    runCase("Geo2/PointVec/point-hit", [] {
        CHECK(inter(P(1, 2), P(1, 2)).kind == HitKind::ONE);
        CHECK(!inter(P(1, 2), P(2, 1)));
        CHECK(near(P(1, 2), P(2, 1)).first == P(1, 2));
    });
    return 0;
}
}

#include "../../../../../src/core/Geometry/Geo2/PolygonConvex.hpp"
#include "../../../../Support/CaseSupport.hpp"

namespace boundary_PolygonConvex {
bool closeAdded(double a, double b) {
    return std::abs(a - b) <= 1e-8 * (1 + std::abs(a) + std::abs(b));
}
using P = Point<double>;
using V = Vec<double>;

int run() {
    runCase("Geo2/PolygonConvex/empty-hull", [] {
        CHECK(convexHull(std::vector<P>{}).empty());
    });
    runCase("Geo2/PolygonConvex/single-hull", [] {
        auto h = convexHull(std::vector<P>{{2, 3}, {2, 3}});
        CHECK(h.size() == 1);
        CHECK(h.loc(P(2, 3)) == Location::ON);
    });
    runCase("Geo2/PolygonConvex/collinear-hull", [] {
        auto h = convexHull(std::vector<P>{{2, 0}, {0, 0}, {1, 0}, {3, 0}, {2, 0}});
        CHECK(h.size() == 2);
        CHECK(h.loc(P(1, 0)) == Location::ON);
    });
    runCase("Geo2/PolygonConvex/square-area", [] {
        Polygon<double> p{{{0, 0}, {4, 0}, {4, 3}, {0, 3}}};
        CHECK(p.area() == 12);
        CHECK(p.perimeter() == 14);
        CHECK(p.centroid() == P(2, 1.5));
    });
    runCase("Geo2/PolygonConvex/clockwise", [] {
        Polygon<double> p{{{0, 0}, {0, 3}, {4, 3}, {4, 0}}};
        CHECK(p.area() == 12);
        CHECK(p.loc(P(2, 1)) == Location::IN);
        CHECK(p.loc(P(4, 1)) == Location::ON);
    });
    runCase("Geo2/PolygonConvex/concave-notch", [] {
        Polygon<double> p{{{0, 0}, {4, 0}, {4, 4}, {2, 2}, {0, 4}}};
        CHECK(!p.isConvex());
        CHECK(p.loc(P(2, 3)) == Location::OUT);
        CHECK(p.loc(P(2, 1)) == Location::IN);
    });
    runCase("Geo2/PolygonConvex/interior-points", [] {
        auto h = convexHull(std::vector<P>{{0, 0}, {4, 0}, {4, 3}, {0, 3}, {2, 1}, {2, 2}, {0, 0}});
        CHECK(h.size() == 4);
        CHECK(h.area() == 12);
    });
    runCase("Geo2/PolygonConvex/cut-square", [] {
        auto h = convexHull(std::vector<P>{{0, 0}, {4, 0}, {4, 4}, {0, 4}});
        auto cut = cutLeft(h, Line<double>{{2, -1}, {2, 5}});
        CHECK(closeAdded(cut.area(), 8));
    });
    runCase("Geo2/PolygonConvex/minkowski", [] {
        auto a = convexHull(std::vector<P>{{0, 0}, {1, 0}, {1, 1}, {0, 1}});
        auto c = minkowskiSum(a, a);
        CHECK(c.area() == 4);
    });
    runCase("Geo2/PolygonConvex/diameter", [] {
        auto h = convexHull(std::vector<P>{{0, 0}, {4, 0}, {4, 3}, {0, 3}});
        CHECK(closeAdded(diameter(h), 5));
        CHECK(closeAdded(minWidth(h), 3));
    });
    return 0;
}
}

#include "../../../../../src/core/Geometry/Geo2/SegLine.hpp"
#include "../../../../Support/CaseSupport.hpp"

namespace boundary_SegLine {
bool closeAdded(double a, double b) {
    return std::abs(a - b) <= 1e-8 * (1 + std::abs(a) + std::abs(b));
}
using P = Point<double>;
using V = Vec<double>;

int run() {
    runCase("Geo2/SegLine/proper-cross", [] {
        auto h = inter(Seg<double>{{0, 0}, {4, 4}}, Seg<double>{{0, 4}, {4, 0}});
        CHECK(h.kind == HitKind::ONE);
        CHECK(h.ps[0] == P(2, 2));
    });
    runCase("Geo2/SegLine/endpoint-contact", [] {
        CHECK(inter(Seg<double>{{0, 0}, {1, 0}}, Seg<double>{{1, 0}, {1, 2}}).kind == HitKind::ONE);
    });
    runCase("Geo2/SegLine/overlap", [] {
        auto h = inter(Seg<double>{{0, 0}, {4, 0}}, Seg<double>{{1, 0}, {3, 0}});
        CHECK(h.kind == HitKind::SEG);
        CHECK(h.ps[0].dist2(h.ps[1]) == 4);
    });
    runCase("Geo2/SegLine/parallel-disjoint", [] {
        CHECK(!inter(Line<double>{{0, 0}, {1, 0}}, Line<double>{{0, 1}, {1, 1}}));
    });
    runCase("Geo2/SegLine/coincident-lines", [] {
        CHECK(inter(Line<double>{{0, 0}, {1, 0}}, Line<double>{{2, 0}, {-3, 0}}).kind ==
              HitKind::CO);
    });
    runCase("Geo2/SegLine/zero-segment", [] {
        Seg<double> s{{2, 3}, {2, 3}};
        CHECK(s.loc(P(2, 3)) == Location::ON);
        CHECK(near(P(7, 3), s).second == P(2, 3));
    });
    runCase("Geo2/SegLine/outside-nearest", [] {
        CHECK(near(P(-1, 2), Seg<double>{{0, 0}, {4, 0}}).second == P(0, 0));
        CHECK(near(P(5, 2), Seg<double>{{0, 0}, {4, 0}}).second == P(4, 0));
    });
    runCase("Geo2/SegLine/projection", [] {
        Line<double> l{{0, 0}, {4, 0}};
        CHECK(near(P(2, 3), l).second == P(2, 0));
        CHECK(l.reflect(P(2, 3)) == P(2, -3));
    });
    runCase("Geo2/SegLine/reversed-line", [] {
        Line<double> l{{0, 0}, {4, 0}};
        CHECK(l.side(P(2, 3)) == -l.reversed().side(P(2, 3)));
    });
    runCase("Geo2/SegLine/integer-boundary", [] {
        Seg<long long> s{{-1000000000, -1000000000}, {1000000000, 1000000000}};
        CHECK(s.loc(Point<long long>(0, 0)) == Location::ON);
        CHECK(s.loc(Point<long long>(0, 1)) == Location::OUT);
    });
    return 0;
}
}

namespace example_cases {

int run() {
    using I = long long;
    std::istringstream input("0 0 4 0 4 3 0 3 2 1 0 0");
    std::vector<Point<I>> ps(6);
    for (auto &p : ps)
        input >> p;
    auto hull = convexHull(std::move(ps));
    CHECK(hull.size() == 4);
    CHECK(hull.area2() == 24);
    CHECK(hull.loc({1, 1}) == Location::IN);
    CHECK(hull.loc({4, 1}) == Location::ON);
    CHECK(hull.loc({5, 1}) == Location::OUT);
    CHECK(inter(hull, Seg<I>{{-1, 1}, {5, 1}}, nullptr));
    return 0;
}
}

namespace bounds_cases {
using I = long long;
using Q = __int128_t;
using P = Point<I>;
using W = FloatPointNumber<double>;

static_assert(Vec<double>{1, 2}.cross({3, 4}) == -2);
static_assert(Vec<W>{1, 2}.cross({3, 4}) == W(-2));

Q cross(P a, P b, P c) {
    return (Q(b.x) - a.x) * (Q(c.y) - a.y) - (Q(b.y) - a.y) * (Q(c.x) - a.x);
}
Q dot(P a, P b, P c) {
    return (Q(b.x) - a.x) * (Q(c.x) - a.x) + (Q(b.y) - a.y) * (Q(c.y) - a.y);
}
int sign(Q x) { return (x > 0) - (x < 0); }
bool on(P a, P b, P p) {
    return cross(a, b, p) == 0 &&
        std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) &&
        std::min(a.y, b.y) <= p.y && p.y <= std::max(a.y, b.y);
}
bool segments(P a, P b, P c, P d) {
    int x = sign(cross(a, b, c)), y = sign(cross(a, b, d));
    int u = sign(cross(c, d, a)), v = sign(cross(c, d, b));
    return (x * y < 0 && u * v < 0) || on(a, b, c) || on(a, b, d) || on(c, d, a) || on(c, d, b);
}
std::vector<P> giftWrap(std::vector<P> ps) {
    std::sort(ps.begin(), ps.end());
    ps.erase(std::unique(ps.begin(), ps.end()), ps.end());
    if (ps.size() < 3) return ps;
    std::vector<P> h;
    int i = 0;
    do {
        h.push_back(ps[i]);
        int j = (i + 1) % ps.size();
        for (int k = 0; k < int(ps.size()); ++k) {
            Q c = cross(ps[i], ps[j], ps[k]);
            if (c < 0 || (c == 0 && dot(ps[i], ps[j], ps[j]) < dot(ps[i], ps[k], ps[k]))) j = k;
        }
        i = j;
    } while (i);
    return h;
}
Location location(const std::vector<P> &ps, P p) {
    if (ps.empty()) return Location::OUT;
    if (ps.size() <= 2) return on(ps.front(), ps.back(), p) ? Location::ON : Location::OUT;
    bool boundary = false;
    for (int i = 0, n = int(ps.size()); i < n; ++i) {
        if (cross(ps[i], ps[(i + 1) % n], p) < 0) return Location::OUT;
        boundary |= on(ps[i], ps[(i + 1) % n], p);
    }
    return boundary ? Location::ON : Location::IN;
}
bool hulls(const std::vector<P> &a, const std::vector<P> &b) {
    if (a.empty() || b.empty()) return false;
    if (location(a, b[0]) != Location::OUT || location(b, a[0]) != Location::OUT) return true;
    for (int i = 0; i < int(a.size()); ++i) for (int j = 0; j < int(b.size()); ++j)
        if (segments(a[i], a[(i + 1) % a.size()], b[j], b[(j + 1) % b.size()])) return true;
    return false;
}
bool circleSeg(P o, I r, P a, P b) {
    Q radius = Q(r) * r, aa = dot(o, a, a), bb = dot(o, b, b);
    if (aa < radius && bb < radius) return false;
    Q length = dot(a, b, b), projection = dot(a, b, o);
    if (length == 0 || projection <= 0) return aa <= radius;
    if (projection >= length) return bb <= radius;
    return aa * length - projection * projection <= radius * length;
}
template <class T> Point<T> convert(P p) { return {T(p.x), T(p.y)}; }
template <class T> double number(T x) {
    if constexpr (std::is_arithmetic_v<T>) return double(x);
    else return double(x.val());
}
void fixedCases() {
    constexpr I m = 1000000000;
    Circle<I> c({0, 0}, m);
    CHECK(inter(c, Line<I>({-m, 0}, {m, 0}), nullptr));
    CHECK(inter(c, Line<I>({-m, m}, {m, m}), nullptr));
    CHECK(!inter(Circle<I>({0, 0}, m - 1), Line<I>({-m, m}, {m, m}), nullptr));
    CHECK(inter(c, Seg<I>{{-m, m}, {m, m}}, nullptr));
    CHECK(!inter(c, Seg<I>{{-1, 0}, {1, 0}}, nullptr));
    CHECK(inter(c, Circle<I>({m, 0}, 0), nullptr));
    CHECK(!inter(c, Circle<I>({m - 1, 0}, 0), nullptr));
    auto h = convexHull<I>({{-m, -m}, {m, -m}, {m, m}, {-m, m}});
    CHECK(h.area2() == 8000000000000000000LL);
    CHECK(inter(h, h, nullptr));
    auto sum = minkowskiSum(h, h);
    CHECK(sum.size() == 4 && sum.loc({0, 0}) == Location::IN);
    CHECK(Vec<I>{4000000000LL, 4000000000LL}.cross({4000000000LL, 3999999999LL}) == -4000000000LL);
    CHECK(Vec<I>{4000000000LL, 4000000000LL}.dot({4000000000LL, -3999999999LL}) == 4000000000LL);
    CHECK(Seg<I>{{-2000000000LL,-2000000000LL},{-1000000000LL,-1000000000LL}}.loc({1000000000LL,1000000000LL})==Location::OUT);
    std::vector<P> path{{-m+2,-m+2}}, left, right;
    for (I i=0;i<6;++i) {
        I lo=-m+2+i*100000000,hi=m-2-i*100000000;
        path.push_back({hi,lo});path.push_back({hi,hi});
        path.push_back({lo,hi});path.push_back({lo,lo+100000000});
    }
    auto normal=[](Vec<I> v) { return Vec<I>{sign(v.y),-sign(v.x)}; };
    for(int i=0;i<int(path.size());++i) {
        Vec<I> offset{};
        if(i) offset+=normal(path[i]-path[i-1]);
        if(i+1<int(path.size())) offset+=normal(path[i+1]-path[i]);
        left.push_back(path[i]-offset);right.push_back(path[i]+offset);
    }
    left.insert(left.end(),right.rbegin(),right.rend());
    Q area=0,prefix=0;
    for(int i=1;i+1<int(left.size());++i) {
        area+=cross(left[0],left[i],left[i+1]);
        prefix=std::max(prefix,area<0?-area:area);
    }
    CHECK(prefix>std::numeric_limits<I>::max());
    CHECK(area==-143599999616LL);
    CHECK(Polygon<I>{left}.area2()==I(area));
    for(int i=0;i<int(left.size());++i) for(int j=i+1;j<int(left.size());++j) {
        if(j==i+1 || (i==0 && j+1==int(left.size()))) continue;
        CHECK(!segments(left[i],left[(i+1)%left.size()],left[j],left[(j+1)%left.size()]));
    }
    for (I scale : {1LL, 1000LL, 1000000LL, 100000000LL}) {
        auto square = convexHull<I>({{0, 0}, {scale, 0}, {scale, scale}, {0, scale}});
        for (auto points : std::vector<std::vector<P>>{
             {}, {{0, 0}}, {{scale, scale}}, {{2*scale, 0}},
             {{0, 0}, {scale, 0}}, {{-scale, 0}, {2*scale, 0}},
             {{scale, 0}, {2*scale, 0}, {2*scale, scale}, {scale, scale}}}) {
            auto other = convexHull(points);
            CHECK(inter(square, other, nullptr) == hulls(square.vertices(), other.vertices()));
            CHECK(inter(other, square, nullptr) == inter(square, other, nullptr));
        }
    }
    for (int i = 0; i < 32; ++i) {
        I n = m - i;
        for (auto wrapped : {false, true}) {
            int actual = wrapped ? orient(Point<W>{0,0}, {W(double(n)),W(double(n-1))}, {W(double(n-1)),W(double(n-2))}) :
                                   orient(Point<double>{0,0}, {double(n),double(n-1)}, {double(n-1),double(n-2)});
            CHECK(actual == -1);
        }
    }
}
void randomIntegers() {
    constexpr I scales[] = {1, 1000, 1000000, 1000000000};
    for (int i = 0; i < 24; ++i) {
        I scale = scales[i % 4];
        auto point = [&] { return P{randomInt(-scale, scale), randomInt(-scale, scale)}; };
        P a=point(), b=point(), c=point(), d=point(), o=point();
        CHECK(orient(a,b,c) == sign(cross(a,b,c)));
        CHECK(inter(Seg<I>{a,b}, Seg<I>{c,d}, nullptr) == segments(a,b,c,d));
        I r=randomInt(0, scale);
        CHECK(inter(Circle<I>(o,r), Seg<I>{a,b}, nullptr) == circleSeg(o,r,a,b));
        if (a != b) {
            Q projection=dot(a,b,o), length=dot(a,b,b), distance=dot(a,o,o);
            bool expected=distance*length-projection*projection <= Q(r)*r*length;
            CHECK(inter(Circle<I>(o,r), Line<I>(a,b), nullptr) == expected);
        }
    }
    for (int i = 0; i < 8; ++i) {
        I scale=scales[i % 4];
        auto points = [&] {
            std::vector<P> ps;
            for (int k=randomInt(0,12); k--;) ps.push_back({randomInt(-scale,scale),randomInt(-scale,scale)});
            return ps;
        };
        auto ap=points(), bp=points();
        auto a=convexHull(ap), b=convexHull(bp);
        auto ar=giftWrap(ap), br=giftWrap(bp);
        CHECK(a.vertices()==ar && b.vertices()==br);
        CHECK(inter(a,b,nullptr)==hulls(ar,br));
        P q{randomInt(-scale,scale),randomInt(-scale,scale)};
        CHECK(a.loc(q)==location(ar,q));
        auto floating=[&](auto tag) {
            using T=decltype(tag);
            std::vector<Point<T>> ps;
            for(P p:ap) ps.push_back(convert<T>(p));
            auto h=convexHull(ps);
            CHECK(h.size()==int(ar.size()));
            CHECK(h.loc(convert<T>(q))==location(ar,q));
            P end{-q.y,q.x};
            if (q==end) end.x=1;
            bool expected=false;
            for(int k=0;k<int(ar.size());++k)
                expected|=sign(cross(q,end,ar[k]))*sign(cross(q,end,ar[(k+1)%ar.size()]))<=0;
            CHECK(inter(h,Line<T>(convert<T>(q),convert<T>(end)),nullptr)==expected);
        };
        floating(double{}); floating(W{});
        if (!a.empty()) {
            Q best=0;
            for (P p:ar) for (P r:ar) best=std::max(best,dot(p,r,r));
            auto pair=farthestPair(a);
            CHECK(dot(a[(*pair)[0]],a[(*pair)[1]],a[(*pair)[1]])==best);
        }
        std::vector<P> sums;
        for (P p:ar) for (P r:br) sums.push_back({p.x+r.x,p.y+r.y});
        CHECK(minkowskiSum(a,b).vertices()==giftWrap(sums));
    }
}
void boundaryCases() {
    for (int rep = 0; rep < 8; ++rep) {
        constexpr I scales[] = {2, 2000, 2000000, 200000000};
        I scale = scales[rep % 4];
        std::vector<P> input;
        for (int k = randomInt(0, 30); k--;) input.push_back({randomInt(-5, 5) * scale, randomInt(-5, 5) * scale});
        auto reference = giftWrap(input);
        std::vector<P> boundary;
        for (int i = 0, n = int(reference.size()); i < n; ++i) {
            auto p = reference[i], q = reference[(i + 1) % n];
            boundary.push_back(p);
            boundary.push_back(p);
            boundary.push_back({(p.x + q.x) / 2, (p.y + q.y) / 2});
        }
        if (!boundary.empty()) {
            std::rotate(boundary.begin(), boundary.begin() + randomInt(0, int(boundary.size()) - 1), boundary.end());
            if (rep % 2) std::reverse(boundary.begin(), boundary.end());
            boundary.push_back(boundary.front());
        }
        auto run = [&](auto tag) {
            using T = decltype(tag);
            std::vector<Point<T>> ps;
            ps.reserve(boundary.size() * 4 + 100);
            for (P p : boundary) ps.push_back(convert<T>(p));
            auto h = Convex<T>::fromBoundary(std::move(ps));
            std::vector<Point<T>> expected;
            for (P p : reference) expected.push_back(convert<T>(p));
            CHECK(h.vertices() == expected);
            CHECK(h.vertices().capacity() <= 2 * h.vertices().size());
            auto copied = h, moved = std::move(copied);
            const int totalQueries = 4 + int(reference.size());
            for (int query = 0; query < totalQueries; ++query) {
                P p{randomInt(-5, 5) * scale, randomInt(-5, 5) * scale};
                P v{randomInt(-5, 5), randomInt(-5, 5)};
                if (query < 4) v = query == 0 ? P{1, 0} : query == 1 ? P{0, 1} : query == 2 ? P{-1, 0} : P{0, -1};
                if (v == P::O) v.x = 1;
                if (query >= 4 && query < 4 + int(reference.size())) {
                    int i = query - 4;
                    p = reference[i];
                    auto edge = reference[(i + 1) % reference.size()] - p;
                    if (edge != Vec<I>::O) v = P{edge.x, edge.y};
                }
                bool positive = false, negative = false;
                for (P q : reference) {
                    Q c = Q(v.x) * (Q(q.y) - p.y) - Q(v.y) * (Q(q.x) - p.x);
                    positive |= c >= 0; negative |= c <= 0;
                }
                auto l = Line<T>::fromVec(convert<T>(p), {T(v.x), T(v.y)});
                CHECK(inter(h, l, nullptr) == (positive && negative));
                CHECK(inter(moved, l, nullptr) == inter(h, l, nullptr));
            }
        };
        run(I{}); run(double{}); run(W{});
    }
}
long double distance(P a, P b, long double x, long double y) {
    long double dx=static_cast<long double>(b.x)-a.x, dy=static_cast<long double>(b.y)-a.y;
    x-=a.x; y-=a.y;
    long double n=dx*dx+dy*dy, t=n==0?0:std::clamp((x*dx+y*dy)/n,0.L,1.L);
    return std::hypot(x-t*dx,y-t*dy);
}
template<class T> void scaledConstruction() {
    for (I scale : {1LL,1000LL,1000000LL,100000000LL}) {
        for (int i=0;i<24;++i) {
            auto point=[&] { return P{randomInt(-5,5)*scale,randomInt(-5,5)*scale}; };
            P a=point(),b=point(),c=point(),d=point();
            auto s=Seg<T>{convert<T>(a),convert<T>(b)}, t=Seg<T>{convert<T>(c),convert<T>(d)};
            auto pair=near(s,t);
            double expected=segments(a,b,c,d)?0:double(std::min({distance(a,b,c.x,c.y),distance(a,b,d.x,d.y),distance(c,d,a.x,a.y),distance(c,d,b.x,b.y)}));
            CHECK(std::abs(number(pair.first.dist(pair.second))-expected)<=2E-6+1E-12*expected);
            CHECK(distance(a,b,number(pair.first.x),number(pair.first.y))<=2E-6);
            CHECK(distance(c,d,number(pair.second.x),number(pair.second.y))<=2E-6);
            Circle<T> circle({0,0},T(3*scale));
            auto hits=inter(circle,s);
            CHECK(bool(hits)==circleSeg({0,0},3*scale,a,b));
            for (int j=0;j<hits.size();++j) {
                CHECK(distance(a,b,number(hits.ps[j].x),number(hits.ps[j].y))<=2E-6);
                CHECK(std::abs(std::hypot(number(hits.ps[j].x),number(hits.ps[j].y))-3*scale)<=2E-6);
            }
            auto shifted=[&](I x,I y) { return Point<T>{T(a.x+x*scale),T(a.y+y*scale)}; };
            auto h=convexHull<T>({shifted(-4,-4),shifted(4,-4),shifted(4,4),shifted(-4,4)});
            auto other=convexHull<T>({shifted(4,-4),shifted(5,-4),shifted(5,4),shifted(4,4)});
            auto overlap=inter(h,other);
            CHECK(overlap.size()==2 && overlap.area()==0);
            auto witness=near(h,other);
            CHECK(witness.first==witness.second);
            auto segment=halfPlaneIntersection<T>({Line<T>(shifted(0,0),shifted(1,0)),Line<T>(shifted(1,0),shifted(0,0))},h);
            CHECK(segment.size()==2 && segment.area()==0);
        }
    }
}
int run() {
    fixedCases(); randomIntegers(); boundaryCases();
    scaledConstruction<double>(); scaledConstruction<W>();
    return 0;
}
} // namespace bounds_cases

namespace halfplane_cases {
double boundaryDistance(const std::vector<Point<double>> &ps, Point<double> p) {
    double best = std::numeric_limits<double>::infinity();
    for (int i=0,n=int(ps.size());i<n;++i) {
        auto a=ps[i],b=ps[(i+1)%n];
        double dx=b.x-a.x,dy=b.y-a.y,x=p.x-a.x,y=p.y-a.y;
        double t=dx==0 && dy==0?0:std::clamp((x*dx+y*dy)/(dx*dx+dy*dy),0.,1.);
        best=std::min(best,std::hypot(x-t*dx,y-t*dy));
    }
    return best;
}
template<class T> double number(T x) {
    if constexpr(std::is_arithmetic_v<T>) return double(x);
    else return double(x.val());
}
template<class T> void checkFile(const char *path) {
    std::ifstream in(path);
    CHECK(bool(in));
    int count; in>>count;
    for (int rep=0;rep<count;++rep) {
        int n,k; double area; in>>n>>k>>area;
        std::vector<Point<T>> box(4);
        for(auto &p:box) { double x,y;in>>x>>y;p={T(x),T(y)}; }
        std::vector<Line<T>> lines;
        for(int i=0;i<n;++i) { double x,y,u,v;in>>x>>y>>u>>v;lines.emplace_back(Point<T>{T(x),T(y)},Point<T>{T(u),T(v)}); }
        std::vector<Point<double>> expected(k);
        for(auto &p:expected) in>>p.x>>p.y;
        CHECK(bool(in));
        auto result=halfPlaneIntersection(lines,Convex<T>::fromBoundary(box));
        CHECK(result.empty()==expected.empty());
        double perimeter=0;
        for(int i=0;i<k;++i) perimeter+=std::hypot(expected[i].x-expected[(i+1)%k].x,expected[i].y-expected[(i+1)%k].y);
        double areaError=1E-7+1E-12*area+2E-5*(perimeter+number(result.perimeter()));
        CHECK(std::abs(number(result.area())-area)<=areaError);
        if(result.empty()) continue;
        std::vector<Point<double>> actual;
        for(auto p:result.vertices()) actual.push_back({number(p.x),number(p.y)});
        for(auto p:actual) CHECK(boundaryDistance(expected,p)<=2E-5);
        for(auto p:expected) CHECK(boundaryDistance(actual,p)<=2E-5);
    }
}
int run() {
    auto path = std::filesystem::path(__FILE__).parent_path() / "HalfPlaneRegression.txt";
    auto file = path.string();
    checkFile<double>(file.c_str());
    checkFile<FloatPointNumber<double>>(file.c_str());
    return 0;
}
} // namespace halfplane_cases

namespace types_cases {
template <class T> long double scalar(T x) {
    if constexpr (std::is_arithmetic_v<T>) return x;
    else return x.val();
}
template <class T> bool belongs(Point<T> p, Point<T> q) { return p == q; }
template <class T> bool belongs(const Line<T> &l, Point<T> p) { return std::abs(scalar(l.eval(p))) < 1E-7; }
template <class T> bool belongs(const Seg<T> &s, Point<T> p) {
    return std::abs(scalar(s.a.cross(s.b, p))) < 1E-7 && scalar((p - s.a).dot(p - s.b)) < 1E-7;
}
template <class T> bool belongs(const Circle<T> &c, Point<T> p) { return std::abs(scalar(c.o.dist2(p) - c.r * c.r)) < 1E-7; }
template <class T> bool belongs(const Polygon<T> &p, Point<T> q) { return p.loc(q) != Location::OUT; }
template <class T> bool belongs(const Convex<T> &h, Point<T> q) { return h.loc(q) != Location::OUT; }

template <class A, class B>
void checkNear(const A &a, const B &b) {
    auto [p, q] = ::near(a, b);
    auto [v, u] = ::near(b, a);
    CHECK(belongs(a, p) && belongs(b, q) && belongs(a, u) && belongs(b, v));
    CHECK(std::abs(scalar(p.dist(q)) - scalar(u.dist(v))) < 1E-7);
    CHECK(::inter(a, b, nullptr) == (scalar(p.dist2(q)) < 1E-14));
}

template <class T, class = void> struct HasSupport : std::false_type {};
template <class T> struct HasSupport<T, std::void_t<decltype(std::declval<T>().support(Vec<double>{}))>> : std::true_type {};
template <class T, class = void> struct HasEdge : std::false_type {};
template <class T> struct HasEdge<T, std::void_t<decltype(std::declval<T>().edge(0))>> : std::true_type {};
template <class T, class = void> struct HasDist : std::false_type {};
template <class T> struct HasDist<T, std::void_t<decltype(std::declval<T>().dist(Point<double>{}))>> : std::true_type {};

template <class T>
void instantiate() {
    Point<T> q{5, 3};
    Line<T> a({0, 0}, {2, 0}), b({1, -1}, {1, 1});
    Seg<T> s{{0, 0}, {2, 0}}, t{{1, -1}, {1, 1}};
    auto h = ::convexHull<T>({{0, 0}, {2, 0}, {2, 2}, {0, 2}});
    Polygon<T> p{{{3, 0}, {6, 0}, {6, 4}, {3, 4}}};
    Circle<T> c({0, 0}, 1), d({2, 0}, 1);
    auto objects = std::make_tuple(q, a, s, h, p, c);
    auto row = [&](const auto &x) { std::apply([&](const auto &...y) { (checkNear(x, y), ...); }, objects); };
    std::apply([&](const auto &...x) { (row(x), ...); }, objects);
    CHECK(::minBoundingRect(h)->area == T(4) && ::minWidth(h) == T(2));
    CHECK(::farthestPair(h).has_value());
    CHECK(::halfPlaneIntersection(std::vector<Line<T>>{a}, h).area() == T(4));
    CHECK(::minkowskiSum(h, h).area() == T(16));
    CHECK(a.loc(s.mid()) == Location::ON && a.parallel(a.reversed()) && a.orthogonal(b));
    CHECK(a.reflect({1, 1}) == Point<T>(1, -1));
    CHECK(::near(Point<T>{1, 3}, s).second == Point<T>(1, 0));
    CHECK(::inter(s, t).kind == HitKind::ONE);
    CHECK(p.isConvex() && p.centroid() == Point<T>(T(4.5), 2));
    CHECK(::near(Point<T>{3, 1}, h).second == Point<T>(2, 1));
    CHECK(::inter(h, t).kind == HitKind::SEG && ::inter(t, h).kind == HitKind::SEG);
    CHECK(::inter(p, t).empty() && ::inter(t, p).empty());
    CHECK(::inter(a, c).size() == 2 && ::inter(s, c).size() == 1);
    CHECK(::inter(c, d).kind == HitKind::ONE && ::inter(c, d, nullptr));
    CHECK(Circle<T>::circum({0, 0}, {2, 0}, {0, 2}).o == Point<T>(1, 1));
    CHECK(::near(Point<T>{0, 0}, c).second == Point<T>(1, 0));
    CHECK(c.loc(c.o) == Location::IN && !::inter(c.o, c, nullptr));
    CHECK(::near(c, Circle<T>({0, 0}, 2)).first.dist(::near(c, Circle<T>({0, 0}, 2)).second) == T(1));
    CHECK(!::inter(c, Seg<T>{{0, 0}, {T(.5), 0}}, nullptr));
    CHECK(!::inter(c, Circle<T>({0, 0}, 2), nullptr));
    CHECK(!::inter(c, Convex<T>{}, nullptr));
    CHECK(::inter(c, h, nullptr) && ::inter(h, c, nullptr));
    CHECK(std::abs(::intersectionArea(c, h) - ::intersectionArea(h, c)) < T(1E-5));
    static_assert(std::is_same_v<decltype(::near(q, s)), Near<T>>);
    static_assert(std::is_same_v<decltype(::inter(s, t)), Hit<T>>);
    static_assert(std::is_same_v<decltype(::inter(s, t, nullptr)), bool>);
}

int run() {
    static_assert(!HasSupport<Convex<double>>::value);
    static_assert(!HasEdge<Convex<double>>::value && !HasEdge<Polygon<double>>::value);
    static_assert(!HasDist<Line<double>>::value && !HasDist<Seg<double>>::value);
    static_assert(!HasDist<Circle<double>>::value && !HasDist<Convex<double>>::value);
    instantiate<double>();
    instantiate<long double>();
    instantiate<FloatPointNumber<double>>();
    instantiate<FloatPointNumber<long double>>();
    auto h = ::convexHull<i64>({{0, 0}, {4, 0}, {4, 4}, {0, 4}});
    auto objects = std::make_tuple(Point<i64>{1, 1}, Line<i64>({0, 0}, {1, 1}), Seg<i64>{{0, 0}, {1, 0}}, h, h.polygon(), Circle<i64>({0, 0}, 2));
    auto row = [&](const auto &x) { std::apply([&](const auto &...y) { (CHECK(::inter(x, y, nullptr) == ::inter(y, x, nullptr)), ...); }, objects); };
    std::apply([&](const auto &...x) { (row(x), ...); }, objects);
    return 0;
}
} // namespace types_cases

int main() {
    runStressCase("Geo2/dense-conditioning", [] { largeHull(); });
    runCase("Geo2/half-plane-corner", [] { halfPlaneCornerRegression<double>(); halfPlaneCornerRegression<Wrapped>(); });
    runCase("Geo2/nearest-witnesses", [] { nearestOracles<double>(8); nearestOracles<Wrapped>(8); });
    runCase("Geo2/circle-predicates", [] { circlePredicateOracle(); });
    runCase("Geo2/segment-oracle", [] { segmentOracle(); });
    runCase("Geo2/circle-polygon-area", [] { areaOracle<double>(); areaOracle<Wrapped>(); });
    runCase("Geo2/bounded-half-planes", [] { boundedHalfPlanes<double>(); boundedHalfPlanes<Wrapped>(); });
    runCase("Geo2/scalar-boundaries", [] { edges<i64>(); edges<double>(); edges<Wrapped>(); });
    runCase("Geo2/hull-predicates", [] { predicates<i64>(8); predicates<double>(8); predicates<Wrapped>(8); });
    runCase("Geo2/hull-constructions", [] { constructions<double>(8); constructions<Wrapped>(8); });
    CHECK(boundary_Circle::run() == 0);
    CHECK(boundary_PointVec::run() == 0);
    CHECK(boundary_PolygonConvex::run() == 0);
    CHECK(boundary_SegLine::run() == 0);
    runCase("Geo2/usage-example", [] { CHECK(example_cases::run() == 0); });
    runCase("Geo2/bounds", [] { CHECK(bounds_cases::run() == 0); });
    runCase("Geo2/halfplane", [] { CHECK(halfplane_cases::run() == 0); });
    runCase("Geo2/types", [] { CHECK(types_cases::run() == 0); });
    runCase("Geo2/header-layer-4", [] { CHECK(layer_check::run() == 0); });
    return 0;
}
