#pragma once

#include <SDL.h>
#include <SDL_ttf.h>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace osu::ui {

enum class FontSize : int {
    Small = 0,   // 14
    Body = 1,    // 18
    Medium = 2,  // 22
    Large = 3,   // 28
    Title = 4,   // 36
    Display = 5, // 56
    Count = 6
};

class FontManager {
public:
    bool init(SDL_Renderer* renderer);
    void shutdown();

    int measureWidth(const std::string& text, FontSize size, bool bold = false);
    int lineHeight(FontSize size, bool bold = false) const;

    void drawText(const std::string& text, float x, float y, FontSize size, SDL_Color color, bool bold = false);
    void drawTextCentered(const std::string& text, float cx, float cy, FontSize size, SDL_Color color, bool bold = false);
    void drawTextRight(const std::string& text, float rightX, float y, FontSize size, SDL_Color color, bool bold = false);
    void drawTextClipped(const std::string& text, float x, float y, float maxW, FontSize size, SDL_Color color, bool bold = false);

private:
    struct CachedTex {
        SDL_Texture* tex = nullptr;
        int w = 0;
        int h = 0;
    };

    TTF_Font* getFont(FontSize size, bool bold) const;
    CachedTex& getOrCreate(const std::string& text, FontSize size, bool bold);
    void clearCache();

    SDL_Renderer* m_renderer = nullptr;
    TTF_Font* m_fonts[static_cast<int>(FontSize::Count)][2]{};
    TTF_Font* m_sharedFonts[static_cast<int>(FontSize::Count)]{};
    bool m_plInitialized = false;
    void* m_sharedFontMem = nullptr;
    uint32_t m_sharedFontSize = 0;
    std::unordered_map<std::string, CachedTex> m_cache;
    static constexpr size_t kMaxCacheEntries = 256;
};

} // namespace osu::ui
