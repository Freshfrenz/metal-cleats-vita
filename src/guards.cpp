#include "guards.h"
#include "audio.h"
#include <cmath>
#include <cstdlib>

static const float TICK = 0.1f;
static const float PI = 3.14159265f;

static float wrap_pi(float a) {
	while (a > PI) a -= 2 * PI;
	while (a < -PI) a += 2 * PI;
	return a;
}
static float lerp_angle(float a, float b, float t) { return a + wrap_pi(b - a) * t; }
static float frand(float a, float b) { return a + (b - a) * (std::rand() / (float)RAND_MAX); }

// ---------------------------------------------------------------- alarm

void Alert::sighting(V3 p) {
	if (caught) return;
	last_known = p;
	contact = true;
	timer = ALERT_TIME;
	if (phase != ALERT) { alerts++; phase = ALERT; }
}

void Alert::contact_at(V3 p) {
	if (phase == ALERT) { last_known = p; contact = true; timer = ALERT_TIME; }
	else sighting(p);
}

int Alert::update(float dt) {
	if (phase == NORMAL || caught) return -1;
	if (phase == ALERT && contact) { contact = false; return -1; }
	timer -= dt;
	if (timer > 0) return -1;
	switch (phase) {
		case ALERT: timer = EVASION_TIME; phase = EVASION; break;
		case EVASION: timer = CAUTION_TIME; phase = CAUTION; break;
		case CAUTION: phase = NORMAL; break;
		default: return -1;
	}
	return phase;
}

// ---------------------------------------------------------------- guard

static const char* LINES[][3] = {
	{"Hm?", "Who's that?", "Oi..."},
	{"What was that?", "Did you hear that?", "Hello?"},
	{"HEY! STOP!", "You there! Stop!", "Security! Over here!"},
	{"Where did he go?", "He was right here...", "Come out, kid."},
	{"Must have been nothing.", "Back to work.", "Kids."},
};

void Guard::say(const char* kind) {
	int k = 0;
	const char* kinds[] = {"hm", "noise", "alarm", "lost", "calm"};
	for (int i = 0; i < 5; i++) if (std::string(kinds[i]) == kind) k = i;
	line = LINES[k][std::rand() % 3];
	line_time = 2.6f;
}

void Guard::reset(const GuardDef& d) {
	def = &d;
	state = PATROL;
	pos = d.pos;
	yaw = home_yaw = d.yaw;
	suspicion = 0; sees = false; speed = 0; friendly = false;
	index = 0; dir = 1; wait = 0; look_time = 0;
	tick = frand(0, TICK);
	path.clear(); repath = 0;
	line.clear(); line_time = 0;
	dig_spot = -1;
	for (int i = 0; i <= RAYS; i++) cone_len[i] = cone_target[i] = d.range;
}

bool Guard::can_see(const Level& level, const Target& t) const {
	if (t.hidden) return false;
	V3 to = t.pos - pos;
	to.y = 0;
	float dist = len(to);
	float reach = def->range * (t.crouching ? 0.55f : 1.0f) * t.vision_factor;
	if (dist > reach) return false;
	if (dist > def->close) {
		float c = dot(norm(to), forward());
		if (c < std::cos(def->angle_deg * PI / 180.0f * 0.5f)) return false;
	}
	// Eye to chest: blocked by anything standing between them at that height.
	float chest = t.crouching ? 0.5f : 1.1f;
	return ray_boxes(level, pos, t.pos, chest, 1.6f) >= dist - 0.05f;
}

float Guard::concern(const Target& t, const Alert& alert) const {
	if (alert.hostile()) return 1.0f;
	if (t.mascot) return 0.0f;   // nobody looks twice at the club mascot
	bool odd = t.running || t.crouching;
	if (t.zone == 0) return odd ? 0.35f : 0.0f;   // just a fan, unless he acts odd
	if (t.zone == 1) {
		// A disguise works from a distance; up close he knows his colleagues.
		float dist = len(t.pos - pos);
		return dist < 2.5f ? 0.5f : (odd ? 0.2f : 0.0f);
	}
	return 1.0f;
}

