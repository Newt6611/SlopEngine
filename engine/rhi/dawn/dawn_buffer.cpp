#include "engine/rhi/dawn/dawn_buffer.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_device.h"
#include "engine/rhi/dawn/dawn_texture.h"

namespace slop {
namespace {

std::uint64_t CopySize(std::uint32_t size) { return (std::uint64_t{size} + 3) & ~std::uint64_t{3}; }

wgpu::BufferUsage ToDawnBufferUsage(BufferUsage usage) {
    namespace flags = BufferUsageFlags;
    constexpr auto supported = flags::VERTEX | flags::INDEX | flags::COPY_SRC | flags::COPY_DST |
                               flags::MAP_READ | flags::MAP_WRITE;
    if (!usage || (usage & ~supported))
        log::Fatal("Invalid Dawn buffer usage");
    if ((usage & flags::MAP_READ) && (usage & ~(flags::MAP_READ | flags::COPY_DST)))
        log::Fatal("MAP_READ can only be combined with COPY_DST");
    if ((usage & flags::MAP_WRITE) && (usage & ~(flags::MAP_WRITE | flags::COPY_SRC)))
        log::Fatal("MAP_WRITE can only be combined with COPY_SRC");

    auto native = wgpu::BufferUsage::None;
    if (usage & flags::VERTEX)
        native |= wgpu::BufferUsage::Vertex;
    if (usage & flags::INDEX)
        native |= wgpu::BufferUsage::Index;
    if (usage & flags::COPY_SRC)
        native |= wgpu::BufferUsage::CopySrc;
    if (usage & flags::COPY_DST)
        native |= wgpu::BufferUsage::CopyDst;
    if (usage & flags::MAP_READ)
        native |= wgpu::BufferUsage::MapRead;
    if (usage & flags::MAP_WRITE)
        native |= wgpu::BufferUsage::MapWrite;
    return native;
}

class DawnBuffer final : public Buffer {
public:
    DawnBuffer(const wgpu::Device& device, BufferDesc desc) : device_(device), desc_(desc) {
        if ((desc.Usage & BufferUsageFlags::INDEX) && desc.Size % sizeof(std::uint16_t))
            log::Fatal("Index buffers require whole uint16 indices");
        native_.size = CopySize(desc.Size);
        native_.usage = ToDawnBufferUsage(desc.Usage);
        wgpu::Limits limits{};
        if (!desc.Size || device.GetLimits(&limits) != wgpu::Status::Success || native_.size > limits.maxBufferSize)
            log::Fatal("Invalid Dawn buffer size: {}", desc.Size);

        // Upload storage is allocated on Map so that each write gets fresh storage.
        native_.mappedAtCreation = (desc.Usage & BufferUsageFlags::MAP_WRITE) != 0;
        if (desc.Usage & BufferUsageFlags::MAP_READ)
            read_state_ = std::make_shared<MapState>(MapState::UNMAPPED);
        if (!native_.mappedAtCreation)
            Allocate();
    }

    std::uint32_t GetSize() const override { return desc_.Size; }
    BufferUsage GetUsage() const override { return desc_.Usage; }

    std::span<std::byte> Map() override {
        if (!(desc_.Usage & BufferUsageFlags::MAP_WRITE))
            log::Fatal("Writable mapping requires MAP_WRITE");
        if (buffer_ && GetMapState() != MapState::UNMAPPED)
            log::Fatal("Buffer already mapped");
        Allocate();
        auto* bytes = static_cast<std::byte*>(buffer_.GetMappedRange());
        if (!bytes)
            log::Fatal("Dawn buffer mapping failed");
        return {bytes, desc_.Size};
    }

