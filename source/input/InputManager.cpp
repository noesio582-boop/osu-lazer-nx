#include "input/InputManager.hpp"
#include "core/Localization.hpp"
#include "core/Logger.hpp"

#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace osu::input {

namespace {
constexpr float kStickDeadzone = 0.15f;
constexpr float kGyroDeadzoneRev = 0.008f;
constexpr float kGyroBasePxPerRev = 2600.0f;
constexpr float kStickCursorSpeed = 760.0f;
constexpr float kDragThresholdPx = 14.0f;

float applyDeadzone(float v, float dz) {
    if (std::fabs(v) < dz) return 0.0f;
    float sign = (v < 0.0f) ? -1.0f : 1.0f;
    return sign * (std::fabs(v) - dz) / (1.0f - dz);
}
} // namespace

bool InputManager::init() {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&m_pad);
    padRepeaterInitialize(&m_navRepeater, 18, 5);
    hidInitializeTouchScreen();
    hidInitializeKeyboard();
    hidInitializeMouse();

    initSixAxis();

    for (auto& t : m_trail) {
        t.x = m_cursorX;
        t.y = m_cursorY;
        t.age = 1.0f;
    }

    core::Logger::info("InputManager initialized (libnx pad, touch, SixAxis).");
    return true;
}

void InputManager::initSixAxis() {
    std::memset(m_sixAxisValid, 0, sizeof(m_sixAxisValid));

    if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&m_sixAxisHandles[0], 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld))) {
        m_sixAxisValid[0] = true;
    }
    if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&m_sixAxisHandles[1], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey))) {
        m_sixAxisValid[1] = true;
    }
    if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&m_sixAxisHandles[2], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual))) {
        m_sixAxisValid[2] = true;
        m_sixAxisValid[3] = true;
    }
    if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&m_sixAxisHandles[4], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyLeft))) {
        m_sixAxisValid[4] = true;
    }
    if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&m_sixAxisHandles[5], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight))) {
        m_sixAxisValid[5] = true;
    }

    int started = 0;
    for (int i = 0; i < 6; ++i) {
        if (m_sixAxisValid[i]) {
            hidStartSixAxisSensor(m_sixAxisHandles[i]);
            hidSetGyroscopeZeroDriftMode(m_sixAxisHandles[i], HidGyroscopeZeroDriftMode_Tight);
            ++started;
        }
    }
    core::Logger::info("SixAxis handles started: %d / 6", started);
}

void InputManager::shutdown() {
    for (int i = 0; i < 6; ++i) {
        if (m_sixAxisValid[i]) {
            hidStopSixAxisSensor(m_sixAxisHandles[i]);
            m_sixAxisValid[i] = false;
        }
    }
}

void InputManager::setCursor(float x, float y) {
    m_cursorX = std::clamp(x, 0.0f, kScreenW - 1.0f);
    m_cursorY = std::clamp(y, 0.0f, kScreenH - 1.0f);
}

void InputManager::recenterCursor() {
    m_cursorX = kScreenW * 0.5f;
    m_cursorY = kScreenH * 0.5f;
    m_justRecentered = true;
    m_recenterFlash = 0.45f;
    for (auto& t : m_trail) {
        t.x = m_cursorX;
        t.y = m_cursorY;
        t.age = 1.0f;
    }
}

