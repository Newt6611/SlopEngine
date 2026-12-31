#include "engine/renderer/gltf.h"

#include "engine/core/logger.h"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>
#include <mikktspace.h>

#include <glm/geometric.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <filesystem>
#include <memory>

namespace slop {
namespace {

Image LoadGltfImage(const cgltf_image& image, const std::string& path) {
    if (const auto* view = image.buffer_view) {
        const auto* bytes = cgltf_buffer_view_data(view);
        if (!bytes) {
            log::Fatal("Missing glTF image buffer");
        }
        return LoadImage(std::as_bytes(std::span{bytes, view->size}));
    }
    std::string uri = image.uri ? image.uri : "";
    if (uri.empty() || uri.starts_with("data:") || uri.contains("://")) {
        log::Fatal("Expected a local PNG/JPEG file or an embedded glTF image buffer");
    }
    uri.resize(cgltf_decode_uri(uri.data()));
    const auto relative = std::filesystem::path(uri);
    if (relative.has_root_path() || uri.contains('\0')) {
        log::Fatal("Expected a relative glTF image path");
    }
    return LoadImage((std::filesystem::path(path).parent_path() / relative).string());
}

glm::vec4 ReadAttribute(const cgltf_accessor& accessor, std::size_t index) {
    float value[4]{};
    if (!cgltf_accessor_read_float(&accessor, index, value, 4)) {
        log::Fatal("Cannot read glTF vertex attribute");
    }
    return {value[0], value[1], value[2], value[3]};
}

// MikkTSpace addresses corners, while our mesh uses local 16-bit indices.
struct TangentInput {
    std::span<const Vertex> Vertices;
    std::span<const std::uint16_t> Indices;
    std::span<glm::vec4> Tangents;

    static TangentInput& Get(const SMikkTSpaceContext* context) {
        return *static_cast<TangentInput*>(context->m_pUserData);
    }

    const Vertex& At(int face, int corner) const { return Vertices[Indices[face * 3 + corner]]; }
};

void GenerateTangents(ModelData& data, const Mesh& mesh, std::size_t first_vertex,
                      std::span<std::uint16_t> indices) {
    std::vector<glm::vec4> tangents(indices.size());
    TangentInput input{std::span(data.Vertices).subspan(mesh.VertexOffset), indices, tangents};
    SMikkTSpaceInterface callbacks{};
    callbacks.m_getNumFaces = [](const SMikkTSpaceContext* context) {
        return static_cast<int>(TangentInput::Get(context).Indices.size() / 3);
    };
    callbacks.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, int) { return 3; };
    callbacks.m_getPosition = [](const SMikkTSpaceContext* context, float* out, int face,
                                 int corner) {
        std::copy_n(glm::value_ptr(TangentInput::Get(context).At(face, corner).Position), 3, out);
    };
    callbacks.m_getNormal = [](const SMikkTSpaceContext* context, float* out, int face,
                               int corner) {
        std::copy_n(glm::value_ptr(TangentInput::Get(context).At(face, corner).Normal), 3, out);
    };
    callbacks.m_getTexCoord = [](const SMikkTSpaceContext* context, float* out, int face,
                                 int corner) {
        std::copy_n(glm::value_ptr(TangentInput::Get(context).At(face, corner).UV), 2, out);
    };
    callbacks.m_setTSpaceBasic = [](const SMikkTSpaceContext* context, const float* tangent,
                                    float sign, int face, int corner) {
        TangentInput::Get(context).Tangents[face * 3 + corner] =
            glm::vec4(glm::make_vec3(tangent), sign);
    };
    const SMikkTSpaceContext context{&callbacks, &input};
    if (!genTangSpaceDefault(&context)) {
        log::Fatal("Cannot generate glTF tangents with MikkTSpace");
    }

