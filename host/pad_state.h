// API condivisa tra SDL desktop e il controller Xbox 360.
#pragma once
#include <stdint.h>

namespace pads {
enum Button { A, B, X, Y, LB, RB, LT, RT, BACK, START, L3, R3, UP, DOWN, LEFT, RIGHT, BUTTONS };

struct State {
	bool connected;
	uint16_t buttons;     // 1 << Button; the triggers are down past a third
	uint8_t lt, rt;       // the triggers, 0 to 255
	short lx, ly, rx, ry; // the sticks, up and right positive
};

// API comune: una sola implementazione deve essere collegata per ogni target.
// Su desktop host/pads.cpp, su Xbox 360 host/xbox360/pads.cpp.
void Load();    // chiamata all'avvio, prima di main nei target che lo richiedono
void Start();
State Read(int port);
bool Connected(int port);
int PlayStation(int port);
bool Rumble(int port, uint16_t left, uint16_t right);
void End();
} // namespace pads
