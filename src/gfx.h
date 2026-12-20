// Drawing: textures, character sprites, the blob shadow, a tiny text font.
// Fixed function OpenGL only, which vitaGL draws without a shader compiler.
#pragma once
#include "mathx.h"
#include "plat.h"
#include <string>
#include <vector>
#include <map>

namespace gfx {

struct Texture { GLuint id = 0; int w = 0, h = 0; };

Texture load_texture(const std::string& path, bool mipmaps, bool nearest, bool compact = false);

struct Clip { int frames = 1; float length = 1; bool loop = true; int start[5] = {}; };

struct SpriteSheet {
	Texture tex;
	int cw = 0, ch = 0, cols = 1;
	int ground[5] = {};
	std::map<std::string, Clip> clips;
	bool load(const std::string& base);
};

// A character drawn as an upright card that faces the camera (it turns
// around the vertical axis only), standing with its soles on the floor.
struct Billboard {
	V3 pos;
	float yaw = 0;          // where the character faces, radians, as Godot: 0 faces -z
	std::string clip = "Idle";
	float time = 0;
	float height_m = 1.85f;
};

// Which clip a character plays at this speed, as the original does: a jog
// for a run, a sprint only when really fast, and the walk when a sheet has no
// running clips. clip_rate keeps the feet from sliding.
std::string pick_clip(const SpriteSheet& s, float speed, bool crouched, const std::string& idle = "Idle", const std::string& walk = "Walk");
float clip_rate(const std::string& clip, float speed, float height_scale = 1.0f);

void begin_sprites(float cam_yaw);
void draw_sprite(const SpriteSheet& s, const Billboard& b);
// The frame flat on the ground along off (ground offset per metre of height).
void draw_sprite_shadow(const SpriteSheet& s, const Billboard& b, V3 off, float alpha, float ground_y);
void end_sprites();
void draw_shadows(const std::vector<V3>& feet);

// 2D overlay in screen pixels (960x544).
void begin_2d();
void rect(float x, float y, float w, float h, unsigned rgba);
void round_rect(float x, float y, float w, float h, float r_top, float r_bottom, unsigned rgba);
void image(const Texture& t, float x, float y, float w, float h, float alpha = 1.0f);
void text(float x, float y, const std::string& s, float scale, unsigned rgba);
float text_width(const std::string& s, float scale);
void end_2d();

}  // namespace gfx
