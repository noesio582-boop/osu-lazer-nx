#pragma once

#include "core/Config.hpp"

#include <array>
#include <cstdint>
#include <switch.h>

namespace osu::input {

enum class InputSource {
    Buttons,
    Stick,
    Gyro,
    Touch,
    Mouse,
    Keyboard
};

struct TouchFinger {
    bool active = false;
    bool began = false;
    bool ended = false;
    uint32_t id = 0;
    float x = 0.0f;
    float y = 0.0f;
    float startX = 0.0f;
    float startY = 0.0f;
    float dx = 0.0f;
    float dy = 0.0f;
    float totalDrag = 0.0f;
};

struct TrailPoint {
    float x = 640.0f;
    float y = 360.0f;
    float age = 1.0f;
};

class InputManager {
public:
    static constexpr int kMaxFingers = 16;
    static constexpr int kTrailSize = 20;
    static constexpr float kScreenW = 1280.0f;
    static constexpr float kScreenH = 720.0f;

    bool init();
    void shutdown();

    // Update once per frame. Returns false if application received SDL_QUIT.
    bool update(float dt, const core::Config& cfg, bool isGameplay);

    // Physical controller buttons (libnx HidNpadButton bitmask)
    uint64_t buttons() const { return m_buttonsCur; }
    uint64_t buttonsDown() const { return m_buttonsDown; }
    uint64_t buttonsUp() const { return m_buttonsUp; }
    uint64_t navDown() const { return m_navDown; }

    bool isPressed(uint64_t mask) const { return (m_buttonsCur & mask) != 0; }
    bool isDown(uint64_t mask) const { return (m_buttonsDown & mask) != 0; }
    bool isUp(uint64_t mask) const { return (m_buttonsUp & mask) != 0; }

    // Normalized analog sticks: x in [-1, 1] (right +), y in [-1, 1] (down + for screen coords)
    float leftStickX() const { return m_lx; }
    float leftStickY() const { return m_ly; }
    float rightStickX() const { return m_rx; }
    float rightStickY() const { return m_ry; }
    int32_t leftStickRawX() const { return m_leftRaw.x; }
    int32_t leftStickRawY() const { return m_leftRaw.y; }
    int32_t rightStickRawX() const { return m_rightRaw.x; }
    int32_t rightStickRawY() const { return m_rightRaw.y; }

    // Virtual cursor (driven by SixAxis gyro, analog sticks, and touch)
    float cursorX() const { return m_cursorX; }
    float cursorY() const { return m_cursorY; }
    void setCursor(float x, float y);
    void recenterCursor();
    bool justRecentered() const { return m_justRecentered; }
    float recenterFlash() const { return m_recenterFlash; }

    // Pointer click helper (for menus/UI: touch tap OR mouse left OR ZR/ZL at cursor)
    bool uiClickDown() const { return m_uiClickDown; }
    bool uiClickHeld() const { return m_uiClickHeld; }
    bool uiClickUp() const { return m_uiClickUp; }
    bool uiConfirmClick() const { return m_uiConfirmClick; }
    bool pointerMoved() const { return m_pointerMoved; }
    float uiPointerX() const { return m_pointerX; }
    float uiPointerY() const { return m_pointerY; }

    // USB Mouse support
    bool mouseConnected() const { return m_mouseConnected; }
    bool mouseLeftDown() const { return (m_mouseButtonsDown & HidMouseButton_Left) != 0; }
    bool mouseLeftHeld() const { return (m_mouseButtonsCur & HidMouseButton_Left) != 0; }
    bool mouseRightDown() const { return (m_mouseButtonsDown & HidMouseButton_Right) != 0; }
    bool mouseRightHeld() const { return (m_mouseButtonsCur & HidMouseButton_Right) != 0; }
    int32_t mouseWheelY() const { return m_mouseWheelY; }
    int32_t mouseDeltaX() const { return m_mouseDeltaX; }
    int32_t mouseDeltaY() const { return m_mouseDeltaY; }

    // USB Keyboard support
    bool keyboardConnected() const { return m_kbConnected; }
    bool keyHeld(HidKeyboardKey key) const;
    bool keyDown(HidKeyboardKey key) const;
    int activeKeyCount() const;

