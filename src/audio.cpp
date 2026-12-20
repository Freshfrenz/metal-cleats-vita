#include "audio.h"
#include "plat.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#define STB_VORBIS_NO_PUSHDATA_API
#include "../third_party/stb_vorbis.c"

#ifdef __vita__
#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#else
#include <SDL2/SDL.h>
#endif

namespace audio {

static const int RATE = 48000;
static const int GRAIN = 512;
static const float SILENT_DB = -60.0f;

struct Sound {
	std::vector<short> data;
	int rate = 22050;
};

enum Bus { SFX, MUSIC, AMB };

struct Voice {
	std::shared_ptr<Sound> s;
	double pos = 0;
	double step = 1;
	bool loop = false, active = false;
	int bus = SFX;
	float gl = 0, gr = 0;     // where the gains are going
	float cl = 0, cr = 0;     // where they are, ramped per buffer
	bool fresh = true;
	// In the world
	bool placed = false;
	V3 at;
	float db = 0, maxd = 18;
	bool dull = false;
	float lp_l = 0, lp_r = 0;
	int layer = -1;           // 0..2 for the music layers, 3 for the ambience bed
};

static std::mutex mtx;
static std::vector<Voice> voices(40);
static std::map<std::string, std::shared_ptr<Sound>> cache;
static float bus_gain[3] = {1, 0.8f, 1};
static V3 ears, ear_right(1, 0, 0);
static int arrangement = -1;
static float layer_db[4] = {SILENT_DB, SILENT_DB, SILENT_DB, SILENT_DB};
static float layer_target[4] = {SILENT_DB, SILENT_DB, SILENT_DB, SILENT_DB};
static bool running = false;

static float db2lin(float db) { return db <= SILENT_DB + 0.1f ? 0.0f : std::pow(10.0f, db / 20.0f); }

static std::shared_ptr<Sound> load(const std::string& name) {
	auto it = cache.find(name);
	if (it != cache.end()) return it->second;
	std::shared_ptr<Sound> s;
	int ch = 0, rate = 0;
	short* out = nullptr;
	int n = stb_vorbis_decode_filename(plat::data_path("audio/" + name + ".ogg").c_str(), &ch, &rate, &out);
	if (n > 0 && out) {
		s = std::make_shared<Sound>();
		s->rate = rate;
		s->data.resize(n);
		for (int i = 0; i < n; i++) s->data[i] = out[i * ch];   // mono: the first channel
		std::free(out);
	} else {
		std::printf("audio: no %s\n", name.c_str());
	}
	cache[name] = s;
	return s;
}

static Voice* free_voice() {
	// A free one, or else the oldest effect that is nearly done.
	Voice* best = nullptr;
	for (Voice& v : voices) if (!v.active) return &v;
	double most = -1;
	for (Voice& v : voices) {
		if (v.layer >= 0 || v.loop) continue;
		double left = v.s ? (double)v.pos / v.s->data.size() : 1;
		if (left > most) { most = left; best = &v; }
	}
	return best;
}

// Gains of a voice placed in the world, as Godot's inverse distance with unit size 4.
static void place(Voice& v) {
	V3 d = v.at - ears;
	float dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
	if (dist > v.maxd) { v.gl = v.gr = 0; return; }
	float att = std::fmin(4.0f / std::fmax(dist, 0.01f), 1.41f);
	// The last metres fade out instead of cutting.
	att *= std::fmin(1.0f, (v.maxd - dist) / (v.maxd * 0.15f));
	float g = db2lin(v.db - (v.dull ? 7.0f : 0.0f)) * att;
	float pan = dist > 0.5f ? (d.x * ear_right.x + d.z * ear_right.z) / dist : 0.0f;
	pan = clampf(pan * 0.6f, -1, 1);
	float a = (pan + 1) * 0.7853982f;
	v.gl = g * std::cos(a) * 1.41421f;
	v.gr = g * std::sin(a) * 1.41421f;
}

static void mix(short* out, int frames) {
	static std::vector<float> acc;
	acc.assign(frames * 2, 0.0f);
	{
		std::lock_guard<std::mutex> lock(mtx);
		const float lp = 0.178f;   // one pole at about 1.5 kHz
		for (Voice& v : voices) {
			if (!v.active || !v.s || v.s->data.empty()) continue;
			const short* d = v.s->data.data();
			const size_t n = v.s->data.size();
			float bg = bus_gain[v.bus];
			float tl = v.gl * bg, tr = v.gr * bg;
			if (v.fresh) { v.cl = tl; v.cr = tr; v.fresh = false; }
			float dl = (tl - v.cl) / frames, dr = (tr - v.cr) / frames;
			float cl = v.cl, cr = v.cr;
			double pos = v.pos;
			for (int i = 0; i < frames; i++) {
				size_t k = (size_t)pos;
				if (k >= n) {
					if (!v.loop) { v.active = false; break; }
					pos -= n;
					k = (size_t)pos;
				}
				size_t k2 = k + 1 < n ? k + 1 : (v.loop ? 0 : k);
				float f = (float)(pos - k);
				float s = (d[k] + (d[k2] - d[k]) * f) * (1.0f / 32768.0f);
				cl += dl; cr += dr;
				float l = s * cl, r = s * cr;
				if (v.dull) { v.lp_l += (l - v.lp_l) * lp; v.lp_r += (r - v.lp_r) * lp; l = v.lp_l; r = v.lp_r; }
				acc[i * 2] += l;
				acc[i * 2 + 1] += r;
				pos += v.step;
			}
			v.pos = pos;
			v.cl = tl; v.cr = tr;
		}
	}
	for (int i = 0; i < frames * 2; i++) {
		float x = acc[i];
		// Soft knee instead of hard clipping when a lot happens at once.
		if (x > 0.8f) x = 0.8f + (x - 0.8f) / (1 + (x - 0.8f) * 5);
		else if (x < -0.8f) x = -0.8f + (x + 0.8f) / (1 - (x + 0.8f) * 5);
		out[i] = (short)clampf(x * 32767.0f, -32768.0f, 32767.0f);
	}
}

#ifdef __vita__
static int port = -1;
static SceUID thread = -1;
static int audio_thread(SceSize, void*) {
	static short buf[2][GRAIN * 2];
	int b = 0;
	while (running) {
		mix(buf[b], GRAIN);
		sceAudioOutOutput(port, buf[b]);
		b ^= 1;
	}
	return 0;
}
#else
static SDL_AudioDeviceID dev = 0;
static void sdl_cb(void*, Uint8* stream, int len) { mix((short*)stream, len / 4); }
#endif

// Test runs: no device, the game clock drives the mixer and it all goes to a WAV file.
static std::FILE* offline = nullptr;
static double offline_due = 0;
static long offline_frames = 0;

bool init() {
	if (const char* path = std::getenv("MC_AUDIO_FILE")) {
		offline = std::fopen(path, "wb");
		if (!offline) return false;
		static const char hdr[44] = {0};
		std::fwrite(hdr, 1, 44, offline);
		running = true;
		return true;
	}
#ifdef __vita__
	port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, GRAIN, RATE, SCE_AUDIO_OUT_MODE_STEREO);
	if (port < 0) { std::printf("audio: no port %x\n", port); return false; }
	int vol[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
	sceAudioOutSetVolume(port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
	running = true;
	thread = sceKernelCreateThread("mc_audio", audio_thread, 0x10000100, 0x10000, 0, 0, nullptr);
	if (thread < 0) { running = false; return false; }
	sceKernelStartThread(thread, 0, nullptr);
	return true;
#else
	if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { std::printf("audio: %s\n", SDL_GetError()); return false; }
	SDL_AudioSpec want{}, have{};
	want.freq = RATE;
	want.format = AUDIO_S16SYS;
	want.channels = 2;
	want.samples = GRAIN * 2;
	want.callback = sdl_cb;
	dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
	if (!dev) { std::printf("audio: %s\n", SDL_GetError()); return false; }
	running = true;
	SDL_PauseAudioDevice(dev, 0);
	return true;
#endif
}

static void put32(unsigned char* p, unsigned v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

void shutdown() {
	if (!running) return;
	running = false;
	if (offline) {
		unsigned char h[44] = {'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,0,0,0,0,0,0,0,0,4,0,16,0,'d','a','t','a',0,0,0,0};
		unsigned bytes = (unsigned)offline_frames * 4;
		put32(h + 4, 36 + bytes); put32(h + 24, RATE); put32(h + 28, RATE * 4); put32(h + 40, bytes);
		std::fseek(offline, 0, SEEK_SET);
		std::fwrite(h, 1, 44, offline);
		std::fclose(offline);
		offline = nullptr;
		return;
	}
#ifdef __vita__
	sceKernelWaitThreadEnd(thread, nullptr, nullptr);
	sceKernelDeleteThread(thread);
	sceAudioOutReleasePort(port);
#else
	SDL_CloseAudioDevice(dev);
#endif
}

void set_volumes(float music, float sfx) {
	std::lock_guard<std::mutex> lock(mtx);
	bus_gain[MUSIC] = music;
	bus_gain[SFX] = sfx;
	bus_gain[AMB] = sfx;
}

static float rnd(float a, float b) { return a + (b - a) * (std::rand() / (float)RAND_MAX); }

static bool logging() { static int l = std::getenv("MC_AUDIO_LOG") ? 1 : 0; return l; }

void play(const std::string& name, float db, float pitch_spread) {
	if (!running) return;
	if (logging()) std::printf("SND %s %.0f\n", name.c_str(), db);
	auto s = load(name);
	if (!s) return;
	std::lock_guard<std::mutex> lock(mtx);
	Voice* v = free_voice();
	if (!v) return;
	*v = Voice();
	v->s = s;
	v->step = s->rate / (double)RATE * rnd(1 - pitch_spread, 1 + pitch_spread);
	v->gl = v->gr = db2lin(db);
	v->active = true;
}

void preload(const std::string& name) { load(name); }

void play_at(const std::string& name, V3 pos, float db, float max_distance, float pitch, bool blocked) {
	if (!running) return;
	V3 d = pos - ears;
	if (d.x * d.x + d.z * d.z > max_distance * max_distance * 1.2f) return;   // too far to hear at all
	if (logging()) std::printf("SND3D %s %.0f d=%.1f%s\n", name.c_str(), db, std::sqrt(d.x * d.x + d.z * d.z), blocked ? " blocked" : "");
	auto s = load(name);
	if (!s) return;
	std::lock_guard<std::mutex> lock(mtx);
	Voice* v = free_voice();
	if (!v) return;
	*v = Voice();
	v->s = s;
	v->step = s->rate / (double)RATE * pitch * rnd(0.95f, 1.05f);
	v->placed = true;
	v->at = pos;
	v->db = db;
	v->maxd = max_distance;
	v->dull = blocked;
	place(*v);
	v->active = true;
}

void set_listener(V3 e, V3 right) {
	std::lock_guard<std::mutex> lock(mtx);
	ears = e;
	ear_right = right;
}

static void start_loop(int layer, const std::string& name, int bus) {
	auto s = load(name);
	std::lock_guard<std::mutex> lock(mtx);
	for (Voice& v : voices) if (v.layer == layer) v = Voice();
	if (!s) return;
	Voice* v = free_voice();
	if (!v) return;
	*v = Voice();
	v->s = s;
	v->step = s->rate / (double)RATE;
	v->loop = true;
	v->bus = bus;
	v->layer = layer;
	v->active = true;
	v->gl = v->gr = db2lin(layer_db[layer]);
}

static void stop_layers() {
	std::lock_guard<std::mutex> lock(mtx);
	for (Voice& v : voices) if (v.layer >= 0) v = Voice();
	for (int i = 0; i < 4; i++) layer_db[i] = layer_target[i] = SILENT_DB;
}

void set_level_music(int a) {
	if (!running || a == arrangement) return;
	arrangement = a;
	stop_layers();
	if (a <= 0) return;
	char base[40];
	std::snprintf(base, sizeof(base), "music_base_level_%02d", a);
	// Decode first, start together: the layers have to stay in step.
	load(base); load("music_tension"); load("music_alert"); load("amb_bed_outdoor");
	start_loop(0, base, MUSIC);
	start_loop(1, "music_tension", MUSIC);
	start_loop(2, "music_alert", MUSIC);
	layer_db[3] = layer_target[3] = -12.0f;
	start_loop(3, a == 2 ? "amb_bed_indoor" : "amb_bed_outdoor", AMB);
}

void set_layers(float b, float t, float al) {
	layer_target[0] = b;
	layer_target[1] = t;
	layer_target[2] = al;
}

void intro_music(bool on) {
	if (!running) return;
	if (on) {
		arrangement = 0;
		stop_layers();
		layer_db[0] = layer_target[0] = -16.0f;
		start_loop(0, "music_base", MUSIC);
	} else {
		stop_layers();
		arrangement = -1;
	}
}

void update(float dt) {
	if (!running) return;
	if (offline) {
		offline_due += dt * RATE;
		int n = (int)offline_due;
		offline_due -= n;
		static std::vector<short> buf;
		buf.resize(n * 2);
		if (n > 0) { mix(buf.data(), n); std::fwrite(buf.data(), 2, n * 2, offline); offline_frames += n; }
	}
	std::lock_guard<std::mutex> lock(mtx);
	// Up fast, down slower: like the original's move_toward 40 and 18 dB a second.
	for (int i = 0; i < 3; i++) {
		float want = layer_target[i];
		float rate = (want > layer_db[i] ? 40.0f : 18.0f) * dt;
		layer_db[i] = std::fabs(want - layer_db[i]) <= rate ? want : layer_db[i] + (want > layer_db[i] ? rate : -rate);
	}
	for (Voice& v : voices) {
		if (!v.active) continue;
		if (v.layer >= 0) v.gl = v.gr = db2lin(layer_db[v.layer]);
		else if (v.placed) place(v);
	}
}

}