    void MapAsync() override {
        if (!read_state_ || *read_state_ != MapState::UNMAPPED)
            log::Fatal("Async mapping requires an unmapped MAP_READ buffer");
        *read_state_ = MapState::PENDING;
        // The request can outlive the buffer. Only its completion state is shared.
        buffer_.MapAsync(wgpu::MapMode::Read, 0, native_.size,
                         wgpu::CallbackMode::AllowProcessEvents,
                         [state = read_state_](wgpu::MapAsyncStatus status, wgpu::StringView) {
                             *state = status == wgpu::MapAsyncStatus::Success ? MapState::MAPPED
                                                                              : MapState::FAILED;
                         });
    }

    MapState GetMapState() const override {
        if (read_state_)
            return *read_state_;
        return buffer_ && buffer_.GetMapState() == wgpu::BufferMapState::Mapped
                   ? MapState::MAPPED
                   : MapState::UNMAPPED;
    }

    std::span<const std::byte> GetMappedRange() const override {
        if (!read_state_ || *read_state_ != MapState::MAPPED)
            log::Fatal("Read mapping is not ready");
        const auto* bytes = static_cast<const std::byte*>(buffer_.GetConstMappedRange());
        if (!bytes)
            log::Fatal("Dawn read mapping failed");
        return {bytes, desc_.Size};
    }

    void Unmap() override {
        const auto state = GetMapState();
        if (state == MapState::MAPPED)
            buffer_.Unmap();
        else if (state != MapState::FAILED)
            log::Fatal("Buffer is not mapped");
        if (read_state_)
            *read_state_ = MapState::UNMAPPED;
    }

    const wgpu::Buffer& Native(const wgpu::Device& device, BufferUsage required) const {
        if (device_.Get() != device.Get() || !buffer_ || GetMapState() != MapState::UNMAPPED)
            log::Fatal("Expected an unmapped buffer belonging to this Dawn device");
        if ((desc_.Usage & required) != required)
            log::Fatal("Buffer usage {} lacks required flags {}", desc_.Usage, required);
        return buffer_;
    }

private:
    void Allocate() {
        buffer_ = device_.CreateBuffer(&native_);
        if (!buffer_)
            log::Fatal("Dawn buffer creation failed");
    }

    const wgpu::Device& device_;
    BufferDesc desc_;
    wgpu::BufferDescriptor native_{};
    wgpu::Buffer buffer_;
    std::shared_ptr<MapState> read_state_;
};

class DawnCopyPass final : public CopyPass {
public:
    DawnCopyPass(const wgpu::Device& device, const wgpu::CommandEncoder& encoder, bool& active)
        : device_(device), encoder_(encoder), active_(active) {
        active_ = true;
    }
    ~DawnCopyPass() override { active_ = false; }

    void CopyBufferToBuffer(const Buffer& src, const Buffer& dst, std::uint32_t size,
                            std::uint32_t from, std::uint32_t to) override {
        if (&src == &dst || !size || from % 4 || to % 4 || from > src.GetSize() ||
            size > src.GetSize() - from || to > dst.GetSize() || size > dst.GetSize() - to)
            log::Fatal("Invalid Dawn buffer copy range");
        // Only pad a final partial word into unused destination storage.
        if (size % 4 && size != dst.GetSize() - to)
            log::Fatal("Unaligned Dawn copy would overwrite adjacent buffer data");
        encoder_.CopyBufferToBuffer(GetDawnBuffer(device_, src, BufferUsageFlags::COPY_SRC), from,
                                    GetDawnBuffer(device_, dst, BufferUsageFlags::COPY_DST), to,
                                    CopySize(size));
    }

