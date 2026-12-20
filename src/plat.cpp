#include "plat.h"
#include <cmath>
#include <cstdlib>
#include <vector>

#ifdef __vita__
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include <cstdio>

// Memory on the Vita: the game's own heap (levels, sounds, decoding) gets 192 MB;
// vitaGL takes the rest of RAM and the video memory for textures and models.
extern "C" {
int _newlib_heap_size_user = 192 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 1 * 1024 * 1024;
}
#else
#include <SDL2/SDL.h>
#include "../third_party/stb_image_write.h"
#endif

namespace plat {

#ifdef __vita__

static SceCtrlData g_prev{};

// Writes one line straight to ux0:data/MetalCleats/start.txt with the system calls, without
// newlib's stdio, and closes the file at once, so the line survives even a hard crash.
void mark(const char* line) {
	SceUID fd = sceIoOpen("ux0:data/MetalCleats/start.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
	if (fd < 0) return;
	int n = 0;
	while (line[n]) n++;
	sceIoWrite(fd, line, n);
	sceIoWrite(fd, "\n", 1);
	sceIoClose(fd);
}

bool init(const char*) {
	// A log next to the save, written as it goes: if the game ever stops, the last line says where.
	sceIoMkdir("ux0:data/MetalCleats", 0777);
	sceIoRemove("ux0:data/MetalCleats/start.txt");
	mark("start: build " __DATE__ " " __TIME__);
	if (std::freopen("ux0:data/MetalCleats/log.txt", "w", stdout)) std::setvbuf(stdout, nullptr, _IOLBF, 1024);   // whole lines: start.txt has the crash trail
	// vitaGL loads the shader compiler from ur0:data/external only; without it the game cannot draw.
	SceIoStat st;
	bool external = sceIoGetstat("ur0:data/external/libshacccg.suprx", &st) >= 0;
	bool old_place = sceIoGetstat("ur0:data/libshacccg.suprx", &st) >= 0;
	std::printf("start: libshacccg in ur0:data/external %s, in ur0:data %s\n", external ? "yes" : "NO", old_place ? "yes" : "no");
	mark(external ? "start: libshacccg found in ur0:data/external" : "start: libshacccg NOT in ur0:data/external");
	if (!external) {
		std::printf("stop: copy libshacccg.suprx to ur0:data/external/ (or run ShaRKF00D), then start again\n");
		std::fclose(stdout);
		sceKernelExitProcess(0);
	}
	// Full clocks: the game needs all of the Vita's speed.
	scePowerSetArmClockFrequency(444);
	scePowerSetBusClockFrequency(222);
	scePowerSetGpuClockFrequency(222);
	scePowerSetGpuXbarClockFrequency(166);
	mark("start: clocks set, starting vitaGL");
	// The first number is the pool for glBegin/glVertex (used by the HUD, cubes and effects): without it the first glVertex crashes.
	vglInitExtended(8 * 1024 * 1024, W, H, 8 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
	std::printf("start: vitaGL ready\n");
	mark("start: vitaGL ready");
	sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
	return true;
}

void shutdown() {}

static float axis(unsigned char v) {
	float f = (v - 128) / 127.0f;
	float a = std::fabs(f);
	if (a < 0.18f) return 0;
	return (f > 0 ? 1 : -1) * std::fmin((a - 0.18f) / 0.8f, 1.0f);
}

void poll(Input& in) {
	SceCtrlData c{};
	sceCtrlPeekBufferPositive(0, &c, 1);
	static const unsigned map[BUTTON_COUNT] = {SCE_CTRL_CROSS, SCE_CTRL_CIRCLE, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE,
		SCE_CTRL_LTRIGGER, SCE_CTRL_RTRIGGER, SCE_CTRL_START, SCE_CTRL_SELECT, SCE_CTRL_UP, SCE_CTRL_DOWN, SCE_CTRL_LEFT, SCE_CTRL_RIGHT};
	for (int i = 0; i < BUTTON_COUNT; i++) {
		bool h = c.buttons & map[i];
		in.pressed[i] = h && !(g_prev.buttons & map[i]);
		in.held[i] = h;
	}
	in.lx = axis(c.lx);
	in.ly = axis(c.ly);
	g_prev = c;
}

void swap() { vglSwapBuffers(GL_FALSE); }
void viewport() { glViewport(0, 0, W, H); }
double now() { return sceKernelGetProcessTimeWide() / 1000000.0; }
std::string data_path(const std::string& rel) { return "app0:data/" + rel; }
void set_title(const std::string&) {}
bool screenshot(const std::string&) { return false; }

#else

static SDL_Window* g_win = nullptr;
static SDL_GLContext g_ctx = nullptr;
static SDL_GameController* g_pad = nullptr;
static bool g_prev[BUTTON_COUNT] = {};

void mark(const char* line) { std::printf("%s\n", line); }

bool init(const char* title) {
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) return false;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	int scale = std::getenv("MC_SCALE") ? std::atoi(std::getenv("MC_SCALE")) : 1;
	g_win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W * scale, H * scale, SDL_WINDOW_OPENGL);
	if (!g_win) return false;
	g_ctx = SDL_GL_CreateContext(g_win);
	if (!g_ctx) return false;
	// The Vita runs at 30: so does the PC build, so it feels the same.
	SDL_GL_SetSwapInterval(std::getenv("MC_NOVSYNC") ? 0 : 1);
	return true;
}

void shutdown() {
	if (g_pad) SDL_GameControllerClose(g_pad);
	SDL_GL_DeleteContext(g_ctx);
	SDL_DestroyWindow(g_win);
	SDL_Quit();
}

void poll(Input& in) {
	SDL_Event e;
	while (SDL_PollEvent(&e)) {
		if (e.type == SDL_QUIT) in.quit = true;
		if (e.type == SDL_CONTROLLERDEVICEADDED && !g_pad) g_pad = SDL_GameControllerOpen(e.cdevice.which);
	}
	const Uint8* k = SDL_GetKeyboardState(nullptr);
	bool h[BUTTON_COUNT] = {};
	h[CROSS] = k[SDL_SCANCODE_SPACE] || k[SDL_SCANCODE_E];
	h[CIRCLE] = k[SDL_SCANCODE_Q];
	h[SQUARE] = k[SDL_SCANCODE_C] || k[SDL_SCANCODE_LCTRL];
	h[TRIANGLE] = k[SDL_SCANCODE_F];
	h[L] = k[SDL_SCANCODE_TAB];
	h[R] = k[SDL_SCANCODE_LSHIFT];
	h[START] = k[SDL_SCANCODE_ESCAPE] || k[SDL_SCANCODE_RETURN];
	h[SELECT] = k[SDL_SCANCODE_BACKSPACE];
	h[UP] = k[SDL_SCANCODE_UP]; h[DOWN] = k[SDL_SCANCODE_DOWN];
	h[LEFT] = k[SDL_SCANCODE_LEFT]; h[RIGHT] = k[SDL_SCANCODE_RIGHT];
	float x = (k[SDL_SCANCODE_D] ? 1.f : 0.f) - (k[SDL_SCANCODE_A] ? 1.f : 0.f);
	float y = (k[SDL_SCANCODE_S] ? 1.f : 0.f) - (k[SDL_SCANCODE_W] ? 1.f : 0.f);
	if (g_pad) {
		static const SDL_GameControllerButton map[BUTTON_COUNT] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B,
			SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
			SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
			SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT};
		for (int i = 0; i < BUTTON_COUNT; i++) h[i] = h[i] || SDL_GameControllerGetButton(g_pad, map[i]);
		float px = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
		float py = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
		if (std::fabs(px) > 0.18f || std::fabs(py) > 0.18f) { x = px; y = py; }
	}
	float l = std::sqrt(x * x + y * y);
	if (l > 1) { x /= l; y /= l; }
	// Walking with keys is a walk; shift held makes it a run, like the stick pushed all the way.
	if (!g_pad && l > 0 && !h[R]) { x *= 0.6f; y *= 0.6f; }
	in.lx = x; in.ly = y;
	for (int i = 0; i < BUTTON_COUNT; i++) {
		in.pressed[i] = h[i] && !g_prev[i];
		in.held[i] = h[i];
		g_prev[i] = h[i];
	}
}

void swap() { SDL_GL_SwapWindow(g_win); }
void viewport() {
	int w, h;
	SDL_GL_GetDrawableSize(g_win, &w, &h);
	glViewport(0, 0, w, h);
}
double now() { return SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }

std::string data_path(const std::string& rel) {
	const char* d = std::getenv("MC_DATA");
	return std::string(d ? d : "data") + "/" + rel;
}

void set_title(const std::string& t) { SDL_SetWindowTitle(g_win, t.c_str()); }

bool screenshot(const std::string& path) {
	int w, h;
	SDL_GL_GetDrawableSize(g_win, &w, &h);
	std::vector<unsigned char> px(w * h * 4), flipped(w * h * 4);
	glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	for (int y = 0; y < h; y++)
		std::copy(px.begin() + (h - 1 - y) * w * 4, px.begin() + (h - y) * w * 4, flipped.begin() + y * w * 4);
	return stbi_write_png(path.c_str(), w, h, 4, flipped.data(), w * 4) != 0;
}

#endif

}  // namespace plat
