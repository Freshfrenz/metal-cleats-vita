// A level exported from MetalCleats2 (tools/export_level.gd): static geometry
// with the light already in the vertex colours, cut into chunks so only what
// is on screen gets drawn, plus the collision boxes.
#pragma once
#include "gfx.h"
#include <string>
#include <map>
#include <vector>

struct Vertex { float x, y, z, u, v; unsigned char r, g, b, a; };

enum BatchFlags { ALPHA_TEST = 1, BLEND = 2, CUTAWAY = 4, UNSHADED = 8, ROOF = 32, FANS = 64 };

struct Chunk {
	int tex = -1;
	unsigned flags = 0;
	V3 lo, hi;
	GLuint vbo = 0;
	int count = 0;
	std::vector<Vertex> verts;   // kept until uploaded
};

struct Box { V3 c, size; float yaw; };   // collision, turned around the vertical axis

// Someone in the background: stands about or walks a route, back and forth.
struct Extra {
	std::string name, look, idle = "Idle", walk = "Walk";
	std::string gesture;      // a one-off clip (Interact, Yes), played once over the idle
	float gesture_time = -1, cheer_time = 0;
	V3 pos;
	float yaw = 0, speed = 1.2f, wait = 2.0f, height = 1.0f;
	bool loop = true;
	std::vector<V3> points;
	int index = 0, dir = 1;
	float timer = 0, anim = 0;
	bool walking = false;
	bool hidden = false;   // waits off stage until the level's story needs it
	void update(float dt);
	// Directed by the story: walk this way once, play a clip once, jump for joy, look at someone.
	void go(const std::vector<V3>& pts, float spd) { points = pts; index = 0; dir = 1; loop = false; speed = spd; timer = 0; wait = 0.1f; }
	void play(const std::string& clip, float delay = 0) { gesture = clip; gesture_time = -delay; }
	void cheer(float seconds) { cheer_time = seconds; gesture = "Yes"; gesture_time = 0; }
	void face(V3 at) { V3 d = at - pos; yaw = std::atan2(-d.x, -d.z); }
};

// A guard as the level places him; the live guard is in guards.h.
struct GuardDef {
	std::string name, look;
	V3 pos;
	float yaw = 0, height = 1, wait = 2, walk = 1.7f, investigate = 2.3f, run = 4.0f;
	float range = 10.5f, angle_deg = 95, close = 1.8f, suspicion_rate = 1.5f, catch_range = 1.15f;
	bool ping_pong = false;
	std::vector<V3> route;
};

struct Rect { float x, z, w, d; bool has(V3 p) const { return p.x >= x && p.x <= x + w && p.z >= z && p.z <= z + d; } };

struct CheckpointDef { V3 pos; float yaw, w, d; };

// Something Milan can use, a gate, a trigger: its kind and its settings from Godot.
struct Object {
	std::string type, name;
	V3 pos, size;
	float yaw = 0;
	std::map<std::string, std::string> props;
	// Live state, used by the game.
	bool gone = false;
	float open = 0;        // gates, barrier, doors: 0 closed .. 1 open
	bool fired = false;    // triggers
	bool asked = false;
	signed char was = -1;  // last open/closed, for the sound when it turns    // people Milan talks to
	std::string s(const std::string& k, const std::string& def = "") const;
	float f(const std::string& k, float def = 0) const;
	bool b(const std::string& k) const;
	V3 forward() const { return V3(-std::sin(yaw), 0, -std::cos(yaw)); }
	V3 right() const { return V3(std::cos(yaw), 0, -std::sin(yaw)); }
};

// A part that moves (gate panel, barrier arm, door leaf, an arriving car),
// drawn with its own transform.
struct Movable {
	std::string id;
	float frame[16];
	V3 origin, x_axis;
	std::vector<Chunk> chunks;
};

struct Zone { std::string kind, id; Rect r; };

// Supporters on a square: walk from a to b and back with a pause, or stand.
struct CrowdMember { V3 a, b; float speed = 1, phase = 0, facing = 0; int look = 0; };
struct Crowd { std::vector<std::string> looks; std::vector<CrowdMember> people; };
// A ground rectangle with a number: camera distance, or a room.
struct AreaRect { Rect r; float value = 0; };

struct Level {
	std::vector<gfx::Texture> textures;
	std::vector<Chunk> chunks;
	std::vector<Box> boxes;
	V3 start;
	std::vector<Extra> extras;
	std::vector<GuardDef> guards;
	std::vector<Rect> public_zones;
	std::vector<CheckpointDef> checkpoints;
	std::vector<Object> objects;
	std::vector<Movable> movables;
	std::vector<Zone> zones;
	std::vector<Crowd> crowds;
	std::vector<AreaRect> camera_zones, buildings;
	float fan_time = 0;   // the fans in the stands jump in four groups
	Movable* movable(const std::string& id);
	// extra: applied in world space before the part's own frame; local: after it.
	void draw_movable(const Movable& m, const float* extra, const float* local = nullptr);
	int tris_total = 0;

	bool load(const std::string& mcl, const std::string& tex_list);
	void unload();
	// Returns triangles drawn.
	int draw(const Frustum& fr, V3 focus);
	// Pushes a circle (feet of a character) out of the walls.
	V3 collide(V3 from, V3 to, float radius) const;
};