    void CopyBufferToTexture(const Buffer& src, const Texture& dst, std::uint32_t from) override {
        const auto* texture = dynamic_cast<const DawnTexture*>(&dst);
        if (!texture || texture->GetDevice().Get() != device_.Get() || !IsRGBA8(dst.GetFormat()))
            log::Fatal("Expected an RGBA8 texture belonging to this Dawn device");
        const auto pitch = dst.GetWidth() * 4u;
        if (from % 4 || from > src.GetSize() ||
            std::uint64_t{pitch} * dst.GetHeight() > src.GetSize() - from)
            log::Fatal("Invalid Dawn texture upload range");

        wgpu::TexelCopyBufferInfo source{};
        source.buffer = GetDawnBuffer(device_, src, BufferUsageFlags::COPY_SRC);
        source.layout.offset = from;
        wgpu::TexelCopyTextureInfo target{};
        target.texture = texture->GetNativeTexture();
        // WebGPU requires a 256-byte stride for multi-row copies. A single row
        // needs no stride, so tightly packed uploads can stay in the same buffer.
        wgpu::Extent3D extent{dst.GetWidth(), 1, 1};
        if (pitch % 256 == 0) {
            source.layout.bytesPerRow = pitch;
            extent.height = dst.GetHeight();
        }
        for (std::uint32_t y = 0; y < dst.GetHeight(); y += extent.height) {
            target.origin.y = y;
            encoder_.CopyBufferToTexture(&source, &target, &extent);
            source.layout.offset += pitch;
        }
    }

    void CopyTextureToBuffer(const Texture& src, std::uint32_t x, std::uint32_t y,
                             const Buffer& dst, TextureSize size) override {
        const auto* texture = dynamic_cast<const DawnTexture*>(&src);
        if (!texture || texture->GetDevice().Get() != device_.Get() ||
            !IsColorFormat(src.GetFormat()))
            log::Fatal("Expected a color texture belonging to this Dawn device");
        if (!size.Width || !size.Height || x >= src.GetWidth() || y >= src.GetHeight() ||
            size.Width > src.GetWidth() - x || size.Height > src.GetHeight() - y)
            log::Fatal("Texture copy region is outside the source texture");

        const auto bytes_per_texel = src.GetFormat() == TextureFormat::RGBA16_FLOAT ? 8u : 4u;
        const auto pitch = size.Width * bytes_per_texel;
        if (std::uint64_t{pitch} * size.Height > dst.GetSize())
            log::Fatal("Destination buffer is too small for the texture copy");

        wgpu::TexelCopyTextureInfo source{};
        source.texture = texture->GetNativeTexture();
        source.origin = {x, y, 0};
        wgpu::TexelCopyBufferInfo target{};
        target.buffer = GetDawnBuffer(device_, dst, BufferUsageFlags::COPY_DST);
        // As with uploads, omit the row stride for narrow rows, including a single pixel.
        wgpu::Extent3D extent{size.Width, 1, 1};
        if (pitch % 256 == 0) {
            target.layout.bytesPerRow = pitch;
            extent.height = size.Height;
        }
        for (std::uint32_t row = 0; row < size.Height; row += extent.height) {
            source.origin.y = y + row;
            target.layout.offset = std::uint64_t{row} * pitch;
            encoder_.CopyTextureToBuffer(&source, &target, &extent);
        }
    }

private:
    const wgpu::Device& device_;
    const wgpu::CommandEncoder& encoder_;
    bool& active_;
};

} // namespace

std::unique_ptr<Buffer> DawnDevice::CreateBuffer(BufferDesc desc) {
    return std::make_unique<DawnBuffer>(device_, desc);
}

const wgpu::Buffer& GetDawnBuffer(const wgpu::Device& device, const Buffer& buffer,
                                  BufferUsage required) {
    const auto* native = dynamic_cast<const DawnBuffer*>(&buffer);
    if (!native)
        log::Fatal("Expected a Dawn buffer");
    return native->Native(device, required);
}

std::unique_ptr<CopyPass> BeginDawnCopyPass(const wgpu::Device& device,
                                            const wgpu::CommandEncoder& encoder, bool& active) {
    if (!encoder || active)
        log::Fatal("Expected an idle Dawn command encoder for a copy pass");
    return std::make_unique<DawnCopyPass>(device, encoder, active);
}

} // namespace slop
