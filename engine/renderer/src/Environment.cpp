#include <algorithm>
#include <art/renderer/Environment.hpp>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
namespace art::renderer {
namespace {
constexpr float pi = 3.14159265358979323846f;
using V = std::array<float, 3>;
float dot(V a, V b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V cross(V a, V b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0]};
}
V normal(V a) {
    float s = 1 / std::sqrt(std::max(dot(a, a), 1e-20f));
    for (auto &x : a)
        x *= s;
    return a;
}
V direction(float u, float v) {
    float t = pi * v, p = 2 * pi * (u - .5f);
    return {std::sin(t) * std::sin(p), std::cos(t), std::sin(t) * std::cos(p)};
}
V basis(V n, V h) {
    V t = normal(cross(std::abs(n[1]) < .999f ? V{0, 1, 0} : V{1, 0, 0}, n)),
      b = cross(n, t);
    return {t[0] * h[0] + b[0] * h[1] + n[0] * h[2],
            t[1] * h[0] + b[1] * h[1] + n[1] * h[2],
            t[2] * h[0] + b[2] * h[1] + n[2] * h[2]};
}
float radical(unsigned bits) {
    bits = (bits << 16) | (bits >> 16);
    bits = ((bits & 0x55555555u) << 1) | ((bits & 0xaaaaaaaau) >> 1);
    bits = ((bits & 0x33333333u) << 2) | ((bits & 0xccccccccu) >> 2);
    bits = ((bits & 0x0f0f0f0fu) << 4) | ((bits & 0xf0f0f0f0u) >> 4);
    bits = ((bits & 0x00ff00ffu) << 8) | ((bits & 0xff00ff00u) >> 8);
    return float(bits) * 2.3283064365386963e-10f;
}
V halfVector(unsigned i, unsigned count, float rough) {
    float a = rough * rough, u = radical(i), phi = 2 * pi * float(i) / count;
    float c = std::sqrt((1 - u) / (1 + (a * a - 1) * u)),
          s = std::sqrt(std::max(0.f, 1 - c * c));
    return {s * std::cos(phi), s * std::sin(phi), c};
}
EnvironmentImage image(unsigned w, unsigned h) {
    return {w, h, std::vector<float>(std::size_t(w) * h * 4, 0)};
}
void put(EnvironmentImage &m, unsigned x, unsigned y, V c) {
    auto o = (std::size_t(y) * m.width + x) * 4;
    for (unsigned k = 0; k < 3; ++k)
        m.pixels[o + k] = c[k];
    m.pixels[o + 3] = 1;
}
Result<EnvironmentImage> fail() {
    return Result<EnvironmentImage>::Failure(
        Error{ErrorCode::InvalidArgument,
              "Invalid/unsupported Radiance HDR (requires "
              "RGBE -Y +X scanlines, bounded dimensions)"});
}
} // namespace
std::array<float, 3> SampleEnvironment(const EnvironmentImage &m, V d) {
    float u = std::atan2(d[0], d[2]) / (2 * pi) + .5f,
          v = std::acos(std::clamp(d[1], -1.f, 1.f)) / pi;
    float x = u * m.width - .5f,
          y = std::clamp(v * m.height - .5f, 0.f, float(m.height - 1));
    int ix = int(std::floor(x)), iy = int(y);
    float fx = x - std::floor(x), fy = y - iy;
    V c{};
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            auto px = (ix + i + int(m.width)) % int(m.width),
                 py = std::min(iy + j, int(m.height) - 1);
            float w = (i ? fx : 1 - fx) * (j ? fy : 1 - fy);
            for (int k = 0; k < 3; ++k)
                c[k] += m.pixels[(std::size_t(py) * m.width + px) * 4 + k] * w;
        }
    return c;
}
Result<EnvironmentImage>
LoadRadianceEnvironment(const std::filesystem::path &path) {
    std::ifstream f(path, std::ios::binary);
    std::string line;
    if (!std::getline(f, line) || line.rfind("#?", 0) != 0)
        return fail();
    bool format = false;
    for (unsigned lines = 0; lines < 256 && std::getline(f, line); ++lines) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            break;
        if (line == "FORMAT=32-bit_rle_rgbe")
            format = true;
    }
    if (!format || !std::getline(f, line))
        return fail();
    std::istringstream size(line);
    std::string ys, xs;
    unsigned w = 0, h = 0;
    size >> ys >> h >> xs >> w;
    if (ys != "-Y" || xs != "+X" || !w || !h || w > 8192 || h > 4096 ||
        std::uint64_t(w) * h > 16 * 1024 * 1024)
        return fail();
    auto result = image(w, h);
    std::vector<unsigned char> row(std::size_t(w) * 4);
    auto read = [&](unsigned char *p, std::size_t n) {
        return bool(f.read(reinterpret_cast<char *>(p), n));
    };
    for (unsigned y = 0; y < h; ++y) {
        unsigned char head[4];
        if (!read(head, 4))
            return fail();
        if (w >= 8 && w <= 32767 && head[0] == 2 && head[1] == 2 &&
            (head[2] & 128) == 0) {
            if ((unsigned(head[2]) * 256 + head[3]) != w)
                return fail();
            for (unsigned c = 0; c < 4; ++c) {
                unsigned x = 0;
                while (x < w) {
                    unsigned char count, value;
                    if (!read(&count, 1) || !count)
                        return fail();
                    if (count > 128) {
                        unsigned n = count - 128;
                        if (n > w - x || !read(&value, 1))
                            return fail();
                        for (unsigned i = 0; i < n; ++i)
                            row[(x + i) * 4 + c] = value;
                        x += n;
                    } else {
                        if (count > w - x)
                            return fail();
                        for (unsigned i = 0; i < count; ++i)
                            if (!read(&row[(x + i) * 4 + c], 1))
                                return fail();
                        x += count;
                    }
                }
            }
        } else {
            std::copy_n(head, 4, row.begin());
            if (w > 1 && !read(row.data() + 4, (w - 1) * 4))
                return fail();
            for (unsigned x = 0; x < w; ++x)
                if (row[x * 4] == 1 && row[x * 4 + 1] == 1 &&
                    row[x * 4 + 2] == 1)
                    return fail();
        }
        for (unsigned x = 0; x < w; ++x) {
            V rgb{};
            auto o = x * 4;
            float s = row[o + 3] ? std::ldexp(1.f, int(row[o + 3]) - 136) : 0;
            for (unsigned k = 0; k < 3; ++k) {
                rgb[k] = row[o + k] * s;
                if (!std::isfinite(rgb[k]))
                    return fail();
            }
            put(result, x, y, rgb);
        }
    }
    return Result<EnvironmentImage>::Success(std::move(result));
}
EnvironmentImage MakeStudioEnvironment() {
    auto m = image(256, 128);
    for (unsigned y = 0; y < m.height; ++y)
        for (unsigned x = 0; x < m.width; ++x) {
            V n = direction((x + .5f) / m.width, (y + .5f) / m.height);
            float sky = std::max(0.f, n[1]);
            float key = std::pow(
                std::max(0.f, dot(n, normal(V{-.5f, .7f, .5f}))), 80.f);
            put(m, x, y,
                {.08f + .35f * sky + 12 * key, .09f + .45f * sky + 10 * key,
                 .12f + .7f * sky + 7 * key});
        }
    return m;
}
Result<EnvironmentLighting> BakeEnvironment(const EnvironmentImage &source) {
    if (!source.width || !source.height || source.width > 8192 ||
        source.height > 4096 ||
        source.pixels.size() != std::size_t(source.width) * source.height * 4)
        return Result<EnvironmentLighting>::Failure(
            Error{ErrorCode::InvalidArgument, "Invalid linear HDR image"});
    for (float v : source.pixels)
        if (!std::isfinite(v) || v < 0 || v > 1e12f)
            return Result<EnvironmentLighting>::Failure(
                Error{ErrorCode::InvalidArgument, "Invalid HDR radiance"});
    EnvironmentLighting out;
    out.diffuse = image(64, 32);
    constexpr unsigned samples = 256;
    for (unsigned y = 0; y < 32; ++y)
        for (unsigned x = 0; x < 64; ++x) {
            V n = direction((x + .5f) / 64, (y + .5f) / 32), sum{};
            for (unsigned i = 0; i < samples; ++i) {
                float u = (i + .5f) / samples, p = 2 * pi * radical(i);
                V l = basis(n, {std::sqrt(u) * std::cos(p),
                                std::sqrt(u) * std::sin(p), std::sqrt(1 - u)}),
                  v = SampleEnvironment(source, l);
                for (unsigned k = 0; k < 3; ++k)
                    sum[k] += v[k] / samples;
            }
            put(out.diffuse, x, y, sum);
        }
    constexpr unsigned mipCount = 9;
    for (unsigned mip = 0; mip < mipCount; ++mip) {
        auto m = image(std::max(1u, 256u >> mip), std::max(1u, 128u >> mip));
        float rough = float(mip) / (mipCount - 1);
        for (unsigned y = 0; y < m.height; ++y)
            for (unsigned x = 0; x < m.width; ++x) {
                V n = direction((x + .5f) / m.width, (y + .5f) / m.height),
                  sum{};
                float weight = 0;
                if (!mip)
                    sum = SampleEnvironment(source, n);
                else
                    for (unsigned i = 0; i < samples; ++i) {
                        V h = basis(n, halfVector(i, samples, rough));
                        float nh = dot(n, h);
                        V l{2 * nh * h[0] - n[0], 2 * nh * h[1] - n[1],
                            2 * nh * h[2] - n[2]};
                        float nl = std::max(0.f, dot(n, l));
                        if (nl > 0) {
                            auto v = SampleEnvironment(source, l);
                            for (unsigned k = 0; k < 3; ++k)
                                sum[k] += v[k] * nl;
                            weight += nl;
                        }
                    }
                if (mip)
                    for (auto &v : sum)
                        v /= std::max(weight, 1e-8f);
                put(m, x, y, sum);
            }
        out.specular.push_back(std::move(m));
    }
    out.brdf = image(128, 128);
    for (unsigned y = 0; y < 128; ++y)
        for (unsigned x = 0; x < 128; ++x) {
            float nv = (x + .5f) / 128, rough = (y + .5f) / 128,
                  a = rough * rough, a2 = a * a;
            V v{std::sqrt(1 - nv * nv), 0, nv};
            float A = 0, B = 0;
            for (unsigned i = 0; i < 512; ++i) {
                V h = halfVector(i, 512, rough);
                float vh = std::max(0.f, dot(v, h)), nl = 2 * vh * h[2] - nv;
                if (nl > 0) {
                    float visibility =
                        .5f /
                        std::max(nl * std::sqrt(nv * nv * (1 - a2) + a2) +
                                     nv * std::sqrt(nl * nl * (1 - a2) + a2),
                                 1e-8f);
                    float g = 4 * visibility * nl * vh / std::max(h[2], 1e-8f),
                          fc = std::pow(1 - vh, 5.f);
                    A += (1 - fc) * g / 512;
                    B += fc * g / 512;
                }
            }
            put(out.brdf, x, y, {A, B, 0});
        }
    return Result<EnvironmentLighting>::Success(std::move(out));
}
} // namespace art::renderer
