#include "engine/assets/font.h"

#include "engine/core/logger.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"

#include <SDL3/SDL_stdinc.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <span>
#include <utility>

namespace slop {
namespace {
constexpr int atlas_size = 1024;

bool IsCjk(char32_t c) {
    return (c >= 0x3040 && c <= 0x30ff) || (c >= 0x3400 && c <= 0x9fff) ||
           (c >= 0xac00 && c <= 0xd7af) || (c >= 0x20000 && c <= 0x323af);
}
} // namespace

struct Font::Page {
    std::unique_ptr<Texture> Atlas;
    std::vector<unsigned char> Pixels;
    int Size;
    int X = 0;
    int Y = 0;
    int RowHeight = 0;
    bool Dirty = false;
};

Font::Font(Device& device, const std::filesystem::path& path, int pixel_height, FontOptions options)
    : device_(device), face_(std::make_unique<stbtt_fontinfo>()), options_(options) {
    if (pixel_height <= 0 || pixel_height > atlas_size) {
        log::Fatal("Font pixel height must be between 1 and {}", atlas_size);
    }
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto length = file.tellg();
    if (length < 12) {
        log::Fatal("Cannot read font {}", path.string());
    }
    bytes_.resize(static_cast<std::size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes_.data()), length) ||
        !stbtt_InitFont(face_.get(), bytes_.data(), 0)) {
        log::Fatal("Cannot load font {}", path.string());
    }

    scale_ = stbtt_ScaleForPixelHeight(face_.get(), static_cast<float>(pixel_height));
    int ascent, descent, gap;
    stbtt_GetFontVMetrics(face_.get(), &ascent, &descent, &gap);
    ascent_ = std::round(ascent * scale_);
    line_height_ = std::round((ascent - descent + gap) * scale_);
}

Font::~Font() = default;

void Font::AddFallback(Font& font) {
    if (&font.device_ != &device_) {
        log::Fatal("Fallback fonts must use the same device");
    }
    if (&font != this && std::ranges::find(fallbacks_, &font) == fallbacks_.end()) {
        fallbacks_.push_back(&font);
    }
}

void Font::SetFallbacks(std::vector<Font*> fonts) {
    if (fallbacks_ == fonts)
        return;
    for (auto* font : fonts)
        if (!font || font == this || &font->device_ != &device_)
            log::Fatal("Invalid fallback font");
    fallbacks_ = std::move(fonts);
    // A shared codepoint can have different glyphs in different locales.
    std::erase_if(glyphs_, [&](const auto& entry) {
        return entry.first != 0 && !stbtt_FindGlyphIndex(face_.get(), entry.first);
    });
}

void Font::Prewarm(std::string_view text) {
    auto cursor = text.data();
    auto remaining = text.size();
    while (remaining) {
        const auto codepoint = SDL_StepUTF8(&cursor, &remaining);
        if (!codepoint) {
            break;
        }
        if (codepoint != '\n' && codepoint != '\r') {
            (void)GetGlyph(codepoint);
        }
    }
}

Font::GlyphSource Font::ResolveGlyph(char32_t codepoint) const {
    const int character = static_cast<int>(codepoint);
    const int index = stbtt_FindGlyphIndex(face_.get(), character);
    if (index != 0 || codepoint == 0) {
        return {nullptr, index};
    }
    // Only search explicitly registered faces, in priority order.
    for (auto* font : fallbacks_) {
        const int alternate = stbtt_FindGlyphIndex(font->face_.get(), character);
        if (alternate != 0) {
            return {font, alternate};
        }
    }
    return {nullptr, 0};
}

float Font::GlyphAdvance(int index) const {
    int advance;
    stbtt_GetGlyphHMetrics(face_.get(), index, &advance, nullptr);
    const float pixels = advance * scale_;
    return options_.PixelMetrics ? std::round(pixels) : pixels;
}

float Font::Kerning(char32_t left, char32_t right) const {
    if (!options_.PixelMetrics || !left || !right)
        return 0;
    const auto a = ResolveGlyph(left);
    const auto b = ResolveGlyph(right);
    if (a.Fallback != b.Fallback || !a.Index || !b.Index)
        return 0;
    const auto* font = a.Fallback ? a.Fallback : this;
    return std::trunc(stbtt_GetGlyphKernAdvance(font->face_.get(), a.Index, b.Index) *
                      font->scale_);
}

glm::vec2 Font::MeasureText(std::string_view text, float scale, float max_width) const {
    if (text.find_first_not_of('\r') == std::string_view::npos) {
        return {};
    }
    float width = 0.0f;
    int lines = text.ends_with('\n') ? 1 : 0;
    while (!text.empty()) {
        const auto line = NextLine(text, scale, max_width);
        width = std::max(width, line.Width);
        ++lines;
    }
    return {width, lines * line_height_ * scale};
}

