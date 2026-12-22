#pragma once

#include "engine/renderer/mesh.h"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <optional>
#include <vector>

namespace slop {

struct NodeData {
    glm::mat4 local_transform{1.0f};
    std::optional<std::size_t> mesh_index;
    std::vector<std::size_t> children;
};

struct MaterialData {
    glm::vec4 base_color_factor{1.0f};
};

struct ModelData {
    std::vector<MaterialData> materials;
    std::vector<MeshData> meshes;
    std::vector<NodeData> nodes;
    std::vector<std::size_t> roots;
};

struct MeshInstance {
    std::size_t mesh_index;
    glm::mat4 transform;
    bool mirrored;
};

class Model final {
public:
    Model(Device& device, const ModelData& data);
    void queue_upload(UploadBatch& batch, const ModelData& data);

    [[nodiscard]] std::span<const MeshInstance> get_instances() const { return instances_; }
    [[nodiscard]] const Mesh& get_mesh(std::size_t index) const { return meshes_.at(index); }

    [[nodiscard]] const MaterialData& get_material(std::size_t index) const {
        return materials_.at(index);
    }

private:
    std::vector<MaterialData> materials_;
    std::vector<Mesh> meshes_;
    std::vector<MeshInstance> instances_;
};

} // namespace slop
