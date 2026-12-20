#pragma once

#include <SDL.h>
#include <cstdint>

namespace osu::core {

enum class OverlayColourScheme {
    Red,
    Orange,
    Lime,
    Green,
    Aquamarine,
    Blue,
    Purple,
    Plum,
    Pink
};

enum class ScoreRank {
    XH,
    X,
    SH,
    S,
    A,
    B,
    C,
    D,
    F
};

enum class HitResult {
    None,
    IgnoreMiss,
    Miss,
    Meh,      // 50
    Ok,       // 100
    Good,     // 200 (mania)
    Great,    // 300
    Perfect   // 300g / MAX (mania)
};

class OverlayColourProvider {
public:
    explicit OverlayColourProvider(OverlayColourScheme scheme);
    explicit OverlayColourProvider(int hue);

    int hue() const { return m_hue; }
    void setScheme(OverlayColourScheme scheme);
    void setHue(int hue) { m_hue = hue; }

    SDL_Color colour0() const;
    SDL_Color colour1() const;
    SDL_Color colour2() const;
    SDL_Color colour3() const;
    SDL_Color colour4() const;

    SDL_Color highlight1() const;
    SDL_Color highlight2() const;
    SDL_Color content1() const;
    SDL_Color content2() const;
    SDL_Color light1() const;
    SDL_Color light2() const;
    SDL_Color light3() const;
    SDL_Color light4() const;
    SDL_Color dark1() const;
    SDL_Color dark2() const;
    SDL_Color dark3() const;
    SDL_Color dark4() const;
    SDL_Color dark5() const;
    SDL_Color dark6() const;
    SDL_Color foreground1() const;
    SDL_Color background1() const;
    SDL_Color background2() const;
    SDL_Color background3() const;
    SDL_Color background4() const;
    SDL_Color background5() const;
    SDL_Color background6() const;

private:
    SDL_Color getColour(float s, float l) const;
    int m_hue;
};

namespace OsuColour {

int schemeHue(OverlayColourScheme scheme);
SDL_Color fromHex(uint32_t rgb, uint8_t a = 255);
SDL_Color fromHSL(float h01, float s, float l, uint8_t a = 255);
SDL_Color withAlpha(SDL_Color c, uint8_t a);
SDL_Color lerp(SDL_Color a, SDL_Color b, float t);
SDL_Color gray(float amt, uint8_t a = 255);

SDL_Color forStarDifficulty(double stars);
SDL_Color forStarDifficultyText(double stars);
SDL_Color forRank(ScoreRank rank);
SDL_Color forHitResult(HitResult result);
const char* rankString(ScoreRank rank);

// Official ppy/osu OsuColour palette constants
inline SDL_Color pink()       { return fromHex(0xff66aa); }
inline SDL_Color pinkLight()  { return fromHex(0xff99c7); }
inline SDL_Color pinkDark()   { return fromHex(0xcc5288); }
inline SDL_Color pinkDarker() { return fromHex(0x993d66); }
inline SDL_Color blue()       { return fromHex(0x66ccff); }
inline SDL_Color blueLight()  { return fromHex(0xaaeeff); }
inline SDL_Color blueDark()   { return fromHex(0x44aadd); }
inline SDL_Color blueDarker() { return fromHex(0x2288bb); }
inline SDL_Color purple()     { return fromHex(0x8866ee); }
inline SDL_Color purpleLight(){ return fromHex(0xb399ff); }
inline SDL_Color purpleDark() { return fromHex(0x6644cc); }
inline SDL_Color green()      { return fromHex(0x88b300); }
inline SDL_Color greenLight() { return fromHex(0xb3d944); }
inline SDL_Color yellow()     { return fromHex(0xffcc22); }
inline SDL_Color orange1()    { return fromHex(0xff9966); }
inline SDL_Color red()        { return fromHex(0xed1121); }
inline SDL_Color redLight()   { return fromHex(0xff5a5a); }
inline SDL_Color lime()       { return fromHex(0xb3ff66); }
inline SDL_Color white()      { return {255, 255, 255, 255}; }
inline SDL_Color black()      { return {0, 0, 0, 255}; }

} // namespace OsuColour

} // namespace osu::core
