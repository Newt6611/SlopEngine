#pragma once

#include "engine/renderer/image.h"
#include "engine/renderer/mesh.h"

#include "engine/rhi/buffer.h"
#include "engine/rhi/texture.h"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace slop {

class CommandBuffer;
class Device;
class RenderPass;
class UploadBatch;

struct NodeData {
    glm::mat4 LocalTransform{1.0f};
    std::optional<std::size_t> MeshIndex;
    std::vector<std::size_t> Children;
    std::string Name{};
};

struct MaterialData {
    glm::vec4 BaseColorFactor{1.0f};
    std::optional<std::size_t> BaseColorImage;
    std::optional<std::size_t> NormalImage;
    float NormalScale = 1.0f;
};

struct ModelData {
    std::vector<Image> Images;
    std::vector<MaterialData> Materials;
    std::vector<Vertex> Vertices;
    std::vector<std::uint16_t> Indices;
    std::vector<Mesh> Meshes;
    std::vector<NodeData> Nodes;
    std::vector<std::size_t> Roots;
};

struct MeshInstance {
    std::size_t MeshIndex;
    glm::mat4 Transform;
    bool Mirrored;
};

class Model final {
public:
    Model(Device& device, const ModelData& data);
    void QueueUpload(UploadBatch& batch, const ModelData& data) const;
    void Bind(RenderPass& pass) const;
    // Without a material callback, draw each mesh as one depth-only batch.
    void Draw(CommandBuffer& commands, RenderPass& pass, const glm::mat4& transform,
              const std::function<void(const MaterialData&)>& bind_material = {},
              std::optional<std::size_t> mesh_index = {}) const;

    [[nodiscard]] std::span<const NodeData> GetNodes() const { return nodes_; }
    [[nodiscard]] std::span<const std::size_t> GetRoots() const { return roots_; }

    // Instances are grouped by mesh index.
    [[nodiscard]] std::span<const MeshInstance> GetInstances() const { return instances_; }
    [[nodiscard]] const Mesh& GetMesh(std::size_t index) const { return meshes_.at(index); }

    [[nodiscard]] const Texture& GetTexture(std::size_t index) const {
        return *textures_.at(index);
    }
    [[nodiscard]] const MaterialData& GetMaterial(std::size_t index) const {
        return materials_.at(index);
    }

private:
    std::unique_ptr<Buffer> vertex_buffer_;
    std::unique_ptr<Buffer> index_buffer_;
    std::vector<std::unique_ptr<Texture>> textures_;
    std::vector<MaterialData> materials_;
    std::vector<Mesh> meshes_;
    std::vector<MeshInstance> instances_;
    std::vector<NodeData> nodes_;
    std::vector<std::size_t> roots_;
};

} // namespace slop
