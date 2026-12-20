// The guards and the alarm, ported from MetalCleats2 (scripts/ai/guard.gd and
// autoload/alert_manager.gd). A person, not a turret: walks a route, sees what
// is in front of him and not behind a wall, gets curious before he gets
// angry, and gives up after a while.
#pragma once
#include "world.h"
#include <string>
#include <vector>

// What the guards need to know about Milan.
struct Target {
	V3 pos;
	bool crouching = false;
	bool running = false;
	bool hidden = false;
	float vision_factor = 1.0f, suspicion_factor = 1.0f;   // difficulty: Relaxed sees less, slower
	int zone = 2;            // 0 public ground, 1 allowed there (disguise, pass), 2 trespassing
	bool mascot = false;
};

struct Alert {
	enum Phase { NORMAL, CAUTION, ALERT, EVASION };
	static constexpr float ALERT_TIME = 10, EVASION_TIME = 16, CAUTION_TIME = 25;
	Phase phase = NORMAL;
	float timer = 0;
	V3 last_known;
	bool contact = false, caught = false;
	int alerts = 0;
	bool hostile() const { return phase == ALERT || phase == EVASION; }
	void reset() { *this = Alert(); }
	void sighting(V3 p);
	void contact_at(V3 p);
	// Returns the phase it moved to, or -1 when nothing changed.
	int update(float dt);
};

struct Guard {
	enum State { PATROL, SUSPICIOUS, INVESTIGATE, CHASE, SEARCH, RETURN };
	const GuardDef* def = nullptr;
	State state = PATROL;
	V3 pos;
	float yaw = 0, home_yaw = 0;
	float suspicion = 0;
	bool sees = false;
	bool friendly = false;   // level 4 after the handover: "He's with Leon?!"
	float speed = 0, anim = 0;
	int index = 0, dir = 1;
	float wait = 0, look_time = 0, tick = 0;
	int search_left = 0;
	V3 focus;
	// Path following.
	std::vector<V3> path;
	V3 path_goal;
	float repath = 0;
	// Speech above his head.
	std::string line;
	float line_time = 0;
	// The view cone: one length per ray, gliding towards what the rays hit.
	static constexpr int RAYS = 32;
	float cone_len[RAYS + 1] = {}, cone_target[RAYS + 1] = {};
	float cone_tick = 0;
	// Saw Milan climb into a hiding spot during a chase: goes there and opens it.
	int dig_spot = -1;
	V3 dig_point;

	void reset(const GuardDef& d);
	void say(const char* kind);
	void update(float dt, const Level& level, const Nav& nav, const Target& t, Alert& alert, const std::vector<Rect>& pub, bool& caught);
	void on_alert_phase(int phase, const Alert& alert);
	void update_cone(float dt, const Level& level);
	unsigned cone_color() const;   // rgba
	V3 forward() const { return V3(-std::sin(yaw), 0, -std::cos(yaw)); }

private:
	bool can_see(const Level& level, const Target& t) const;
	float concern(const Target& t, const Alert& alert) const;
	void perceive(const Level& level, const Target& t, Alert& alert, const std::vector<Rect>& pub, bool& caught);
	bool go(V3 target, float speed, float dt, const Nav& nav);
	void face(V3 p, float dt);
	void look_around(float dt);
public:
	void set_state(State s, const Alert& alert);
private:
	void patrol(float dt, const Nav& nav);
};
