#include <art/core/BuildInfo.hpp>
#include <array>
#include <span>

static_assert(art::build::cpp_standard == 20);
static_assert(__cplusplus >= 202002L
#ifdef _MSVC_LANG
              || _MSVC_LANG >= 202002L
#endif
);

int main() {
    // Exercise a required C++20 facility through the module's public include path.
    std::array values{1, 2, 3};
    const std::span<const int> view{values};
    return view.size() == 3 && view[2] == 3 ? 0 : 1;
}
