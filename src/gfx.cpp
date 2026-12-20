#include "gfx.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <cstring>
#include <fstream>
#include <sstream>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../third_party/stb_image.h"
#ifndef __vita__
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#endif
#include "../third_party/stb_easy_font.h"

namespace gfx {

// compact: 16 bits a pixel (5 bits per colour, alpha on or off) for the sprite
// sheets: half the memory, and sprites are cut out with an alpha test anyway.
// A sheet already in the upload format (tools/make_r16.py): one read, no decoding.
static bool load_r16(const std::string& png, Texture& t, bool nearest) {
	if (png.size() < 4) return false;
	std::FILE* f = std::fopen((png.substr(0, png.size() - 4) + ".r16").c_str(), "rb");
	if (!f) return false;
	char magic[4];
	unsigned w = 0, h = 0;
	bool ok = std::fread(magic, 1, 4, f) == 4 && magic[0] == 'R' && magic[1] == '1' && magic[2] == '6' &&
	          std::fread(&w, 4, 1, f) == 1 && std::fread(&h, 4, 1, f) == 1 && w > 0 && h > 0 && w <= 4096 && h <= 4096;
	std::vector<unsigned short> px;
	if (ok) {
		px.resize((size_t)w * h);
		ok = std::fread(px.data(), 2, px.size(), f) == px.size();
	}
	std::fclose(f);
	if (!ok) return false;
	t.w = (int)w; t.h = (int)h;
	glGenTextures(1, &t.id);
	glBindTexture(GL_TEXTURE_2D, t.id);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1, px.data());
	return true;
}

Texture load_texture(const std::string& path, bool mipmaps, bool nearest, bool compact) {
	Texture t;
	if (compact && !mipmaps && load_r16(path, t, nearest)) return t;
	int n = 0;
	unsigned char* px = stbi_load(path.c_str(), &t.w, &t.h, &n, 4);
	if (!px) {
		std::printf("texture missing: %s\n", path.c_str());
		return t;
	}
	glGenTextures(1, &t.id);
	glBindTexture(GL_TEXTURE_2D, t.id);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmaps ? GL_LINEAR_MIPMAP_LINEAR : (nearest ? GL_NEAREST : GL_LINEAR));
#ifndef __vita__
	if (mipmaps) glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
#endif
	if (compact) {
		std::vector<unsigned short> half((size_t)t.w * t.h);
		for (size_t i = 0; i < half.size(); i++) {
			const unsigned char* q = px + i * 4;
			auto c5 = [](unsigned char v) { return (unsigned short)((v * 31 + 127) / 255); };
			half[i] = (unsigned short)((c5(q[0]) << 11) | (c5(q[1]) << 6) | (c5(q[2]) << 1) | (q[3] >= 128 ? 1 : 0));
		}
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1, half.data());
	} else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
#ifdef __vita__
	if (mipmaps) glGenerateMipmap(GL_TEXTURE_2D);
#endif
	stbi_image_free(px);
	return t;
}

bool SpriteSheet::load(const std::string& base) {
	tex = load_texture(base + ".png", false, true, true);
	std::ifstream f(base + ".meta");
	if (!f || !tex.id) return false;
	f >> cw >> ch >> cols;
	for (int& g : ground) f >> g;
	std::string name;
	while (f >> name) {
		Clip c;
		int loop = 1;
		f >> c.frames >> c.length >> loop;
		c.loop = loop != 0;
		for (int& s : c.start) f >> s;
		clips[name] = c;
	}
	return true;
}

std::string pick_clip(const SpriteSheet& s, float speed, bool crouched, const std::string& idle, const std::string& walk) {
	std::string clip = idle;
	if (crouched) clip = speed > 0.15f ? "Crouch_Fwd" : "Crouch_Idle";
	else if (speed > 4.2f) clip = "Sprint";
	else if (speed > 2.3f) clip = "Jog_Fwd";
	else if (speed > 0.15f) clip = walk;
	if (!s.clips.count(clip)) clip = (speed > 0.15f && s.clips.count("Walk")) ? "Walk" : "Idle";
	return clip;
}

float clip_rate(const std::string& clip, float speed, float height_scale) {
	static const std::map<std::string, float> natural = {{"Walk", 1.35f}, {"Walk_Formal", 1.25f}, {"Walk_Carry", 1.3f}, {"Push", 1.1f}, {"Jog_Fwd", 3.1f}, {"Sprint", 5.2f}, {"Crouch_Fwd", 1.0f}};
	auto it = natural.find(clip);
	if (it == natural.end()) return 1.0f;
	return clampf(speed / (it->second * height_scale), 0.55f, 1.7f);
}

static float g_cam_yaw = 0;
static V3 g_right;

