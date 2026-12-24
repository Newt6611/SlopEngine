#pragma once

#include "engine/assets/sprite.h"

#include <filesystem>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

struct stbtt_fontinfo;

namespace slop {

class Device;
class UploadBatch;

struct Glyph {
    Sprite Image;
    glm::vec2 Offset;
    float Advance;
};

struct TextLine {
    std::string_view Text;
    float Width;
};

class Font final {
public:
    Font(Device& device, const std::filesystem::path& path, int pixel_height);
    ~Font();
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    // Borrow fonts in priority order. Each must outlive this font's use.
    void AddFallback(Font& font);
    void Prewarm(std::string_view text);
    // Layout size includes trailing spaces and blank lines. No atlas updates.
    [[nodiscard]] glm::vec2 MeasureText(std::string_view text, float scale = 1.0f,
                                        float max_width = 0.0f) const;
    // Consume one line without copying UTF-8 bytes. Widths are in canvas units.
    [[nodiscard]] TextLine NextLine(std::string_view& text, float scale, float max_width) const;
    [[nodiscard]] const Glyph& GetGlyph(char32_t codepoint);
    [[nodiscard]] float GetLineHeight() const { return line_height_; }
    void QueueUpload(UploadBatch& batch);

private:
    struct Page;
    struct GlyphSource {
        Font* Fallback;
        int Index;
    };
    [[nodiscard]] GlyphSource ResolveGlyph(char32_t codepoint) const;
    [[nodiscard]] float GlyphAdvance(int index) const;
    Sprite Rasterize(int index, int width, int height);

    Device& device_;
    // stb keeps pointers into the original font bytes.
    std::vector<unsigned char> bytes_;
    std::unique_ptr<stbtt_fontinfo> face_;
    float scale_;
    float ascent_;
    float line_height_;
    std::vector<Page> pages_;
    std::vector<Font*> fallbacks_;
    std::unordered_map<char32_t, Glyph> glyphs_;
};

} // namespace slop
