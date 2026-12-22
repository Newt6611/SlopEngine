#include "engine/renderer/model.h"

#include <glm/matrix.hpp>

#include <stdexcept>

namespace slop {

Model::Model(Device& device, const ModelData& data) : materials_(data.materials) {
    // A static hierarchy only needs to be evaluated once, including meshless parents.
    std::vector<bool> visited(data.nodes.size());
    auto visit = [&](auto& self, std::size_t index, const glm::mat4& parent) -> void {
        const auto& node = data.nodes.at(index);
        if (visited[index]) {
            throw std::invalid_argument("Model nodes must form a tree under each root");
        }
        visited[index] = true;
        const auto transform = parent * node.local_transform;
        if (node.mesh_index) {
            if (*node.mesh_index >= data.meshes.size()) {
                throw std::out_of_range("Invalid model mesh index");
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
        throw std::invalid_argument("Model contains no mesh instances");
    }

    meshes_.reserve(data.meshes.size());
    for (const auto& mesh : data.meshes) {
        for (const auto& primitive : mesh.primitives) {
            if (primitive.material_index >= materials_.size()) {
                throw std::out_of_range("Invalid primitive material index");
            }
        }
        meshes_.emplace_back(device, mesh);
    }
}

void Model::queue_upload(UploadBatch& batch, const ModelData& data) {
    if (data.meshes.size() != meshes_.size()) {
        throw std::invalid_argument("Upload must match the model's mesh count");
    }
    for (std::size_t i = 0; i < meshes_.size(); ++i) {
        const auto& mesh = data.meshes[i];
        meshes_[i].queue_upload(batch, mesh.vertices, mesh.indices);
    }
}

} // namespace slop
