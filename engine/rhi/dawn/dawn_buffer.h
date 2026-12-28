#pragma once

#include "engine/rhi/copy_pass.h"

#include <webgpu/webgpu_cpp.h>

#include <memory>

namespace slop {

// Only the logical range is visible to draws, even when the copy is padded.
[[nodiscard]] const wgpu::Buffer& GetDawnBuffer(const wgpu::Device& device,
                                                const VertexBuffer& buffer);
[[nodiscard]] const wgpu::Buffer& GetDawnBuffer(const wgpu::Device& device,
                                                const IndexBuffer& buffer);

[[nodiscard]] std::unique_ptr<CopyPass>
BeginDawnCopyPass(const wgpu::Device& device, const wgpu::CommandEncoder& encoder, bool& active);

} // namespace slop
