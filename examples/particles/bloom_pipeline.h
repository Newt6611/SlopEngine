#pragma once

#include "engine/renderer/post_process_2d.h"
#include "engine/renderer/render_pipeline.h"
#include "engine/rhi/device.h"

#include <algorithm>
#include <cstdint>
#include <memory>

class BloomPipeline final : public slop::RenderPipeline {
public:
    void Init(slop::RenderContext& context) override {
        using Output = slop::PostProcess2D::Output;
        post_.Init(context);
        bright_ = post_.CreateEffect(context, "bright_pass", Output::TEXTURE);
        blur_ = post_.CreateEffect(context, "blur", Output::TEXTURE);
        composite_ = post_.CreateEffect(context, "bloom", Output::FINAL, 2);
    }

    void Render(slop::RenderContext& context, slop::RenderFrame& frame,
                const slop::RenderScene& scene, const slop::Camera& camera) override {
        struct Bright {
            float threshold;
            std::uint32_t srgb;
        };
        struct Blur {
            float x, y;
            std::uint32_t srgb, padding;
        };
        struct Bloom {
            float strength;
            std::uint32_t srgb, tone_map;
            float exposure;
        };

        const auto original =
            post_.RenderScene(context, frame, scene, camera, {0.002f, 0.004f, 0.017f, 1});
        const auto [width, height] = frame.Size;
        const slop::TextureSize half{std::max(1u, width / 2), std::max(1u, height / 2)};
        const auto glow = post_.PrepareTarget(context.Device, half, highlights_);
        const auto horizontal = post_.PrepareTarget(context.Device, half, intermediate_);
        post_.Draw(frame.Commands, *bright_, {original}, highlights_.get(), Bright{0.65f, 0});
        post_.Draw(frame.Commands, *blur_, {glow}, intermediate_.get(), Blur{2.f / width, 0, 0, 0});
        post_.Draw(frame.Commands, *blur_, {horizontal}, highlights_.get(),
                   Blur{0, 2.f / height, 0, 0});
        post_.Draw(frame.Commands, *composite_, {original, glow}, frame.ColorTarget,
                   Bloom{1.3f, context.NeedsSRGBEncoding(), 1, 1.f});
    }

private:
    slop::PostProcess2D post_{slop::TextureFormat::RGBA16_FLOAT};
    std::unique_ptr<slop::Texture> highlights_, intermediate_;
    std::unique_ptr<slop::GraphicsPipeline> bright_, blur_, composite_;
};