void Guard::set_state(State s, const Alert& alert) {
	state = s;
	wait = 0;
	path.clear();
	switch (s) {
		case SUSPICIOUS: look_time = 3.0f; break;
		case INVESTIGATE: look_time = 4.0f; break;
		case SEARCH: search_left = 3; focus = alert.last_known; look_time = 2.0f; break;
		default: break;
	}
}

void Guard::on_alert_phase(int phase, const Alert& alert) {
	switch (phase) {
		case Alert::ALERT:
			if (state != CHASE && len(pos - alert.last_known) < 30.0f) set_state(CHASE, alert);
			break;
		case Alert::EVASION:
			if (state == CHASE) { say("lost"); set_state(SEARCH, alert); }
			break;
		case Alert::CAUTION:
		case Alert::NORMAL:
			if (state == CHASE || state == SEARCH) { say("calm"); set_state(RETURN, alert); }
			suspicion = 0;
			break;
	}
}

void Guard::perceive(const Level& level, const Target& t, Alert& alert, const std::vector<Rect>& pub, bool& caught) {
	sees = can_see(level, t);
	float c = sees ? concern(t, alert) : 0.0f;
	if (c > 0) {
		float dist = len(t.pos - pos);
		suspicion = std::fmin(suspicion + def->suspicion_rate * t.suspicion_factor * c * lerpf(2.2f, 0.6f, clampf(dist / def->range, 0, 1)) * TICK, 1.0f);
		focus = t.pos;
		if (state == CHASE) alert.contact_at(t.pos);
		else if (suspicion >= 1.0f) {
			say("alarm");
			audio::play("sting", -4);
			set_state(CHASE, alert);
			alert.sighting(t.pos);
		} else if (suspicion > 0.3f && (state == PATROL || state == RETURN)) {
			say("hm");
			set_state(SUSPICIOUS, alert);
		}
	} else {
		suspicion = std::fmax(suspicion - 0.3f * TICK, 0.0f);
	}
	if (state == CHASE && sees && len(t.pos - pos) < def->catch_range) caught = true;
}

bool Guard::go(V3 target, float spd, float dt, const Nav& nav) {
	V3 flat = target - pos;
	flat.y = 0;
	if (len(flat) < 0.6f) return true;
	// A new path when the goal moves (a chase), never just because time passed.
	if (path.empty() || len(path_goal - target) > 0.5f) {
		path = nav.path(pos, target);
		path_goal = target;
		repath = 0.6f;
		// No way there (a can over a wall, a radio behind a counter): he looks from
		// where he is instead of standing still for ever.
		if (path.empty()) return true;
	}
	V3 next = path.front();
	V3 step = next - pos;
	step.y = 0;
	float d = len(step);
	if (d < 0.25f) {
		path.erase(path.begin());
		if (path.empty()) return len(flat) < 1.2f;
		next = path.front();
		step = next - pos;
		step.y = 0;
		d = len(step);
	}
	float mv = std::fmin(spd * dt, d);
	pos = pos + step * (mv / std::fmax(d, 1e-4f));
	speed = spd;
	yaw = lerp_angle(yaw, std::atan2(-step.x, -step.z), std::fmin(dt * 7.0f, 1.0f));
	return false;
}

void Guard::face(V3 p, float dt) {
	V3 to = p - pos;
	if (std::sqrt(to.x * to.x + to.z * to.z) > 0.2f) yaw = lerp_angle(yaw, std::atan2(-to.x, -to.z), std::fmin(dt * 5.0f, 1.0f));
}

void Guard::look_around(float dt) {
	static float clock = 0;
	clock += dt;
	yaw += std::sin(clock * 1.5f + index) * dt * 1.8f;
}

