// Entrada al estilo SFML desde el mando de la Vita (código propio).
// Joystick 0 = mando de la Vita (botones 0..11 en el orden de un mando de Xbox, que es lo que espera el juego),
// ejes X/Y = stick izquierdo, U/V = stick derecho, PovX/PovY = cruceta. El teclado virtual repite el mando
// en las teclas que el juego consulta (flechas, Return, Escape, Z/X/C/A/S/D) para los menús que leen teclado.
// Mouse = táctil frontal (en coordenadas de la pantalla 960x544).
#pragma once
#include "Graphics.hpp"

namespace sf {

namespace Keyboard {
enum Key {
    Unknown = -1, A = 0, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9, Escape, LControl, LShift, LAlt, LSystem,
    RControl, RShift, RAlt, RSystem, Menu, LBracket, RBracket, Semicolon, Comma, Period, Quote, Slash,
    Backslash, Tilde, Equal, Hyphen, Space, Enter, Backspace, Tab, PageUp, PageDown, End, Home, Insert,
    Delete, Add, Subtract, Multiply, Divide, Left, Right, Up, Down, Numpad0, Numpad1, Numpad2, Numpad3,
    Numpad4, Numpad5, Numpad6, Numpad7, Numpad8, Numpad9, F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    F13, F14, F15, Pause, KeyCount, Return = Enter, BackSpace = Backspace, Dash = Hyphen, SemiColon = Semicolon
};
bool isKeyPressed(Key k);
}

namespace Joystick {
enum { Count = 8, ButtonCount = 32, AxisCount = 8 };
enum Axis { X, Y, Z, R, U, V, PovX, PovY };
struct Identification { std::string name = "PS Vita"; unsigned vendorId = 0x054C, productId = 0x0000; };
bool isConnected(unsigned j);
unsigned getButtonCount(unsigned j);
bool hasAxis(unsigned j, Axis a);
bool isButtonPressed(unsigned j, unsigned b);
float getAxisPosition(unsigned j, Axis a);   // -100..100
Identification getIdentification(unsigned j);
inline void update() {}
}

namespace Mouse {
enum Button { Left, Right, Middle, XButton1, XButton2, ButtonCount };
bool isButtonPressed(Button b);
Vector2i getPosition();
template <class W> Vector2i getPosition(const W&) { return getPosition(); }
}

namespace vitainput {
void poll();   // una vez por frame, antes de la lógica
}

}  // namespace sf