bool InputManager::update(float dt, const core::Config& cfg, bool isGameplay) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            return false;
        }
    }

    dt = std::clamp(dt, 0.0005f, 0.05f);
    m_justRecentered = false;
    if (m_recenterFlash > 0.0f) {
        m_recenterFlash = std::max(0.0f, m_recenterFlash - dt);
    }

    padUpdate(&m_pad);
    m_buttonsCur = padGetButtons(&m_pad);
    m_buttonsDown = padGetButtonsDown(&m_pad);
    m_buttonsUp = padGetButtonsUp(&m_pad);
    m_styleSet = padGetStyleSet(&m_pad);
    m_isHandheld = padIsHandheld(&m_pad);

    m_leftRaw = padGetStickPos(&m_pad, 0);
    m_rightRaw = padGetStickPos(&m_pad, 1);
    m_lx = std::clamp(static_cast<float>(m_leftRaw.x) / 32767.0f, -1.0f, 1.0f);
    m_ly = std::clamp(-static_cast<float>(m_leftRaw.y) / 32767.0f, -1.0f, 1.0f);
    m_rx = std::clamp(static_cast<float>(m_rightRaw.x) / 32767.0f, -1.0f, 1.0f);
    m_ry = std::clamp(-static_cast<float>(m_rightRaw.y) / 32767.0f, -1.0f, 1.0f);

    // Poll USB Keyboard
    m_kbPrev = m_kbCur;
    HidKeyboardState kbState{};
    if (hidGetKeyboardStates(&kbState, 1) > 0) {
        m_kbConnected = true;
        m_kbCur = kbState;
    } else {
        m_kbConnected = false;
    }

    // Combine D-Pad, Left Stick pseudo-buttons, and USB Keyboard arrows for UI navigation + auto-repeat
    uint64_t navMask = 0;
    if ((m_buttonsCur & (HidNpadButton_Left | HidNpadButton_StickLLeft)) || keyHeld(HidKeyboardKey_LeftArrow))
        navMask |= HidNpadButton_Left;
    if ((m_buttonsCur & (HidNpadButton_Right | HidNpadButton_StickLRight)) || keyHeld(HidKeyboardKey_RightArrow))
        navMask |= HidNpadButton_Right;
    if ((m_buttonsCur & (HidNpadButton_Up | HidNpadButton_StickLUp)) || keyHeld(HidKeyboardKey_UpArrow))
        navMask |= HidNpadButton_Up;
    if ((m_buttonsCur & (HidNpadButton_Down | HidNpadButton_StickLDown)) || keyHeld(HidKeyboardKey_DownArrow))
        navMask |= HidNpadButton_Down;
    padRepeaterUpdate(&m_navRepeater, navMask);
    uint64_t rawNavDown = 0;
    if ((m_buttonsDown & (HidNpadButton_Left | HidNpadButton_StickLLeft)) || keyDown(HidKeyboardKey_LeftArrow))
        rawNavDown |= HidNpadButton_Left;
    if ((m_buttonsDown & (HidNpadButton_Right | HidNpadButton_StickLRight)) || keyDown(HidKeyboardKey_RightArrow))
        rawNavDown |= HidNpadButton_Right;
    if ((m_buttonsDown & (HidNpadButton_Up | HidNpadButton_StickLUp)) || keyDown(HidKeyboardKey_UpArrow))
        rawNavDown |= HidNpadButton_Up;
    if ((m_buttonsDown & (HidNpadButton_Down | HidNpadButton_StickLDown)) || keyDown(HidKeyboardKey_DownArrow))
        rawNavDown |= HidNpadButton_Down;
    m_navDown = rawNavDown | padRepeaterGetButtons(&m_navRepeater);

    // Map convenient keyboard shortcuts to virtual button edges
    if (keyDown(HidKeyboardKey_Escape)) {
        m_buttonsDown |= isGameplay ? HidNpadButton_Plus : HidNpadButton_B;
        m_lastSource = InputSource::Keyboard;
    }
    if (!isGameplay) {
        if (keyDown(HidKeyboardKey_Return) || keyDown(HidKeyboardKey_Space)) {
            m_buttonsDown |= HidNpadButton_A;
            m_lastSource = InputSource::Keyboard;
        }
        if (keyDown(HidKeyboardKey_Backspace)) {
            m_buttonsDown |= HidNpadButton_B;
            m_lastSource = InputSource::Keyboard;
        }
        if (keyDown(HidKeyboardKey_Tab)) {
            m_buttonsDown |= HidNpadButton_Minus;
            m_lastSource = InputSource::Keyboard;
        }
        if (keyDown(HidKeyboardKey_F5)) {
            m_buttonsDown |= HidNpadButton_X;
            m_lastSource = InputSource::Keyboard;
        }
    }
    if (keyDown(HidKeyboardKey_LeftArrow) || keyDown(HidKeyboardKey_RightArrow) ||
        keyDown(HidKeyboardKey_UpArrow) || keyDown(HidKeyboardKey_DownArrow)) {
        m_lastSource = InputSource::Keyboard;
    }

    if ((m_buttonsDown & (HidNpadButton_Left | HidNpadButton_Right | HidNpadButton_Up | HidNpadButton_Down |
                          HidNpadButton_StickLLeft | HidNpadButton_StickLRight | HidNpadButton_StickLUp | HidNpadButton_StickLDown |
                          HidNpadButton_A | HidNpadButton_B | HidNpadButton_X | HidNpadButton_Y | HidNpadButton_L | HidNpadButton_R)) &&
        m_lastSource != InputSource::Keyboard) {
        m_lastSource = InputSource::Buttons;
    }

    float prevCursorX = m_cursorX;
    float prevCursorY = m_cursorY;

    // Update TouchScreen first so direct taps can override cursor cleanly
    updateTouch(dt);

    // Update SixAxis gyro motion
    updateGyro(dt, cfg, isGameplay);

    // Poll USB Mouse
    m_mouseWheelY = 0;
    m_mouseDeltaX = 0;
    m_mouseDeltaY = 0;
    HidMouseState msStates[4]{};
    size_t mCount = hidGetMouseStates(msStates, 4);
    if (mCount > 0) {
        m_mouseConnected = (msStates[0].attributes & HidMouseAttribute_IsConnected) != 0;
        u32 prevBtns = m_mouseButtonsCur;
        m_mouseButtonsCur = msStates[0].buttons;
        m_mouseButtonsDown = ~prevBtns & m_mouseButtonsCur;
        m_mouseButtonsUp = prevBtns & ~m_mouseButtonsCur;

        int32_t totalDX = 0, totalDY = 0, totalWY = 0;
        for (int i = static_cast<int>(mCount) - 1; i >= 0; --i) {
            if (msStates[i].sampling_number <= m_lastMouseSampling && m_lastMouseSampling != 0) continue;
            m_lastMouseSampling = msStates[i].sampling_number;
            totalDX += msStates[i].delta_x;
            totalDY += msStates[i].delta_y;
            totalWY += msStates[i].wheel_delta_y;
        }
        m_mouseDeltaX = totalDX;
        m_mouseDeltaY = totalDY;
        m_mouseWheelY = totalWY;
        if (totalDX != 0 || totalDY != 0) {
            setCursor(m_cursorX + static_cast<float>(totalDX), m_cursorY + static_cast<float>(totalDY));
            m_lastSource = InputSource::Mouse;
        }
        if (m_mouseButtonsDown != 0 || totalWY != 0) {
            m_lastSource = InputSource::Mouse;
        }
        if (m_mouseButtonsDown & HidMouseButton_Middle) {
            recenterCursor();
        }
    } else {
        m_mouseConnected = false;
        m_mouseButtonsCur = 0;
        m_mouseButtonsDown = 0;
        m_mouseButtonsUp = 0;
    }

    // Analog sticks drive cursor smoothly
    float rsx = applyDeadzone(m_rx, kStickDeadzone);
    float rsy = applyDeadzone(m_ry, kStickDeadzone);
    if (rsx != 0.0f || rsy != 0.0f) {
        setCursor(m_cursorX + rsx * kStickCursorSpeed * cfg.stickSensitivity * dt,
                  m_cursorY + rsy * kStickCursorSpeed * cfg.stickSensitivity * dt);
        m_lastSource = InputSource::Stick;
    }

    if (isGameplay) {
        float lsx = applyDeadzone(m_lx, kStickDeadzone);
        float lsy = applyDeadzone(m_ly, kStickDeadzone);
        if (lsx != 0.0f || lsy != 0.0f) {
            setCursor(m_cursorX + lsx * kStickCursorSpeed * cfg.stickSensitivity * dt,
                      m_cursorY + lsy * kStickCursorSpeed * cfg.stickSensitivity * dt);
            m_lastSource = InputSource::Stick;
        }
    }

    // Right Stick Click (R3) immediately recenters cursor to screen center!
    if (m_buttonsDown & HidNpadButton_StickR) {
        recenterCursor();
        m_lastSource = InputSource::Gyro;
    }

    // Track whether the non-touch pointer (gyro, stick, or mouse) moved this frame for hover-to-select!
    m_pointerMoved = (!m_primaryTouchHeld && !m_primaryTouchBegan) &&
                     (std::hypot(m_cursorX - prevCursorX, m_cursorY - prevCursorY) > 1.2f);

    // Sync pointer coordinates for UI hit-testing
    if (m_primaryTouchBegan || m_primaryTouchHeld) {
        m_pointerX = m_primaryTouchX;
        m_pointerY = m_primaryTouchY;
    } else {
        m_pointerX = m_cursorX;
        m_pointerY = m_cursorY;
    }

    // Unified UI cursor click: touch OR mouse left OR ZR/ZL click
    bool triggerDown = (m_buttonsDown & (HidNpadButton_ZR | HidNpadButton_ZL)) != 0;
    bool triggerHeld = (m_buttonsCur & (HidNpadButton_ZR | HidNpadButton_ZL)) != 0;
    bool triggerUp   = (m_buttonsUp & (HidNpadButton_ZR | HidNpadButton_ZL)) != 0;
    bool mDown = (m_mouseButtonsDown & HidMouseButton_Left) != 0;
    bool mHeld = (m_mouseButtonsCur & HidMouseButton_Left) != 0;
    bool mUp   = (m_mouseButtonsUp & HidMouseButton_Left) != 0;
    m_uiClickDown = m_primaryTouchBegan || triggerDown || mDown;
    m_uiClickHeld = m_primaryTouchHeld || triggerHeld || mHeld;
    m_uiClickUp   = m_primaryTouchEnded || triggerUp || mUp;
    m_uiConfirmClick = m_primaryTap || triggerDown || mDown;

    // Update cursor trail
    for (auto& tp : m_trail) {
        tp.age = std::min(1.0f, tp.age + dt * 5.0f);
    }
    m_trailAccum += dt;
    if (m_trailAccum >= 0.012f) {
        m_trailAccum = 0.0f;
        m_trailHead = (m_trailHead + 1) % kTrailSize;
        m_trail[m_trailHead] = {m_cursorX, m_cursorY, 0.0f};
    }

    return true;
}

