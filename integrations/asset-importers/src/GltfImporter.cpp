#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include <art/asset-importers/GltfImporter.hpp>

#include <algorithm>
#include <map>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <string>
#include <utility>

namespace art::import {
using asset::AssetKind;
namespace {
template <class T>
void Append(std::vector<std::byte>& bytes, const T& value) {
    const auto* first = reinterpret_cast<const std::byte*>(&value);
    bytes.insert(bytes.end(), first, first + sizeof(T));
}

std::string NameOr(const char* name, std::string_view kind, std::size_t index,
                   const std::filesystem::path& source) {
    auto key=source.generic_string()+":"+std::string(kind)+"-"+std::to_string(index);
    if(name&&name[0]!='\0')key+=":"+std::string(name);
    return key;
}

Error ImportError(std::string message, const std::filesystem::path& path,
                  cgltf_result result = cgltf_result_success) {
    std::vector<ErrorContext> context{{"path", path.string()}};
    if (result != cgltf_result_success)
        context.push_back({"cgltf_result", std::to_string(static_cast<int>(result))});
    return Error(ErrorCode::ImportFailed, std::move(message), std::move(context));
}

Result<std::vector<std::byte>> ReadFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input)
        return Result<std::vector<std::byte>>::Failure(ImportError("Unable to open glTF source", path));
    const auto size = input.tellg();
    if (size < 0)
        return Result<std::vector<std::byte>>::Failure(ImportError("Unable to measure glTF source", path));
    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!bytes.empty() && !input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
        return Result<std::vector<std::byte>>::Failure(ImportError("Unable to read glTF source", path));
    return Result<std::vector<std::byte>>::Success(std::move(bytes));
}

Result<void> Ready(AssetRegistry& registry, AssetId asset, std::vector<std::byte> payload) {
    auto loading = registry.BeginLoad(asset);
    if (!loading) return loading;
    return registry.CompleteLoad(asset, std::move(payload));
}
} // namespace

