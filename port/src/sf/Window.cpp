#include "Window.hpp"
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <cstring>

namespace sf {
namespace {
SceCtrlData g_pad;
SceTouchData g_touch;
bool g_init = false;

void init() {
    if (g_init) return;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    g_init = true;
}
bool btn(uint32_t m) { return (g_pad.buttons & m) != 0; }
float stick(uint8_t v) { float f = (v - 128) / 127.f * 100.f; return f > 100 ? 100 : f < -100 ? -100 : f; }
// Orden de botones de un mando de Xbox en SFML/Windows: A B X Y LB RB Back Start LS RS
const uint32_t kButtons[] = {SCE_CTRL_CROSS, SCE_CTRL_CIRCLE, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE,
                             SCE_CTRL_LTRIGGER | SCE_CTRL_L1, SCE_CTRL_RTRIGGER | SCE_CTRL_R1, SCE_CTRL_SELECT, SCE_CTRL_START, 0, 0};  // L/R: gatillo de la Vita o L1/R1 (mando de PS TV)
}  // namespace

void vitainput::poll() {
    init();
    sceCtrlPeekBufferPositive(0, &g_pad, 1);
    sceTouchPeek(SCE_TOUCH_PORT_FRONT, &g_touch, 1);
}

bool Keyboard::isKeyPressed(Key k) {
    switch (k) {
    case Up: return btn(SCE_CTRL_UP) || g_pad.ly < 40;
    case Down: return btn(SCE_CTRL_DOWN) || g_pad.ly > 216;
    case Left: return btn(SCE_CTRL_LEFT) || g_pad.lx < 40;
    case Right: return btn(SCE_CTRL_RIGHT) || g_pad.lx > 216;
    case Enter: case Z: return btn(SCE_CTRL_CROSS);
    case Escape: case X: return btn(SCE_CTRL_CIRCLE);
    case C: case A: return btn(SCE_CTRL_SQUARE);
    case S: return btn(SCE_CTRL_TRIANGLE);
    case LShift: case Q: return btn(SCE_CTRL_LTRIGGER);
    case LControl: case W: return btn(SCE_CTRL_RTRIGGER);
    case Tab: case I: return btn(SCE_CTRL_SELECT);
    default: return false;
    }
}

bool Joystick::isConnected(unsigned j) { return j == 0; }
unsigned Joystick::getButtonCount(unsigned j) { return j == 0 ? 10 : 0; }
bool Joystick::hasAxis(unsigned j, Axis) { return j == 0; }
bool Joystick::isButtonPressed(unsigned j, unsigned b) { return j == 0 && b < 10 && kButtons[b] && btn(kButtons[b]); }
float Joystick::getAxisPosition(unsigned j, Axis a) {
    if (j != 0) return 0;
    switch (a) {
    case X: return stick(g_pad.lx);
    case Y: return stick(g_pad.ly);
    case U: return stick(g_pad.rx);
    case V: return stick(g_pad.ry);
    case PovX: return btn(SCE_CTRL_LEFT) ? -100.f : btn(SCE_CTRL_RIGHT) ? 100.f : 0.f;
    case PovY: return btn(SCE_CTRL_UP) ? 100.f : btn(SCE_CTRL_DOWN) ? -100.f : 0.f;  // como XInput en SFML
    default: return 0;
    }
}
Joystick::Identification Joystick::getIdentification(unsigned) { return Identification(); }

bool Mouse::isButtonPressed(Button b) { return b == Left && g_touch.reportNum > 0; }
Vector2i Mouse::getPosition() {
    if (!g_touch.reportNum) return {0, 0};
    return {g_touch.report[0].x / 2, g_touch.report[0].y / 2};  // táctil 1920x1088 → 960x544
}

}  // namespace sf
