#pragma once

#include "engine/renderer/mesh.h"

#include "engine/rhi/index_buffer.h"
#include "engine/rhi/vertex_buffer.h"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace slop {

class Device;
class RenderPass;
class UploadBatch;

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
    std::vector<Vertex> vertices;
    std::vector<std::uint16_t> indices;
    std::vector<Mesh> meshes;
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
    void queue_upload(UploadBatch& batch, const ModelData& data) const;
    void bind(RenderPass& pass) const;

    // Instances are grouped by mesh index.
    [[nodiscard]] std::span<const MeshInstance> get_instances() const { return instances_; }
    [[nodiscard]] const Mesh& get_mesh(std::size_t index) const { return meshes_.at(index); }

    [[nodiscard]] const MaterialData& get_material(std::size_t index) const {
        return materials_.at(index);
    }

private:
    std::unique_ptr<VertexBuffer> vertex_buffer_;
    std::unique_ptr<IndexBuffer> index_buffer_;
    std::vector<MaterialData> materials_;
    std::vector<Mesh> meshes_;
    std::vector<MeshInstance> instances_;
};

} // namespace slop
