#pragma once
#include <art/qhwi-adapter/QhwiAdapter.hpp>
namespace art::qhwi_adapter {
// Commit only after command submission. Same-queue ordering protects later
// reuse.
class ShadowAtlasCache {
  public:
    bool Reusable(const PbrShadowPlan &p, std::array<float, 3> sun,
                  std::uint64_t revision) const {
        return valid_ && rows_ == p.rows && sun_ == sun &&
               revision_ == revision;
    }
    void Submitted(const PbrShadowPlan &p, std::array<float, 3> sun,
                   std::uint64_t revision) {
        rows_ = p.rows;
        sun_ = sun;
        revision_ = revision;
        valid_ = true;
    }

  private:
    bool valid_ = false;
    std::array<std::array<float, 12>, 4> rows_{};
    std::array<float, 3> sun_{};
    std::uint64_t revision_ = 0;
};
} // namespace art::qhwi_adapter