void begin_sprites(float cam_yaw) {
	g_cam_yaw = cam_yaw;
	g_right = V3(std::cos(cam_yaw), 0, -std::sin(cam_yaw));
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.5f);
	glColor4f(1, 1, 1, 1);
}

void draw_sprite(const SpriteSheet& s, const Billboard& b) {
	auto it = s.clips.find(b.clip);
	if (it == s.clips.end()) it = s.clips.find("Idle");
	if (it == s.clips.end()) return;
	const Clip& c = it->second;
	float len = c.length > 0.01f ? c.length : 0.01f;
	float t = c.loop ? std::fmod(b.time, len) : std::fmin(b.time, len * 0.999f);
	int f = (int)(t / len * c.frames);
	if (f >= c.frames) f = c.frames - 1;
	// Direction relative to the camera, exactly as the original
	// (character_sprite.gd): 0 faces the viewer, 4 faces away.
	float rel = b.yaw - g_cam_yaw - 3.14159265f;
	while (rel > 3.14159265f) rel -= 6.2831853f;
	while (rel < -3.14159265f) rel += 6.2831853f;
	int d = (int)std::lround(rel / (3.14159265f * 0.25f));
	bool flip = d < 0;
	d = d < 0 ? -d : d;
	if (d > 4) d = 4;
	int idx = c.start[d] + f;
	float u0 = (idx % s.cols) * s.cw / (float)s.tex.w, v0 = (idx / s.cols) * s.ch / (float)s.tex.h;
	float u1 = u0 + s.cw / (float)s.tex.w, v1 = v0 + s.ch / (float)s.tex.h;
	if (flip) std::swap(u0, u1);
	float px = b.height_m / 64.0f;               // metres per pixel at 64 px bodies
	float w = s.cw * px, h = s.ch * px;
	float below = (s.ch - s.ground[d] - 1) * px;  // pixels under the soles
	V3 base = b.pos + V3(0, -below, 0);
	V3 r = g_right * (w * 0.5f);
	glBindTexture(GL_TEXTURE_2D, s.tex.id);
	glBegin(GL_TRIANGLE_STRIP);
	glTexCoord2f(u0, v1); glVertex3f(base.x - r.x, base.y, base.z - r.z);
	glTexCoord2f(u1, v1); glVertex3f(base.x + r.x, base.y, base.z + r.z);
	glTexCoord2f(u0, v0); glVertex3f(base.x - r.x, base.y + h, base.z - r.z);
	glTexCoord2f(u1, v0); glVertex3f(base.x + r.x, base.y + h, base.z + r.z);
	glEnd();
}

// The same frame laid flat on the ground, leaning away from the sun: a shadow that
// walks and waves along with the character. off = ground offset per metre of height.
void draw_sprite_shadow(const SpriteSheet& s, const Billboard& b, V3 off, float alpha, float ground_y) {
	auto it = s.clips.find(b.clip);
	if (it == s.clips.end()) it = s.clips.find("Idle");
	if (it == s.clips.end() || !s.tex.id) return;
	const Clip& c = it->second;
	float len = c.length > 0.01f ? c.length : 0.01f;
	float t = c.loop ? std::fmod(b.time, len) : std::fmin(b.time, len * 0.999f);
	int f = (int)(t / len * c.frames);
	if (f >= c.frames) f = c.frames - 1;
	float rel = b.yaw - g_cam_yaw - 3.14159265f;
	while (rel > 3.14159265f) rel -= 6.2831853f;
	while (rel < -3.14159265f) rel += 6.2831853f;
	int d = (int)std::lround(rel / (3.14159265f * 0.25f));
	bool flip = d < 0;
	d = d < 0 ? -d : d;
	if (d > 4) d = 4;
	int idx = c.start[d] + f;
	float u0 = (idx % s.cols) * s.cw / (float)s.tex.w, v0 = (idx / s.cols) * s.ch / (float)s.tex.h;
	float u1 = u0 + s.cw / (float)s.tex.w, v1 = v0 + s.ch / (float)s.tex.h;
	if (flip) std::swap(u0, u1);
	float px = b.height_m / 64.0f;
	float w = s.cw * px, h = s.ch * px;
	float below = (s.ch - s.ground[d] - 1) * px;
	// The feet stay on the spot; the rest of the picture falls along off. Someone off the
	// ground (a jump, the fence) has his shadow further along.
	float lift = std::fmax(b.pos.y - ground_y, 0.0f);
	V3 base = V3(b.pos.x, ground_y + 0.03f, b.pos.z) + off * (lift - below);
	V3 top = base + off * h;
	// The picture's own width axis: the shadow is the standing sprite projected along
	// the sun, so the feet of the shadow sit exactly under the feet of the sprite.
	V3 r = g_right * (w * 0.5f);
	glBindTexture(GL_TEXTURE_2D, s.tex.id);
	glColor4f(0.04f, 0.05f, 0.11f, alpha);
	glBegin(GL_TRIANGLE_STRIP);
	glTexCoord2f(u0, v1); glVertex3f(base.x - r.x, base.y, base.z - r.z);
	glTexCoord2f(u1, v1); glVertex3f(base.x + r.x, base.y, base.z + r.z);
	glTexCoord2f(u0, v0); glVertex3f(top.x - r.x, top.y, top.z - r.z);
	glTexCoord2f(u1, v0); glVertex3f(top.x + r.x, top.y, top.z + r.z);
	glEnd();
}