static Result<ThinSurfaceMaterial> ReadThin(const cgltf_material& material,const std::filesystem::path& path) {
    ThinSurfaceMaterial out;
    if(material.has_diffuse_transmission){const auto& d=material.diffuse_transmission;
        const cgltf_texture_view* maps[]{&d.diffuse_transmission_color_texture,&d.diffuse_transmission_texture};
        for(unsigned i=0;i<2;++i)if(maps[i]->texture){const auto* image=maps[i]->texture->image;
            if(!image||!image->uri)return Result<ThinSurfaceMaterial>::Failure(ImportError("Transmission maps require external images",path));
            out.images[i]=(path.parent_path()/image->uri).lexically_normal();}
        out.factor=d.diffuse_transmission_factor;std::copy_n(d.diffuse_transmission_color_factor,3,out.color.begin());
    }
    if(material.has_volume){const auto& v=material.volume;
        if(v.thickness_texture.texture)return Result<ThinSurfaceMaterial>::Failure(ImportError("Volume thickness textures are not supported yet",path));
        if(std::isfinite(v.attenuation_distance)&&v.attenuation_distance<=0)return Result<ThinSurfaceMaterial>::Failure(ImportError("Attenuation distance must be positive",path));
        out.thickness=v.thickness_factor;std::copy_n(v.attenuation_color,3,out.attenuation_color.begin());
        out.attenuation_distance=std::isfinite(v.attenuation_distance)?v.attenuation_distance:0;
    }
    const auto unit=[](float f){return std::isfinite(f)&&f>=0&&f<=1;};
    if(!unit(out.factor)||!std::isfinite(out.thickness)||out.thickness<0||out.attenuation_distance<0)
        return Result<ThinSurfaceMaterial>::Failure(ImportError("Invalid thin-surface material parameters",path));
    for(unsigned i=0;i<3;++i)if(!unit(out.color[i])||!unit(out.attenuation_color[i]))
        return Result<ThinSurfaceMaterial>::Failure(ImportError("Invalid thin-surface color or attenuation",path));
    if(material.unlit&&out.factor>0)return Result<ThinSurfaceMaterial>::Failure(ImportError("Diffuse transmission cannot be combined with unlit",path));
    return Result<ThinSurfaceMaterial>::Success(out);
}
static Result<GltfImportReport> ImportDocument(const std::filesystem::path& path,
                                                   AssetRegistry& registry,bool retainInstances,const MaterialOverrides* overrides) {
    if (path.empty())
        return Result<GltfImportReport>::Failure(ImportError("glTF path cannot be empty", path));
    auto source = ReadFile(path);
    if (!source) return Result<GltfImportReport>::Failure(std::move(source).GetError());

    cgltf_options options{};
    cgltf_data* document = nullptr;
    const auto parsed = cgltf_parse_file(&options, path.string().c_str(), &document);
    if (parsed != cgltf_result_success)
        return Result<GltfImportReport>::Failure(ImportError("Malformed or unsupported glTF source", path, parsed));
    struct DocumentGuard { cgltf_data* document; ~DocumentGuard() { cgltf_free(document); } } guard{document};
    const auto validated = cgltf_validate(document);
    if (validated != cgltf_result_success)
        return Result<GltfImportReport>::Failure(ImportError("glTF validation failed", path, validated));
    const auto buffers = cgltf_load_buffers(&options, document, path.string().c_str());
    if (buffers != cgltf_result_success)
        return Result<GltfImportReport>::Failure(ImportError("glTF buffer dependency could not be loaded", path, buffers));

    GltfImportReport report;
    std::vector<bool> active(document->nodes_count,document->scene==nullptr);
    if(document->scene) {
        std::vector<cgltf_node*> pending;
        if(document->scene->nodes_count)
            pending.assign(document->scene->nodes,document->scene->nodes+document->scene->nodes_count);
        while(!pending.empty()) {
            const auto* node=pending.back();pending.pop_back();
            const auto index=static_cast<std::size_t>(node-document->nodes);
            if(active[index])continue;
            active[index]=true;
            if(node->children_count)pending.insert(pending.end(),node->children,node->children+node->children_count);
        }
    }
    std::vector<AssetId> texture_ids(document->textures_count);
    std::vector<AssetId> material_ids(document->materials_count);
    std::vector<AssetId> mesh_ids(document->meshes_count);

    for (cgltf_size index = 0; index < document->textures_count; ++index) {
        const auto& texture = document->textures[index];
        auto asset = registry.Register({NameOr(texture.name, "texture", index, path), AssetKind::Texture, path.string()});
        if (!asset) return Result<GltfImportReport>::Failure(std::move(asset).GetError());
        texture_ids[index] = asset.Value();
        std::vector<std::byte> payload;
        const auto length = texture.image && texture.image->uri ? static_cast<std::uint32_t>(std::strlen(texture.image->uri)) : 0U;
        Append(payload, length);
        if (length) payload.insert(payload.end(), reinterpret_cast<const std::byte*>(texture.image->uri),
                                   reinterpret_cast<const std::byte*>(texture.image->uri) + length);
        auto ready = Ready(registry, asset.Value(), std::move(payload));
        if (!ready) return Result<GltfImportReport>::Failure(std::move(ready).GetError());
        report.textures.push_back(asset.Value());
    }

    std::map<std::filesystem::path,AssetId> thinTextureIds;
    for(cgltf_size i=0;i<document->textures_count;++i)if(document->textures[i].image&&document->textures[i].image->uri)
        thinTextureIds.emplace((path.parent_path()/document->textures[i].image->uri).lexically_normal(),texture_ids[i]);
    std::vector<ThinSurfaceMaterial> materialThin(document->materials_count);
    for (cgltf_size index = 0; index < document->materials_count; ++index) {
        const auto& material = document->materials[index];
        auto thin=ReadThin(material,path);if(!thin)return Result<GltfImportReport>::Failure(thin.GetError());
        materialThin[index]=thin.Value();
        if(overrides){const auto key=std::filesystem::relative(path,overrides->root).generic_string()+"#"+std::to_string(index);
            if(const auto* found=overrides->Find(key)){materialThin[index]=*found;report.material_override_matches.push_back(key);}}
        if(material.unlit&&materialThin[index].factor>0)return Result<GltfImportReport>::Failure(ImportError("An unlit material cannot receive a diffuse-transmission override",path));
        auto asset = registry.Register({NameOr(material.name, "material", index, path), AssetKind::Material, path.string()});
        if (!asset) return Result<GltfImportReport>::Failure(std::move(asset).GetError());
        material_ids[index] = asset.Value();
        const cgltf_texture_view* material_views[]{&material.pbr_metallic_roughness.base_color_texture,
            &material.pbr_metallic_roughness.metallic_roughness_texture, &material.normal_texture,
            &material.occlusion_texture, &material.emissive_texture};
        for (const auto* view : material_views) {
            if (!view->texture) continue;
            const auto dependency = texture_ids[static_cast<std::size_t>(view->texture - document->textures)];
            auto added = registry.AddDependency(asset.Value(), dependency);
            if (!added) return Result<GltfImportReport>::Failure(std::move(added).GetError());
        }
        for(const auto& image:materialThin[index].images)if(!image.empty()){
            auto found=thinTextureIds.find(image);
            if(found==thinTextureIds.end()){
                auto texture=registry.Register({"thin-texture:"+image.generic_string(),AssetKind::Texture,image.string()});
                if(!texture)return Result<GltfImportReport>::Failure(texture.GetError());
                std::vector<std::byte> imagePayload;const auto uri=image.generic_string();const auto length=std::uint32_t(uri.size());Append(imagePayload,length);
                imagePayload.insert(imagePayload.end(),reinterpret_cast<const std::byte*>(uri.data()),reinterpret_cast<const std::byte*>(uri.data()+uri.size()));
                auto ready=Ready(registry,texture.Value(),std::move(imagePayload));if(!ready)return Result<GltfImportReport>::Failure(ready.GetError());
                found=thinTextureIds.emplace(image,texture.Value()).first;report.textures.push_back(texture.Value());}
            auto dependency=registry.AddDependency(asset.Value(),found->second);if(!dependency)return Result<GltfImportReport>::Failure(dependency.GetError());}
        std::vector<std::byte> payload;
        const auto& pbr = material.pbr_metallic_roughness;
        for (float factor : pbr.base_color_factor) Append(payload, factor);
        Append(payload, pbr.metallic_factor);
        Append(payload, pbr.roughness_factor);
        const auto& thinData=materialThin[index];
        if(material.has_diffuse_transmission||material.has_volume||thinData.factor>0||thinData.thickness>0||!thinData.images[0].empty()||!thinData.images[1].empty()){
        Append(payload,std::uint32_t(0x314e4854)); // THN1 extension after the legacy 24-byte prefix.
        Append(payload,thinData.factor);
        for(float v:thinData.color)Append(payload,v);Append(payload,thinData.thickness);
        for(float v:thinData.attenuation_color)Append(payload,v);Append(payload,thinData.attenuation_distance);
        for(const auto& image:thinData.images){const auto uri=image.generic_string();const auto length=std::uint32_t(uri.size());Append(payload,length);
            payload.insert(payload.end(),reinterpret_cast<const std::byte*>(uri.data()),reinterpret_cast<const std::byte*>(uri.data()+uri.size()));}
        }
        auto ready = Ready(registry, asset.Value(), std::move(payload));
        if (!ready) return Result<GltfImportReport>::Failure(std::move(ready).GetError());
        report.materials.push_back(asset.Value());
    }

    for (cgltf_size index = 0; index < document->meshes_count; ++index) {
        const auto& mesh = document->meshes[index];
        auto asset = registry.Register({NameOr(mesh.name, "mesh", index, path), AssetKind::Mesh, path.string()});
        if (!asset) return Result<GltfImportReport>::Failure(std::move(asset).GetError());
        mesh_ids[index] = asset.Value();
        std::vector<std::byte> payload;
        const auto primitives = static_cast<std::uint32_t>(mesh.primitives_count);
        Append(payload, primitives);
        // Flatten with the authored world transform of the first scene node that
        // references this mesh. The first renderer path has one aggregate draw;
        // instancing is intentionally deferred until it owns per-draw transforms.
        std::array<float, 16> world{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        for (cgltf_size node_index = 0; node_index < document->nodes_count; ++node_index) {
            if (document->nodes[node_index].mesh == &mesh) {
                cgltf_node_transform_world(&document->nodes[node_index], world.data());
                break;
            }
        }
        const auto transformPoint = [&world](float value[3]) {
            const float x = value[0], y = value[1], z = value[2];
            value[0] = world[0] * x + world[4] * y + world[8] * z + world[12];
            value[1] = world[1] * x + world[5] * y + world[9] * z + world[13];
            value[2] = world[2] * x + world[6] * y + world[10] * z + world[14];
        };
        const auto transformNormal = [&world](float value[3]) {
            const float x = value[0], y = value[1], z = value[2];
            value[0] = world[0] * x + world[4] * y + world[8] * z;
            value[1] = world[1] * x + world[5] * y + world[9] * z;
            value[2] = world[2] * x + world[6] * y + world[10] * z;
            const float length = std::sqrt(value[0] * value[0] + value[1] * value[1] + value[2] * value[2]);
            if (length > 0.00001f) { value[0] /= length; value[1] /= length; value[2] /= length; }
        };
        std::vector<std::array<float,16>> instances;
        if(retainInstances)for(cgltf_size node=0;node<document->nodes_count;++node) {
            if(active[node]&&document->nodes[node].mesh==&mesh) {
                std::array<float,16> transform{};
                cgltf_node_transform_world(&document->nodes[node],transform.data());
                instances.push_back(transform);
            }
        }
        for (cgltf_size primitive_index = 0; primitive_index < mesh.primitives_count; ++primitive_index) {
            const auto& primitive = mesh.primitives[primitive_index];
            const auto vertices = primitive.attributes_count && primitive.attributes[0].data
                ? static_cast<std::uint32_t>(primitive.attributes[0].data->count) : 0U;
            const auto indices = primitive.indices ? static_cast<std::uint32_t>(primitive.indices->count) : 0U;
            Append(payload, vertices);
            Append(payload, indices);
            const cgltf_accessor* positions = nullptr;
            const cgltf_accessor* normals = nullptr;
            const cgltf_accessor* texcoords = nullptr;
            const cgltf_accessor* vertex_colors = nullptr;
            for (cgltf_size attribute_index = 0; attribute_index < primitive.attributes_count; ++attribute_index) {
                const auto& attribute = primitive.attributes[attribute_index];
                if (attribute.type == cgltf_attribute_type_position) {
                    positions = attribute.data;
                }
                if (attribute.type == cgltf_attribute_type_normal) normals = attribute.data;
                if (attribute.type == cgltf_attribute_type_texcoord && attribute.index == 0) texcoords = attribute.data;
                if (attribute.type == cgltf_attribute_type_color && attribute.index == 0) vertex_colors = attribute.data;
            }
            if (!positions)
                return Result<GltfImportReport>::Failure(ImportError("Mesh primitive is missing POSITION data", path));
            const auto base_vertex = static_cast<std::uint32_t>(report.positions.size() / 3);
            GltfPrimitive draw;
            if(mesh.name)draw.mesh_name=mesh.name;
            draw.first_index = static_cast<std::uint32_t>(report.indices.size());
            draw.first_vertex = base_vertex;
            draw.vertex_count = static_cast<std::uint32_t>(positions->count);
            int uvSet=0;std::array<float,5> uvTransform{0,0,1,1,0};bool mappingSet=false;
            if (const auto* material = primitive.material) {
                if(material->name)draw.material_name=material->name;
                draw.thin_surface=materialThin[material-document->materials];
                const auto& pbr = material->pbr_metallic_roughness;
                draw.metallic = pbr.metallic_factor; draw.roughness = pbr.roughness_factor;
                draw.normal_scale = material->normal_texture.scale;
                draw.occlusion_strength = material->occlusion_texture.scale;
                std::copy_n(material->emissive_factor, 3, draw.emissive.begin());
                draw.alpha_mode = material->alpha_mode == cgltf_alpha_mode_mask ? 1 : material->alpha_mode == cgltf_alpha_mode_blend ? 2 : 0;
                draw.alpha_cutoff = material->alpha_cutoff;
                draw.double_sided = material->double_sided;
                draw.unlit=material->unlit;
                if(material->has_emissive_strength)
                    for(auto& value:draw.emissive)value*=material->emissive_strength.emissive_strength;
                const cgltf_texture_view* views[]{&pbr.base_color_texture, &pbr.metallic_roughness_texture,
                    &material->normal_texture, &material->occlusion_texture, &material->emissive_texture,
                    &material->diffuse_transmission.diffuse_transmission_color_texture,&material->diffuse_transmission.diffuse_transmission_texture};
                for (std::size_t slot = 0; slot < 7; ++slot) {
                    const auto& view = *views[slot];
                    if (!view.texture) continue;
                    if (!view.texture->image || !view.texture->image->uri)
                        return Result<GltfImportReport>::Failure(ImportError("Preview requires external texture images",path));
                    const int set=view.has_transform&&view.transform.has_texcoord?view.transform.texcoord:view.texcoord;
                    std::array<float,5> transform{0,0,1,1,0};
                    if(view.has_transform)transform={view.transform.offset[0],view.transform.offset[1],view.transform.scale[0],view.transform.scale[1],view.transform.rotation};
                    if(mappingSet&&(uvSet!=set||uvTransform!=transform))
                        return Result<GltfImportReport>::Failure(ImportError("Material requires different UV mappings per texture; shared preview UV stream cannot represent them",path));
                    mappingSet=true;uvSet=set;uvTransform=transform;
                    if(slot<5)draw.images[slot] = path.parent_path() / view.texture->image->uri;
                }
            }

            if(mappingSet){
                texcoords=nullptr;
                for(cgltf_size i=0;i<primitive.attributes_count;++i){const auto& a=primitive.attributes[i];
                    if(a.type==cgltf_attribute_type_texcoord&&a.index==uvSet)texcoords=a.data;}
                if(!texcoords&&uvSet!=0)return Result<GltfImportReport>::Failure(ImportError("Referenced texture coordinate set is missing",path));
            }
            for (cgltf_size vertex_index = 0; vertex_index < positions->count; ++vertex_index) {
                float position[3]{};
                if (!cgltf_accessor_read_float(positions, vertex_index, position, 3))
                    return Result<GltfImportReport>::Failure(ImportError("Unable to read glTF POSITION accessor", path));
                if(!retainInstances)transformPoint(position);
                report.positions.insert(report.positions.end(), std::begin(position), std::end(position));
                float normal[3]{0.0f, 1.0f, 0.0f};
                if (normals && !cgltf_accessor_read_float(normals, vertex_index, normal, 3))
                    return Result<GltfImportReport>::Failure(ImportError("Unable to read glTF NORMAL accessor", path));
                const float white[4]{1, 1, 1, 1};
                const float* color = primitive.material && primitive.material->has_pbr_metallic_roughness
                    ? primitive.material->pbr_metallic_roughness.base_color_factor : white;
                float tinted[4]{color[0], color[1], color[2], color[3]};
                if (vertex_colors) {
                    float vertex_color[4]{1,1,1,1};
                    const auto components=cgltf_num_components(vertex_colors->type);
                    if (!cgltf_accessor_read_float(vertex_colors,vertex_index,vertex_color,components))
                        return Result<GltfImportReport>::Failure(ImportError("Unable to read glTF COLOR_0",path));
                    for (unsigned c=0;c<4;++c) tinted[c]*=vertex_color[c];
                }
                report.base_colors.insert(report.base_colors.end(), tinted, tinted + 4);
                float uv[2]{};
                if (texcoords && !cgltf_accessor_read_float(texcoords, vertex_index, uv, 2))
                    return Result<GltfImportReport>::Failure(ImportError("Unable to read glTF TEXCOORD_0", path));
                const float u=uv[0]*uvTransform[2],v=uv[1]*uvTransform[3];
                const float c=std::cos(uvTransform[4]),sn=std::sin(uvTransform[4]);
                uv[0]=uvTransform[0]+c*u-sn*v;uv[1]=uvTransform[1]+sn*u+c*v;
                report.texcoords.insert(report.texcoords.end(), uv, uv + 2);
                if(!retainInstances)transformNormal(normal);
                report.normals.insert(report.normals.end(), std::begin(normal), std::end(normal));
            }
            if (primitive.indices) {
                for (cgltf_size index_value = 0; index_value < primitive.indices->count; ++index_value)
                    report.indices.push_back(base_vertex + static_cast<std::uint32_t>(
                        cgltf_accessor_read_index(primitive.indices, index_value)));
            } else {
                if(mappingSet){
                texcoords=nullptr;
                for(cgltf_size i=0;i<primitive.attributes_count;++i){const auto& a=primitive.attributes[i];
                    if(a.type==cgltf_attribute_type_texcoord&&a.index==uvSet)texcoords=a.data;}
                if(!texcoords&&uvSet!=0)return Result<GltfImportReport>::Failure(ImportError("Referenced texture coordinate set is missing",path));
            }
            for (cgltf_size vertex_index = 0; vertex_index < positions->count; ++vertex_index)
                    report.indices.push_back(base_vertex + static_cast<std::uint32_t>(vertex_index));
            }
            if (primitive.material) {
                const auto material_index = static_cast<std::size_t>(primitive.material - document->materials);
                auto added = registry.AddDependency(asset.Value(), material_ids[material_index]);
                if (!added) return Result<GltfImportReport>::Failure(std::move(added).GetError());
            }
            draw.index_count = static_cast<std::uint32_t>(report.indices.size()) - draw.first_index;
            if(retainInstances)for(const auto& transform:instances)
                report.instances.push_back({static_cast<std::uint32_t>(report.primitives.size()),transform});
            report.primitives.push_back(std::move(draw));
            ++report.primitive_count;
        }
        auto ready = Ready(registry, asset.Value(), std::move(payload));
        if (!ready) return Result<GltfImportReport>::Failure(std::move(ready).GetError());
        report.meshes.push_back(asset.Value());
    }

    auto scene = registry.Register({NameOr(document->scene ? document->scene->name : nullptr, "scene", 0, path),
                                    AssetKind::Scene, path.string()});
    if (!scene) return Result<GltfImportReport>::Failure(std::move(scene).GetError());
    for (const auto mesh : mesh_ids) {
        auto added = registry.AddDependency(scene.Value(), mesh);
        if (!added) return Result<GltfImportReport>::Failure(std::move(added).GetError());
    }
    auto ready = Ready(registry, scene.Value(), std::move(source).Value());
    if (!ready) return Result<GltfImportReport>::Failure(std::move(ready).GetError());
    report.scene = scene.Value();
    return Result<GltfImportReport>::Success(std::move(report));
}
Result<GltfImportReport> GltfImporter::ImportFile(const std::filesystem::path& path,AssetRegistry& registry,const MaterialOverrides* overrides) {
    return ImportDocument(path,registry,false,overrides);
}
Result<GltfImportReport> GltfImporter::ImportInstancedFile(const std::filesystem::path& path,AssetRegistry& registry,const MaterialOverrides* overrides) {
    return ImportDocument(path,registry,true,overrides);
}
Result<MaterialOverrides> GltfImporter::ReadMaterialOverrides(const std::filesystem::path& file,const std::filesystem::path& root) {
    cgltf_options options{};cgltf_data* data=nullptr;
    const auto status=cgltf_parse_file(&options,file.string().c_str(),&data);
    if(status!=cgltf_result_success)return Result<MaterialOverrides>::Failure(ImportError("Cannot parse explicit material profile",file,status));
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(data,cgltf_free);
    MaterialOverrides out;out.root=root;
    for(cgltf_size i=0;i<data->materials_count;++i){const auto& m=data->materials[i];
        if(!m.name||!m.name[0])return Result<MaterialOverrides>::Failure(ImportError("Material override requires an exact source/material identity",file));
        auto thin=ReadThin(m,file);if(!thin)return Result<MaterialOverrides>::Failure(thin.GetError());
        if(out.Find(m.name))return Result<MaterialOverrides>::Failure(ImportError("Duplicate material override identity",file));
        out.materials.emplace_back(m.name,thin.Value());}
    return Result<MaterialOverrides>::Success(std::move(out));
}
} // namespace art::import
