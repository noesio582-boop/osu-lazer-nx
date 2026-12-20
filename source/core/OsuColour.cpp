#include "core/OsuColour.hpp"

#include <algorithm>
#include <cmath>

namespace osu::core {

int OsuColour::schemeHue(OverlayColourScheme scheme) {
    switch (scheme) {
        case OverlayColourScheme::Red:        return 0;
        case OverlayColourScheme::Orange:     return 45;
        case OverlayColourScheme::Lime:       return 90;
        case OverlayColourScheme::Green:      return 125;
        case OverlayColourScheme::Aquamarine: return 160;
        case OverlayColourScheme::Blue:       return 200;
        case OverlayColourScheme::Purple:     return 255;
        case OverlayColourScheme::Plum:       return 320;
        case OverlayColourScheme::Pink:       return 333;
    }
    return 333;
}

OverlayColourProvider::OverlayColourProvider(OverlayColourScheme scheme)
    : m_hue(OsuColour::schemeHue(scheme)) {}

OverlayColourProvider::OverlayColourProvider(int hue)
    : m_hue(hue) {}

void OverlayColourProvider::setScheme(OverlayColourScheme scheme) {
    m_hue = OsuColour::schemeHue(scheme);
}

SDL_Color OverlayColourProvider::getColour(float s, float l) const {
    return OsuColour::fromHSL(static_cast<float>(m_hue) / 360.0f, s, l, 255);
}

SDL_Color OverlayColourProvider::colour0() const     { return getColour(1.0f, 0.8f); }
SDL_Color OverlayColourProvider::colour1() const     { return getColour(1.0f, 0.7f); }
SDL_Color OverlayColourProvider::colour2() const     { return getColour(0.8f, 0.6f); }
SDL_Color OverlayColourProvider::colour3() const     { return getColour(0.6f, 0.5f); }
SDL_Color OverlayColourProvider::colour4() const     { return getColour(0.4f, 0.3f); }
SDL_Color OverlayColourProvider::highlight1() const  { return getColour(1.0f, 0.7f); }
SDL_Color OverlayColourProvider::highlight2() const  { return getColour(0.5f, 0.45f); }
SDL_Color OverlayColourProvider::content1() const    { return getColour(0.4f, 1.0f); }
SDL_Color OverlayColourProvider::content2() const    { return getColour(0.4f, 0.9f); }
SDL_Color OverlayColourProvider::light1() const      { return getColour(0.4f, 0.8f); }
SDL_Color OverlayColourProvider::light2() const      { return getColour(0.4f, 0.75f); }
SDL_Color OverlayColourProvider::light3() const      { return getColour(0.4f, 0.7f); }
SDL_Color OverlayColourProvider::light4() const      { return getColour(0.4f, 0.5f); }
SDL_Color OverlayColourProvider::dark1() const       { return getColour(0.2f, 0.35f); }
SDL_Color OverlayColourProvider::dark2() const       { return getColour(0.2f, 0.3f); }
SDL_Color OverlayColourProvider::dark3() const       { return getColour(0.2f, 0.25f); }
SDL_Color OverlayColourProvider::dark4() const       { return getColour(0.2f, 0.2f); }
SDL_Color OverlayColourProvider::dark5() const       { return getColour(0.2f, 0.15f); }
SDL_Color OverlayColourProvider::dark6() const       { return getColour(0.2f, 0.1f); }
SDL_Color OverlayColourProvider::foreground1() const { return getColour(0.1f, 0.6f); }
SDL_Color OverlayColourProvider::background1() const { return getColour(0.1f, 0.4f); }
SDL_Color OverlayColourProvider::background2() const { return getColour(0.1f, 0.3f); }
SDL_Color OverlayColourProvider::background3() const { return getColour(0.1f, 0.25f); }
SDL_Color OverlayColourProvider::background4() const { return getColour(0.1f, 0.2f); }
SDL_Color OverlayColourProvider::background5() const { return getColour(0.1f, 0.15f); }
SDL_Color OverlayColourProvider::background6() const { return getColour(0.1f, 0.1f); }

namespace OsuColour {

SDL_Color fromHex(uint32_t rgb, uint8_t a) {
    return {
        static_cast<uint8_t>((rgb >> 16) & 0xFF),
        static_cast<uint8_t>((rgb >> 8) & 0xFF),
        static_cast<uint8_t>(rgb & 0xFF),
        a
    };
}

static float hue2rgb(float p, float q, float t) {
    if (t < 0.0f) t += 1.0f;
    if (t > 1.0f) t -= 1.0f;
    if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
    if (t < 1.0f / 2.0f) return q;
    if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
    return p;
}

SDL_Color fromHSL(float h01, float s, float l, uint8_t a) {
    h01 = h01 - std::floor(h01);
    s = std::clamp(s, 0.0f, 1.0f);
    l = std::clamp(l, 0.0f, 1.0f);

    float r, g, b;
    if (s == 0.0f) {
        r = g = b = l;
    } else {
        float q = l < 0.5f ? l * (1.0f + s) : l + s - l * s;
        float p = 2.0f * l - q;
        r = hue2rgb(p, q, h01 + 1.0f / 3.0f);
        g = hue2rgb(p, q, h01);
        b = hue2rgb(p, q, h01 - 1.0f / 3.0f);
    }
    return {
        static_cast<uint8_t>(std::clamp(std::lround(r * 255.0f), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(std::lround(g * 255.0f), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(std::lround(b * 255.0f), 0L, 255L)),
        a
    };
}

SDL_Color withAlpha(SDL_Color c, uint8_t a) {
    c.a = a;
    return c;
}

SDL_Color lerp(SDL_Color a, SDL_Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return {
        static_cast<uint8_t>(a.r + (b.r - a.r) * t),
        static_cast<uint8_t>(a.g + (b.g - a.g) * t),
        static_cast<uint8_t>(a.b + (b.b - a.b) * t),
        static_cast<uint8_t>(a.a + (b.a - a.a) * t)
    };
}

SDL_Color gray(float amt, uint8_t a) {
    uint8_t v = static_cast<uint8_t>(std::clamp(amt, 0.0f, 1.0f) * 255.0f);
    return {v, v, v, a};
}

namespace {
struct GradientStop {
    float pos;
    uint32_t hex;
};

// Exact 13-stop STAR_DIFFICULTY_SPECTRUM from ppy/osu OsuColour.cs
constexpr GradientStop kStarSpectrum[] = {
    {0.10f, 0xaaaaaa},
    {0.10f, 0x4290fb},
    {1.25f, 0x4fc0ff},
    {2.00f, 0x4fffd5},
    {2.50f, 0x7cff4f},
    {3.30f, 0xf6f05c},
    {4.20f, 0xff8068},
    {4.90f, 0xff4e6f},
    {5.80f, 0xc645b8},
    {6.70f, 0x6563de},
    {7.70f, 0x18158e},
    {9.00f, 0x000000},
    {10.0f, 0x000000},
};

constexpr GradientStop kStarTextSpectrum[] = {
    {9.0f,  0xf6f05c},
    {9.9f,  0xff8068},
    {10.6f, 0xff4e6f},
    {11.5f, 0xc645b8},
    {12.4f, 0x6563de},
};

template <size_t N>
SDL_Color sampleGradient(const GradientStop (&stops)[N], float value) {
    if (value <= stops[0].pos) return fromHex(stops[0].hex);
    if (value >= stops[N - 1].pos) return fromHex(stops[N - 1].hex);

    for (size_t i = 0; i + 1 < N; ++i) {
        if (value <= stops[i + 1].pos) {
            float span = stops[i + 1].pos - stops[i].pos;
            float t = (span <= 0.0001f) ? 1.0f : (value - stops[i].pos) / span;
            return lerp(fromHex(stops[i].hex), fromHex(stops[i + 1].hex), t);
        }
    }
    return fromHex(stops[N - 1].hex);
}
} // namespace

SDL_Color forStarDifficulty(double stars) {
    float v = static_cast<float>(std::round(stars * 100.0) / 100.0);
    return sampleGradient(kStarSpectrum, v);
}

SDL_Color forStarDifficultyText(double stars) {
    if (stars < 6.5) return {0, 0, 0, 191};
    if (stars < 9.0) return orange1();
    float v = static_cast<float>(std::round(stars * 100.0) / 100.0);
    return sampleGradient(kStarTextSpectrum, v);
}

SDL_Color forRank(ScoreRank rank) {
    switch (rank) {
        case ScoreRank::XH:
        case ScoreRank::X:  return fromHex(0xde31ae);
        case ScoreRank::SH:
        case ScoreRank::S:  return fromHex(0x02b5c3);
        case ScoreRank::A:  return fromHex(0x88da20);
        case ScoreRank::B:  return fromHex(0xe3b130);
        case ScoreRank::C:  return fromHex(0xff8e5d);
        case ScoreRank::D:  return fromHex(0xff5a5a);
        case ScoreRank::F:  return fromHex(0x3f3f3f);
    }
    return fromHex(0x3f3f3f);
}

const char* rankString(ScoreRank rank) {
    switch (rank) {
        case ScoreRank::XH: return "SS+";
        case ScoreRank::X:  return "SS";
        case ScoreRank::SH: return "S+";
        case ScoreRank::S:  return "S";
        case ScoreRank::A:  return "A";
        case ScoreRank::B:  return "B";
        case ScoreRank::C:  return "C";
        case ScoreRank::D:  return "D";
        case ScoreRank::F:  return "F";
    }
    return "D";
}

SDL_Color forHitResult(HitResult result) {
    switch (result) {
        case HitResult::IgnoreMiss: return gray(0.5f);
        case HitResult::Miss:       return red();
        case HitResult::Meh:        return yellow();
        case HitResult::Ok:         return green();
        case HitResult::Good:       return greenLight();
        case HitResult::Great:      return blue();
        case HitResult::Perfect:    return blueLight();
        case HitResult::None:       return white();
    }
    return white();
}

} // namespace OsuColour

} // namespace osu::core
