#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <switch.h>

#include "audio/AudioEngine.hpp"
#include "beatmap/BeatmapImporter.hpp"
#include "beatmap/BeatmapLibrary.hpp"
#include "core/Config.hpp"
#include "core/Localization.hpp"
#include "core/Logger.hpp"
#include "core/OsuColour.hpp"
#include "core/ScoreStore.hpp"
#include "core/SkinManager.hpp"
#include "gameplay/GameplayScreen.hpp"
#include "gameplay/ResultsScreen.hpp"
#include "input/InputManager.hpp"
#include "ui/FontManager.hpp"
#include "ui/MainMenuScreen.hpp"
#include "ui/OsuDraw.hpp"
#include "ui/SettingsOverlay.hpp"
#include "ui/SongSelectScreen.hpp"
#include "ui/Toolbar.hpp"

namespace {
enum class AppScreen {
    MainMenu,
    SongSelect,
    Gameplay,
    Results
};
} // namespace

int main(int /*argc*/, char* /*argv*/[]) {
    Result romfsRc = romfsInit();
    std::srand(static_cast<unsigned int>(time(nullptr)));

    osu::core::Logger::init("sdmc:/switch/osu-lazer-nx/debug.log");
    osu::core::Logger::info("=== osu!lazer NX booting ===");
    osu::core::Logger::info("romfsInit rc=0x%x", romfsRc);

    osu::core::Localization::initFromConsole();

    osu::core::Config config;
    config.load();
    osu::core::Localization::applySetting(config.language);
    osu::core::ScoreStore scores;
    scores.load();

    // Do NOT pass SDL_INIT_JOYSTICK; libnx handles all Switch buttons, sticks, SixAxis, and touch.
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0) {
        osu::core::Logger::error("SDL_Init failed: %s", SDL_GetError());
        osu::core::Logger::close();
        romfsExit();
        return -1;
    }

    // 1280x720 guarantees 1:1 coordinate mapping with Switch HidTouchScreenState.
    SDL_Window* window = SDL_CreateWindow("osu!lazer NX",
                                          SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          1280, 720, 0);
    if (!window) {
        osu::core::Logger::error("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        osu::core::Logger::close();
        romfsExit();
        return -1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        osu::core::Logger::error("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        osu::core::Logger::close();
        romfsExit();
        return -1;
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    osu::core::Logger::info("SDL2 1280x720 renderer initialized.");

    if (TTF_Init() < 0) {
        osu::core::Logger::error("TTF_Init failed: %s", TTF_GetError());
    }
    int imgFlags = IMG_INIT_PNG | IMG_INIT_JPG;
    IMG_Init(imgFlags);

    osu::ui::FontManager fonts;
    fonts.init(renderer);

    osu::ui::SharedAssets assets;
    assets.load(renderer);

    osu::audio::AudioEngine audio;
    audio.init(config);

    osu::input::InputManager input;
    input.init();

    // Auto-import beatmaps from sdmc:/osumaps and skins from sdmc:/osuskins (deleting imported sources on success)
    osu::beatmap::BeatmapLibrary library;
    osu::core::SkinManager skins;
    osu::ui::ToastManager toasts;

    auto runSkinImport = [&](bool showEmptyToast) {
        auto sres = skins.importFromDirectories(
            osu::core::Config::kSkinsInboxDir,
            osu::core::Config::kInboxDir,
            osu::core::Config::kSkinsDir);
        int totalSkins = sres.importedOsk + sres.importedFolders;
        skins.scan(osu::core::Config::kSkinsDir);
        if (totalSkins > 0) {
            char msg[128];
            snprintf(msg, sizeof(msg), osu::core::L("Skins importadas: %d  |  Borradas: %d", "Skins imported: %d  |  Deleted: %d"),
                     totalSkins, sres.deletedItems);
            toasts.push(osu::core::L("Skins importadas", "Skins imported"), msg, osu::core::OsuColour::purpleLight(), 5.0f);
            audio.playSfx(osu::audio::Sfx::CheckOn);
        } else if (showEmptyToast) {
            toasts.push(osu::core::L("Sin skins nuevas", "No new skins"),
                        osu::core::L("Coloca archivos .osk en sdmc:/osuskins/", "Place .osk files in sdmc:/osuskins/"),
                        osu::core::OsuColour::blueLight(), 3.5f);
        }
    };

    auto runSdImport = [&](bool showEmptyToast) {
        runSkinImport(false);
        auto res = osu::beatmap::BeatmapImporter::importFromDirectory(
            osu::core::Config::kInboxDir,
            osu::core::Config::kSongsDir);
        int totalImported = res.importedOsz + res.importedFolders;
        if (totalImported > 0) {
            char msg[128];
            snprintf(msg, sizeof(msg), osu::core::L("Importados: %d  |  Borrados de osumaps: %d",
                                                    "Imported: %d  |  Deleted from osumaps: %d"),
                     totalImported, res.deletedItems);
            toasts.push(osu::core::L("Mapas importados desde SD", "Maps imported from SD"), msg, osu::core::OsuColour::lime(), 5.0f);
            audio.playSfx(osu::audio::Sfx::CheckOn);
        } else if (res.failedItems > 0) {
            char msg[128];
            snprintf(msg, sizeof(msg), osu::core::L("%d archivo(s) fallaron y se conservaron.",
                                                    "%d file(s) failed and were kept intact."), res.failedItems);
            toasts.push(osu::core::L("Error al importar", "Import error"), msg, osu::core::OsuColour::redLight(), 5.0f);
            audio.playSfx(osu::audio::Sfx::Error);
        } else if (showEmptyToast) {
            toasts.push(osu::core::L("Sin mapas nuevos", "No new maps"),
                        osu::core::L("Coloca archivos .osz en sdmc:/osumaps/", "Place .osz files in sdmc:/osumaps/"),
                        osu::core::OsuColour::blueLight(), 3.5f);
        }
        osu::beatmap::BeatmapImporter::ensureStarterBeatmaps(osu::core::Config::kSongsDir);
        library.scan(osu::core::Config::kSongsDir);
    };

    runSdImport(false);
    skins.apply(config.activeSkin, renderer, audio);

    osu::ui::TrianglesBackground triangles;
    osu::ui::Toolbar toolbar;
    osu::ui::MainMenuScreen mainMenu;
    osu::ui::SongSelectScreen songSelect;
    osu::ui::SettingsOverlay settings;
    osu::gameplay::GameplayScreen gameplay;
    osu::gameplay::ResultsScreen results;

    osu::beatmap::ModeFilter modeFilter = osu::beatmap::ModeFilter::All;
    AppScreen screen = AppScreen::MainMenu;
    osu::beatmap::BeatmapSummary activeSummary;
    songSelect.refresh(library, modeFilter, audio);

    // Start menu music from first library map or welcome
    if (!library.all().empty() && !library.all()[0].audioPath.empty()) {
        double psec = (library.all()[0].previewTimeMs > 0) ? library.all()[0].previewTimeMs / 1000.0 : 0.0;
        audio.playMusic(library.all()[0].audioPath, psec, true);
    }

    uint64_t lastCounter = SDL_GetPerformanceCounter();
    const double invFreq = 1.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    float fpsSmooth = 60.0f;
    bool running = true;
    int frameCount = 0;

    osu::core::Logger::info("Entering main loop with %zu beatmaps.", library.count());

    while (running && appletMainLoop()) {
        ++frameCount;
        uint64_t nowCounter = SDL_GetPerformanceCounter();
        float dt = static_cast<float>((nowCounter - lastCounter) * invFreq);
        lastCounter = nowCounter;
        dt = std::clamp(dt, 0.001f, 0.05f);
        if (dt > 0.0f) {
            fpsSmooth += ((1.0f / dt) - fpsSmooth) * 0.1f;
        }

        if (!input.update(dt, config, screen == AppScreen::Gameplay && !gameplay.isPaused() && !settings.isOpen())) {
            running = false;
            break;
        }

        triangles.update(dt, screen == AppScreen::MainMenu ? 1.0f : 0.65f);
        toasts.update(dt);

        // Snapshot whether Settings was already open BEFORE processing global shortcuts,
        // so pressing Minus to open Settings never gets immediately consumed to close it in the same frame!
        bool settingsWasOpen = settings.isOpen();

        // Global shortcuts (when not inside gameplay and Settings was not open)
        if (screen != AppScreen::Gameplay && !settingsWasOpen) {
            if (input.buttonsDown() & HidNpadButton_Minus) {
                settings.open(osu::ui::SettingsTab::Gyro, &audio);
            } else if (screen == AppScreen::MainMenu && (input.buttonsDown() & HidNpadButton_Plus)) {
                running = false;
                break;
            }
        }

        // Update Settings drawer overlay (only handle input if it was already open; always animate slide)
        if (settingsWasOpen) {
            auto sAct = settings.update(dt, input, config, skins, audio, library.count());
            if (sAct.requestMapImport) {
                runSdImport(true);
                songSelect.refresh(library, modeFilter, audio);
            }
            if (sAct.requestSkinImport) {
                runSkinImport(true);
            }
            if (!sAct.applySkinName.empty()) {
                if (skins.apply(sAct.applySkinName, renderer, audio)) {
                    config.activeSkin = skins.activeSkin();
                    config.save();
                    toasts.push(osu::core::L("Skin aplicada", "Skin applied"), config.activeSkin, osu::core::OsuColour::pink(), 3.0f);
                }
            }
        } else {
            settings.updateAnimation(dt);
        }

        // Block underlying screens whenever Settings is open or just opened/closed this frame
        bool blocked = settingsWasOpen || settings.isOpen();
        if (screen == AppScreen::MainMenu) {
            auto act = mainMenu.update(dt, input, audio, blocked);
            if (act == osu::ui::MainMenuAction::Play) {
                screen = AppScreen::SongSelect;
                songSelect.refresh(library, modeFilter, audio);
            } else if (act == osu::ui::MainMenuAction::ImportSd) {
                runSdImport(true);
                songSelect.refresh(library, modeFilter, audio);
            } else if (act == osu::ui::MainMenuAction::OpenSettings) {
                settings.open(osu::ui::SettingsTab::Gyro, &audio);
            } else if (act == osu::ui::MainMenuAction::Exit) {
                running = false;
            }
        } else if (screen == AppScreen::SongSelect) {
            auto act = songSelect.update(dt, input, library, audio, blocked);
            if (act == osu::ui::SongSelectAction::Back) {
                screen = AppScreen::MainMenu;
                mainMenu.onEnter();
            } else if (act == osu::ui::SongSelectAction::CycleMode) {
                if (modeFilter == osu::beatmap::ModeFilter::All) modeFilter = osu::beatmap::ModeFilter::Standard;
                else if (modeFilter == osu::beatmap::ModeFilter::Standard) modeFilter = osu::beatmap::ModeFilter::Mania;
                else modeFilter = osu::beatmap::ModeFilter::All;
                songSelect.setFilter(modeFilter, library, audio);
            } else if (act == osu::ui::SongSelectAction::ImportSd) {
                runSdImport(true);
                songSelect.refresh(library, modeFilter, audio);
            } else if (act == osu::ui::SongSelectAction::OpenSettings) {
                settings.open(osu::ui::SettingsTab::Gyro, &audio);
            } else if (act == osu::ui::SongSelectAction::PlaySelected) {
                const auto* sel = songSelect.selectedSummary(library);
                if (sel) {
                    activeSummary = *sel;
                    if (gameplay.start(renderer, activeSummary, config, audio)) {
                        screen = AppScreen::Gameplay;
                    } else {
                        toasts.push("Error al cargar mapa", sel->title, osu::core::OsuColour::redLight(), 4.0f);
                    }
                }
            }
        } else if (screen == AppScreen::Gameplay) {
            auto act = gameplay.update(dt, input, config, audio, blocked);
            if (act == osu::gameplay::GameplayAction::OpenSettings) {
                settings.open(activeSummary.mode == osu::beatmap::GameMode::Mania
                                  ? osu::ui::SettingsTab::Mania
                                  : osu::ui::SettingsTab::Gyro,
                              &audio);
            } else if (act == osu::gameplay::GameplayAction::Retry) {
                gameplay.start(renderer, activeSummary, config, audio);
            } else if (act == osu::gameplay::GameplayAction::ExitToSelect) {
                screen = AppScreen::SongSelect;
                songSelect.refresh(library, modeFilter, audio);
            } else if (act == osu::gameplay::GameplayAction::Finished) {
                results.setResults(activeSummary, gameplay.result(), scores, audio);
                screen = AppScreen::Results;
            }
        } else if (screen == AppScreen::Results) {
            if (!blocked) {
                auto act = results.update(dt, input, audio);
                if (act == osu::gameplay::ResultsAction::Retry) {
                    if (gameplay.start(renderer, activeSummary, config, audio)) {
                        screen = AppScreen::Gameplay;
                    }
                } else if (act == osu::gameplay::ResultsAction::BackToSelect) {
                    screen = AppScreen::SongSelect;
                    songSelect.refresh(library, modeFilter, audio);
                }
            }
        }

        // Render frame
        SDL_SetRenderDrawColor(renderer, 16, 12, 22, 255);
        SDL_RenderClear(renderer);

        if (screen == AppScreen::MainMenu) {
            mainMenu.render(renderer, fonts, assets, triangles, input, library.count(), config.gyroEnabled, config.gyroSensitivity);
        } else if (screen == AppScreen::SongSelect) {
            songSelect.render(renderer, fonts, assets, triangles, library, scores, modeFilter);
        } else if (screen == AppScreen::Gameplay) {
            gameplay.render(renderer, fonts, assets, skins, input, config, audio);
        } else if (screen == AppScreen::Results) {
            results.render(renderer, fonts, assets, triangles);
        }

        // Top official osu!lazer Toolbar on non-gameplay screens
        if (screen != AppScreen::Gameplay) {
            std::string npTitle;
            if (const auto* sel = songSelect.selectedSummary(library)) {
                npTitle = sel->artist + " - " + sel->title;
            }
            auto tbAct = toolbar.updateAndRender(renderer, fonts, assets, input, modeFilter,
                                                 settings.isOpen(), audio.isMusicPlaying(),
                                                 npTitle, config.showFps, fpsSmooth);
            if (tbAct == osu::ui::ToolbarAction::ToggleSettings) {
                settings.toggle(config, &audio);
            } else if (tbAct == osu::ui::ToolbarAction::SelectStandard) {
                modeFilter = osu::beatmap::ModeFilter::Standard;
                songSelect.setFilter(modeFilter, library, audio);
                audio.playSfx(osu::audio::Sfx::UiSelect);
            } else if (tbAct == osu::ui::ToolbarAction::SelectMania) {
                modeFilter = osu::beatmap::ModeFilter::Mania;
                songSelect.setFilter(modeFilter, library, audio);
                audio.playSfx(osu::audio::Sfx::UiSelect);
            } else if (tbAct == osu::ui::ToolbarAction::ImportSd) {
                runSdImport(true);
                songSelect.refresh(library, modeFilter, audio);
            } else if (tbAct == osu::ui::ToolbarAction::ToggleMusic) {
                if (audio.isMusicPlaying()) audio.pauseMusic();
                else audio.resumeMusic();
            }
        }

        // Settings Drawer Overlay (above toolbar/screens)
        settings.render(renderer, fonts, assets, input, config, skins, library.count());

        // Notifications
        toasts.render(renderer, fonts);

        // Render osu!lazer cursor + trail (hide cursor during Mania gameplay unless paused/settings open)
        bool hideCursor = (screen == AppScreen::Gameplay &&
                           activeSummary.mode == osu::beatmap::GameMode::Mania &&
                           !gameplay.isPaused() &&
                           !settings.isOpen());
        if (!hideCursor) {
            SDL_Texture* curTex = skins.cursor() ? skins.cursor() : assets.cursor;
            SDL_Texture* trTex  = skins.cursorTrail() ? skins.cursorTrail() : assets.cursorTrail;
            osu::ui::OsuDraw::drawCursor(renderer, input, curTex, trTex, config.cursorScale);
        }

        SDL_RenderPresent(renderer);
    }
    osu::core::Logger::info("Exited main loop after %d frames (running=%d).", frameCount, running ? 1 : 0);

    config.save();
    results.shutdown();
    gameplay.shutdown();
    songSelect.shutdown();
    skins.shutdown();
    input.shutdown();
    audio.shutdown();
    assets.destroy();
    fonts.shutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    IMG_Quit();
    TTF_Quit();
    SDL_Quit();
    osu::core::Logger::close();
    romfsExit();
    return 0;
}
