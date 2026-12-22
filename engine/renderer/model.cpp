#include "engine/renderer/model.h"

#include "engine/core/logger.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/rhi/render_pass.h"

#include <glm/matrix.hpp>

#include <algorithm>

namespace slop {

Model::Model(Device& device, const ModelData& data)
    : materials_(data.materials), meshes_(data.meshes) {
    // A static hierarchy only needs to be evaluated once, including meshless parents.
    std::vector<bool> visited(data.nodes.size());
    auto visit = [&](auto& self, std::size_t index, const glm::mat4& parent) -> void {
        const auto& node = data.nodes.at(index);
        if (visited[index]) {
            log::fatal("Model nodes must form a tree under each root");
        }
        visited[index] = true;
        const auto transform = parent * node.local_transform;
        if (node.mesh_index) {
            if (*node.mesh_index >= data.meshes.size()) {
                log::fatal("Invalid model mesh index");
            }
            // A zero scale collapses the mesh and makes the normal matrix singular.
            const float determinant = glm::determinant(glm::mat3(transform));
            if (determinant != 0.0f) {
                instances_.push_back({*node.mesh_index, transform, determinant < 0.0f});
            }
        }
        for (auto child : node.children) {
            self(self, child, transform);
        }
    };
    for (auto root : data.roots) {
        visit(visit, root, glm::mat4(1.0f));
    }
    if (instances_.empty()) {
        log::fatal("Model contains no mesh instances");
    }

    // Static opaque instances of the same mesh share geometry and primitive materials.
    std::ranges::stable_sort(instances_, {}, &MeshInstance::mesh_index);

    if (data.vertices.size() > UINT32_MAX / sizeof(Vertex) ||
        data.indices.size() > UINT32_MAX / sizeof(std::uint16_t)) {
        log::fatal("Model exceeds the RHI buffer size limit");
    }
    for (const auto& mesh : meshes_) {
        if (mesh.vertex_count == 0 || mesh.vertex_count > 65536 ||
            mesh.vertex_offset > data.vertices.size() ||
            mesh.vertex_count > data.vertices.size() - mesh.vertex_offset ||
            mesh.index_offset > data.indices.size() ||
            mesh.index_count > data.indices.size() - mesh.index_offset ||
            mesh.index_count % 3 != 0 || mesh.primitives.empty()) {
            log::fatal("Invalid mesh range in model");
        }
        for (const auto& primitive : mesh.primitives) {
            if (primitive.index_count == 0 || primitive.index_count % 3 != 0 ||
                primitive.first_index > mesh.index_count ||
                primitive.index_count > mesh.index_count - primitive.first_index ||
                primitive.material_index >= materials_.size()) {
                log::fatal("Invalid primitive range or material");
            }
        }
    }
    vertex_buffer_ = device.create_vertex_buffer(
        static_cast<std::uint32_t>(data.vertices.size() * sizeof(Vertex)));
    index_buffer_ = device.create_index_buffer(
        static_cast<std::uint32_t>(data.indices.size() * sizeof(std::uint16_t)));
}

void Model::queue_upload(UploadBatch& batch, const ModelData& data) const {
    const auto vertices = std::span(data.vertices);
    const auto indices = std::span(data.indices);
    if (vertices.size_bytes() != vertex_buffer_->get_size() ||
        indices.size_bytes() != index_buffer_->get_size()) {
        log::fatal("Geometry must match the allocated model size");
    }
    for (const auto& mesh : meshes_) {
        const auto local_indices = indices.subspan(mesh.index_offset, mesh.index_count);
        if (std::ranges::max(local_indices) >= mesh.vertex_count) {
            log::fatal("Mesh index exceeds the local vertex range");
        }
    }
    batch.add(std::as_bytes(vertices), *vertex_buffer_);
    batch.add(std::as_bytes(indices), *index_buffer_);
}

void Model::bind(RenderPass& pass) const {
    pass.bind_vertex_buffer(*vertex_buffer_);
    pass.bind_index_buffer(*index_buffer_);
}

} // namespace slop