void InputManager::updateTouch(float /*dt*/) {
    std::array<TouchFinger, kMaxFingers> prev = m_fingers;
    for (auto& f : m_fingers) {
        f.began = false;
        f.ended = false;
        f.dx = 0.0f;
        f.dy = 0.0f;
    }

    HidTouchScreenState state{};
    size_t got = hidGetTouchScreenStates(&state, 1);

    std::array<bool, kMaxFingers> seenPrev{};
    int curCount = (got > 0) ? std::min(static_cast<int>(state.count), kMaxFingers) : 0;

    std::array<TouchFinger, kMaxFingers> next{};
    int nextIdx = 0;

    for (int i = 0; i < curCount; ++i) {
        const HidTouchState& ts = state.touches[i];
        float tx = std::clamp(static_cast<float>(ts.x), 0.0f, kScreenW - 1.0f);
        float ty = std::clamp(static_cast<float>(ts.y), 0.0f, kScreenH - 1.0f);

        int match = -1;
        for (int p = 0; p < kMaxFingers; ++p) {
            if (prev[p].active && !prev[p].ended && prev[p].id == ts.finger_id) {
                match = p;
                seenPrev[p] = true;
                break;
            }
        }

        TouchFinger f{};
        f.active = true;
        f.id = ts.finger_id;
        f.x = tx;
        f.y = ty;

        if (match >= 0) {
            f.began = false;
            f.startX = prev[match].startX;
            f.startY = prev[match].startY;
            f.dx = tx - prev[match].x;
            f.dy = ty - prev[match].y;
            f.totalDrag = prev[match].totalDrag + std::hypot(f.dx, f.dy);
        } else {
            f.began = true;
            f.startX = tx;
            f.startY = ty;
            f.dx = 0.0f;
            f.dy = 0.0f;
            f.totalDrag = 0.0f;
        }
        if (nextIdx < kMaxFingers) {
            next[nextIdx++] = f;
        }
    }

    // Mark lifted fingers as ended for one frame
    for (int p = 0; p < kMaxFingers; ++p) {
        if (prev[p].active && !prev[p].ended && !seenPrev[p]) {
            if (nextIdx < kMaxFingers) {
                TouchFinger f = prev[p];
                f.active = true;
                f.began = false;
                f.ended = true;
                f.dx = 0.0f;
                f.dy = 0.0f;
                next[nextIdx++] = f;
            }
        }
    }

    m_fingers = next;
    m_activeFingerCount = curCount;

    // Primary finger tracking for UI taps & scrolling
    m_primaryTouchBegan = false;
    m_primaryTouchHeld = false;
    m_primaryTouchEnded = false;
    m_primaryTap = false;
    m_primaryDragDX = 0.0f;
    m_primaryDragDY = 0.0f;

    if (!m_primaryTracked) {
        for (const auto& f : m_fingers) {
            if (f.active && f.began && !f.ended) {
                m_primaryTracked = true;
                m_primaryId = f.id;
                m_primaryTouchBegan = true;
                m_primaryTouchHeld = true;
                m_primaryTouchX = f.x;
                m_primaryTouchY = f.y;
                m_primaryIsDragging = false;
                setCursor(f.x, f.y);
                m_lastSource = InputSource::Touch;
                break;
            }
        }
    } else {
        bool found = false;
        for (const auto& f : m_fingers) {
            if (f.active && f.id == m_primaryId) {
                found = true;
                m_primaryTouchX = f.x;
                m_primaryTouchY = f.y;
                m_primaryDragDX = f.dx;
                m_primaryDragDY = f.dy;
                m_primaryIsDragging = (f.totalDrag >= kDragThresholdPx);
                if (f.ended) {
                    m_primaryTouchEnded = true;
                    m_primaryTap = !m_primaryIsDragging;
                    m_primaryTracked = false;
                } else {
                    m_primaryTouchHeld = true;
                    setCursor(f.x, f.y);
                }
                m_lastSource = InputSource::Touch;
                break;
            }
        }
        if (!found) {
            m_primaryTouchEnded = true;
            m_primaryTracked = false;
        }
    }
}

