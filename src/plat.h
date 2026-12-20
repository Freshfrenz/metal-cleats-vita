// The thin layer between the game and the machine: window and OpenGL,
// buttons and sticks, time. On the Vita this is vitaGL plus the SDK's
// controller calls; on a Mac or Linux PC it is SDL2 with OpenGL.
#pragma once
#include <string>

#ifdef __vita__
#include <vitaGL.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <SDL2/SDL_opengl.h>
#endif

namespace plat {

constexpr int W = 960;   // the Vita's screen
constexpr int H = 544;

enum Button { CROSS, CIRCLE, SQUARE, TRIANGLE, L, R, START, SELECT, UP, DOWN, LEFT, RIGHT, BUTTON_COUNT };

struct Input {
	float lx = 0, ly = 0;          // left stick, -1..1, y down
	bool held[BUTTON_COUNT] = {};
	bool pressed[BUTTON_COUNT] = {};
	bool quit = false;
};

bool init(const char* title);
// One line in the start log (on the Vita written straight to start.txt, so it survives a crash).
void mark(const char* line);
void shutdown();
void poll(Input& in);
void swap();
// Sets the GL viewport to the whole window (a scaled PC window is bigger than 960x544).
void viewport();
double now();                     // seconds
std::string data_path(const std::string& rel);
void set_title(const std::string& t);
// Saves the back buffer as a PNG (desktop only: used by the tests).
bool screenshot(const std::string& path);

}  // namespace plat