TextLine Font::NextLine(std::string_view& text, float scale, float max_width) const {
    auto cursor = text.data();
    auto remaining = text.size();
    float width = 0.0f;
    char32_t previous = 0;
    TextLine candidate{};

    while (remaining) {
        const auto start = text.size() - remaining;
        const auto c = SDL_StepUTF8(&cursor, &remaining);
        if (!c || c == '\n') {
            const TextLine line{text.substr(0, start), width * scale};
            text.remove_prefix(c ? text.size() - remaining : text.size());
            return line;
        }
        if (c == '\r') {
            continue;
        }

        // Keep English words intact and allow breaks between CJK characters.
        if (max_width > 0 && previous && previous != ' ' &&
            (c == ' ' || IsCjk(previous) || IsCjk(c))) {
            candidate = {text.substr(0, start), width * scale};
        }

        float advance;
        if (auto it = glyphs_.find(c); it != glyphs_.end()) {
            advance = it->second.Advance;
        } else {
            const auto [fallback, index] = ResolveGlyph(c);
            advance = (fallback ? fallback : this)->GlyphAdvance(index);
        }

        advance += Kerning(previous, c);
        if (max_width > 0 && previous && (width + advance) * scale > max_width) {
            if (!candidate.Text.empty()) {
                text.remove_prefix(candidate.Text.size());
                if (text.starts_with(' ')) {
                    while (text.starts_with(' ')) {
                        text.remove_prefix(1);
                    }
                    // An explicit break immediately after the separator ends this same line.
                    if (text.starts_with("\r\n")) {
                        text.remove_prefix(2);
                    } else if (text.starts_with('\n')) {
                        text.remove_prefix(1);
                    }
                }
                return candidate;
            }
            // Split oversized words only at a codepoint boundary. Always fit one glyph.
            const TextLine line{text.substr(0, start), width * scale};
            text.remove_prefix(start);
            return line;
        }
        width += advance;
        previous = c;
    }
    const TextLine line{text, width * scale};
    text = {};
    return line;
}

const Glyph& Font::GetGlyph(char32_t codepoint) {
    if (auto it = glyphs_.find(codepoint); it != glyphs_.end()) {
        return it->second;
    }
    const auto [fallback, index] = ResolveGlyph(codepoint);
    if (fallback) {
        // Pixel-sized CJK faces use their own ascent inside the same line box.
        auto glyph = fallback->GetGlyph(codepoint);
        if (!options_.PixelMetrics)
            glyph.Offset.y += ascent_ - fallback->ascent_;
        return glyphs_.emplace(codepoint, glyph).first->second;
    }
    if (index == 0 && codepoint != 0) {
        return GetGlyph(0);
    }
    int x0, y0, x1, y1;
    stbtt_GetGlyphBitmapBox(face_.get(), index, scale_, scale_, &x0, &y0, &x1, &y1);
    // The caller positions the top of the line. The bitmap offset is relative to the baseline.
    Glyph glyph{.Image = {}, .Offset = {x0, ascent_ + y0}, .Advance = GlyphAdvance(index)};
    if (x1 > x0 && y1 > y0) {
        glyph.Image = Rasterize(index, x1 - x0, y1 - y0);
    }
    return glyphs_.emplace(codepoint, glyph).first->second;
}

Sprite Font::Rasterize(int index, int width, int height) {
    if (width > atlas_size || height > atlas_size) {
        log::Fatal("Glyph {}x{} exceeds the font atlas size", width, height);
    }
    // Pack left to right. Never move cached glyphs: existing sprites borrow their UVs.
    if (!pages_.empty() && pages_.back().X + width > pages_.back().Size) {
        auto& page = pages_.back();
        page.X = 0;
        page.Y += page.RowHeight + 1;
        page.RowHeight = 0;
    }
    if (pages_.empty() || width > pages_.back().Size ||
        pages_.back().Y + height > pages_.back().Size) {
        // Large animated titles often use just a few glyphs at each pixel height.
        const unsigned size = pages_.empty() && std::max(width, height) <= 256 ? 256 : atlas_size;
        auto texture = device_.CreateTexture({.Width = size,
                                              .Height = size,
                                              .Format = TextureFormat::RGBA8_UNORM,
                                              .Usage = TextureUsageFlags::SAMPLED});
        pages_.push_back(
            {std::move(texture), std::vector<unsigned char>(size * size * 4), int(size)});
    }
    auto& page = pages_.back();
    std::vector<unsigned char> coverage(width * height);
    stbtt_MakeGlyphBitmap(face_.get(), coverage.data(), width, height, width, scale_, scale_,
                          index);
    // Straight-alpha sprites use white RGB so the canvas tint supplies the text color.
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto pixel = ((page.Y + y) * page.Size + page.X + x) * 4;
            page.Pixels[pixel] = page.Pixels[pixel + 1] = page.Pixels[pixel + 2] = 255;
            auto alpha = coverage[y * width + x];
            if (options_.LightOnDark) {
                // Match an sRGB blend over a 20% gray panel on a linear target.
                const float encoded = .2f + .8f * (alpha / 255.f);
                const float linear = std::pow((encoded + .055f) / 1.055f, 2.4f);
                alpha = static_cast<unsigned char>(
                    std::round(255.f * (linear - .033105f) / (1.f - .033105f)));
            }
            page.Pixels[pixel + 3] = alpha;
        }
    }
    Sprite image(*page.Atlas, {static_cast<unsigned>(page.X), static_cast<unsigned>(page.Y),
                               static_cast<unsigned>(width), static_cast<unsigned>(height)});
    page.X += width + 1;
    page.RowHeight = std::max(page.RowHeight, height);
    page.Dirty = true;
    return image;
}

void Font::QueueUpload(UploadBatch& batch) {
    for (auto& page : pages_) {
        if (page.Dirty) {
            batch.Add(std::as_bytes(std::span{page.Pixels}), *page.Atlas);
            page.Dirty = false;
        }
    }
}

} // namespace slop