void InputManager::updateGyro(float /*dt*/, const core::Config& cfg, bool isGameplay) {
    m_gyroSamplesFrame = 0;

    int activeIdx = -1;
    if ((m_styleSet & HidNpadStyleTag_NpadHandheld) && m_sixAxisValid[0]) {
        activeIdx = 0;
    } else if ((m_styleSet & HidNpadStyleTag_NpadFullKey) && m_sixAxisValid[1]) {
        activeIdx = 1;
    } else if (m_styleSet & HidNpadStyleTag_NpadJoyDual) {
        u32 attrib = padGetAttributes(&m_pad);
        if ((attrib & HidNpadAttribute_IsRightConnected) && m_sixAxisValid[3]) activeIdx = 3;
        else if ((attrib & HidNpadAttribute_IsLeftConnected) && m_sixAxisValid[2]) activeIdx = 2;
    } else if ((m_styleSet & HidNpadStyleTag_NpadJoyLeft) && m_sixAxisValid[4]) {
        activeIdx = 4;
    } else if ((m_styleSet & HidNpadStyleTag_NpadJoyRight) && m_sixAxisValid[5]) {
        activeIdx = 5;
    }

    if (activeIdx < 0) {
        m_gyroConnected = false;
        m_lastActiveHandleIdx = -1;
        return;
    }

    if (activeIdx != m_lastActiveHandleIdx) {
        m_lastActiveHandleIdx = activeIdx;
        m_lastSamplingNumber = 0;
    }

    HidSixAxisSensorState states[16]{};
    size_t count = hidGetSixAxisSensorStates(m_sixAxisHandles[activeIdx], states, 16);
    if (count == 0) {
        m_gyroConnected = false;
        return;
    }

    m_gyroConnected = (states[0].attributes & HidSixAxisSensorAttribute_IsConnected) != 0 || count > 0;

    bool applyMotion = cfg.gyroEnabled && (isGameplay || cfg.gyroInMenus);
    float totalDx = 0.0f;
    float totalDy = 0.0f;
    bool moved = false;

    // libnx returns newest sample first; iterate oldest -> newest
    for (int i = static_cast<int>(count) - 1; i >= 0; --i) {
        const HidSixAxisSensorState& s = states[i];
        if (s.sampling_number <= m_lastSamplingNumber && m_lastSamplingNumber != 0) {
            continue;
        }
        m_lastSamplingNumber = s.sampling_number;
        m_lastAngVel = s.angular_velocity;
        m_lastAccel = s.acceleration;
        ++m_gyroSamplesFrame;

        if (!applyMotion) continue;

        float sdt = static_cast<float>(s.delta_time) * 1e-9f;
        if (sdt <= 0.0f || sdt > 0.05f) sdt = 0.005f;

        float lenYZ = std::sqrt(s.acceleration.y * s.acceleration.y + s.acceleration.z * s.acceleration.z);
        float wy = (lenYZ > 0.1f) ? (std::fabs(s.acceleration.y) / lenYZ) : 0.0f;
        float wz = (lenYZ > 0.1f) ? (std::fabs(s.acceleration.z) / lenYZ) : 1.0f;

        float ax = (std::fabs(s.angular_velocity.x) < kGyroDeadzoneRev) ? 0.0f : s.angular_velocity.x;
        float ay = (std::fabs(s.angular_velocity.y) < kGyroDeadzoneRev) ? 0.0f : s.angular_velocity.y;
        float az = (std::fabs(s.angular_velocity.z) < kGyroDeadzoneRev) ? 0.0f : s.angular_velocity.z;

        float yawRight = -(ay * wy + az * wz);
        float pitchDown = -ax;

        if (cfg.gyroInvertX) yawRight = -yawRight;
        if (cfg.gyroInvertY) pitchDown = -pitchDown;

        if (yawRight != 0.0f || pitchDown != 0.0f) {
            totalDx += yawRight * kGyroBasePxPerRev * cfg.gyroSensitivity * sdt;
            totalDy += pitchDown * kGyroBasePxPerRev * cfg.gyroSensitivity * sdt;
            moved = true;
        }
    }

    if (moved && !m_primaryTouchHeld) {
        setCursor(m_cursorX + totalDx, m_cursorY + totalDy);
        if (std::fabs(totalDx) + std::fabs(totalDy) > 0.5f) {
            m_lastSource = InputSource::Gyro;
        }
    }
}