void Guard::patrol(float dt, const Nav& nav) {
	const auto& route = def->route;
	if (route.empty()) return;
	if (!go(route[index], def->walk, dt, nav)) return;
	if (route.size() == 1) {
		// A standing post: the last steps to the exact spot, then face his way.
		V3 home(route[0].x, pos.y, route[0].z);
		V3 d = home - pos;
		float l = len(d);
		if (l > 0.03f) { pos = pos + d * (std::fmin(def->walk * 0.6f * dt, l) / l); speed = def->walk * 0.6f; }
		yaw = lerp_angle(yaw, home_yaw, std::fmin(dt * 4.0f, 1.0f));
		return;
	}
	wait += dt;
	if (wait < def->wait) {
		// At a waypoint: look left and right instead of freezing.
		if (wait > 0.5f) yaw += std::cos((wait - 0.5f) / std::fmax(def->wait - 0.5f, 0.1f) * 2 * PI) * dt * 1.2f;
		return;
	}
	wait = 0;
	if (def->ping_pong) {
		if (index + dir >= (int)route.size() || index + dir < 0) dir = -dir;
		index += dir;
	} else index = (index + 1) % route.size();
}

void Guard::update(float dt, const Level& level, const Nav& nav, const Target& t, Alert& alert, const std::vector<Rect>& pub, bool& caught) {
	tick -= dt;
	if (tick <= 0) { tick = TICK; if (!friendly) perceive(level, t, alert, pub, caught); else { sees = false; suspicion = 0; } }
	if (line_time > 0) line_time -= dt;
	speed = 0;
	if (dig_spot >= 0) {
		if (state != CHASE && state != SEARCH) dig_spot = -1;
		else {
			if (go(dig_point, def->run, dt, nav) || len(pos - dig_point) < 1.4f) {
				face(dig_point, dt);
				caught = true;   // opens the bin: there he is
				dig_spot = -1;
			}
			anim += dt;
			return;
		}
	}
	switch (state) {
		case PATROL: patrol(dt, nav); break;
		case SUSPICIOUS:
			face(focus, dt);
			look_time -= dt;
			if (look_time <= 0 && suspicion < 0.25f) set_state(RETURN, alert);
			break;
		case INVESTIGATE:
			if (go(focus, def->investigate, dt, nav)) {
				look_around(dt);
				look_time -= dt;
				if (look_time <= 0) { say("calm"); set_state(RETURN, alert); }
			}
			break;
		case CHASE:
			if (go(alert.last_known, def->run, dt, nav) && !sees) look_around(dt);
			break;
		case SEARCH:
			if (go(focus, def->investigate, dt, nav)) {
				look_around(dt);
				look_time -= dt;
				if (look_time <= 0) {
					search_left--;
					look_time = 2.0f;
					focus = nav.nearest(alert.last_known + V3(frand(-5, 5), 0, frand(-5, 5)));
					path.clear();
					if (search_left <= 0) set_state(RETURN, alert);
				}
			}
			break;
		case RETURN:
			if (def->route.empty() || go(def->route[index], def->walk, dt, nav)) set_state(PATROL, alert);
			break;
	}
	anim += dt;
}

void Guard::update_cone(float dt, const Level& level) {
	cone_tick -= dt;
	if (cone_tick <= 0) {
		cone_tick = 0.1f;
		float half = def->angle_deg * PI / 180.0f * 0.5f;
		for (int i = 0; i <= RAYS; i++) {
			float a = yaw + lerpf(-half, half, i / (float)RAYS);
			V3 d(-std::sin(a), 0, -std::cos(a));
			cone_target[i] = std::fmax(ray_boxes(level, pos, pos + d * def->range, 0.4f, 1.6f) - 0.05f, 0.0f);
		}
	}
	// Glide: quick when something closer blocks the view, slower when it opens.
	float shrink = 1.0f - std::exp(-28.0f * dt), grow = 1.0f - std::exp(-10.0f * dt);
	for (int i = 0; i <= RAYS; i++) {
		float tg = cone_target[i];
		cone_len[i] = lerpf(cone_len[i], tg, tg < cone_len[i] ? shrink : grow);
	}
}

unsigned Guard::cone_color() const {
	if (state == CHASE || state == SEARCH) return 0xff2e24ff;
	if (suspicion > 0.3f || state == INVESTIGATE) return 0xffd133ff;
	return 0x59c7ffff;
}