void end_sprites() { glDisable(GL_ALPHA_TEST); }

void draw_shadows(const std::vector<V3>& feet) {
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(-1.0f, -6.0f);
	for (const V3& p : feet) {
		glBegin(GL_TRIANGLE_FAN);
		glColor4f(0.05f, 0.05f, 0.1f, 0.42f);
		glVertex3f(p.x, p.y + 0.026f, p.z);
		glColor4f(0.05f, 0.05f, 0.1f, 0.0f);
		for (int i = 0; i <= 12; i++) {
			float a = i * 6.2831853f / 12;
			glVertex3f(p.x + std::cos(a) * 0.42f, p.y + 0.026f, p.z + std::sin(a) * 0.3f);
		}
		glEnd();
	}
	glDisable(GL_POLYGON_OFFSET_FILL);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	glColor4f(1, 1, 1, 1);
}

void begin_2d() {
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, plat::W, plat::H, 0, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_FOG);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

static void color(unsigned rgba) {
	glColor4ub(rgba >> 24, (rgba >> 16) & 255, (rgba >> 8) & 255, rgba & 255);
}

void rect(float x, float y, float w, float h, unsigned rgba) {
	color(rgba);
	glBegin(GL_TRIANGLE_STRIP);
	glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x, y + h); glVertex2f(x + w, y + h);
	glEnd();
}

// A rectangle with rounded corners (top and bottom radius apart, for a screen
// whose top bar is a different colour).
void round_rect(float x, float y, float w, float h, float rt, float rb, unsigned rgba) {
	color(rgba);
	rt = std::fmin(rt, std::fmin(w, h) * 0.5f);
	rb = std::fmin(rb, std::fmin(w, h) * 0.5f);
	auto box = [](float x0, float y0, float x1, float y1) {
		if (x1 <= x0 || y1 <= y0) return;
		glVertex2f(x0, y0); glVertex2f(x1, y0); glVertex2f(x1, y1);
		glVertex2f(x0, y0); glVertex2f(x1, y1); glVertex2f(x0, y1);
	};
	auto corner = [](float cx, float cy, float r, float a0) {
		const int N = 8;
		for (int i = 0; i < N; i++) {
			float b0 = a0 + i * 1.5707963f / N, b1 = a0 + (i + 1) * 1.5707963f / N;
			glVertex2f(cx, cy); glVertex2f(cx + std::cos(b0) * r, cy + std::sin(b0) * r); glVertex2f(cx + std::cos(b1) * r, cy + std::sin(b1) * r);
		}
	};
	glBegin(GL_TRIANGLES);
	box(x + rt, y, x + w - rt, y + rt);                       // top strip between the corners
	box(x, y + rt, x + w, y + h - rb);                        // the middle
	box(x + rb, y + h - rb, x + w - rb, y + h);               // bottom strip
	if (rt > 0) { corner(x + rt, y + rt, rt, 3.1415927f); corner(x + w - rt, y + rt, rt, 4.712389f); }
	if (rb > 0) { corner(x + w - rb, y + h - rb, rb, 0.0f); corner(x + rb, y + h - rb, rb, 1.5707963f); }
	glEnd();
}

void image(const Texture& t, float x, float y, float w, float h, float alpha) {
	if (!t.id) return;
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, t.id);
	glColor4f(1, 1, 1, alpha);
	glBegin(GL_TRIANGLE_STRIP);
	glTexCoord2f(0, 0); glVertex2f(x, y);
	glTexCoord2f(1, 0); glVertex2f(x + w, y);
	glTexCoord2f(0, 1); glVertex2f(x, y + h);
	glTexCoord2f(1, 1); glVertex2f(x + w, y + h);
	glEnd();
	glDisable(GL_TEXTURE_2D);
}

// The UI font: Open Sans SemiBold (the original's font), baked at several sizes with an
// outline by tools/make_font.py. MC_FONT=old brings back the tiny stroke font.
struct Glyph { float x = 0, y = 0, w = 0, h = 0, xoff = 0, yoff = 0, adv = 0; };
struct FontSize { int size = 0; float asc = 0, cap = 0, line = 0; int outlined = 1; Glyph g[96]; };
static std::vector<FontSize> font_sizes;
static Texture font_tex;
static bool font_tried = false, old_font = false;

