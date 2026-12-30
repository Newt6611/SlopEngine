#pragma once

#include "engine/rhi/buffer.h"
#include "engine/rhi/copy_pass.h"

#include <webgpu/webgpu_cpp.h>

#include <memory>

namespace slop {

[[nodiscard]] const wgpu::Buffer& GetDawnBuffer(const wgpu::Device& device, const Buffer& buffer,
                                                BufferUsage required);

[[nodiscard]] std::unique_ptr<CopyPass>
BeginDawnCopyPass(const wgpu::Device& device, const wgpu::CommandEncoder& encoder, bool& active);

} // namespace slop
