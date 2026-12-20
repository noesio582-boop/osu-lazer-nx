#include "ui/FontManager.hpp"
#include "core/Logger.hpp"

#include <switch.h>

namespace osu::ui {

namespace {
constexpr int kSizes[static_cast<int>(FontSize::Count)] = {14, 18, 22, 28, 36, 56};
} // namespace

bool FontManager::init(SDL_Renderer* renderer) {
    m_renderer = renderer;

    // Load bundled Exo2 font (official osu!lazer aesthetic)
    for (int i = 0; i < static_cast<int>(FontSize::Count); ++i) {
        TTF_Font* normal = TTF_OpenFont("romfs:/fonts/Exo2.ttf", kSizes[i]);
        TTF_Font* bold = TTF_OpenFont("romfs:/fonts/Exo2.ttf", kSizes[i]);
        if (bold) TTF_SetFontStyle(bold, TTF_STYLE_BOLD);
        m_fonts[i][0] = normal;
        m_fonts[i][1] = bold ? bold : normal;
        if (!normal) {
            core::Logger::error("Failed to open Exo2.ttf size %d: %s", kSizes[i], TTF_GetError());
        }
    }

    // Attempt Switch shared system font as fallback for CJK/extended glyphs
    Result rc = plInitialize(PlServiceType_User);
    if (R_SUCCEEDED(rc)) {
        m_plInitialized = true;
        PlFontData fontData{};
        rc = plGetSharedFontByType(&fontData, PlSharedFontType_Standard);
        if (R_SUCCEEDED(rc) && fontData.address && fontData.size > 0) {
            m_sharedFontMem = fontData.address;
            m_sharedFontSize = fontData.size;
            for (int i = 0; i < static_cast<int>(FontSize::Count); ++i) {
                SDL_RWops* rw = SDL_RWFromConstMem(m_sharedFontMem, static_cast<int>(m_sharedFontSize));
                if (rw) {
                    m_sharedFonts[i] = TTF_OpenFontRW(rw, 1, kSizes[i]);
                }
            }
            core::Logger::info("Switch shared standard font loaded (%u bytes).", m_sharedFontSize);
        } else {
            core::Logger::warn("plGetSharedFontByType unavailable (rc=0x%x); using Exo2.ttf only.", rc);
        }
    } else {
        core::Logger::warn("plInitialize unavailable (rc=0x%x); using Exo2.ttf only.", rc);
    }

    return m_fonts[static_cast<int>(FontSize::Body)][0] != nullptr;
}

void FontManager::clearCache() {
    for (auto& [k, v] : m_cache) {
        if (v.tex) SDL_DestroyTexture(v.tex);
    }
    m_cache.clear();
}

void FontManager::shutdown() {
    clearCache();
    for (int i = 0; i < static_cast<int>(FontSize::Count); ++i) {
        if (m_fonts[i][1] && m_fonts[i][1] != m_fonts[i][0]) {
            TTF_CloseFont(m_fonts[i][1]);
        }
        if (m_fonts[i][0]) {
            TTF_CloseFont(m_fonts[i][0]);
        }
        m_fonts[i][0] = nullptr;
        m_fonts[i][1] = nullptr;
        if (m_sharedFonts[i]) {
            TTF_CloseFont(m_sharedFonts[i]);
            m_sharedFonts[i] = nullptr;
        }
    }
    if (m_plInitialized) {
        plExit();
        m_plInitialized = false;
    }
}

TTF_Font* FontManager::getFont(FontSize size, bool bold) const {
    int i = static_cast<int>(size);
    return m_fonts[i][bold ? 1 : 0];
}

FontManager::CachedTex& FontManager::getOrCreate(const std::string& text, FontSize size, bool bold) {
    std::string key;
    key.reserve(text.size() + 4);
    key.push_back(static_cast<char>('0' + static_cast<int>(size)));
    key.push_back(bold ? 'B' : 'R');
    key.push_back('|');
    key += text;

    auto it = m_cache.find(key);
    if (it != m_cache.end()) {
        return it->second;
    }

    if (m_cache.size() >= kMaxCacheEntries) {
        clearCache();
    }

    CachedTex entry{};
    TTF_Font* font = getFont(size, bold);
    if (!font) font = m_sharedFonts[static_cast<int>(size)];

    // If text contains non-ASCII CJK characters (> 0x2000), prefer Switch shared font if present
    bool hasWide = false;
    for (unsigned char c : text) {
        if (c >= 0xE0) { hasWide = true; break; }
    }
    if (hasWide && m_sharedFonts[static_cast<int>(size)]) {
        font = m_sharedFonts[static_cast<int>(size)];
    }

    if (font && !text.empty()) {
        SDL_Color white{255, 255, 255, 255};
        SDL_Surface* surf = TTF_RenderUTF8_Blended(font, text.c_str(), white);
        if (surf) {
            entry.tex = SDL_CreateTextureFromSurface(m_renderer, surf);
            entry.w = surf->w;
            entry.h = surf->h;
            SDL_FreeSurface(surf);
            if (entry.tex) {
                SDL_SetTextureBlendMode(entry.tex, SDL_BLENDMODE_BLEND);
            }
        }
    }

    auto [ins, _] = m_cache.emplace(std::move(key), entry);
    return ins->second;
}

int FontManager::measureWidth(const std::string& text, FontSize size, bool bold) {
    if (text.empty()) return 0;
    return getOrCreate(text, size, bold).w;
}

int FontManager::lineHeight(FontSize size, bool bold) const {
    TTF_Font* f = getFont(size, bold);
    return f ? TTF_FontHeight(f) : kSizes[static_cast<int>(size)];
}

void FontManager::drawText(const std::string& text, float x, float y, FontSize size, SDL_Color color, bool bold) {
    if (text.empty() || color.a == 0) return;
    CachedTex& ct = getOrCreate(text, size, bold);
    if (!ct.tex) return;
    SDL_SetTextureColorMod(ct.tex, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(ct.tex, color.a);
    SDL_Rect dst{static_cast<int>(x), static_cast<int>(y), ct.w, ct.h};
    SDL_RenderCopy(m_renderer, ct.tex, nullptr, &dst);
}

void FontManager::drawTextCentered(const std::string& text, float cx, float cy, FontSize size, SDL_Color color, bool bold) {
    if (text.empty() || color.a == 0) return;
    CachedTex& ct = getOrCreate(text, size, bold);
    if (!ct.tex) return;
    SDL_SetTextureColorMod(ct.tex, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(ct.tex, color.a);
    SDL_Rect dst{static_cast<int>(cx - ct.w * 0.5f), static_cast<int>(cy - ct.h * 0.5f), ct.w, ct.h};
    SDL_RenderCopy(m_renderer, ct.tex, nullptr, &dst);
}

void FontManager::drawTextRight(const std::string& text, float rightX, float y, FontSize size, SDL_Color color, bool bold) {
    if (text.empty() || color.a == 0) return;
    CachedTex& ct = getOrCreate(text, size, bold);
    if (!ct.tex) return;
    SDL_SetTextureColorMod(ct.tex, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(ct.tex, color.a);
    SDL_Rect dst{static_cast<int>(rightX - ct.w), static_cast<int>(y), ct.w, ct.h};
    SDL_RenderCopy(m_renderer, ct.tex, nullptr, &dst);
}

void FontManager::drawTextClipped(const std::string& text, float x, float y, float maxW, FontSize size, SDL_Color color, bool bold) {
    if (text.empty() || maxW <= 4.0f) return;
    std::string shown = text;
    if (measureWidth(shown, size, bold) > maxW) {
        while (shown.size() > 3 && measureWidth(shown + "...", size, bold) > maxW) {
            // Trim UTF-8 continuation bytes safely
            shown.pop_back();
            while (!shown.empty() && (static_cast<unsigned char>(shown.back()) & 0xC0) == 0x80) {
                shown.pop_back();
            }
        }
        shown += "...";
    }
    drawText(shown, x, y, size, color, bold);
}

} // namespace osu::ui
