add_library(art_asset_importers STATIC src/GltfImporter.cpp)
target_include_directories(art_asset_importers PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
# cgltf remains a private archive extraction. Using compiler-only include flags
# prevents its generated path from becoming part of our module include contract.
if(MSVC)
    target_compile_options(art_asset_importers PRIVATE "/I${ART_CGLTF_SOURCE_DIR}")
else()
    target_compile_options(art_asset_importers PRIVATE "-isystem${ART_CGLTF_SOURCE_DIR}")
endif()
target_compile_features(art_asset_importers PUBLIC cxx_std_20)
target_link_libraries(art_asset_importers PUBLIC art_asset_core)
add_library(art::asset_importers ALIAS art_asset_importers)
