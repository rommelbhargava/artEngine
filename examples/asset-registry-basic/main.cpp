#include <art/asset-core/AssetRegistry.hpp>

#include <cstddef>
#include <iostream>

int main() {
    using namespace art;
    using namespace art::asset;
    AssetRegistry registry;
    auto texture = registry.Register({"checker", AssetKind::Texture, "memory://checker"});
    auto material = registry.Register({"paint", AssetKind::Material, "memory://paint"});
    if (!texture || !material || !registry.AddDependency(material.Value(), texture.Value())) return 1;
    if (!registry.BeginLoad(texture.Value()) ||
        !registry.CompleteLoad(texture.Value(), {std::byte{0xCC}, std::byte{0x33}})) return 2;
    if (!registry.BeginLoad(material.Value()) ||
        !registry.CompleteLoad(material.Value(), {std::byte{0x01}})) return 3;
    auto info = registry.Inspect(material.Value());
    if (!info || info.Value().state != AssetState::Ready || info.Value().dependencies.size() != 1) return 4;
    std::cout << info.Value().name << " is ready with " << info.Value().payload_size
              << " CPU byte and " << info.Value().dependencies.size() << " dependency.\n";
    return 0;
}