static void load_font() {
	font_tried = true;
	old_font = std::getenv("MC_FONT") && std::string(std::getenv("MC_FONT")) == "old";
	if (old_font) return;
	std::FILE* f = std::fopen(plat::data_path("ui/font.txt").c_str(), "r");
	if (!f) { old_font = true; return; }
	char kind[4];
	while (std::fscanf(f, "%3s", kind) == 1) {
		if (kind[0] == 'S') {
			FontSize fs;
			if (std::fscanf(f, "%d %f %f %f %d", &fs.size, &fs.asc, &fs.cap, &fs.line, &fs.outlined) != 5) break;
			font_sizes.push_back(fs);
		} else {
			int size, code;
			Glyph g;
			if (std::fscanf(f, "%d %d %f %f %f %f %f %f %f", &size, &code, &g.x, &g.y, &g.w, &g.h, &g.xoff, &g.yoff, &g.adv) != 9) break;
			if (!font_sizes.empty() && code >= 32 && code < 128) font_sizes.back().g[code - 32] = g;
		}
	}
	std::fclose(f);
	font_tex = load_texture(plat::data_path("ui/font.png"), false, false);
	if (!font_tex.id || font_sizes.empty()) old_font = true;
}

// The stroke font's capitals are 7 px at scale 1; the new one is a touch larger.
// Light text gets the outline, dark text on a light panel is drawn plain.
static const FontSize& pick_size(float scale, float& k, bool outlined = true) {
	float want = 7.0f * scale * 1.15f;
	const FontSize* best = nullptr;
	for (const FontSize& fs : font_sizes)
		if (fs.outlined == (outlined ? 1 : 0) && (!best || std::fabs(fs.cap - want) < std::fabs(best->cap - want))) best = &fs;
	if (!best) best = &font_sizes[0];
	k = want / best->cap;
	return *best;
}

float text_width(const std::string& s, float scale) {
	if (!font_tried) load_font();
	if (old_font) return s.size() * 6.0f * scale;
	float k;
	const FontSize& fs = pick_size(scale, k);
	float w = 0;
	for (unsigned char c : s) if (c >= 32 && c < 128) w += fs.g[c - 32].adv;
	return w * k;
}

void text(float x, float y, const std::string& s, float scale, unsigned rgba) {
	if (!font_tried) load_font();
	if (!old_font) {
		float k;
		float lum = ((rgba >> 24) & 255) * 0.3f + ((rgba >> 16) & 255) * 0.59f + ((rgba >> 8) & 255) * 0.11f;
		const FontSize& fs = pick_size(scale, k, lum > 110);
		float top = fs.asc - fs.cap;   // from the ascender line down to the top of a capital
		float iw = 1.0f / font_tex.w, ih = 1.0f / font_tex.h;
		glDisable(GL_ALPHA_TEST);
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, font_tex.id);
		color(rgba);
		glBegin(GL_TRIANGLES);
		float px = x;
		for (unsigned char c : s) {
			if (c < 32 || c >= 128) continue;
			const Glyph& g = fs.g[c - 32];
			if (g.w > 0) {
				float x0 = std::floor(px + g.xoff * k + 0.5f), y0 = std::floor(y + (g.yoff - top) * k + 0.5f);
				float x1 = x0 + g.w * k, y1 = y0 + g.h * k;
				float u0 = g.x * iw, v0 = g.y * ih, u1 = (g.x + g.w) * iw, v1 = (g.y + g.h) * ih;
				glTexCoord2f(u0, v0); glVertex2f(x0, y0);
				glTexCoord2f(u1, v0); glVertex2f(x1, y0);
				glTexCoord2f(u1, v1); glVertex2f(x1, y1);
				glTexCoord2f(u0, v0); glVertex2f(x0, y0);
				glTexCoord2f(u1, v1); glVertex2f(x1, y1);
				glTexCoord2f(u0, v1); glVertex2f(x0, y1);
			}
			px += g.adv * k;
		}
		glEnd();
		glDisable(GL_TEXTURE_2D);
		return;
	}
	static char buf[60000];
	int quads = stb_easy_font_print(0, 0, (char*)s.c_str(), nullptr, buf, sizeof(buf));
	color(rgba);
	glBegin(GL_TRIANGLES);
	for (int q = 0; q < quads; q++) {
		float* v = (float*)(buf + q * 64);
		const int order[6] = {0, 1, 2, 0, 2, 3};
		for (int k : order) glVertex2f(x + v[k * 4] * scale, y + v[k * 4 + 1] * scale);
	}
	glEnd();
}

void end_2d() {
	glDisable(GL_BLEND);
	glEnable(GL_CULL_FACE);
	glEnable(GL_DEPTH_TEST);
	glColor4f(1, 1, 1, 1);
}

}  // namespace gfx
