// LTC approximation: Heitz, Dupuy, Hill, Neubelt, SIGGRAPH 2016.
// Fit data attribution and redistribution license: THIRD_PARTY_NOTICES.md.
#include <art/renderer/Ltc.hpp>
#include <ltc_tables.hpp>
namespace art::renderer {
LtcLookupTables GetLtcLookupTables() noexcept {
    return {ltc_data::table1, ltc_data::table2};
}
namespace {
using V = std::array<float, 3>;
constexpr float pi = 3.14159265358979323846f;
float dot(V a, V b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V add(V a, V b, float s = 1) {
    for (unsigned d = 0; d < 3; ++d)
        a[d] += b[d] * s;
    return a;
}
V cross(V a, V b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0]};
}
V unit(V a) {
    float s = 1 / std::sqrt(std::max(dot(a, a), 1e-24f));
    for (float &x : a)
        x *= s;
    return a;
}
std::array<float, 4> lookup(std::span<const float> data, float rough,
                            float nv) {
    float x = std::clamp(rough, 0.f, 1.f) * 63,
          y = std::sqrt(1 - std::clamp(nv, 0.f, 1.f)) * 63;
    unsigned ix = unsigned(x), iy = unsigned(y);
    float fx = x - ix, fy = y - iy;
    std::array<float, 4> r{};
    for (unsigned j = 0; j < 2; ++j)
        for (unsigned i = 0; i < 2; ++i) {
            auto o = (std::min(63u, iy + j) * 64 + std::min(63u, ix + i)) * 4;
            float w = (i ? fx : 1 - fx) * (j ? fy : 1 - fy);
            for (unsigned k = 0; k < 4; ++k)
                r[k] += data[o + k] * w;
        }
    return r;
}
float integral(std::array<V, 4> corners, V n, V tangent, V bitangent,
               std::array<float, 4> t) {
    std::array<V, 8> p{}, clipped{};
    for (unsigned i = 0; i < 4; ++i) {
        V v{dot(corners[i], tangent), dot(corners[i], bitangent),
            dot(corners[i], n)};
        p[i] = {t[0] * v[0] + t[2] * v[2], v[1], t[1] * v[0] + t[3] * v[2]};
    }
    unsigned count = 0;
    for (unsigned i = 0; i < 4; ++i) {
        V a = p[i], b = p[(i + 1) % 4];
        bool inside = a[2] > 0, next = b[2] > 0;
        if (inside)
            clipped[count++] = a;
        if (inside != next) {
            float s = a[2] / (a[2] - b[2]);
            V q;
            for (unsigned d = 0; d < 3; ++d)
                q[d] = a[d] + s * (b[d] - a[d]);
            clipped[count++] = q;
        }
    }
    if (count < 3)
        return 0;
    float sum = 0;
    for (unsigned i = 0; i < count; ++i) {
        V a = unit(clipped[i]), b = unit(clipped[(i + 1) % count]),
          c = cross(a, b);
        float length = std::sqrt(dot(c, c));
        sum += c[2] * std::atan2(length, std::clamp(dot(a, b), -1.f, 1.f)) /
               std::max(length, 1e-8f);
    }
    return std::abs(sum) / (2 * pi);
}
} // namespace
std::array<float, 3> EvaluateRectangleLtc(const PackedLocalLight &light, V p,
                                          V n, V v, V base, float metal,
                                          float rough) {
    const auto &a = light.values;
    V center{a[0], a[1], a[2]}, u{a[8], a[9], a[10]}, w{a[12], a[13], a[14]};
    V c = add(center, p, -1);
    if (dot(cross(u, w), c) >= 0)
        return {};
    float range = a[3] - std::sqrt(dot(u, u) + dot(w, w)),
          ratio = dot(c, c) / (range * range);
    if (ratio >= 1)
        return {};
    float fade = std::max(0.f, 1 - ratio * ratio);
    fade *= fade;
    float nv = std::clamp(dot(n, v), 1e-4f, 1.f);
    V tangent = add(v, n, -nv);
    if (dot(tangent, tangent) < 1e-8f)
        tangent = cross(std::abs(n[2]) < .99f ? V{0, 0, 1} : V{0, 1, 0}, n);
    tangent = unit(tangent);
    V bitangent = cross(n, tangent);
    std::array<V, 4> corners{add(add(c, u, -1), w, -1), add(add(c, u), w, -1),
                             add(add(c, u), w), add(add(c, u, -1), w)};
    auto tables = GetLtcLookupTables();
    auto t = lookup(tables.matrix, std::clamp(rough, .045f, 1.f), nv),
         amp = lookup(tables.amplitude, std::clamp(rough, .045f, 1.f), nv);
    float diffuse = integral(corners, n, tangent, bitangent, {1, 0, 0, 1}),
          specular = integral(corners, n, tangent, bitangent, t);
    V result{};
    for (unsigned d = 0; d < 3; ++d) {
        float f0 = .04f * (1 - metal) + base[d] * metal;
        result[d] = a[4 + d] * a[7] * fade *
                    (base[d] * (1 - metal) * (1 - f0) * diffuse +
                     (f0 * amp[0] + (1 - f0) * amp[1]) * specular);
    }
    return result;
}
} // namespace art::renderer
