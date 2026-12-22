#include "engine/renderer/gltf.h"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include <glm/geometric.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec4.hpp>

#include <memory>
#include <stdexcept>

namespace slop {
namespace {

glm::vec4 read_attribute(const cgltf_accessor& accessor, std::size_t index) {
    float value[4]{};
    if (!cgltf_accessor_read_float(&accessor, index, value, 4)) {
        throw std::runtime_error("Cannot read glTF vertex attribute");
    }
    return {value[0], value[1], value[2], value[3]};
}

void append_primitive(ModelData& data, const Mesh& mesh, const cgltf_primitive& primitive) {
    if (primitive.type != cgltf_primitive_type_triangles || primitive.has_draco_mesh_compression) {
        throw std::runtime_error("Expected an uncompressed glTF TRIANGLES primitive");
    }
    const auto* positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);
    const auto* normals = cgltf_find_accessor(&primitive, cgltf_attribute_type_normal, 0);
    const auto* uvs = cgltf_find_accessor(&primitive, cgltf_attribute_type_texcoord, 0);
    const auto* colors = cgltf_find_accessor(&primitive, cgltf_attribute_type_color, 0);
    if (!positions || positions->type != cgltf_type_vec3 ||
        (normals && normals->type != cgltf_type_vec3) || (uvs && uvs->type != cgltf_type_vec2) ||
        (colors && colors->type != cgltf_type_vec3 && colors->type != cgltf_type_vec4)) {
        throw std::runtime_error("Invalid glTF POSITION, NORMAL, TEXCOORD_0 or COLOR_0");
    }

    const auto* indices = primitive.indices;
    const auto count = indices ? indices->count : positions->count;
    if (count == 0 || count % 3 != 0) {
        throw std::runtime_error("Expected complete glTF triangles");
    }

    // Without normals each triangle needs independent vertices for flat shading.
    const auto first_vertex = data.vertices.size();
    const auto base = first_vertex - mesh.vertex_offset;
    const auto vertex_count = normals ? positions->count : count;
    if (vertex_count > 65536 - base) {
        throw std::runtime_error("Mesh exceeds the 16-bit index limit of 65536 vertices");
    }
    if (vertex_count > UINT32_MAX / sizeof(Vertex) - first_vertex ||
        count > UINT32_MAX / sizeof(std::uint16_t) - data.indices.size()) {
        throw std::length_error("Model exceeds the RHI buffer size limit");
    }
    auto read_vertex = [&](std::size_t i) {
        return Vertex{
            .position = glm::vec3(read_attribute(*positions, i)),
            .color = colors ? glm::vec3(read_attribute(*colors, i)) : glm::vec3(1.0f),
            .uv = uvs ? glm::vec2(read_attribute(*uvs, i)) : glm::vec2(0.0f),
            .normal = normals ? glm::vec3(read_attribute(*normals, i)) : glm::vec3(0.0f),
        };
    };

