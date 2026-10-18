#include <art/renderer/CascadedShadows.hpp>
#include <cstdlib>
#include <iostream>
using namespace art::renderer;
int main() {
    unsigned checks = 0;
    auto check = [&](bool b) {
        ++checks;
        if (!b) {
            std::cerr << "Cascade check failed: " << checks << "\n";
            std::exit(1);
        }
    };
    for (float near : {.0001f, .005f})
        for (float aspect : {.6f, 1.7777778f, 3.2f})
            for (float distance : {.3f, 1.5f, 20.f})
                for (float lambda : {0.f, .8f, 1.f})
                    for (float blend : {0.f, .1f, .3f})
                        for (float yaw : {0.f, 1.f, 3.f})
                            for (float az : {0.f, 1.f, 3.f}) {
                                CascadeView v;
                                v.minimum = {-30, -30, -30};
                                v.maximum = {30, 30, 30};
                                v.sun = {std::sin(az) * .8f, .6f,
                                         std::cos(az) * .8f};
                                v.distance = distance;
                                v.lambda = lambda;
                                v.blend = blend;
                                v.camera = {.12f,
                                            -.03f,
                                            .1f,
                                            aspect,
                                            std::cos(yaw),
                                            0,
                                            std::sin(yaw),
                                            near,
                                            0,
                                            1,
                                            0,
                                            0,
                                            std::sin(yaw),
                                            0,
                                            -std::cos(yaw),
                                            0};
                                auto f = FitCascadedShadows(v);
                                check(bool(f));
                                const auto &p = f.Value();
                                check(p.splits[3] == distance);
                                for (unsigned c = 0; c < 4; ++c) {
                                    check(p.splits[c] >
                                          (c ? p.splits[c - 1] : near));
                                    float lo = c ? p.splits[c - 1] : near;
                                    if (c)
                                        lo -= blend *
                                              (lo - (c > 1 ? p.splits[c - 2]
                                                           : near));
                                    for (float depth : {lo, p.splits[c]})
                                        for (float sx : {-1.f, 1.f})
                                            for (float sy : {-1.f, 1.f}) {
                                                std::array<float, 3> point;
                                                for (unsigned d = 0; d < 3; ++d)
                                                    point[d] =
                                                        v.camera[d] +
                                                        depth *
                                                            (v.camera[12 + d] +
                                                             .75f *
                                                                 (sx * aspect *
                                                                      v.camera
                                                                          [4 +
                                                                           d] +
                                                                  sy *
                                                                      v.camera
                                                                          [8 +
                                                                           d]));
                                                for (unsigned axis = 0;
                                                     axis < 2; ++axis) {
                                                    float projected =
                                                        p.rows[c][axis * 4 + 3];
                                                    for (unsigned d = 0; d < 3;
                                                         ++d)
                                                        projected +=
                                                            p.rows[c][axis * 4 +
                                                                      d] *
                                                            point[d];
                                                    check(std::abs(projected) <
                                                          1.00001f);
                                                }
                                            }
                                    float toward = 0;
                                    for (unsigned d = 0; d < 3; ++d)
                                        toward += p.rows[c][8 + d] * v.sun[d];
                                    check(toward < 0);
                                }
                                // Camera rotation preserves projection scale,
                                // avoiding extent pumping.
                                auto rotated = v;
                                rotated.camera[4] = 1;
                                rotated.camera[6] = 0;
                                rotated.camera[12] = 0;
                                rotated.camera[14] = -1;
                                auto r = FitCascadedShadows(rotated);
                                check(bool(r));
                                for (unsigned c = 0; c < 4; ++c)
                                    for (unsigned row = 0; row < 2; ++row)
                                        for (unsigned d = 0; d < 3; ++d)
                                            check(
                                                p.rows[c][row * 4 + d] ==
                                                r.Value().rows[c][row * 4 + d]);
                            }
    CascadeView stable;
    stable.minimum = {-1, -1, -1};
    stable.maximum = {1, 1, 1};
    stable.sun = {0, 1, 0};
    stable.camera = {0, 0, 0, 1.7777778f, 1, 0, 0,  .005f,
                     0, 1, 0, 0,          0, 0, -1, 0};
    auto fixed = FitCascadedShadows(stable);
    check(bool(fixed));
    stable.camera[0] = 1e-7f;
    auto tiny = FitCascadedShadows(stable);
    check(bool(tiny));
    check(fixed.Value().rows == tiny.Value().rows);
    stable.camera[0] = .1f;
    auto moved = FitCascadedShadows(stable);
    check(bool(moved));
    check(fixed.Value().rows != moved.Value().rows);
    CascadeView invalid;
    check(!FitCascadedShadows(invalid));
    std::cout << checks
              << " cascade split, overlap, frustum coverage, stability and "
                 "depth-order checks passed\n";
}
