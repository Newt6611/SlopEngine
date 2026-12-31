#include "engine/renderer/model.h"

#include "engine/core/logger.h"
#include "engine/renderer/shaders/mesh_limits.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/rhi/render_pass.h"

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <array>

namespace slop {

Model::Model(Device& device, const ModelData& data)
    : materials_(data.Materials), meshes_(data.Meshes), nodes_(data.Nodes), roots_(data.Roots) {
    // A static hierarchy only needs to be evaluated once, including meshless parents.
    std::vector<bool> visited(data.Nodes.size());
    auto Visit = [&](auto& self, std::size_t index, const glm::mat4& parent) -> void {
        const auto& node = data.Nodes.at(index);
        if (visited[index]) {
            log::Fatal("Model nodes must form a tree under each root");
        }
        visited[index] = true;
        const auto transform = parent * node.LocalTransform;
        if (node.MeshIndex) {
            if (*node.MeshIndex >= data.Meshes.size()) {
                log::Fatal("Invalid model mesh index");
            }
            // A zero scale collapses the mesh and makes the normal matrix singular.
            const float determinant = glm::determinant(glm::mat3(transform));
            if (determinant != 0.0f) {
                instances_.push_back({*node.MeshIndex, transform, determinant < 0.0f});
            }
        }
        for (auto child : node.Children) {
            self(self, child, transform);
        }
    };
    for (auto root : data.Roots) {
        Visit(Visit, root, glm::mat4(1.0f));
    }
    if (instances_.empty()) {
        log::Fatal("Model contains no mesh instances");
    }

    // Static opaque instances of the same mesh share geometry and primitive materials.
    std::ranges::stable_sort(instances_, {}, &MeshInstance::MeshIndex);

    if (data.Vertices.size() > UINT32_MAX / sizeof(Vertex) ||
        data.Indices.size() > UINT32_MAX / sizeof(std::uint16_t)) {
        log::Fatal("Model exceeds the RHI buffer size limit");
    }
    for (const auto& mesh : meshes_) {
        if (mesh.VertexCount == 0 || mesh.VertexCount > 65536 ||
            mesh.VertexOffset > data.Vertices.size() ||
            mesh.VertexCount > data.Vertices.size() - mesh.VertexOffset ||
            mesh.IndexOffset > data.Indices.size() ||
            mesh.IndexCount > data.Indices.size() - mesh.IndexOffset || mesh.IndexCount % 3 != 0 ||
            mesh.Primitives.empty()) {
            log::Fatal("Invalid mesh range in model");
        }
        for (const auto& primitive : mesh.Primitives) {
            if (primitive.IndexCount == 0 || primitive.IndexCount % 3 != 0 ||
                primitive.FirstIndex > mesh.IndexCount ||
                primitive.IndexCount > mesh.IndexCount - primitive.FirstIndex ||
                primitive.MaterialIndex >= materials_.size()) {
                log::Fatal("Invalid primitive range or material");
            }
        }
    }
    std::vector<TextureFormat> formats(data.Images.size(), TextureFormat::RGBA8_SRGB);
    for (const auto& material : materials_) {
        if (material.BaseColorImage && *material.BaseColorImage >= data.Images.size()) {
            log::Fatal("Invalid base color image index");
        }
        if (material.NormalImage) {
            if (*material.NormalImage >= data.Images.size()) {
                log::Fatal("Invalid normal image index");
            }
            formats[*material.NormalImage] = TextureFormat::RGBA8_UNORM;
        }
    }
    for (std::size_t i = 0; i < data.Images.size(); ++i) {
        const auto& image = data.Images[i];
        textures_.push_back(device.CreateTexture({
            .Width = image.Width,
            .Height = image.Height,
            .Format = formats[i],
            .Usage = TextureUsageFlags::SAMPLED,
        }));
    }
    vertex_buffer_ = device.CreateBuffer(
        {.Size = static_cast<std::uint32_t>(data.Vertices.size() * sizeof(Vertex)),
         .Usage = BufferUsageFlags::VERTEX | BufferUsageFlags::COPY_DST});
    index_buffer_ = device.CreateBuffer(
        {.Size = static_cast<std::uint32_t>(data.Indices.size() * sizeof(std::uint16_t)),
         .Usage = BufferUsageFlags::INDEX | BufferUsageFlags::COPY_DST});
}

void Model::QueueUpload(UploadBatch& batch, const ModelData& data) const {
    const auto vertices = std::span(data.Vertices);
    const auto indices = std::span(data.Indices);
    if (vertices.size_bytes() != vertex_buffer_->GetSize() ||
        indices.size_bytes() != index_buffer_->GetSize()) {
        log::Fatal("Geometry must match the allocated model size");
    }
    for (const auto& mesh : meshes_) {
        const auto local_indices = indices.subspan(mesh.IndexOffset, mesh.IndexCount);
        if (std::ranges::max(local_indices) >= mesh.VertexCount) {
            log::Fatal("Mesh index exceeds the local vertex range");
        }
    }
    batch.Add(std::as_bytes(vertices), *vertex_buffer_);
    batch.Add(std::as_bytes(indices), *index_buffer_);
    if (data.Images.size() != textures_.size()) {
        log::Fatal("Image count must match the allocated model textures");
    }
    for (std::size_t i = 0; i < textures_.size(); ++i) {
        const auto& image = data.Images[i];
        const auto& texture = *textures_[i];
        if (image.Width != texture.GetWidth() || image.Height != texture.GetHeight()) {
            log::Fatal("Image dimensions must match the allocated model texture");
        }
        batch.Add(image.Pixels, texture);
    }
}

void Model::Bind(RenderPass& pass) const {
    pass.BindVertexBuffer(*vertex_buffer_);
    pass.BindIndexBuffer(*index_buffer_);
}

void Model::Draw(CommandBuffer& commands, RenderPass& pass, const glm::mat4& model_transform,
                 const std::function<void(const MaterialData&)>& bind_material,
                 std::optional<std::size_t> selected_mesh) const {
    const bool depth_only = !bind_material;
    Bind(pass);
    // Expanded nodes already carry the full world transform, including meshless ancestors.
    const MeshInstance single{selected_mesh.value_or(0), glm::mat4(1.f), false};
    auto instances = selected_mesh ? std::span{&single, 1} : GetInstances();
    // WGSL validates the full declared array even for a partially filled batch.
    std::array<glm::mat4, max_instances_per_draw> model_matrices{};
    // Use float4x4 for both arrays so C++ and Slang agree on column padding.
    std::array<glm::mat4, max_instances_per_draw> normal_matrices{};
    while (!instances.empty()) {
        const auto mesh_index = instances.front().MeshIndex;
        std::uint32_t count = 0;
        while (count < instances.size() && count < model_matrices.size() &&
               instances[count].MeshIndex == mesh_index) {
            const auto model_to_world = model_transform * instances[count].Transform;
            model_matrices[count] = model_to_world;
            if (!depth_only) {
                normal_matrices[count] =
                    glm::mat4(glm::inverseTranspose(glm::mat3(model_to_world)));
            }
            ++count;
        }
        // Each draw starts at instance 0, including the next batch of a large mesh group.
        commands.PushVertexUniformData(1, std::as_bytes(std::span(model_matrices)));
        instances = instances.subspan(count);
        const auto& mesh = GetMesh(mesh_index);
        if (depth_only) {
            // All opaque primitives share the same depth-only state.
            pass.DrawIndexed(mesh.IndexCount, mesh.IndexOffset, mesh.VertexOffset, count);
            continue;
        }

        commands.PushVertexUniformData(2, std::as_bytes(std::span(normal_matrices)));
        for (const auto& primitive : mesh.Primitives) {
            bind_material(GetMaterial(primitive.MaterialIndex));
            pass.DrawIndexed(primitive.IndexCount, mesh.IndexOffset + primitive.FirstIndex,
                             mesh.VertexOffset, count);
        }
    }
}

} // namespace slop
