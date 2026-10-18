#include <art/renderer/ClusteredLighting.hpp>
#include <art/renderer/Ltc.hpp>
#include <cstdlib>
#include <iostream>
using namespace art::renderer;
using V = std::array<double, 3>;
double dot(V a, V b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V unit(V a) {
    double s = 1 / std::sqrt(dot(a, a));
    for (auto &x : a)
        x *= s;
    return a;
}
// Independent area-domain integration of correlated Smith GGX + Lambert.
double reference(float rough, float nv, float metal) {
    V v{std::sqrt(1 - double(nv) * nv), 0, nv};
    const double pi = 3.141592653589793, a2 = std::pow(double(rough), 4);
    double sum = 0;
    constexpr unsigned steps = 1024;
    for (unsigned y = 0; y < steps; ++y)
        for (unsigned x = 0; x < steps; ++x) {
            V p{(x + .5) * 1.4 / steps - .7, (y + .5) * .8 / steps - .4, 2};
            double d2 = dot(p, p);
            V l = unit(p), h = unit({v[0] + l[0], v[1] + l[1], v[2] + l[2]});
            double nl = l[2], nh = h[2], vh = std::max(0., dot(v, h));
            double den = nh * nh * (a2 - 1) + 1, D = a2 / (pi * den * den),
                   vis = .5 / (nl * std::sqrt(nv * nv * (1 - a2) + a2) +
                               nv * std::sqrt(nl * nl * (1 - a2) + a2));
            double f0 = .04 * (1 - metal) + .5 * metal,
                   F = f0 + (1 - f0) * std::pow(1 - vh, 5);
            double brdf = (1 - metal) * .5 * (1 - f0) / pi + D * vis * F;
            sum += brdf * nl * (2 / std::sqrt(d2)) / d2 *
                   (1.4 * .8 / (steps * steps));
        }
    double ratio = 4. / 10000;
    double fade = 1 - ratio * ratio;
    return sum * fade * fade;
}
int main() {
    unsigned checks = 0;
    auto check = [&](bool b) {
        ++checks;
        if (!b) {
            std::cerr << "LTC check " << checks << " failed\n";
            std::exit(1);
        }
    };
    LocalLight a;
    a.type = LocalLightType::Rectangle;
    a.position = {0, 0, 2};
    a.half_u = {.7f, 0, 0};
    a.half_v = {0, -.4f, 0};
    a.range = 100;
    auto packed = PackLocalLights(std::span(&a, 1));
    check(bool(packed));
    check(packed.Value()[0].values[15] == 2);
    check(!PackLocalLights(std::span(&a, 1), {}, 1e-30f));
    auto scaled = PackLocalLights(std::span(&a, 1), {}, .1f);
    check(bool(scaled));
    check(scaled.Value()[0].values[7] == a.intensity);
    float worst = 0;
    for (float rough : {.045f, .1f, .3f, .7f, 1.f})
        for (float nv : {1.f, .5f, .1f, .01f})
            for (float metal : {0.f, 1.f}) {
                auto color = EvaluateRectangleLtc(
                    packed.Value()[0], {0, 0, 0}, {0, 0, 1},
                    {std::sqrt(1 - nv * nv), 0, nv}, {.5f, .5f, .5f}, metal,
                    rough);
                double exact = reference(rough, nv, metal);
                float error =
                    float(std::abs(color[0] - exact) / std::max(.02, exact));
                worst = std::max(worst, error);
                if (error > .3f)
                    std::cerr << "rough=" << rough << " NoV=" << nv
                              << " metal=" << metal << " LTC=" << color[0]
                              << " ref=" << exact
                              << " normalized error=" << error << "\n";
                check(std::isfinite(color[0]) && color[0] >= 0 &&
                      (error <= .3f || std::abs(color[0] - exact) <= .015));
                auto normalized = EvaluateRectangleLtc(
                    scaled.Value()[0], {0, 0, 0}, {0, 0, 1},
                    {std::sqrt(1 - nv * nv), 0, nv}, {.5f, .5f, .5f}, metal,
                    rough);
                check(std::abs(normalized[0] - color[0]) < 1e-5f);
            }
    auto reverse = a;
    reverse.half_v[1] = .4f;
    auto back = PackLocalLights(std::span(&reverse, 1));
    check(bool(back));
    check(EvaluateRectangleLtc(back.Value()[0], {0, 0, 0}, {0, 0, 1}, {0, 0, 1},
                               {1, 1, 1}, 0, .5f)[0] == 0);
    reverse = a;
    reverse.half_u = {0, 0, 0};
    check(!PackLocalLights(std::span(&reverse, 1)));
    reverse = a;
    reverse.half_v = {1, 1, 0};
    check(!PackLocalLights(std::span(&reverse, 1)));
    const auto radius = packed.Value()[0].values[3];
    check(radius >= a.range + std::sqrt(.7f * .7f + .4f * .4f));
    for (unsigned i = 0; i < 1000; ++i) {
        float t = float(i) / 999 * 6.2831853f;
        ClusterBounds cell{
            {std::cos(t) * 100 - .01f, -.01f, std::sin(t) * 100 - .01f},
            {std::cos(t) * 100 + .01f, .01f, std::sin(t) * 100 + .01f}};
        check(ClusterSphereIntersects(cell, {0, 0, 0}, radius));
    }
    std::cout << checks
              << " LTC packing/bounds/reference checks passed; worst "
                 "normalized quadrature error="
              << worst << " (absolute floor .02 radiance)\n";
}
