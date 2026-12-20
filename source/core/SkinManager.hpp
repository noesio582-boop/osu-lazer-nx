#pragma once

#include "audio/AudioEngine.hpp"

#include <SDL.h>
#include <array>
#include <string>
#include <vector>

namespace osu::core {

struct SkinImportResult {
    int importedOsk = 0;
    int importedFolders = 0;
    int deletedItems = 0;
    int failedItems = 0;
};

class SkinManager {
public:
    void shutdown();

    SkinImportResult importFromDirectories(const std::string& skinsInbox,
                                           const std::string& mapsInbox,
                                           const std::string& skinsDir);
    void scan(const std::string& skinsDir);
    bool apply(const std::string& skinName, SDL_Renderer* r, audio::AudioEngine& audio);

    const std::vector<std::string>& skins() const { return m_skins; }
    const std::string& activeSkin() const { return m_activeSkin; }

    SDL_Texture* cursor() const { return m_cursor; }
    SDL_Texture* cursorTrail() const { return m_cursorTrail; }
    SDL_Texture* hitCircle() const { return m_hitCircle; }
    SDL_Texture* hitCircleOverlay() const { return m_hitCircleOverlay; }
    SDL_Texture* approachCircle() const { return m_approachCircle; }
    SDL_Texture* spinnerCircle() const { return m_spinnerCircle; }
    SDL_Texture* maniaNote(int lane, int keyCount) const;
    SDL_Texture* maniaKey(int lane, int keyCount) const;
    SDL_Color comboColour(int idx) const;

private:
    void unloadTextures();
    void loadSkinIni(const std::string& folder);
    SDL_Texture* loadOptionalTex(SDL_Renderer* r, const std::string& folder, const char* baseName);

    std::string m_skinsDir = "sdmc:/switch/osu-lazer-nx/skins";
    std::vector<std::string> m_skins = {"Default"};
    std::string m_activeSkin = "Default";

    SDL_Texture* m_cursor = nullptr;
    SDL_Texture* m_cursorTrail = nullptr;
    SDL_Texture* m_hitCircle = nullptr;
    SDL_Texture* m_hitCircleOverlay = nullptr;
    SDL_Texture* m_approachCircle = nullptr;
    SDL_Texture* m_spinnerCircle = nullptr;
    SDL_Texture* m_maniaNote1 = nullptr;
    SDL_Texture* m_maniaNote2 = nullptr;
    SDL_Texture* m_maniaNoteS = nullptr;
    SDL_Texture* m_maniaKey1 = nullptr;
    SDL_Texture* m_maniaKey2 = nullptr;
    SDL_Texture* m_maniaKeyS = nullptr;

    std::vector<SDL_Color> m_comboColours;
};

} // namespace osu::core