    // A mirrored UV seam can give one source vertex multiple tangent frames.
    std::vector<std::vector<std::uint16_t>> variants(data.Vertices.size() - first_vertex);
    for (std::size_t i = 0; i < indices.size(); ++i) {
        auto& index = indices[i];
        const auto original = mesh.VertexOffset + index;
        auto& vertex = data.Vertices[original];
        if (vertex.Tangent.w == 0.0f) {
            vertex.Tangent = tangents[i];
            continue;
        }
        if (vertex.Tangent == tangents[i]) {
            continue;
        }

        auto& matches = variants[original - first_vertex];
        const auto match = std::ranges::find_if(matches, [&](auto candidate) {
            return data.Vertices[mesh.VertexOffset + candidate].Tangent == tangents[i];
        });
        if (match != matches.end()) {
            index = *match;
            continue;
        }
        const auto next = data.Vertices.size() - mesh.VertexOffset;
        if (next >= 65536 || data.Vertices.size() >= UINT32_MAX / sizeof(Vertex)) {
            log::Fatal("Splitting glTF tangent seams exceeds the mesh or buffer limit");
        }
        auto split = vertex;
        split.Tangent = tangents[i];
        data.Vertices.push_back(split);
        index = static_cast<std::uint16_t>(next);
        matches.push_back(index);
    }
}

void AppendPrimitive(ModelData& data, const Mesh& mesh, const cgltf_primitive& primitive) {
    if (primitive.type != cgltf_primitive_type_triangles || primitive.has_draco_mesh_compression) {
        log::Fatal("Expected an uncompressed glTF TRIANGLES primitive");
    }
    const auto* positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);
    const auto* normals = cgltf_find_accessor(&primitive, cgltf_attribute_type_normal, 0);
    const auto* tangents = cgltf_find_accessor(&primitive, cgltf_attribute_type_tangent, 0);
    const auto* uvs = cgltf_find_accessor(&primitive, cgltf_attribute_type_texcoord, 0);
    const auto* colors = cgltf_find_accessor(&primitive, cgltf_attribute_type_color, 0);
    if (!positions || positions->type != cgltf_type_vec3 ||
        (normals && normals->type != cgltf_type_vec3) || (uvs && uvs->type != cgltf_type_vec2) ||
        (tangents && tangents->type != cgltf_type_vec4) ||
        (colors && colors->type != cgltf_type_vec3 && colors->type != cgltf_type_vec4)) {
        log::Fatal("Invalid glTF POSITION, NORMAL, TANGENT, TEXCOORD_0 or COLOR_0");
    }

    const bool normal_map = primitive.material && primitive.material->normal_texture.texture;
    if (!uvs && primitive.material &&
        (normal_map || primitive.material->pbr_metallic_roughness.base_color_texture.texture)) {
        log::Fatal("Textured glTF primitive requires TEXCOORD_0");
    }

    const auto* indices = primitive.indices;
    const auto count = indices ? indices->count : positions->count;
    if (count == 0 || count % 3 != 0) {
        log::Fatal("Expected complete glTF triangles");
    }

    // Without normals each triangle needs independent vertices for flat shading.
    const auto first_vertex = data.Vertices.size();
    const auto base = first_vertex - mesh.VertexOffset;
    const auto vertex_count = normals ? positions->count : count;
    if (vertex_count > 65536 - base) {
        log::Fatal("Mesh exceeds the 16-bit index limit of 65536 vertices");
    }
    if (vertex_count > UINT32_MAX / sizeof(Vertex) - first_vertex ||
        count > UINT32_MAX / sizeof(std::uint16_t) - data.Indices.size()) {
        log::Fatal("Model exceeds the RHI buffer size limit");
    }
    auto ReadVertex = [&](std::size_t i) {
        return Vertex{
            .Position = glm::vec3(ReadAttribute(*positions, i)),
            .Color = colors ? glm::vec3(ReadAttribute(*colors, i)) : glm::vec3(1.0f),
            .UV = uvs ? glm::vec2(ReadAttribute(*uvs, i)) : glm::vec2(0.0f),
            .Normal = normals ? glm::vec3(ReadAttribute(*normals, i)) : glm::vec3(0.0f),
            // Authored tangents belong to the authored normals, not generated flat normals.
            .Tangent = normals && tangents ? ReadAttribute(*tangents, i) : glm::vec4(0.0f),
        };
    };

    if (normals) {
        for (std::size_t i = 0; i < vertex_count; ++i) {
            data.Vertices.push_back(ReadVertex(i));
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        const auto index = indices ? cgltf_accessor_read_index(indices, i) : i;
        if (index >= positions->count) {
            log::Fatal("glTF index exceeds vertex count");
        }
        if (!normals) {
            data.Vertices.push_back(ReadVertex(index));
        }
        data.Indices.push_back(static_cast<std::uint16_t>(base + (normals ? index : i)));
    }
    if (!normals) {
        for (auto i = first_vertex; i < data.Vertices.size(); i += 3) {
            auto& a = data.Vertices[i];
            auto& b = data.Vertices[i + 1];
            auto& c = data.Vertices[i + 2];
            const auto cross = glm::cross(b.Position - a.Position, c.Position - a.Position);
            const auto length = glm::length(cross);
            if (length > 0.0f) {
                a.Normal = b.Normal = c.Normal = cross / length;
            }
        }
    }
    if (normal_map && (!normals || !tangents)) {
        GenerateTangents(data, mesh, first_vertex, std::span(data.Indices).last(count));
    }
}

} // namespace