uint64_t InputManager::captureAnyRemappableButton() const {
    static constexpr uint64_t kCandidates[] = {
        HidNpadButton_A, HidNpadButton_B, HidNpadButton_X, HidNpadButton_Y,
        HidNpadButton_L, HidNpadButton_R, HidNpadButton_ZL, HidNpadButton_ZR,
        HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_Right, HidNpadButton_Down,
        HidNpadButton_StickL, HidNpadButton_StickR,
        HidNpadButton_LeftSL, HidNpadButton_LeftSR, HidNpadButton_RightSL, HidNpadButton_RightSR,
        HidNpadButton_Minus
    };
    for (uint64_t btn : kCandidates) {
        if (m_buttonsDown & btn) return btn;
    }
    return 0;
}

bool InputManager::keyHeld(HidKeyboardKey key) const {
    return hidKeyboardStateGetKey(&m_kbCur, key);
}

bool InputManager::keyDown(HidKeyboardKey key) const {
    return hidKeyboardStateGetKey(&m_kbCur, key) && !hidKeyboardStateGetKey(&m_kbPrev, key);
}

int InputManager::activeKeyCount() const {
    int count = 0;
    for (int i = 0; i < 4; ++i) {
        count += __builtin_popcountll(m_kbCur.keys[i]);
    }
    return count;
}

const char* InputManager::lastInputSourceName() const {
    switch (m_lastSource) {
        case InputSource::Buttons:  return core::L("BOTONES", "BUTTONS");
        case InputSource::Stick:    return "STICK";
        case InputSource::Gyro:     return core::L("GIRO", "GYRO");
        case InputSource::Touch:    return "TOUCH";
        case InputSource::Mouse:    return "MOUSE";
        case InputSource::Keyboard: return core::L("TECLADO", "KEYB");
    }
    return core::L("BOTONES", "BUTTONS");
}

} // namespace osu::input