    // Touch summary
    const std::array<TouchFinger, kMaxFingers>& fingers() const { return m_fingers; }
    int activeFingerCount() const { return m_activeFingerCount; }
    bool primaryTouchBegan() const { return m_primaryTouchBegan; }
    bool primaryTouchHeld() const { return m_primaryTouchHeld; }
    bool primaryTouchEnded() const { return m_primaryTouchEnded; }
    bool primaryTap() const { return m_primaryTap; }
    float primaryTouchX() const { return m_primaryTouchX; }
    float primaryTouchY() const { return m_primaryTouchY; }
    float primaryDragDX() const { return m_primaryDragDX; }
    float primaryDragDY() const { return m_primaryDragDY; }
    bool primaryIsDragging() const { return m_primaryIsDragging; }

    // SixAxis telemetry
    bool gyroConnected() const { return m_gyroConnected; }
    float gyroAngVelX() const { return m_lastAngVel.x; }
    float gyroAngVelY() const { return m_lastAngVel.y; }
    float gyroAngVelZ() const { return m_lastAngVel.z; }
    float gyroAccelX() const { return m_lastAccel.x; }
    float gyroAccelY() const { return m_lastAccel.y; }
    float gyroAccelZ() const { return m_lastAccel.z; }
    int gyroSamplesThisFrame() const { return m_gyroSamplesFrame; }
    uint32_t styleSet() const { return m_styleSet; }
    bool isHandheld() const { return m_isHandheld; }

    InputSource lastInputSource() const { return m_lastSource; }
    const char* lastInputSourceName() const;

    const std::array<TrailPoint, kTrailSize>& trail() const { return m_trail; }
    int trailHead() const { return m_trailHead; }

    // Returns first physical remappable button pressed this frame, or 0.
    // Excludes stick directional pseudo-buttons and Plus (cancel).
    uint64_t captureAnyRemappableButton() const;

private:
    void initSixAxis();
    void updateTouch(float dt);
    void updateGyro(float dt, const core::Config& cfg, bool isGameplay);

    PadState m_pad{};
    PadRepeater m_navRepeater{};
    HidSixAxisSensorHandle m_sixAxisHandles[6]{};
    bool m_sixAxisValid[6]{};
    uint64_t m_lastSamplingNumber = 0;
    int m_lastActiveHandleIdx = -1;

    uint64_t m_buttonsCur = 0;
    uint64_t m_buttonsDown = 0;
    uint64_t m_buttonsUp = 0;
    uint64_t m_navDown = 0;
    uint32_t m_styleSet = 0;
    bool m_isHandheld = false;

    HidAnalogStickState m_leftRaw{};
    HidAnalogStickState m_rightRaw{};
    float m_lx = 0.0f;
    float m_ly = 0.0f;
    float m_rx = 0.0f;
    float m_ry = 0.0f;

    float m_cursorX = 640.0f;
    float m_cursorY = 360.0f;
    bool m_justRecentered = false;
    float m_recenterFlash = 0.0f;

    float m_pointerX = 640.0f;
    float m_pointerY = 360.0f;
    bool m_uiClickDown = false;
    bool m_uiClickHeld = false;
    bool m_uiClickUp = false;
    bool m_uiConfirmClick = false;
    bool m_pointerMoved = false;

    bool m_mouseConnected = false;
    u32 m_mouseButtonsCur = 0;
    u32 m_mouseButtonsDown = 0;
    u32 m_mouseButtonsUp = 0;
    int32_t m_mouseWheelY = 0;
    int32_t m_mouseDeltaX = 0;
    int32_t m_mouseDeltaY = 0;
    u64 m_lastMouseSampling = 0;

    bool m_kbConnected = false;
    HidKeyboardState m_kbCur{};
    HidKeyboardState m_kbPrev{};

    std::array<TouchFinger, kMaxFingers> m_fingers{};
    int m_activeFingerCount = 0;
    bool m_primaryTracked = false;
    uint32_t m_primaryId = 0;
    bool m_primaryTouchBegan = false;
    bool m_primaryTouchHeld = false;
    bool m_primaryTouchEnded = false;
    bool m_primaryTap = false;
    float m_primaryTouchX = 0.0f;
    float m_primaryTouchY = 0.0f;
    float m_primaryDragDX = 0.0f;
    float m_primaryDragDY = 0.0f;
    bool m_primaryIsDragging = false;

    bool m_gyroConnected = false;
    HidVector m_lastAngVel{};
    HidVector m_lastAccel{};
    int m_gyroSamplesFrame = 0;

    InputSource m_lastSource = InputSource::Buttons;
    std::array<TrailPoint, kTrailSize> m_trail{};
    int m_trailHead = 0;
    float m_trailAccum = 0.0f;
};

} // namespace osu::input
