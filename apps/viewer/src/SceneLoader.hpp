#pragma once
#include "TreeWindSelection.hpp"
#include <art/asset-importers/GltfImporter.hpp>
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <algorithm>
#include <optional>
#include <set>
#include <cstdlib>
#include <array>
#include <cmath>
#include <cctype>
#include <cstring>
#include <iostream>
#include <limits>
#include <map>
#include <span>
#include <unordered_map>
namespace art::viewer {
inline bool IsSkyMesh(std::string name) {
    std::string compact;
    for(unsigned char c:name)if(std::isalnum(c))compact+=static_cast<char>(std::tolower(c));
    return compact=="sky"||compact.find("skysphere")!=std::string::npos||
        compact.find("skydome")!=std::string::npos||compact.find("skybox")!=std::string::npos;
}
inline std::array<float,12> ThinTransport(const import::ThinSurfaceMaterial& m){
    return {m.color[0],m.color[1],m.color[2],m.factor,m.attenuation_color[0],m.attenuation_color[1],m.attenuation_color[2],m.thickness,m.attenuation_distance,0,0,0};
}
struct MultipartScene {
    std::vector<float> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<qhwi_adapter::PbrDraw> draws;
    std::vector<qhwi_adapter::PbrInstance> instances;
};
inline std::uint64_t GeometryHash(std::span<const float> vertices,std::span<const std::uint32_t> indices) {
    std::uint64_t hash=14695981039346656037ull;
    for(const auto span:{std::as_bytes(vertices),std::as_bytes(indices)})
        for(auto value:span){hash^=std::to_integer<unsigned char>(value);hash*=1099511628211ull;}
    return hash;
}
inline Result<MultipartScene> LoadMultipartScene(const std::filesystem::path& directory) {
    using Vector=std::array<float,3>;
    using Matrix=std::array<float,16>;
    const auto fail=[](std::string message){return Result<MultipartScene>::Failure(Error{ErrorCode::ImportFailed,std::move(message)});};
    std::optional<import::MaterialOverrides> materialProfile;
    if(const auto* file=std::getenv("ART_MATERIAL_OVERRIDES");file&&file[0]){
        auto profile=import::GltfImporter::ReadMaterialOverrides(file,directory);
        if(!profile)return fail(profile.GetError().message);
        materialProfile=std::move(profile).Value();
        std::cout<<"Explicit material profile: "<<materialProfile->materials.size()<<" identities\n";
    }
    std::set<std::string> materialMatches;
    std::error_code error;
    std::vector<std::filesystem::path> files;
    for(std::filesystem::recursive_directory_iterator it(directory,error),end;it!=end&&!error;it.increment(error))
        if(it->is_regular_file(error)) {
            auto extension=it->path().extension().string();
            std::transform(extension.begin(),extension.end(),extension.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
            if(extension==".gltf"||extension==".glb")files.push_back(it->path());
        }
    if(error)return fail("Cannot enumerate scene directory: "+error.message());
    std::sort(files.begin(),files.end());
    if(files.empty())return fail("Scene directory has no glTF parts");
    struct Geometry {std::size_t first_vertex,vertices,first_index,indices;Vector minimum,maximum;};
    struct Batch {qhwi_adapter::PbrDraw draw;std::size_t geometry;std::vector<Matrix> worlds;};
    std::vector<Geometry> geometries;
    std::unordered_multimap<std::uint64_t,std::size_t> hashes;
    std::vector<Batch> batches;
    MultipartScene output;
    Vector minimum{1e30f,1e30f,1e30f},maximum{-1e30f,-1e30f,-1e30f};
    auto allMinimum=minimum,allMaximum=maximum;
    std::size_t totalInstances=0;
    std::cout<<"Loading multipart scene: "<<files.size()<<" glTF files"<<std::endl;
    for(std::size_t file=0;file<files.size();++file) {
        asset::AssetRegistry registry;
        auto imported=import::GltfImporter::ImportInstancedFile(files[file],registry,materialProfile?&*materialProfile:nullptr);
        if(!imported)return fail(files[file].string()+": "+imported.GetError().message);
        materialMatches.insert(imported.Value().material_override_matches.begin(),imported.Value().material_override_matches.end());
        auto& report=imported.Value();
        const auto windRoots=TreeWindRoots(report);
        std::vector<std::vector<Matrix>> worlds(report.primitives.size());
        for(const auto& instance:report.instances) {
            if(instance.primitive>=worlds.size())return fail("Invalid imported instance primitive");
            worlds[instance.primitive].push_back(instance.world);
        }
        for(std::size_t primitive=0;primitive<report.primitives.size();++primitive) {
            if(worlds[primitive].empty())continue;
            const auto& source=report.primitives[primitive];
            std::vector<float> packed;packed.reserve(std::size_t(source.vertex_count)*12);
            Vector lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f};
            for(std::size_t v=source.first_vertex;v<std::size_t(source.first_vertex)+source.vertex_count;++v) {
                for(unsigned d=0;d<3;++d){const float value=report.positions[v*3+d];lo[d]=std::min(lo[d],value);hi[d]=std::max(hi[d],value);}
                packed.insert(packed.end(),report.positions.begin()+v*3,report.positions.begin()+v*3+3);
                packed.insert(packed.end(),report.normals.begin()+v*3,report.normals.begin()+v*3+3);
                packed.insert(packed.end(),report.base_colors.begin()+v*4,report.base_colors.begin()+v*4+4);
                packed.insert(packed.end(),report.texcoords.begin()+v*2,report.texcoords.begin()+v*2+2);
            }
            std::vector<std::uint32_t> local;local.reserve(source.index_count);
            for(std::size_t i=source.first_index;i<std::size_t(source.first_index)+source.index_count;++i) {
                if(report.indices[i]<source.first_vertex||report.indices[i]>=std::size_t(source.first_vertex)+source.vertex_count)
                    return fail("Primitive index escapes its vertex range");
                local.push_back(report.indices[i]-source.first_vertex);
            }
            auto hash=GeometryHash(packed,local);
            // Static geometry must never share a writable wind vertex range.
            if(windRoots[primitive][1]>0) {
                hash^=0x77696e6474726565ull;
                for(float value:windRoots[primitive]) {unsigned bits;std::memcpy(&bits,&value,4);hash=(hash^bits)*1099511628211ull;}
            }
            std::size_t geometry=geometries.size();
            const auto candidates=hashes.equal_range(hash);
            for(auto candidate=candidates.first;candidate!=candidates.second;++candidate) {
                const auto& g=geometries[candidate->second];
                if(g.vertices!=source.vertex_count||g.indices!=source.index_count||
                   std::memcmp(output.vertices.data()+g.first_vertex*12,packed.data(),packed.size()*sizeof(float)))continue;
                bool equal=true;
                for(std::size_t i=0;i<local.size();++i)if(output.indices[g.first_index+i]-g.first_vertex!=local[i]){equal=false;break;}
                if(equal){geometry=candidate->second;break;}
            }
            if(geometry==geometries.size()) {
                const auto base=output.vertices.size()/12;
                if(base+source.vertex_count>std::numeric_limits<std::uint32_t>::max()||
                   output.indices.size()+local.size()>std::numeric_limits<std::uint32_t>::max())return fail("Scene exceeds 32-bit indexing");
                geometries.push_back({base,source.vertex_count,output.indices.size(),local.size(),lo,hi});
                output.vertices.insert(output.vertices.end(),packed.begin(),packed.end());
                for(auto index:local)output.indices.push_back(static_cast<std::uint32_t>(base+index));
                hashes.emplace(hash,geometry);
            }
            const auto& g=geometries[geometry];
            qhwi_adapter::PbrDraw draw;
            draw.first_index=static_cast<std::uint32_t>(g.first_index);draw.index_count=static_cast<std::uint32_t>(g.indices);
            draw.images=source.images;draw.alpha_blend=source.alpha_mode==2;draw.double_sided=source.double_sided;
            draw.sky_geometry=IsSkyMesh(source.mesh_name);
            draw.wind_root_height=windRoots[primitive];
            draw.thin_surface=ThinTransport(source.thin_surface);
            draw.thin_images=source.thin_surface.images;
            draw.material={source.metallic,source.roughness,source.normal_scale,source.occlusion_strength,
                source.emissive[0],source.emissive[1],source.emissive[2],float(source.alpha_mode),source.alpha_cutoff,0,source.unlit?1.f:0.f,0};
            for(const auto& world:worlds[primitive])for(unsigned corner=0;corner<8;++corner) {
                Vector position{};
                for(unsigned d=0;d<3;++d)position[d]=(corner&(1<<d))?hi[d]:lo[d];
                for(unsigned d=0;d<3;++d) {
                    const float value=world[d]*position[0]+world[4+d]*position[1]+world[8+d]*position[2]+world[12+d];
                    if(!std::isfinite(value))return fail("Instance has non-finite bounds");
                    allMinimum[d]=std::min(allMinimum[d],value);allMaximum[d]=std::max(allMaximum[d],value);
                    if(!source.unlit){minimum[d]=std::min(minimum[d],value);maximum[d]=std::max(maximum[d],value);}
                }
            }
            totalInstances+=worlds[primitive].size();
            batches.push_back({std::move(draw),geometry,std::move(worlds[primitive])});
        }
        if((file+1)%10==0||file+1==files.size())std::cout<<"Imported "<<file+1<<"/"<<files.size()<<" parts, unique vertices="
            <<output.vertices.size()/12<<", instances="<<totalInstances<<std::endl;
    }
    if(output.vertices.empty()||batches.empty())return fail("Scene contains no active mesh instances");
    if(minimum[0]>maximum[0]){minimum=allMinimum;maximum=allMaximum;}
    const float scale=std::max({maximum[0]-minimum[0],maximum[1]-minimum[1],maximum[2]-minimum[2],0.001f});
    Vector center{};
    for(unsigned d=0;d<3;++d)center[d]=(minimum[d]+maximum[d])*0.5f;
    output.instances.reserve(totalInstances);
    for(auto& batch:batches) {
        auto& draw=batch.draw;
        draw.first_instance=static_cast<std::uint32_t>(output.instances.size());
        draw.instance_count=static_cast<std::uint32_t>(batch.worlds.size());
        const auto& g=geometries[batch.geometry];
        Vector localCenter{};
        for(unsigned d=0;d<3;++d)localCenter[d]=(g.minimum[d]+g.maximum[d])*0.5f;
        for(const auto& world:batch.worlds) {
            qhwi_adapter::PbrInstance instance;
            auto& rows=instance.values;
            for(unsigned d=0;d<3;++d) {
                rows[d*4]=world[d]/scale;rows[d*4+1]=world[4+d]/scale;rows[d*4+2]=world[8+d]/scale;
                rows[d*4+3]=(world[12+d]-center[d])/scale;
                draw.center[d]+=(rows[d*4]*localCenter[0]+rows[d*4+1]*localCenter[1]+rows[d*4+2]*localCenter[2]+rows[d*4+3])/draw.instance_count;
            }
            const Vector a{world[0],world[4],world[8]},b{world[1],world[5],world[9]},c{world[2],world[6],world[10]};
            const auto cross=[](Vector x,Vector y){return Vector{x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0]};};
            const std::array<Vector,3> cofactors{cross(b,c),cross(c,a),cross(a,b)};
            const float determinant=a[0]*cofactors[0][0]+a[1]*cofactors[0][1]+a[2]*cofactors[0][2];
            if(std::abs(determinant)<1e-20f)return fail("Instance has singular transform");
            // Reflected instances need inverted winding; render their group without
            // face culling until per-instance winding grouping is introduced.
            if(determinant<0)draw.double_sided=true;
            for(unsigned r=0;r<3;++r)for(unsigned d=0;d<3;++d)rows[12+r*4+d]=cofactors[r][d]/determinant;
            output.instances.push_back(instance);
        }
        output.draws.push_back(std::move(draw));
    }
    if(materialProfile)std::cout<<"Material profile coverage: "<<materialMatches.size()<<"/"<<materialProfile->materials.size()<<" exact identities matched\n";
    std::size_t thinBatches=0,thinInstances=0;
    for(const auto& draw:output.draws)if(draw.thin_surface[3]>0){++thinBatches;thinInstances+=draw.instance_count;}
    std::cout<<"Authored diffuse transmission: "<<thinBatches<<" batches, "<<thinInstances<<" instances\n";
    std::cout<<"Multipart scene ready: "<<files.size()<<" parts, "<<geometries.size()<<" unique primitives, "
        <<output.vertices.size()/12<<" unique vertices, "<<output.indices.size()/3<<" unique triangles, "
        <<output.instances.size()<<" instances, "<<output.draws.size()<<" batches"<<std::endl;
    std::cout<<"Source bounds: "<<minimum[0]<<","<<minimum[1]<<","<<minimum[2]<<" to "<<maximum[0]<<","<<maximum[1]<<","<<maximum[2]<<std::endl;
    return Result<MultipartScene>::Success(std::move(output));
}
}
