#include <art/d3d12-adapter/D3D12Probe.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("D3D12 adapter creates hardware device queue and fence", "[d3d12][gpu]") {
    auto probe = art::d3d12::ProbeDevice();
    REQUIRE(probe);
    REQUIRE_FALSE(probe.Value().adapter_name.empty());
    REQUIRE(probe.Value().vendor_id != 0);
    REQUIRE(probe.Value().fence_initial_value == 0);
}

TEST_CASE("D3D12 adapter copies an upload payload through GPU memory", "[d3d12][gpu]") {
    REQUIRE(art::d3d12::ProbeBufferRoundTrip());
}
