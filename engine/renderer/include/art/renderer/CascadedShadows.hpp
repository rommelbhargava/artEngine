#pragma once
#include <algorithm>
#include <array>
#include <art/core/Result.hpp>
#include <cmath>
namespace art::renderer {
struct CascadeView {
    std::array<float, 16> camera{};
    std::array<float, 3> sun{}, minimum{}, maximum{};
    float distance = 1.5f, lambda = .8f, blend = .1f;
};
struct CascadedShadows {
    std::array<std::array<float, 12>, 4> rows{};
    std::array<float, 4> splits{};
};
// Camera layout follows renderer perspective: XYZ/aspect, right/near, up,
// forward. Whole-scene light-depth bounds retain every potentially upstream
// caster.
inline Result<CascadedShadows> FitCascadedShadows(const CascadeView &v) {
    using V = std::array<float, 3>;
    auto dot = [](V a, V b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    auto cross = [](V a, V b) -> V {
        return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
                a[0] * b[1] - a[1] * b[0]};
    };
    auto unit = [&](V a) {
        float s = 1 / std::sqrt(std::max(dot(a, a), 1e-20f));
        for (auto &x : a)
            x *= s;
        return a;
    };
    auto fail = []() {
        return Result<CascadedShadows>::Failure(
            Error{ErrorCode::InvalidArgument,
                  "Invalid cascade view, bounds or split settings"});
    };
    for (float f : v.camera)
        if (!std::isfinite(f))
            return fail();
    for (unsigned d = 0; d < 3; ++d)
        if (!std::isfinite(v.sun[d]) || !std::isfinite(v.minimum[d]) ||
            !std::isfinite(v.maximum[d]) || v.maximum[d] < v.minimum[d])
            return fail();
    float near = v.camera[7];
    if (near < 1e-6f || v.camera[3] <= 0 || v.camera[3] > 32 ||
        !std::isfinite(v.distance) || v.distance <= near || v.distance > 20 ||
        !std::isfinite(v.lambda) || v.lambda < 0 || v.lambda > 1 ||
        !std::isfinite(v.blend) || v.blend < 0 || v.blend > .3f ||
        dot(v.sun, v.sun) < .5f)
        return fail();
    for (unsigned row = 0; row < 3; ++row) {
        V axis{v.camera[4 + row * 4], v.camera[5 + row * 4],
               v.camera[6 + row * 4]};
        if (std::abs(dot(axis, axis) - 1) > 1e-3f)
            return fail();
        for (unsigned other = 0; other < row; ++other) {
            V b{v.camera[4 + other * 4], v.camera[5 + other * 4],
                v.camera[6 + other * 4]};
            if (std::abs(dot(axis, b)) > 1e-3f)
                return fail();
        }
    }
    if (std::abs(dot(v.sun, v.sun) - 1) > 1e-3f)
        return fail();
    V z = unit({-v.sun[0], -v.sun[1], -v.sun[2]});
    V x = unit(cross(z, std::abs(z[1]) > .99f ? V{0, 0, 1} : V{0, 1, 0})),
      y = cross(x, z);
    float zmin = 1e30f, zmax = -1e30f;
    for (unsigned corner = 0; corner < 8; ++corner) {
        V p;
        for (unsigned d = 0; d < 3; ++d)
            p[d] = (corner & (1 << d)) ? v.maximum[d] : v.minimum[d];
        float depth = dot(z, p);
        zmin = std::min(zmin, depth);
        zmax = std::max(zmax, depth);
    }
    float pad = std::max(.002f, (zmax - zmin) * .03f);
    zmin -= pad;
    zmax += pad;
    CascadedShadows out;
    for (unsigned i = 0; i < 4; ++i) {
        float t = float(i + 1) / 4;
        out.splits[i] = (1 - v.lambda) * (near + (v.distance - near) * t) +
                        v.lambda * near * std::pow(v.distance / near, t);
    }
    out.splits[3] = v.distance;
    for (unsigned i = 0; i < 4; ++i) {
        float lo = i ? out.splits[i - 1] : near, hi = out.splits[i];
        // Extend the next cascade backward over the previous cascade blend
        // band.
        if (i)
            lo -= v.blend * (lo - (i > 1 ? out.splits[i - 2] : near));
        float center = (lo + hi) * .5f;
        float radius =
            std::sqrt(hi * hi * .75f * .75f * (1 + v.camera[3] * v.camera[3]) +
                      (hi - lo) * (hi - lo) * .25f);
        // Radius does not vary with camera rotation. Guard for snapping + 3x3
        // PCF.
        radius = std::ceil(radius * 4096) / 4096;
        radius *= 2048.f / 2042.f;
        V c;
        for (unsigned d = 0; d < 3; ++d)
            c[d] = v.camera[d] + v.camera[12 + d] * center;
        float texel = 2 * radius / 2048,
              cx = std::round(dot(x, c) / texel) * texel,
              cy = std::round(dot(y, c) / texel) * texel;
        auto &r = out.rows[i];
        for (unsigned d = 0; d < 3; ++d) {
            r[d] = x[d] / radius;
            r[4 + d] = y[d] / radius;
            r[8 + d] = z[d] / (zmax - zmin);
        }
        r[3] = -cx / radius;
        r[7] = -cy / radius;
        r[11] = -zmin / (zmax - zmin);
    }
    return Result<CascadedShadows>::Success(out);
}
} // namespace art::renderer