ModelData LoadGltfModel(const std::string& path) {
    const cgltf_options options{};
    cgltf_data* raw = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &raw) != cgltf_result_success) {
        log::Fatal("Cannot open or parse glTF: {}", path);
    }
    const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> file(raw, cgltf_free);
    if (cgltf_load_buffers(&options, file.get(), path.c_str()) != cgltf_result_success) {
        log::Fatal("Cannot load glTF buffers (check external .bin files): {}", path);
    }
    if (cgltf_validate(file.get()) != cgltf_result_success) {
        log::Fatal("Invalid glTF data: {}", path);
    }
    if (file->extensions_required_count != 0) {
        log::Fatal("Unsupported required glTF extension: {}", file->extensions_required[0]);
    }

    ModelData data;
    // The same source may need both an sRGB color texture and a linear normal texture.
    std::vector<std::optional<std::size_t>> color_images(file->images_count);
    std::vector<std::optional<std::size_t>> normal_images(file->images_count);
    auto ImportImage = [&](const cgltf_texture_view& view,
                           auto& cache) -> std::optional<std::size_t> {
        if (!view.texture) {
            return std::nullopt;
        }
        const auto* image = view.texture->image;
        if (!image || view.texcoord != 0) {
            log::Fatal("Expected a glTF image using TEXCOORD_0");
        }
        auto& index = cache[cgltf_image_index(file.get(), image)];
        if (!index) {
            index = data.Images.size();
            data.Images.push_back(LoadGltfImage(*image, path));
        }
        return index;
    };
    for (std::size_t i = 0; i < file->materials_count; ++i) {
        const auto& source = file->materials[i];
        const auto& pbr = source.pbr_metallic_roughness;
        auto& material = data.Materials.emplace_back();
        material.BaseColorFactor = glm::make_vec4(pbr.base_color_factor);
        material.BaseColorImage = ImportImage(pbr.base_color_texture, color_images);
        material.NormalImage = ImportImage(source.normal_texture, normal_images);
        if (material.NormalImage) {
            material.NormalScale = source.normal_texture.scale;
        }
    }
    // Preserve glTF material indices and use the last slot for unassigned primitives.
    const auto default_material = data.Materials.size();
    data.Materials.emplace_back();

    std::vector<std::optional<std::size_t>> mesh_indices(file->meshes_count);
    auto ImportMesh = [&](const cgltf_mesh& source) {
        auto& index = mesh_indices[cgltf_mesh_index(file.get(), &source)];
        if (!index) {
            index = data.Meshes.size();
            auto& mesh = data.Meshes.emplace_back();
            mesh.VertexOffset = static_cast<std::uint32_t>(data.Vertices.size());
            mesh.IndexOffset = static_cast<std::uint32_t>(data.Indices.size());
            for (std::size_t i = 0; i < source.primitives_count; ++i) {
                const auto& primitive = source.primitives[i];
                const auto first = data.Indices.size();
                AppendPrimitive(data, mesh, primitive);
                mesh.Primitives.push_back({
                    .FirstIndex = static_cast<std::uint32_t>(first - mesh.IndexOffset),
                    .IndexCount = static_cast<std::uint32_t>(data.Indices.size() - first),
                    .MaterialIndex = primitive.material
                                         ? cgltf_material_index(file.get(), primitive.material)
                                         : default_material,
                });
            }
            mesh.VertexCount = static_cast<std::uint32_t>(data.Vertices.size() - mesh.VertexOffset);
            mesh.IndexCount = static_cast<std::uint32_t>(data.Indices.size() - mesh.IndexOffset);
        }
        return *index;
    };

    // Keep glTF node indices, but import geometry only for the selected scene.
    data.Nodes.resize(file->nodes_count);
    auto ImportNode = [&](auto& self, const cgltf_node& source) -> std::size_t {
        const auto index = cgltf_node_index(file.get(), &source);
        auto& node = data.Nodes[index];
        if (source.name)
            node.Name = source.name;
        cgltf_node_transform_local(&source, glm::value_ptr(node.LocalTransform));
        if (source.mesh) {
            node.MeshIndex = ImportMesh(*source.mesh);
        }
        for (std::size_t i = 0; i < source.children_count; ++i) {
            node.Children.push_back(self(self, *source.children[i]));
        }
        return index;
    };

    if (file->scenes_count) {
        const auto& scene = file->scene ? *file->scene : file->scenes[0];
        for (std::size_t i = 0; i < scene.nodes_count; ++i) {
            data.Roots.push_back(ImportNode(ImportNode, *scene.nodes[i]));
        }
    } else if (file->nodes_count) {
        for (std::size_t i = 0; i < file->nodes_count; ++i) {
            if (!file->nodes[i].parent) {
                data.Roots.push_back(ImportNode(ImportNode, file->nodes[i]));
            }
        }
    } else {
        // A mesh-only file has no transforms. Preview each mesh at the origin.
        for (std::size_t i = 0; i < file->meshes_count; ++i) {
            data.Roots.push_back(data.Nodes.size());
            data.Nodes.emplace_back().MeshIndex = ImportMesh(file->meshes[i]);
        }
    }
    if (data.Meshes.empty()) {
        log::Fatal("No meshes in the selected glTF scene: {}", path);
    }
    return data;
}

} // namespace slop
