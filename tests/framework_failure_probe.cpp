#include <catch2/catch_test_macros.hpp>

TEST_CASE("Intentional reporting probe", "[.][framework-probe]") {
    FAIL("Intentional framework failure probe");
}
