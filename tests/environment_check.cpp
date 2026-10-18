#include <art/renderer/Environment.hpp>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
using namespace art::renderer;
int main() {
    unsigned checks = 0;
    auto check = [&](bool b) {
        ++checks;
        if (!b) {
            std::cerr << "Failed environment check " << checks << "\n";
            std::exit(1);
        }
    };
    EnvironmentImage constant{16, 8, std::vector<float>(16 * 8 * 4, 1)};
    for (unsigned i = 0; i < constant.pixels.size(); i += 4) {
        constant.pixels[i] = 4;
        constant.pixels[i + 1] = 2;
        constant.pixels[i + 2] = .5f;
    }
    auto baked = BakeEnvironment(constant);
    check(bool(baked));
    for (const auto *m :
         {&baked.Value().diffuse, &baked.Value().specular.front(),
          &baked.Value().specular.back()})
        for (unsigned i = 0; i < m->pixels.size(); i += 4) {
            check(std::abs(m->pixels[i] - 4) < .001f);
            check(std::abs(m->pixels[i + 1] - 2) < .001f);
            check(std::abs(m->pixels[i + 2] - .5f) < .001f);
        }
    // Independent direct hemisphere integration of correlated-Smith GGX BRDF.
    const double pi = 3.141592653589793;
    for (float rough : {.3f, .6f, .95f})
        for (float nv : {.25f, .5f, .95f}) {
            unsigned x = unsigned(nv * 128), y = unsigned(rough * 128);
            double N = (x + .5) / 128, R = (y + .5) / 128, a2 = std::pow(R, 4),
                   sum = 0;
            constexpr unsigned nt = 256, np = 512;
            for (unsigned t = 0; t < nt; ++t) {
                double theta = (t + .5) * pi / (2 * nt), nl = std::cos(theta),
                       sl = std::sin(theta);
                for (unsigned p = 0; p < np; ++p) {
                    double phi = (p + .5) * 2 * pi / np,
                           vl = std::sqrt(1 - N * N) * sl * std::cos(phi) +
                                N * nl,
                           hz = (N + nl) / std::sqrt(2 + 2 * vl),
                           vh = std::sqrt((1 + vl) / 2);
                    double den = hz * hz * (a2 - 1) + 1,
                           D = a2 / (pi * den * den),
                           vis = .5 / (nl * std::sqrt(N * N * (1 - a2) + a2) +
                                       N * std::sqrt(nl * nl * (1 - a2) + a2));
                    double F = .04 + .96 * std::pow(1 - vh, 5);
                    sum +=
                        D * vis * F * nl * sl * (pi / (2 * nt)) * (2 * pi / np);
                }
            }
            auto o = (y * 128 + x) * 4;
            double split = .04 * baked.Value().brdf.pixels[o] +
                           baked.Value().brdf.pixels[o + 1];
            check(std::abs(split - sum) < .007);
        }
    auto path =
        std::filesystem::temp_directory_path() / "art-environment-fixture.hdr";
    {
        std::ofstream f(path, std::ios::binary);
        f << "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 8\n";
        for (int row = 0; row < 2; ++row) {
            const unsigned char h[]{2,   2,  0,   8,  136, 128,
                                    136, 64, 136, 16, 136, 131};
            f.write(reinterpret_cast<const char *>(h), sizeof(h));
        }
    }
    auto hdr = LoadRadianceEnvironment(path);
    check(bool(hdr));
    check(hdr.Value().pixels[0] == 4 && hdr.Value().pixels[1] == 2 &&
          hdr.Value().pixels[2] == .5f);
    {
        std::ofstream f(path, std::ios::binary | std::ios::trunc);
        f << "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 8\n";
        const unsigned char h[]{2, 2, 0, 8, 255, 128};
        f.write(reinterpret_cast<const char *>(h), sizeof(h));
    }
    check(!LoadRadianceEnvironment(path));
    std::filesystem::remove(path);
    constant.pixels[0] = std::numeric_limits<float>::infinity();
    check(!BakeEnvironment(constant));
    std::cout
        << checks
        << " environment checks passed (HDR, constant energy, independent "
           "GGX quadrature).\n";
}