    if (normals) {
        for (std::size_t i = 0; i < vertex_count; ++i) {
            data.vertices.push_back(read_vertex(i));
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        const auto index = indices ? cgltf_accessor_read_index(indices, i) : i;
        if (index >= positions->count) {
            throw std::runtime_error("glTF index exceeds vertex count");
        }
        if (!normals) {
            data.vertices.push_back(read_vertex(index));
        }
        data.indices.push_back(static_cast<std::uint16_t>(base + (normals ? index : i)));
    }
    if (!normals) {
        for (auto i = first_vertex; i < data.vertices.size(); i += 3) {
            auto& a = data.vertices[i];
            auto& b = data.vertices[i + 1];
            auto& c = data.vertices[i + 2];
            const auto cross = glm::cross(b.position - a.position, c.position - a.position);
            const auto length = glm::length(cross);
            if (length > 0.0f) {
                a.normal = b.normal = c.normal = cross / length;
            }
        }
    }
}

} // namespace

ModelData load_gltf_model(const std::string& path) {
    const cgltf_options options{};
    cgltf_data* raw = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &raw) != cgltf_result_success) {
        throw std::runtime_error("Cannot open or parse glTF: " + path);
    }
    const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> file(raw, cgltf_free);
    if (cgltf_load_buffers(&options, file.get(), path.c_str()) != cgltf_result_success) {
        throw std::runtime_error("Cannot load glTF buffers (check external .bin files): " + path);
    }
    if (cgltf_validate(file.get()) != cgltf_result_success) {
        throw std::runtime_error("Invalid glTF data: " + path);
    }
    if (file->extensions_required_count != 0) {
        throw std::runtime_error(std::string("Unsupported required glTF extension: ") +
                                 file->extensions_required[0]);
    }

    ModelData data;
    for (std::size_t i = 0; i < file->materials_count; ++i) {
        const auto& pbr = file->materials[i].pbr_metallic_roughness;
        data.materials.push_back({glm::make_vec4(pbr.base_color_factor)});
    }
    // Preserve glTF material indices and use the last slot for unassigned primitives.
    const auto default_material = data.materials.size();
    data.materials.emplace_back();

    std::vector<std::optional<std::size_t>> mesh_indices(file->meshes_count);
    auto import_mesh = [&](const cgltf_mesh& source) {
        auto& index = mesh_indices[cgltf_mesh_index(file.get(), &source)];
        if (!index) {
            index = data.meshes.size();
            auto& mesh = data.meshes.emplace_back();
            mesh.vertex_offset = static_cast<std::uint32_t>(data.vertices.size());
            mesh.index_offset = static_cast<std::uint32_t>(data.indices.size());
            for (std::size_t i = 0; i < source.primitives_count; ++i) {
                const auto& primitive = source.primitives[i];
                const auto first = data.indices.size();
                append_primitive(data, mesh, primitive);
                mesh.primitives.push_back({
                    .first_index = static_cast<std::uint32_t>(first - mesh.index_offset),
                    .index_count = static_cast<std::uint32_t>(data.indices.size() - first),
                    .material_index = primitive.material
                                          ? cgltf_material_index(file.get(), primitive.material)
                                          : default_material,
                });
            }
            mesh.vertex_count =
                static_cast<std::uint32_t>(data.vertices.size() - mesh.vertex_offset);
            mesh.index_count = static_cast<std::uint32_t>(data.indices.size() - mesh.index_offset);
        }
        return *index;
    };

    // Keep glTF node indices, but import geometry only for the selected scene.
    data.nodes.resize(file->nodes_count);
    auto import_node = [&](auto& self, const cgltf_node& source) -> std::size_t {
        const auto index = cgltf_node_index(file.get(), &source);
        auto& node = data.nodes[index];
        cgltf_node_transform_local(&source, glm::value_ptr(node.local_transform));
        if (source.mesh) {
            node.mesh_index = import_mesh(*source.mesh);
        }
        for (std::size_t i = 0; i < source.children_count; ++i) {
            node.children.push_back(self(self, *source.children[i]));
        }
        return index;
    };

    if (file->scenes_count) {
        const auto& scene = file->scene ? *file->scene : file->scenes[0];
        for (std::size_t i = 0; i < scene.nodes_count; ++i) {
            data.roots.push_back(import_node(import_node, *scene.nodes[i]));
        }
    } else if (file->nodes_count) {
        for (std::size_t i = 0; i < file->nodes_count; ++i) {
            if (!file->nodes[i].parent) {
                data.roots.push_back(import_node(import_node, file->nodes[i]));
            }
        }
    } else {
        // A mesh-only file has no transforms. Preview each mesh at the origin.
        for (std::size_t i = 0; i < file->meshes_count; ++i) {
            data.roots.push_back(data.nodes.size());
            data.nodes.emplace_back().mesh_index = import_mesh(file->meshes[i]);
        }
    }
    if (data.meshes.empty()) {
        throw std::runtime_error("No meshes in the selected glTF scene: " + path);
    }
    return data;
}

} // namespace slop
