#include <set>
#include "game.h"
#include "audio.h"

static const float LANE_X = 4.0f, BARRIER_Z = 12.5f;   // level 1: the car lane and the barrier
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

static const float PI = 3.14159265f;
static const float WALK = 2.0f, RUN = 4.6f, SNEAK = 1.2f;
static const float YAW_DEG = 45.0f, PITCH_DEG = 35.264f, FOV_DEG = 18.0f, DISTANCE = 26.0f;
static const float REACH = 1.4f;
static const std::string MILAN_LOOK = "teen_hoodie_hair_buzzed_n_8c6140";

// ------------------------------------------------------------------ texts

static std::string unescape(std::string t) {
	std::string o;
	for (size_t i = 0; i < t.size(); i++) {
		if (t[i] == '\\' && i + 1 < t.size() && t[i + 1] == 'n') { o += '\n'; i++; }
		else o += t[i];
	}
	return o;
}

void Texts::load(const std::string& path) {
	std::ifstream f(path);
	std::string line;
	while (std::getline(f, line)) {
		std::vector<std::string> c;
		std::stringstream ss(line);
		std::string part;
		while (std::getline(ss, part, '\t')) c.push_back(part);
		if (c.empty()) continue;
		if (c[0] == "N" && c.size() >= 4) notes[c[1]] = {unescape(c[2]), unescape(c[3])};
		else if (c[0] == "O" && c.size() >= 3) objectives[c[1]] = c[2];
		else if (c[0] == "C" && c.size() >= 3) convs[c[1]].title = c[2];
		else if (c[0] == "L" && c.size() >= 4) convs[c[1]].lines.push_back({c[2], unescape(c[3])});
		else if (c[0] == "Q" && c.size() >= 2) quips.push_back(unescape(c[1]));
	}
}

// ------------------------------------------------------------------ helpers

static float wrap_pi(float a) {
	while (a > PI) a -= 2 * PI;
	while (a < -PI) a += 2 * PI;
	return a;
}

static std::vector<std::string> wrap_text(const std::string& t, size_t width) {
	std::vector<std::string> out;
	std::stringstream paras(t);
	std::string para;
	while (std::getline(paras, para, '\n')) {
		std::stringstream words(para);
		std::string w, line;
		while (words >> w) {
			if (!line.empty() && line.size() + 1 + w.size() > width) { out.push_back(line); line.clear(); }
			line += (line.empty() ? "" : " ") + w;
		}
		out.push_back(line);
	}
	return out;
}

static float tw(const std::string& s, float scale) { return gfx::text_width(s, scale); }

static void centered(float x, float y, const std::string& s, float scale, unsigned rgba, bool box = true) {
	float w = tw(s, scale);
	if (box) gfx::rect(x - w * 0.5f - 6, y - 4, w + 12, 7 * scale + 8, 0x00000088);
	gfx::text(x - w * 0.5f, y, s, scale, rgba);
}

static bool to_screen(const M4& vp, V3 p, float& sx, float& sy) {
	const float* m = vp.m;
	float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
	float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
	float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
	if (w <= 0.01f) return false;
	sx = (x / w * 0.5f + 0.5f) * plat::W;
	sy = (1.0f - (y / w * 0.5f + 0.5f)) * plat::H;
	return true;
}

static void translate(float* m, V3 t) {
	for (int i = 0; i < 16; i++) m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
	m[12] = t.x; m[13] = t.y; m[14] = t.z;
}

// Distance from p to an object's box (turned with the object), flat.
static float box_dist(const Object& o, V3 p, float pad = 0) {
	float cs = std::cos(o.yaw), sn = std::sin(o.yaw);
	float dx = p.x - o.pos.x, dz = p.z - o.pos.z;
	float lx = dx * cs - dz * sn, lz = dx * sn + dz * cs;
	float ex = std::fmax(std::fabs(lx) - (o.size.x * 0.5f + pad), 0.0f);
	float ez = std::fmax(std::fabs(lz) - (o.size.z * 0.5f + pad), 0.0f);
	return std::sqrt(ex * ex + ez * ez);
}

static V3 exit_point(const Object& o) { return o.pos + o.forward() * o.f("exit_distance", 1.0f); }

// ------------------------------------------------------------------ setup

gfx::SpriteSheet& Game::sheet(const std::string& look) {
	if (!sheets.count(look)) sheets[look].load(plat::data_path("sprites/" + look));
	return sheets[look];
}

bool Game::init() {
	const float pitch = PITCH_DEG * PI / 180.0f;
	cam_yaw = YAW_DEG * PI / 180.0f;
	cam_dir = V3(std::sin(cam_yaw) * std::cos(pitch), std::sin(pitch), std::cos(cam_yaw) * std::cos(pitch));
	proj = M4::perspective(FOV_DEG, plat::W / (float)plat::H, 1.0f, 120.0f);
	int first = 1;
	if (const char* l = std::getenv("MC_LEVEL")) first = std::atoi(l);
	if (!load_level(first)) return false;
	new_game(first);
	return true;
}

// Everything of one level: geometry, people, texts, floors, air.
bool Game::load_level(int n) {
	if (n < 1 || n > 4) return false;
	// A plain card while the level loads, with a bar that fills as it goes. The card
	// is drawn twice at the start so it is on screen before the work begins (the Vita
	// shows a frame one swap later), and again now and then so it never looks frozen.
	bool show_card = story || std::getenv("MC_TITLE");
	auto card = [&](float progress) {
		if (!show_card) return;
		static const char* names[] = {"THE PARKING", "THE TRAINING COMPLEX", "THE STADIUM", "KICK OFF"};
		static const char* whens[] = {"SATURDAY 11:00", "SATURDAY 13:00", "SATURDAY 18:45", "SATURDAY 20:30"};
		plat::viewport();
		glClearColor(0.06f, 0.07f, 0.1f, 1);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		gfx::begin_2d();
		char head[32];
		std::snprintf(head, sizeof(head), "LEVEL %d", n);
		centered(plat::W * 0.5f, plat::H * 0.36f, head, 2.0f, 0xf2c94cff, false);
		centered(plat::W * 0.5f, plat::H * 0.36f + 40, names[n - 1], 3.6f, 0xffffffff, false);
		centered(plat::W * 0.5f, plat::H * 0.36f + 100, whens[n - 1], 1.6f, 0xffffffaa, false);
		const float bw = 240, bx = (plat::W - bw) * 0.5f, by = plat::H - 64;
		gfx::rect(bx, by, bw, 4, 0xffffff22);
		gfx::rect(bx, by, bw * clampf(progress, 0, 1), 4, 0xdc1a22ff);
		gfx::end_2d();
		plat::swap();
	};
	card(0);
	card(0);
	std::string base = "levels/level" + std::to_string(n);
	double t_start = plat::now();
	Level fresh;
	level.unload();
	if (!level.load(plat::data_path(base + ".mcl"), plat::data_path(base + ".tex"))) return false;
	card(0.35f);
	// levelN.dress (optional): other clothes for people of the level, by name.
	if (std::FILE* df = std::fopen(plat::data_path(base + ".dress").c_str(), "r")) {
		char name[128], look[256];
		while (std::fscanf(df, " %127s", name) == 1) {
			if (name[0] == '#') { int c; while ((c = std::fgetc(df)) != '\n' && c != EOF) {} continue; }
			if (std::fscanf(df, " %255s", look) != 1) break;
			for (Extra& e : level.extras) if (e.name == name) e.look = look;
		}
		std::fclose(df);
	}
	// levelN.decor (optional): doorways into the stand and such, drawn over the level.
	openings.clear();
	if (std::FILE* df = std::fopen(plat::data_path(base + ".decor").c_str(), "r")) {
		char kind[64];
		while (std::fscanf(df, " %63s", kind) == 1) {
			if (kind[0] == '#' || std::string(kind) != "opening") { int c; while ((c = std::fgetc(df)) != '\n' && c != EOF) {} continue; }
			Opening o;
			float yaw_deg = 0;
			if (std::fscanf(df, "%f %f %f %f %f %f", &o.pos.x, &o.pos.y, &o.pos.z, &o.w, &o.h, &yaw_deg) == 6) {
				o.yaw = yaw_deg * PI / 180.0f;
				openings.push_back(o);
			}
		}
		std::fclose(df);
	}
	load_photos(base);
	load_radios(base);
	// Decode now what may play in the middle of the action, not when it first sounds.
	if (!radios.empty()) for (int i = 0; i < 5; i++) audio::preload("radio_" + std::to_string(i));
	for (const char* s : {"click", "whoosh", "bird_0", "bird_1", "bird_2", "bird_3", "bird_4", "bird_5"}) audio::preload(s);
	// levelN.walkers (optional): extra people with a route, walked there and back.
	if (std::FILE* wf = std::fopen(plat::data_path(base + ".walkers").c_str(), "r")) {
		char line[512];
		while (std::fgets(line, sizeof(line), wf)) {
			if (line[0] == '#' || line[0] == '\n') continue;
			std::istringstream in(line);
			Extra e;
			if (!(in >> e.name >> e.look >> e.walk >> e.speed >> e.wait)) continue;
			std::string pt;
			while (in >> pt) {
				float x, z;
				if (std::sscanf(pt.c_str(), "%f,%f", &x, &z) == 2) e.points.push_back(V3(x, 0, z));
			}
			if (e.points.empty()) continue;
			e.pos = e.points[0];
			e.loop = true;
			level.extras.push_back(e);
		}
		std::fclose(wf);
	}
	// levelN.crowd (optional): the clothes of the walking crowd, one look per line, in place of
	// the ones in the level file. Level 3 uses it for supporters instead of football kits.
	if (std::FILE* cf = std::fopen(plat::data_path(base + ".crowd").c_str(), "r")) {
		std::vector<std::string> looks;
		char line[256];
		while (std::fgets(line, sizeof(line), cf)) {
			std::string l = line;
			while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
			if (!l.empty() && l[0] != '#') looks.push_back(l);
		}
		std::fclose(cf);
		if (!looks.empty())
			for (Crowd& c : level.crowds) {
				c.looks = looks;
				// Spread the looks so neighbours seldom match: a step of 5 through the list.
				for (size_t k = 0; k < c.people.size(); k++) c.people[k].look = (int)((k * 5 + k / looks.size()) % looks.size());
			}
	}
	level_no = n;
	texts = Texts();
	texts.load(plat::data_path("text/level" + std::to_string(n) + ".txt"));
	surfaces.clear();
	{
		// Footstep floors, exported from the level (x z width depth kind).
		std::FILE* f = std::fopen(plat::data_path(base + ".surf").c_str(), "r");
		char kind[32];
		Surface sf;
		while (f && std::fscanf(f, "%f %f %f %f %31s", &sf.x, &sf.z, &sf.w, &sf.d, kind) == 5) { sf.kind = kind; surfaces.push_back(sf); }
		if (f) std::fclose(f);
	}
	{
		// The air: fog colour, also behind everything.
		haze[0] = 0.80f; haze[1] = 0.85f; haze[2] = 0.91f;
		sun_dir = norm(V3(0.5f, 0.7f, 0.3f));
		sun_energy = 1.5f;
		std::FILE* f = std::fopen(plat::data_path(base + ".env").c_str(), "r");
		char key[32];
		float r, g, b;
		lamps.clear();
		room_lights.clear();
		shafts.clear();
		while (f && std::fscanf(f, "%31s %f %f %f", key, &r, &g, &b) == 4) {
			std::string k = key;
			if (k == "fog") { haze[0] = r; haze[1] = g; haze[2] = b; }
			else if (k == "sun") {
				sun_dir = norm(V3(r, g, b));
				if (std::fscanf(f, "%f", &sun_energy) != 1) sun_energy = 1.5f;
			}
			else if (k == "shaft") {
				Shaft sh;
				sh.c[0] = V3(r, g, b);
				bool ok = true;
				for (int i = 1; i < 4 && ok; i++) ok = std::fscanf(f, "%f %f %f", &sh.c[i].x, &sh.c[i].y, &sh.c[i].z) == 3;
				sh.phase = shafts.size() * 2.1f;
				if (ok) shafts.push_back(sh);
			}
			else if (k == "light") {
				RoomLight l;
				l.pos = V3(r, g, b);
				if (std::fscanf(f, "%f %f %f %f %f", &l.r, &l.g, &l.b, &l.energy, &l.range) == 5) room_lights.push_back(l);
			}
			else if (k == "dusk") { dusk_start = r; dusk_spread = g; }
			else if (k == "lamp") {
				Lamp l;
				l.pos = V3(r, g, b);
				if (std::fscanf(f, "%f %f %f %f %f", &l.r, &l.g, &l.b, &l.energy, &l.reach) == 5) lamps.push_back(l);
			}
		}
		if (f) std::fclose(f);
		// Dark fog means evening or night: lamps count for more.
		float lum = haze[0] * 0.3f + haze[1] * 0.59f + haze[2] * 0.11f;
		night = clampf((0.9f - lum) / 0.6f, 0.0f, 1.0f);
		for (RoomLight& l : room_lights) l.room = room_at(l.pos);
		mood[0] = mood[1] = mood[2] = 1;
	}
	double t_level = plat::now();
	nav = Nav();
	nav.build(level, 0.35f);
	double t_nav = plat::now();
	build_shadows();
	double t_shadow = plat::now();
	build_life();
	if (std::getenv("MC_NAVMAP")) {
		for (float z = -22; z <= 10; z += 1.0f) {
			std::string row;
			for (float x = -26; x <= 26; x += 0.5f) {
				int r = room_at(V3(x, 0, z));
				row += nav.walkable(x, z) ? (r >= 0 ? (char)('a' + r) : '.') : '#';
			}
			std::printf("%6.1f %s\n", z, row.c_str());
		}
	}
	// Sprite sheets: the ones this level needs are loaded first (sheets already in memory,
	// like Milan's, are kept), then the ones of the old level are let go. Deleting first made
	// the Vita hand the freed texture names straight to the new sheets while the old memory
	// was still being released, and Milan came out invisible in level 2.
	std::set<std::string> need;
	need.insert(MILAN_LOOK);
	for (const Extra& e : level.extras) need.insert(e.look);
	for (const GuardDef& d : level.guards) need.insert(d.look);
	for (const Object& o : level.objects) {
		if (!o.s("look").empty()) need.insert(o.s("look"));
		if (o.type == "tv_crew") { need.insert(o.s("cameraman")); need.insert(o.s("reporter")); }
	}
	for (const Crowd& c : level.crowds) for (const std::string& l : c.looks) need.insert(l);
	if (n == 4) need.insert("leonal_gold_hair_long_b_1f140f");
	if (story && !p.look.empty()) need.insert(p.look);   // a disguise Milan still wears
	size_t done_sheets = 0;
	for (const std::string& l : need) {
		if (!sheets.count(l) && (done_sheets % 4) == 0) card(0.45f + 0.5f * done_sheets / std::max<size_t>(need.size(), 1));
		done_sheets++;
		gfx::SpriteSheet& sh = sheet(l);
		if (!sh.tex.id) { std::string m = "sprites: could not load " + l; plat::mark(m.c_str()); }
	}
	glFinish();
	for (auto it = sheets.begin(); it != sheets.end();) {
		if (need.count(it->first)) { ++it; continue; }
		if (it->second.tex.id) glDeleteTextures(1, &it->second.tex.id);
		it = sheets.erase(it);
	}
	double t_sprites = plat::now();
	card(1.0f);
	std::printf("load: level %.2fs, nav %.2fs, shadows %.2fs, sprites %.2fs\n", t_level - t_start, t_nav - t_level, t_shadow - t_nav, t_sprites - t_shadow);
	// Tests: a level without guards, to walk a whole route (MC_NOGUARDS).
	if (std::getenv("MC_NOGUARDS")) level.guards.clear();
	guards.clear();
	guards.resize(level.guards.size());
	tv.clear();
	story = make_story(n, *this);
	std::printf("game: level %d, %zu guards, %zu objects, %zu moving parts, %zu zones, %zu notes, %zu crowds, %zu rooms\n", n, guards.size(), level.objects.size(), level.movables.size(), level.zones.size(), texts.notes.size(), level.crowds.size(), level.buildings.size());
	// Tests: the walk grid, boxes and people of the level for a map from above (MC_MAPFILE).
	if (const char* mf = std::getenv("MC_MAPFILE")) {
		if (FILE* f = std::fopen(mf, "w")) {
			std::fprintf(f, "nav %f %f %f %d %d\n", nav.x0, nav.z0, nav.cell, nav.w, nav.h);
			for (int z = 0; z < nav.h; z++) {
				for (int x = 0; x < nav.w; x++) std::fputc(nav.blocked[z * nav.w + x] ? '#' : '.', f);
				std::fputc('\n', f);
			}
			for (const Box& b : level.boxes) std::fprintf(f, "box %f %f %f %f %f %f %f\n", b.c.x, b.c.y, b.c.z, b.size.x, b.size.y, b.size.z, b.yaw);
			for (const Extra& e : level.extras) std::fprintf(f, "extra %f %f %s\n", e.pos.x, e.pos.z, e.name.c_str());
			for (const GuardDef& d : level.guards) std::fprintf(f, "guard %f %f\n", d.pos.x, d.pos.z);
			std::fprintf(f, "start %f %f\n", p.pos.x, p.pos.z);
			std::fclose(f);
		}
	}
	if (std::getenv("MC_BOXES"))
		for (const Box& b : level.boxes)
			std::printf("  box (%.1f %.1f %.1f) size %.1f %.1f %.1f yaw %.2f\n", b.c.x, b.c.y, b.c.z, b.size.x, b.size.y, b.size.z, b.yaw);
	if (std::getenv("MC_LIST"))
		for (const Extra& e : level.extras)
			std::printf("  extra %-14s %-40s (%.1f, %.1f) points %zu hidden %d\n", e.name.c_str(), e.look.c_str(), e.pos.x, e.pos.z, e.points.size(), (int)e.hidden);
	if (std::getenv("MC_LIST"))
		for (const Object& o : level.objects) {
			std::printf("  %-16s %-20s (%.1f, %.1f) yaw %.2f size %.1f %.1f :", o.type.c_str(), o.name.c_str(), o.pos.x, o.pos.z, o.yaw, o.size.x, o.size.z);
			for (auto& kv : o.props) if (kv.first != "script") std::printf(" %s=%s", kv.first.c_str(), kv.second.substr(0, 30).c_str());
			std::printf("\n");
		}
	return true;
}

bool Game::unlocked(int n) const {
	return n <= 1 || g_save.get("done_level" + std::to_string(n - 1)) == "1" || std::getenv("MC_ALL_LEVELS");
}

static std::vector<std::string> split(const std::string& t);

void Game::new_game(int n) {
	if (n != level_no || !story) load_level(n);
	else { for (Object& o : level.objects) { o.props.erase("told"); } story = make_story(n, *this); }
	photo_this_run = false;
	// Friends from earlier levels stay friends (Ingrid in level 2, Joop in level 4).
	lasting_allies.clear();
	for (auto& x : split(g_save.get("allies"))) lasting_allies.insert(x);
	snap = Snapshot();
	// A new game starts Milan fresh: no disguise, not sneaking, not hidden. Without this the
	// snapshot below took over the outfit he wore when the player chose New game.
	p = Player();
	items.clear(); allies.clear(); flags.clear(); objectives_active.clear(); objectives_done.clear();
	messages.clear(); history.clear(); notes_read.clear(); item_names.clear();
	for (Object& o : level.objects) { o.gone = false; o.fired = false; o.open = 0; o.asked = false; o.was = -1; }
	activate(story->first_objective());
	respawn = level.start;
	if (const char* st = std::getenv("MC_START")) std::sscanf(st, "%f,%f", &respawn.x, &respawn.z);
	last_cp = -1;
	level_time = 0;
	times_caught = 0;
	alarms_total = 0;
	alert.alerts = 0;
	// Tests: start with these things in the bag (MC_ITEMS=a,b), these friends (MC_ALLIES).
	if (const char* it = std::getenv("MC_ITEMS")) for (auto& x : split(it)) items.insert(x);
	if (const char* al = std::getenv("MC_ALLIES")) for (auto& x : split(al)) lasting_allies.insert(x);
	if (const char* dg = std::getenv("MC_DISGUISE")) { p.disguise = dg; snap.disguise = dg; snap.look = p.look = "teen_" + std::string(dg) + "_hair_buzzed_n_8c6140"; }
	take_snapshot();
	restart();
	cam_focus = p.pos;
	mode = PLAY;
	want_title = false;
	story->start(true);
}

static std::string join(const std::set<std::string>& s) {
	std::string o;
	for (const std::string& x : s) o += (o.empty() ? "" : ",") + x;
	return o;
}
static std::string join(const std::vector<std::string>& s) {
	std::string o;
	for (const std::string& x : s) o += (o.empty() ? "" : ",") + x;
	return o;
}
static std::vector<std::string> split(const std::string& t) {
	std::vector<std::string> out;
	size_t a = 0;
	while (a < t.size()) {
		size_t b = t.find(',', a);
		if (b == std::string::npos) b = t.size();
		if (b > a) out.push_back(t.substr(a, b - a));
		a = b + 1;
	}
	return out;
}

// The checkpoint goes into the save file: Continue starts there.
void Game::write_save() {
	g_save.erase_prefix("cp_");
	g_save.set("cp_level", std::to_string(level_no));
	g_save.set("cp_pos", std::to_string(respawn.x) + "," + std::to_string(respawn.z));
	g_save.set("cp_index", std::to_string(last_cp));
	g_save.set("cp_items", join(snap.items));
	g_save.set("cp_allies", join(snap.allies));
	g_save.set("cp_flags", join(snap.flags));
	g_save.set("cp_active", join(snap.active));
	g_save.set("cp_done", join(snap.done));
	g_save.set("cp_notes", join(notes_read));
	g_save.set("cp_route", snap.route);
	g_save.set("cp_disguise", snap.disguise);
	g_save.set("cp_look", snap.look);
	g_save.set("cp_time", std::to_string(level_time));
	std::string gone, fired, unl;
	for (size_t i = 0; i < snap.gone.size(); i++) {
		gone += snap.gone[i] ? "1" : "0";
		fired += snap.fired[i] ? "1" : "0";
		unl += snap.unlocked[i] ? "1" : "0";
	}
	g_save.set("cp_gone", gone);
	g_save.set("cp_fired", fired);
	g_save.set("cp_unlocked", unl);
	std::vector<std::string> names;
	for (auto& kv : item_names) names.push_back(kv.first + ":" + kv.second);
	g_save.set("cp_item_names", join(names));
	g_save.set("continue", "1");
	g_save.save();
}

bool Game::continue_saved() {
	if (g_save.get("continue") != "1") return false;
	int n = std::atoi(g_save.get("cp_level", "1").c_str());
	// A finished level: Continue starts the next one.
	if (g_save.get("cp_next") == "1" || !g_save.has("cp_pos")) { new_game(n); return true; }
	new_game(n);
	messages.clear(); history.clear();
	std::sscanf(g_save.get("cp_pos").c_str(), "%f,%f", &respawn.x, &respawn.z);
	last_cp = std::atoi(g_save.get("cp_index", "-1").c_str());
	snap = Snapshot();
	for (auto& x : split(g_save.get("cp_items"))) snap.items.insert(x);
	for (auto& x : split(g_save.get("cp_allies"))) snap.allies.insert(x);
	for (auto& x : split(g_save.get("cp_flags"))) snap.flags.insert(x);
	snap.active = split(g_save.get("cp_active"));
	snap.done = split(g_save.get("cp_done"));
	notes_read = split(g_save.get("cp_notes"));
	snap.route = g_save.get("cp_route");
	snap.disguise = g_save.get("cp_disguise");
	snap.look = g_save.get("cp_look");
	for (auto& x : split(g_save.get("cp_item_names"))) {
		size_t c = x.find(':');
		if (c != std::string::npos) item_names[x.substr(0, c)] = x.substr(c + 1);
	}
	level_time = (float)std::atof(g_save.get("cp_time", "0").c_str());
	std::string gone = g_save.get("cp_gone"), fired = g_save.get("cp_fired"), unl = g_save.get("cp_unlocked");
	for (size_t i = 0; i < level.objects.size(); i++) {
		snap.gone.push_back(i < gone.size() && gone[i] == '1');
		snap.fired.push_back(i < fired.size() && fired[i] == '1');
		snap.unlocked.push_back(i < unl.size() && unl[i] == '1');
	}
	restart();
	story->restore_after_load();
	cam_focus = p.pos;
	show_toast("CONTINUED FROM THE CHECKPOINT", 2.0f);
	return true;
}

void Game::take_snapshot() {
	snap.items = items; snap.allies = allies; snap.flags = flags;
	snap.active = objectives_active; snap.done = objectives_done;
	snap.disguise = p.disguise; snap.look = p.look; snap.route = story ? story->route : "";
	snap.gone.clear(); snap.fired.clear(); snap.unlocked.clear();
	for (const Object& o : level.objects) { snap.gone.push_back(o.gone); snap.fired.push_back(o.fired); snap.unlocked.push_back(o.b("unlocked")); }
}

// Back to the checkpoint, with the world as it was when Milan got there.
void Game::restart() {
	for (size_t i = 0; i < guards.size(); i++) guards[i].reset(level.guards[i]);
	alert.reset();
	items = snap.items; allies = snap.allies; flags = snap.flags;
	objectives_active = snap.active; objectives_done = snap.done;
	if (story) story->route = snap.route;
	for (size_t i = 0; i < level.objects.size() && i < snap.gone.size(); i++) {
		level.objects[i].gone = snap.gone[i];
		level.objects[i].fired = snap.fired[i];
		if (i < snap.unlocked.size()) level.objects[i].props["unlocked"] = snap.unlocked[i] ? "true" : "false";
	}
	Player np;
	np.pos = respawn;
	np.disguise = snap.disguise;
	np.look = snap.look.empty() ? MILAN_LOOK : snap.look;
	p = np;
	can = Thrown();
	fence_time = -1;
	// No half taken photo and no radio left playing from before.
	pose_t = -1; pose_spot = -1; want_capture = false; flash_t = 0; photo_msg_t = -1;
	for (Radio& r : radios) r.on = false;
	if (story) story->after_restart();
}

void Game::caught(const char* why) {
	if (mode != PLAY) return;
	alert.caught = true;
	mode = CAUGHT;
	mode_time = 0;
	times_caught++;
	alarms_total += alert.alerts;
	caught_quip = texts.quips.empty() ? "" : texts.quips[std::rand() % texts.quips.size()];
	// On the fence Bram only has one thing to say.
	if (std::string(why) == "fence")
		for (const std::string& q : texts.quips) if (q.find("fence") != std::string::npos) caught_quip = q;
	std::printf("caught: %s\n", why);
}

// ------------------------------------------------------------------ story

void Game::say(const std::string& who, const std::string& text) {
	Message m;
	m.who = who;
	m.text = text;
	messages.push_back(m);
	history.push_back(m);
}

void Game::bram(const std::string& text, const std::string& reply) {
	say("Bram", text);
	if (!reply.empty()) say("Milan", reply);
}

void Game::conversation(const std::string& id) {
	auto it = texts.convs.find(id);
	if (it == texts.convs.end()) return;
	for (auto& l : it->second.lines) {
		std::string who = l.first;
		if (who == "bram") who = "Bram";
		else if (who == "milan") who = "Milan";
		else if (!who.empty()) who[0] = (char)std::toupper((unsigned char)who[0]);
		say(who, l.second);
	}
}

void Game::activate(const std::string& obj) {
	if (obj.empty()) return;
	if (std::find(objectives_active.begin(), objectives_active.end(), obj) == objectives_active.end() && !completed(obj))
		objectives_active.push_back(obj);
}

void Game::complete(const std::string& obj) {
	objectives_active.erase(std::remove(objectives_active.begin(), objectives_active.end(), obj), objectives_active.end());
	if (!completed(obj)) { objectives_done.push_back(obj); audio::play("pickup", -4); }
}

std::string Game::surface_at(V3 at) const {
	for (const Surface& s : surfaces)
		if (at.x >= s.x && at.x < s.x + s.w && at.z >= s.z && at.z < s.z + s.d) return s.kind;
	return "tile";
}

bool Game::completed(const std::string& obj) const {
	return std::find(objectives_done.begin(), objectives_done.end(), obj) != objectives_done.end();
}

// Somebody (a camera crew, a steward at the pitch) tells security where Milan is.
void Game::report_sighting(V3 at) {
	Alert::Phase before = alert.phase;
	alert.sighting(at);
	if (alert.phase != before) for (Guard& gd : guards) gd.on_alert_phase(alert.phase, alert);
}

Extra* Game::extra(const std::string& name) {
	for (Extra& e : level.extras) if (e.name == name) return &e;
	return nullptr;
}

Object* Game::object(const std::string& name) {
	for (Object& o : level.objects) if (o.name == name) return &o;
	return nullptr;
}

void Game::befriend_guards(const std::string& line) {
	alert.reset();
	for (Guard& gd : guards) {
		gd.friendly = true;
		gd.suspicion = 0;
		gd.line = line;
		gd.line_time = 4.0f;
		if (gd.state != Guard::PATROL) gd.set_state(Guard::RETURN, alert);
	}
}

// The level is done: results, and the next level opens up.
void Game::complete_level() {
	if (mode == DONE) return;
	mode = DONE;
	mode_time = 0;
	std::string n = std::to_string(level_no);
	g_save.erase_prefix("cp_");
	g_save.set("continue", "0");
	if (level_no < 4) { g_save.set("continue", "1"); g_save.set("cp_level", std::to_string(level_no + 1)); g_save.set("cp_next", "1"); }
	g_save.set("done_level" + n, "1");
	for (const std::string& a : allies) lasting_allies.insert(a);
	g_save.set("allies", join(lasting_allies));
	float best = (float)std::atof(g_save.get("best_level" + n, "0").c_str());
	if (best <= 0 || level_time < best) g_save.set("best_level" + n, std::to_string(level_time));
	g_save.save();
}

// The level 4 start: in the locker, as if he climbed in himself.
void Game::hide_in(int i) {
	if (i < 0 || i >= (int)level.objects.size()) return;
	Object& o = level.objects[i];
	p.mode = Player::HIDDEN;
	p.hide_spot = i;
	p.vel = V3();
	p.pos = o.pos;
}

// ------------------------------------------------------------------ zones

int Game::zone_status(V3 at) const {
	for (const Rect& r : level.public_zones) if (r.has(at)) return 0;
	for (const Zone& z : level.zones) {
		if (!z.r.has(at)) continue;
		if (z.kind == "disguise_zones" && z.id == p.disguise) return 1;
		if (z.kind == "item_zones" && items.count(z.id)) return 1;
	}
	return 2;
}

bool Game::gate_allows(const Object& o) const {
	std::string req = o.s("required_item");
	return o.b("unlocked") || req.empty() || items.count(req);
}

// ------------------------------------------------------------------ objects

bool Game::can_use(const Object& o) const {
	if (o.gone) return false;
	const std::string& t = o.type;
	if (t == "hiding_spot") {
		if (p.mode == Player::HIDDEN) return p.hide_spot >= 0 && &level.objects[p.hide_spot] == &o;
		if (p.disguise == "mascot") return false;
		// Only from the front: never through the wall it stands against.
		V3 ex = exit_point(o);
		return ray_boxes(level, p.pos, ex, 0.5f, 1.5f) >= len(ex - p.pos) - 0.05f;
	}
	if (t == "help_quest") return !allies.count(o.s("ally_id"));
	if (t == "use_point") return o.s("enabled", "true") != "false";
	if (t == "disguise_source" && p.disguise == "mascot" && o.s("disguise_id") != "mascot") return false;
	return t == "note" || t == "pickup" || t == "disguise_source" || t == "fence_climb" || t == "radio";
}

std::string Game::prompt_for(const Object& o) const {
	const std::string& t = o.type;
	if (t == "hiding_spot") return (p.mode == Player::HIDDEN ? "Leave the " : "Hide in the ") + o.s("spot_name", "locker");
	if (t == "note") {
		auto it = texts.notes.find(o.s("note_id"));
		return "Read " + (it != texts.notes.end() ? it->second.title : std::string("the note"));
	}
	if (t == "pickup") return "Pick up " + o.s("item_name");
	if (t == "disguise_source") return p.disguise == o.s("disguise_id") ? "Put your hoodie back on" : "Wear: " + o.s("disguise_name") + " (" + o.s("source_name") + ")";
	if (t == "help_quest") {
		std::string need = o.s("need_item");
		if (!need.empty() && items.count(need)) return "Give " + o.s("person") + " " + o.s("need_name");
		return "Talk to " + o.s("person");
	}
	if (t == "fence_climb") return "Climb over the fence";
	if (t == "radio") { const Radio* r = const_cast<Game*>(this)->radio_of((int)(&o - &level.objects[0])); return r && r->on ? "Turn the radio off" : "Turn the radio on"; }
	if (t == "use_point") return o.s("prompt", "Use");
	return "Use";
}

void Game::interact(int i) {
	Object& o = level.objects[i];
	const std::string& t = o.type;
	if (t == "radio") { if (Radio* r = radio_of(i)) toggle_radio(*r); return; }
	if (t == "hiding_spot") {
		if (p.mode == Player::HIDDEN) {
			p.mode = Player::FREE;
			p.pos = exit_point(o);
			p.hide_spot = -1;
			audio::play("door", -10);
			return;
		}
		// Who is looking right now, as he climbs in?
		for (Guard& g : guards) {
			if (!g.sees) continue;
			if (g.state == Guard::CHASE) { g.dig_spot = i; g.dig_point = exit_point(o); }
			else {
				g.suspicion = std::fmax(g.suspicion, 0.5f);
				g.focus = exit_point(o);
				g.say("hm");
				g.set_state(Guard::INVESTIGATE, alert);
			}
		}
		p.mode = Player::HIDDEN;
		audio::play("door", -10);
		p.hide_spot = i;
		p.vel = V3();
		p.pos = o.pos;
		return;
	}
	if (t == "note") {
		auto it = texts.notes.find(o.s("note_id"));
		reading_title = it != texts.notes.end() ? it->second.title : "Note";
		reading_body = it != texts.notes.end() ? it->second.body : "";
		flags.insert("note_" + o.s("note_id"));
		notes_read.push_back(o.s("note_id"));
		read_from_phone = false;
		o.gone = true;
		mode = READING;
		story->on_note(o.s("note_id"));
		return;
	}
	if (t == "use_point") {
		if (o.b("once")) o.gone = true;
		story->on_trigger(o.s("use_id"));
		return;
	}
	if (t == "pickup") {
		std::string id = o.s("item_id");
		items.insert(id);
		item_names[id] = o.s("item_name");
		audio::play("pickup", -6);
		o.gone = true;
		toast = "Got: " + o.s("item_name");
		toast_time = 1.8f;
		story->on_item(id);
		return;
	}
	if (t == "disguise_source") {
		if (p.disguise == o.s("disguise_id")) { p.disguise.clear(); p.look = MILAN_LOOK; }
		else { p.disguise = o.s("disguise_id"); p.look = o.s("look"); if (p.disguise == "mascot") p.sneaking = false; }
		audio::play("whoosh", -6);
		story->on_disguise(p.disguise);
		return;
	}
	if (t == "help_quest") {
		std::string need = o.s("need_item");
		if (need.empty() || items.count(need)) {
			items.erase(need);
			std::string reward = o.s("reward_item");
			if (!reward.empty()) { items.insert(reward); if (!o.s("reward_name").empty()) item_names[reward] = o.s("reward_name"); }
			if (!o.s("thanks_line").empty()) say(o.s("person"), o.s("thanks_line"));
			allies.insert(o.s("ally_id"));
			audio::play("pickup", -2);
			story->on_ally(o.s("ally_id"));
			return;
		}
		say(o.s("person"), o.asked && !o.s("waiting_line").empty() ? o.s("waiting_line") : o.s("ask_line"));
		o.asked = true;
		return;
	}
	if (t == "fence_climb") {
		// The fence is watched: up he goes, and that is it.
		p.mode = Player::DISABLED;
		fence_time = 0;
		// Face the fence: the nearest point of its box, seen from Milan.
		V3 d = o.pos - p.pos;
		V3 f = o.forward();
		float side = d.x * f.x + d.z * f.z;
		climb_dir = side >= 0 ? V3(f.x, 0, f.z) : V3(-f.x, 0, -f.z);
		if (o.size.x > o.size.z * 2.5f || o.size.z > o.size.x * 2.5f) {
			// A long thin fence: climb straight across it, not along it.
			V3 r = o.right();
			V3 across = o.size.x > o.size.z ? f : r;
			float s2 = d.x * across.x + d.z * across.z;
			climb_dir = s2 >= 0 ? V3(across.x, 0, across.z) : V3(-across.x, 0, -across.z);
		}
		p.yaw = std::atan2(-climb_dir.x, -climb_dir.z);
		p.vel = V3(0, 0, 0);
		// Step in until his chest is at the far side of the spot's box (the mesh).
		float half = (std::fabs(climb_dir.x * f.x + climb_dir.z * f.z) > 0.5f) ? o.size.z * 0.5f : o.size.x * 0.5f;
		climb_gap = std::fmax(0.25f, std::fabs(d.x * climb_dir.x + d.z * climb_dir.z) - 0.35f); (void)half;
		return;
	}
}

// Gates, the barrier, doors, triggers and checkpoints.
void Game::update_objects(float dt) {
	for (Object& o : level.objects) {
		if (o.type == "gate") {
			// Opens for anyone it lets through: guards, and Milan once he has what it asks for.
			float w = o.f("width", 2.0f);
			Object sensor = o;
			sensor.size = V3(w + 0.4f, 2.0f, 3.2f);
			bool someone = false;
			bool player_near = p.mode == Player::FREE && box_dist(sensor, p.pos) <= 0;
			if (player_near && gate_allows(o)) someone = true;
			for (const Guard& g : guards) if (box_dist(sensor, g.pos) <= 0) someone = true;
			if (player_near && !gate_allows(o) && o.f("told", -10) < level_time - 4) {
				o.props["told"] = std::to_string(level_time);
				audio::play_at("knock", o.pos, -6);
				story->on_gate_refused(o.s("gate_id"));
			}
			if (player_near && gate_allows(o) && !o.fired) {
				o.fired = true;
				story->on_gate_opened(o.s("gate_id"));
			}
			if (o.was >= 0 && o.was != (someone ? 1 : 0)) audio::play_at("door", o.pos, -8);
			o.was = someone ? 1 : 0;
			o.open = std::fmin(std::fmax(o.open + (someone ? dt : -dt) / 0.45f, 0.0f), 1.0f);
		} else if (o.type == "barrier_gate") {
			float w = o.f("width", 6.0f);
			Object sensor = o;
			sensor.size = V3(w + 0.6f, 2.0f, 5.0f);
			bool lift = story->barrier_lifted();
			for (const Guard& g : guards) if (box_dist(sensor, g.pos) <= 0) lift = true;
			if (o.was >= 0 && o.was != (lift ? 1 : 0)) audio::play_at("clunk", o.pos, lift ? -4 : -6, 25);
			o.was = lift ? 1 : 0;
			o.open = std::fmin(std::fmax(o.open + (lift ? dt : -dt) / 1.1f, 0.0f), 1.0f);
		} else if (o.type == "auto_door") {
			bool near = len(p.pos - o.pos) < o.f("open_within", 4.5f);
			if (o.was >= 0 && o.was != (near ? 1 : 0)) audio::play_at("door", o.pos, -12, 14);
			o.was = near ? 1 : 0;
			o.open = std::fmin(std::fmax(o.open + (near ? dt : -dt) * 2.2f, 0.0f), 1.0f);
		} else if (o.type == "trigger" && !o.gone && p.mode == Player::FREE && box_dist(o, p.pos) <= 0) {
			if (o.b("once")) o.gone = true;
			// A trigger fires once per visit: walk out and in again to fire it again.
			if (!o.fired) { o.fired = true; story->on_trigger(o.s("trigger_id")); }
		} else if (o.type == "trigger" && o.fired && !o.b("once") && box_dist(o, p.pos) > 0.3f) {
			o.fired = false;
		}
	}
}

// Closed gates and the lowered barrier block the way.
void Game::collide_dynamic(V3& pos, float radius) const {
	for (const Object& o : level.objects) {
		Box b;
		b.yaw = o.yaw;
		if (o.type == "gate" && o.open < 0.6f) {
			float w = o.f("width", 2.0f);
			b.c = o.pos + V3(0, 1, 0); b.size = V3(w, 2.0f, 0.3f);
		} else if (o.type == "barrier_gate" && o.open < 0.5f) {
			b.c = o.pos + V3(0, 0.7f, 0); b.size = V3(o.f("width", 6.0f), 1.4f, 0.4f);
		} else continue;
		float cs = std::cos(b.yaw), sn = std::sin(b.yaw);
		float dx = pos.x - b.c.x, dz = pos.z - b.c.z;
		float lx = dx * cs - dz * sn, lz = dx * sn + dz * cs;
		float hx = b.size.x * 0.5f, hz = b.size.z * 0.5f;
		float qx = clampf(lx, -hx, hx), qz = clampf(lz, -hz, hz);
		float ex = lx - qx, ez = lz - qz, d2 = ex * ex + ez * ez;
		if (d2 >= radius * radius) continue;
		if (d2 > 1e-8f) { float d = std::sqrt(d2); lx = qx + ex / d * radius; lz = qz + ez / d * radius; }
		else lz = (lz < 0 ? -1 : 1) * (hz + radius);
		pos.x = b.c.x + lx * cs + lz * sn;
		pos.z = b.c.z - lx * sn + lz * cs;
	}
}

// A noise: guards close enough come and look, unless a wall is in the way
// and the walk round is too long.
void Game::noise(V3 at, float radius) {
	for (Guard& g : guards) {
		if (g.state == Guard::CHASE) continue;
		float d = len(g.pos - at);
		if (d > radius) continue;
		if (ray_boxes(level, g.pos, at, 0.6f, 1.5f) < d - 0.05f) {
			std::vector<V3> path = nav.path(g.pos, at);
			float l = 0;
			V3 prev = g.pos;
			for (const V3& q : path) { l += len(q - prev); prev = q; }
			if (path.empty() || l > radius) continue;
		}
		if (g.state != Guard::INVESTIGATE) g.say("noise");
		g.focus = at;
		g.set_state(Guard::INVESTIGATE, alert);
	}
}

// ------------------------------------------------------------------ update

void Game::update(const plat::Input& in, float dt) {
	mode_time += dt;
	if (toast_time > 0) toast_time -= dt;
	if (!messages.empty()) {
		Message& m = messages.front();
		m.time += dt;
		// A backlog goes faster, so news is never minutes late.
		m.time += messages.size() > 2 ? dt * 0.8f : 0.0f;
		if (m.time > 1.8f + m.text.size() * 0.035f) messages.erase(messages.begin());
	}

	if (mode == READING) {
		if (in.pressed[plat::CROSS] || in.pressed[plat::CIRCLE] || in.pressed[plat::START]) mode = read_from_phone ? PHONE : PLAY;
		return;
	}
	if (mode == DONE) {
		// On to the next level; after the last one, back to the title.
		if (mode_time > 1.0f && in.pressed[plat::CROSS]) {
			if (level_no < 4) new_game(level_no + 1);
			else want_title = true;
		}
		if (mode_time > 1.0f && in.pressed[plat::CIRCLE]) want_title = true;
		return;
	}
	if (mode == PHONE) {
		update_phone(in);
		return;
	}
	if (mode == PLAY && in.pressed[plat::TRIANGLE]) { mode = PHONE; phone_sel = 0; return; }
	if (in.pressed[plat::START] && mode != CAUGHT) {
		mode = mode == PAUSED ? PLAY : PAUSED;
		menu = 0;
		if (mode == PAUSED) audio::play("clunk", -14);
	}
	if (mode == PAUSED) {
		if (in.pressed[plat::UP]) menu = (menu + 3) % 4;
		if (in.pressed[plat::DOWN]) menu = (menu + 1) % 4;
		if (menu == 2 && (in.pressed[plat::LEFT] || in.pressed[plat::RIGHT] || in.pressed[plat::CROSS])) {
			g_settings.relaxed = !g_settings.relaxed;
			store_settings();
		} else if (in.pressed[plat::CROSS]) {
			if (menu == 1) restart();
			if (menu == 3) want_title = true;
			mode = PLAY;
		}
		if (in.pressed[plat::CIRCLE]) mode = PLAY;
	}
	bool playing = mode == PLAY;
	float gdt = playing ? dt : 0.0f;
	if (playing) level_time += dt;
	update_photo(dt, in);

	// ------------------------------------------ Milan
	V3 fwd(-std::sin(cam_yaw), 0, -std::cos(cam_yaw)), right(std::cos(cam_yaw), 0, -std::sin(cam_yaw));
	bool free = playing && p.mode == Player::FREE;
	float amount = free ? std::sqrt(in.lx * in.lx + in.ly * in.ly) : 0.0f;
	V3 wish = right * in.lx + fwd * (-in.ly);
	if (free && in.pressed[plat::SQUARE] && p.disguise != "mascot") p.sneaking = !p.sneaking;
	// In the lion suit there is no running (and no sneaking, no hiding).
	bool may_run = p.disguise != "mascot";
	float speed = amount < 0.05f ? 0 : (p.sneaking ? SNEAK : (amount > 0.85f && may_run ? RUN : WALK));
	V3 target = amount > 0.05f ? norm(wish) * speed : V3();
	p.vel = p.vel + (target - p.vel) * (1.0f - std::exp(-12.0f * gdt));
	if (gdt > 0 && p.mode == Player::FREE) {
		V3 next = level.collide(p.pos, p.pos + p.vel * gdt, 0.3f);
		collide_dynamic(next, 0.3f);
		p.vel = (next - p.pos) * (1.0f / gdt);
		p.pos = next;
	}
	float v = std::sqrt(p.vel.x * p.vel.x + p.vel.z * p.vel.z);
	if (amount > 0.05f) p.yaw += wrap_pi(std::atan2(-wish.x, -wish.z) - p.yaw) * (1.0f - std::exp(-14.0f * gdt));
	std::string clip = gfx::pick_clip(sheets[p.look], v, p.sneaking);
	if (clip != p.clip) { p.clip = clip; p.anim = 0; }
	p.anim += gdt * gfx::clip_rate(clip, v);

	// The fence: up he climbs, and the cameras see him.
	if (fence_time >= 0 && playing) {
		fence_time += dt;
		if (fence_time > 0.85f) { toast = "SPOTTED ON THE FENCE"; toast_time = 2; audio::play("sting", -2); caught("fence"); }
	}

	// ------------------------------------------ what Milan can use
	focus_obj = -1;
	prompt.clear();
	if (playing && p.mode != Player::DISABLED) {
		float best = 1e9f;
		V3 reach_at = p.pos;
		for (size_t i = 0; i < level.objects.size(); i++) {
			const Object& o = level.objects[i];
			if (!can_use(o)) continue;
			float d = (p.mode == Player::HIDDEN) ? (p.hide_spot == (int)i ? 0.0f : 1e9f) : box_dist(o, reach_at);
			if (d <= REACH * 0.9f && d < best) { best = d; focus_obj = (int)i; }
		}
		if (focus_obj >= 0) {
			prompt = prompt_for(level.objects[focus_obj]);
			if (in.pressed[plat::CROSS]) interact(focus_obj);
		}
		// Throw a can: it clatters where it lands, and guards come to look.
		if (in.pressed[plat::CIRCLE] && p.mode == Player::FREE && items.count("soda_can") && !can.active) {
			items.erase("soda_can");
			V3 dir(-std::sin(p.yaw), 0, -std::cos(p.yaw));
			float reach = ray_boxes(level, p.pos, p.pos + dir * 7.0f, 0.3f, 1.5f);
			can.from = p.pos + V3(0, 1.1f, 0);
			can.to = p.pos + dir * std::fmax(reach - 0.3f, 0.5f);
			can.t = 0;
			can.active = true;
		}
	}
	if (can.active) {
		can.t += gdt;
		if (can.t >= can.dur) { can.active = false; noise(can.to, 9.0f); audio::play_at("can_clink", can.to, 2, 30, 1, sound_blocked(can.to)); }
	}

	Target tgt;
	tgt.pos = p.pos;
	tgt.crouching = p.sneaking;
	tgt.running = v > 3.2f;
	tgt.hidden = p.mode != Player::FREE;
	tgt.zone = zone_status(p.pos);
	tgt.mascot = p.disguise == "mascot";
	tgt.vision_factor = g_settings.relaxed ? 0.8f : 1.0f;
	// One of many: with supporters around him (and walking) he is hard to pick out.
	if (!tgt.running && crowd_covers(p.pos)) tgt.vision_factor *= 0.6f;
	tgt.suspicion_factor = g_settings.relaxed ? 0.65f : 1.0f;

	noise_time -= gdt;
	if (playing && tgt.running && noise_time <= 0) { noise_time = 0.5f; noise(p.pos, 7.0f); }

	// ------------------------------------------ guards, the alarm, the world
	bool got = false;
	if (playing) {
		Alert::Phase before = alert.phase;
		for (Guard& g : guards) g.update(gdt, level, nav, tgt, alert, level.public_zones, got);
		alert.update(gdt);
		if (alert.phase != before) for (Guard& g : guards) g.on_alert_phase(alert.phase, alert);
		for (Extra& e : level.extras) if (!e.hidden) e.update(gdt);
		update_objects(gdt);
		update_tv(gdt);
		update_lamps(gdt);
		update_mood(gdt);
		update_radios(gdt);
		update_life(gdt);
		story->update(gdt);
	}
	for (Guard& g : guards) g.update_cone(dt, level);
	if (playing) crowd_time += dt;
	if (got) caught("guard");
	update_sound(dt, v);
	if (mode == CAUGHT && mode_time > 2.4f) {
		restart();
		mode = PLAY;
		toast = "BACK AT THE CHECKPOINT";
		toast_time = 2.0f;
	}

	// Checkpoints: walk through one (not during a chase) and that is where you come back.
	if (playing && !alert.hostile() && p.mode == Player::FREE) {
		for (size_t i = 0; i < level.checkpoints.size(); i++) {
			const CheckpointDef& c = level.checkpoints[i];
			float cs = std::cos(c.yaw), sn = std::sin(c.yaw);
			float dx = p.pos.x - c.pos.x, dz = p.pos.z - c.pos.z;
			float lx = dx * cs - dz * sn, lz = dx * sn + dz * cs;
			if (std::fabs(lx) < c.w * 0.5f && std::fabs(lz) < c.d * 0.5f && (int)i != last_cp) {
				last_cp = (int)i;
				respawn = story ? story->respawn_point(c.pos) : c.pos;
				take_snapshot();
				write_save();
				if (i > 0) { toast = "CHECKPOINT"; toast_time = 1.8f; }
			}
		}
	}

	// ------------------------------------------ camera
	V3 look = p.pos + V3(p.vel.x * 0.25f, 0.9f, p.vel.z * 0.25f);
	cam_focus = cam_focus + (look - cam_focus) * (1.0f - std::exp(-7.0f * dt));
	// Closer indoors (camera zones), the angle never changes.
	float want_d = DISTANCE;
	for (const AreaRect& z : level.camera_zones) if (z.r.has(p.pos) && z.value > 1) want_d = z.value;
	cam_distance += (want_d - cam_distance) * (1.0f - std::exp(-2.5f * dt));
	view = M4::look_at(cam_focus + cam_dir * cam_distance, cam_focus, V3(0, 1, 0));
	vp = proj * view;
}

// ------------------------------------------------------------------ drawing

static void draw_cone(const Guard& g) {
	unsigned c = g.cone_color();
	float r = (c >> 24) / 255.0f, gr = ((c >> 16) & 255) / 255.0f, b = ((c >> 8) & 255) / 255.0f;
	float half = g.def->angle_deg * PI / 180.0f * 0.5f;
	float y = g.pos.y + 0.06f;
	const float RIM = 0.14f, A = 0.24f;
	glBegin(GL_TRIANGLES);
	for (int i = 0; i < Guard::RAYS; i++) {
		float a0 = g.yaw + lerpf(-half, half, i / (float)Guard::RAYS);
		float a1 = g.yaw + lerpf(-half, half, (i + 1) / (float)Guard::RAYS);
		V3 d0(-std::sin(a0), 0, -std::cos(a0)), d1(-std::sin(a1), 0, -std::cos(a1));
		float l0 = g.cone_len[i], l1 = g.cone_len[i + 1];
		V3 o(g.pos.x, y, g.pos.z);
		V3 i0 = o + d0 * (l0 * (1 - RIM)), i1 = o + d1 * (l1 * (1 - RIM)), e0 = o + d0 * l0, e1 = o + d1 * l1;
		glColor4f(r, gr, b, A);
		glVertex3f(o.x, o.y, o.z); glVertex3f(i1.x, i1.y, i1.z); glVertex3f(i0.x, i0.y, i0.z);
		glVertex3f(i0.x, i0.y, i0.z); glVertex3f(i1.x, i1.y, i1.z);
		glColor4f(r, gr, b, 0); glVertex3f(e1.x, e1.y, e1.z);
		glColor4f(r, gr, b, A); glVertex3f(i0.x, i0.y, i0.z);
		glColor4f(r, gr, b, 0); glVertex3f(e1.x, e1.y, e1.z); glVertex3f(e0.x, e0.y, e0.z);
	}
	glEnd();
}

static void ring(V3 at, float radius, float width, float r, float g, float b, float a) {
	glBegin(GL_TRIANGLE_STRIP);
	for (int i = 0; i <= 32; i++) {
		float t = i * 2 * PI / 32;
		float c = std::cos(t), s = std::sin(t);
		glColor4f(r, g, b, 0); glVertex3f(at.x + c * (radius - width), at.y + 0.05f, at.z + s * (radius - width));
		glColor4f(r, g, b, a); glVertex3f(at.x + c * radius, at.y + 0.05f, at.z + s * radius);
	}
	glEnd();
}

void cube(V3 c, V3 h, float yaw, float r, float g, float b) {
	glPushMatrix();
	glTranslatef(c.x, c.y, c.z);
	glRotatef(yaw * 180.0f / PI, 0, 1, 0);
	glColor4f(r, g, b, 1);
	const float v[8][3] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1}, {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}};
	const int f[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 4, 7, 3}, {1, 2, 6, 5}, {3, 7, 6, 2}, {0, 1, 5, 4}};
	const float shade[6] = {0.8f, 0.8f, 0.7f, 0.9f, 1.0f, 0.5f};
	glBegin(GL_TRIANGLES);
	for (int k = 0; k < 6; k++) {
		glColor4f(r * shade[k], g * shade[k], b * shade[k], 1);
		const int order[6] = {0, 1, 2, 0, 2, 3};
		for (int q : order) { const float* p = v[f[k][q]]; glVertex3f(p[0] * h.x, p[1] * h.y, p[2] * h.z); }
	}
	glEnd();
	glPopMatrix();
}

void Game::draw_objects() {
	float pulse = 0.5f + 0.5f * std::sin(level_time * 3.0f);
	// Moving parts.
	glEnable(GL_CULL_FACE);
	for (const Object& o : level.objects) {
		if (o.type == "gate") {
			if (Movable* m = level.movable(o.name + "/panel")) {
				float e[16];
				translate(e, m->x_axis * (-o.f("width", 2.0f) * o.open));
				level.draw_movable(*m, e);
			}
		} else if (o.type == "barrier_gate") {
			if (Movable* m = level.movable(o.name + "/arm")) {
				float a = -PI * 0.47f * (0.5f - 0.5f * std::cos(o.open * PI));
				float rz[16] = {std::cos(a), std::sin(a), 0, 0, -std::sin(a), std::cos(a), 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
				level.draw_movable(*m, nullptr, rz);
			}
		} else if (o.type == "auto_door") {
			float w = o.f("width", 2.4f);
			float slide = (1 - std::pow(1 - o.open, 2.2f)) * w * 0.46f;
			for (int k = 0; k < 2; k++)
				if (Movable* m = level.movable(o.name + "/leaf" + std::to_string(k))) {
					float e[16];
					translate(e, o.right() * (k == 0 ? -slide : slide));
					level.draw_movable(*m, e);
				}
		}
	}
	story->draw_world();
	// Small things lying about, glowing so you find them.
	glDisable(GL_TEXTURE_2D);
	for (const Object& o : level.objects) {
		if (o.gone) continue;
		if (o.type == "pickup") {
			float r = 0.85f, g = 0.1f, b = 0.12f, a = 1;
			std::sscanf(o.s("color").c_str(), "%f,%f,%f,%f", &r, &g, &b, &a);
			float k = 0.85f + 0.4f * pulse * pulse;
			std::string sh = o.s("shape", "can");
			if (sh == "paper") cube(o.pos + V3(0, 0.02f, 0), V3(0.12f, 0.01f, 0.16f), 0.4f, std::fmin(r * k, 1), std::fmin(g * k, 1), std::fmin(b * k, 1));
			else if (sh == "key") cube(o.pos + V3(0, 0.02f, 0), V3(0.035f, 0.012f, 0.1f), -0.6f, std::fmin(r * k, 1), std::fmin(g * k, 1), std::fmin(b * k, 1));
			else if (sh == "sign") {
				// A folding wet floor sign: two yellow boards leaning together.
				cube(o.pos + V3(0, 0.32f, 0.08f), V3(0.16f, 0.3f, 0.015f), 0.3f, std::fmin(r * k, 1), std::fmin(g * k, 1), std::fmin(b * k, 1));
				cube(o.pos + V3(0, 0.32f, -0.08f), V3(0.16f, 0.3f, 0.015f), 0.3f, std::fmin(r * k * 0.85f, 1), std::fmin(g * k * 0.85f, 1), std::fmin(b * k * 0.85f, 1));
			} else if (sh == "bag") cube(o.pos + V3(0, 0.18f, 0), V3(0.22f, 0.18f, 0.16f), 0.5f, std::fmin(r * k, 1), std::fmin(g * k, 1), std::fmin(b * k, 1));
			else cube(o.pos + V3(0, 0.08f, 0), V3(0.05f, 0.08f, 0.05f), 0, std::fmin(r * k, 1), std::fmin(g * k, 1), std::fmin(b * k, 1));
		} else if (o.type == "note") {
			float k = 0.85f + 0.15f * pulse;
			cube(o.pos + V3(0, 0.02f, 0), V3(0.11f, 0.008f, 0.15f), 0.5f, k, k * 0.98f, k * 0.85f);
		} else if (o.type == "tv_crew") {
			// The camera on his shoulder with its red light, turning with the pan.
			float pan = tv.count((int)(&o - &level.objects[0])) ? tv[(int)(&o - &level.objects[0])].pan : 0.0f;
			float yaw = o.yaw + pan;
			V3 f(-std::sin(yaw), 0, -std::cos(yaw)), r(std::cos(yaw), 0, -std::sin(yaw));
			cube(o.pos + r * 0.28f + f * 0.2f + V3(0, 1.62f, 0), V3(0.11f, 0.11f, 0.25f), yaw, 0.1f, 0.1f, 0.12f);
			cube(o.pos + r * 0.28f + f * 0.4f + V3(0, 1.78f, 0), V3(0.03f, 0.03f, 0.03f), yaw, 1.0f, 0.15f, 0.1f);
		}
	}
	if (can.active) {
		float t = can.t / can.dur;
		V3 at = can.from + (can.to - can.from) * t + V3(0, std::sin(t * PI) * 1.5f - t * 1.0f, 0);
		cube(at, V3(0.05f, 0.08f, 0.05f), level_time * 12, 0.85f, 0.1f, 0.12f);
	}
	// Floor rings: the gold goal ring, and where a hiding spot is entered.
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	for (const Object& o : level.objects) {
		if (o.type == "goal_marker") {
			std::string obj = o.s("objective");
			if (std::find(objectives_active.begin(), objectives_active.end(), obj) == objectives_active.end()) continue;
			float r = o.f("radius", 1.1f);
			ring(o.pos, r * (0.95f + 0.05f * pulse), 0.25f, 1.0f, 0.82f, 0.3f, 0.9f);
			ring(o.pos, r * 0.6f, 0.12f, 1.0f, 0.9f, 0.5f, 0.5f * pulse);
		} else if (o.type == "hiding_spot" && p.mode == Player::FREE && len(o.pos - p.pos) < 4.0f) {
			ring(exit_point(o), 0.45f, 0.12f, 0.45f, 0.85f, 1.0f, 0.55f);
		}
	}
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	glColor4f(1, 1, 1, 1);
	glEnable(GL_CULL_FACE);
}

void Game::idle(float dt) {
	Target t;
	t.hidden = true;
	bool got = false;
	for (Guard& g : guards) g.update(dt, level, nav, t, alert, level.public_zones, got);
	for (Guard& g : guards) g.update_cone(dt, level);
	for (Extra& e : level.extras) if (!e.hidden) e.update(dt);
	level_time += dt;
	crowd_time += dt;
	// A slow drift over the level.
	V3 c = level_no == 1 ? V3(-2.0f, 0, 18.0f) : level.start;
	V3 look = V3(c.x + std::sin(level_time * 0.05f) * 10.0f, 0.9f, c.z - 4.0f + std::cos(level_time * 0.04f) * 6.0f);
	cam_focus = cam_focus + (look - cam_focus) * (1.0f - std::exp(-0.8f * dt));
	view = M4::look_at(cam_focus + cam_dir * DISTANCE, cam_focus, V3(0, 1, 0));
	vp = proj * view;
}

void Game::draw(bool ui) {
	plat::viewport();
	glClearColor(haze[0], haze[1], haze[2], 1);
	const float fogc[4] = {haze[0], haze[1], haze[2], 1};
	glFogfv(GL_FOG_COLOR, fogc);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glMatrixMode(GL_PROJECTION);
	glLoadMatrixf(proj.m);
	glMatrixMode(GL_MODELVIEW);
	glLoadMatrixf(view.m);
	glEnable(GL_FOG);
	Frustum fr;
	fr.from(vp);
	level.fan_time = crowd_time;
	drawn = level.draw(fr, p.pos);
	draw_objects();
	glDisable(GL_CULL_FACE);
	draw_openings();
	draw_radios();
	draw_object_shadows();
	draw_clouds();

	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	for (const Guard& g : guards) draw_cone(g);
	draw_tv();
	draw_lamps();
	draw_room_lights();
	draw_shafts();
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);

	std::vector<V3> feet;
	if (p.mode != Player::HIDDEN) feet.push_back(p.pos);
	for (const Extra& e : level.extras) if (!e.hidden) feet.push_back(e.pos);
	for (const Guard& g : guards) feet.push_back(g.pos);
	gfx::draw_shadows(feet);

	gfx::begin_sprites(cam_yaw);
	gfx::Billboard b;
	bool drawn_player = false;
	// First everybody's shadow, flat on the ground, then everybody.
	shadow_now = shadow_off();
	shadow_a = shadow_alpha();
	if (shadow_a > 0.01f) {
		shadow_pass = true;
		glDisable(GL_ALPHA_TEST);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glDepthMask(GL_FALSE);
		glDisable(GL_FOG);
		glEnable(GL_POLYGON_OFFSET_FILL);
		glPolygonOffset(-1.0f, -8.0f);
		draw_people(ui, b, drawn_player);
		glDisable(GL_POLYGON_OFFSET_FILL);
		glEnable(GL_FOG);
		glDepthMask(GL_TRUE);
		glDisable(GL_BLEND);
		glEnable(GL_ALPHA_TEST);
		glColor4f(1, 1, 1, 1);
		shadow_pass = false;
	}
	draw_people(ui, b, drawn_player);
	draw_life();
	gfx::begin_sprites(cam_yaw);
	// Behind a wall you still see a shape: Milan in blue, nearby guards in orange.
	glDepthFunc(GL_GREATER);
	glDepthMask(GL_FALSE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_FOG);
	for (const Guard& g : guards) {
		if (len(g.pos - p.pos) > 15.0f) continue;
		glColor4f(1.0f, 0.5f, 0.3f, 0.45f);
		gfx::draw_sprite(sheets[g.def->look], guard_billboard(g));
	}
	if (p.mode != Player::HIDDEN && ui) {
		glColor4f(0.35f, 0.65f, 1.0f, 0.6f);
		gfx::draw_sprite(sheets[p.look], b);
	}
	glColor4f(1, 1, 1, 1);
	glEnable(GL_FOG);
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glDepthFunc(GL_LESS);
	gfx::end_sprites();
	glEnable(GL_CULL_FACE);

	draw_mood();
	if (want_capture) capture_photo();
	if (ui) draw_ui();
}

// Extras, guards, the crowd and Milan, in the order they always were drawn.
void Game::draw_people(bool ui, gfx::Billboard& b, bool& player_drawn) {
	for (const Extra& e : level.extras) {
		if (e.hidden) continue;
		gfx::Billboard eb;
		eb.pos = e.pos; eb.yaw = e.yaw;
		gfx::SpriteSheet& es = sheets[e.look];
		eb.clip = e.walking ? (es.clips.count(e.walk) ? e.walk : "Walk") : (es.clips.count(e.idle) ? e.idle : "Idle");
		eb.time = e.anim * (e.walking ? gfx::clip_rate(eb.clip, e.speed, e.height) : 1.0f);
		eb.height_m = 1.85f * e.height;
		if (!e.walking && e.gesture_time >= 0 && es.clips.count(e.gesture)) { eb.clip = e.gesture; eb.time = e.gesture_time; }
		// Cheering: little jumps.
		if (e.cheer_time > 0) eb.pos.y += std::fabs(std::sin(e.cheer_time * 9.0f)) * 0.18f;
		put_sprite(es, eb, e.pos.y);
	}
	for (const Guard& g : guards) put_sprite(sheets[g.def->look], guard_billboard(g), g.pos.y);
	draw_crowds();
	b = gfx::Billboard();
	b.pos = p.pos; b.yaw = p.yaw; b.clip = p.clip; b.time = p.anim;
	if (p.mode == Player::DISABLED && fence_time >= 0) {
		// Up the fence with the climb clip (0.67 s, like the 0.6 s rise of the original), then he hangs at the top.
		float k = std::fmin(fence_time / 0.6f, 1.0f);
		float ease = k * k * (3 - 2 * k);
		b.pos = p.pos + climb_dir * (climb_gap * std::fmin(k * 2.5f, 1.0f)) + V3(0, ease * 1.3f, 0);
		b.yaw = p.yaw;
		bool has = sheets[p.look].clips.count("ClimbUp") > 0;
		b.clip = has ? "ClimbUp" : "Interact";
		b.time = has ? std::fmin(fence_time, 0.62f) : 0.9f;
	}
	if (p.mode != Player::HIDDEN && ui) { put_sprite(sheets[p.look], b, p.pos.y); player_drawn = true; }
}

gfx::Billboard Game::guard_billboard(const Guard& g) {
	gfx::Billboard gb;
	gb.pos = g.pos; gb.yaw = g.yaw;
	gb.clip = gfx::pick_clip(sheets[g.def->look], g.speed, false);
	gb.time = g.anim * gfx::clip_rate(gb.clip, g.speed, g.def->height);
	gb.height_m = 1.85f * g.def->height;
	return gb;
}

void Game::draw_ui() {
	gfx::begin_2d();
	// Above the guards: ? and !, what they say.
	for (const Guard& g : guards) {
		float sx, sy;
		if (!to_screen(vp, g.pos + V3(0, 2.35f * g.def->height, 0), sx, sy)) continue;
		if (g.state == Guard::CHASE) centered(sx, sy - 22, "!", 3.0f, 0xff2e24ff, false);
		else if (g.suspicion > 0.05f) centered(sx, sy - 22, "?", 3.0f, 0xffd13300 | (unsigned)(clampf(g.suspicion * 1.6f, 0, 1) * 255), false);
		if (g.line_time > 0 && !g.line.empty()) centered(sx, sy - 44, g.line, 1.6f, 0xffffff00 | (unsigned)(clampf(g.line_time / 0.4f, 0, 1) * 255));
	}
	// Above people who need a hand: a speech bubble with "!" over their head, following
	// them as they walk. Green when Milan carries what they are missing.
	for (const Object& o : level.objects) {
		if (o.type != "help_quest" || allies.count(o.s("ally_id")) || o.s("enabled", "true") == "false") continue;
		V3 head = o.pos + V3(0, 2.1f, 0);
		for (const Extra& e : level.extras)
			if (e.name == o.s("person")) { if (e.hidden) head = V3(0, -100, 0); else head = e.pos + V3(0, 1.85f * e.height + 0.12f, 0); }
		if (head.y < -50) continue;
		float sx, sy;
		if (!to_screen(vp, head, sx, sy)) continue;
		bool ready = !o.s("need_item").empty() && items.count(o.s("need_item"));
		bool near = len(V3(p.pos.x - head.x, 0, p.pos.z - head.z)) < 3.0f;
		float s = near ? 1.2f : 1.0f;
		sy -= 4 + std::sin(level_time * 3.0f) * 2.5f;
		float w = 30 * s, h = 28 * s;
		unsigned fill = ready ? 0x2fb35aff : 0xf2c94cff;
		gfx::round_rect(sx - w * 0.5f - 2, sy - h - 2, w + 4, h + 4, 9 * s, 9 * s, 0x11131aff);
		gfx::round_rect(sx - w * 0.5f, sy - h, w, h, 8 * s, 8 * s, fill);
		// The tail, pointing down at the head.
		glColor4ub(0x11, 0x13, 0x1a, 0xff);
		glBegin(GL_TRIANGLES);
		glVertex2f(sx - 7 * s, sy - 1); glVertex2f(sx + 7 * s, sy - 1); glVertex2f(sx, sy + 9 * s);
		glEnd();
		glColor4ub((fill >> 24) & 255, (fill >> 16) & 255, (fill >> 8) & 255, 255);
		glBegin(GL_TRIANGLES);
		glVertex2f(sx - 5 * s, sy - 2); glVertex2f(sx + 5 * s, sy - 2); glVertex2f(sx, sy + 6 * s);
		glEnd();
		centered(sx, sy - h * 0.5f - 11 * s, "!", 2.2f * s, ready ? 0xffffffff : 0x11131aff, false);
	}
	// Peeking out of a hiding spot: just the eyes.
	if (p.mode == Player::HIDDEN && p.hide_spot >= 0) {
		const Object& o = level.objects[p.hide_spot];
		float sx, sy;
		if (to_screen(vp, o.pos + V3(0, o.f("peek_height", 1.45f), 0), sx, sy)) {
			gfx::rect(sx - 21, sy - 8, 42, 15, 0x0a0d14ee);
			bool blink = std::fmod(level_time, 3.0f) < 0.12f;
			if (!blink) { gfx::rect(sx - 12, sy - 4, 6, 8, 0xffffffff); gfx::rect(sx + 6, sy - 4, 6, 8, 0xffffffff); }
		}
	}
	// Objectives, top left.
	float y = 14;
	for (const std::string& o : objectives_active) {
		auto it = texts.objectives.find(o);
		std::string t = it != texts.objectives.end() ? it->second : o;
		gfx::rect(12, y - 4, tw(t, 1.6f) + 30, 22, 0x00000088);
		gfx::rect(16, y + 2, 8, 8, 0xf2c94cff);
		gfx::text(30, y, t, 1.6f, 0xffffffff);
		y += 26;
	}
	story->draw_ui();
	// The alarm, top centre.
	if (alert.phase != Alert::NORMAL) {
		const char* names[] = {"", "CAUTION", "ALERT", "EVASION"};
		unsigned cols[] = {0, 0x9fd3ffff, 0xff3b30ff, 0xffd133ff};
		char buf[48];
		if (alert.phase == Alert::CAUTION) std::snprintf(buf, sizeof(buf), "%s", names[alert.phase]);
		else std::snprintf(buf, sizeof(buf), "%s  %.0f", names[alert.phase], std::ceil(alert.timer));
		centered(plat::W * 0.5f, 18, buf, 2.4f, cols[alert.phase]);
	}
	// Bram on the phone: one message at a time, bottom left.
	if (!messages.empty()) {
		const Message& m = messages.front();
		std::vector<std::string> lines = wrap_text(m.text, 46);
		float h = 34 + lines.size() * 19;
		float by = 22 + objectives_active.size() * 26.0f;   // under the objectives, clear of the prompts
		bool me = m.who == "Milan";
		float bx = me ? plat::W - 14 - 430 : 14;
		gfx::rect(bx, by, 430, h, me ? 0x1f5fbfe6 : 0x101620e6);
		gfx::text(bx + 10, by + 8, m.who, 1.6f, me ? 0xd6e8ffff : 0xf2c94cff);
		for (size_t i = 0; i < lines.size(); i++) gfx::text(bx + 10, by + 30 + i * 19, lines[i], 1.5f, 0xffffffff);
	}
	// Where Milan is.
	int zs = zone_status(p.pos);
	const char* zn[] = {"PUBLIC AREA", "ALLOWED", "TRESPASSING"};
	unsigned zc[] = {0xb8ffb8ff, 0x9fd3ffff, 0xffb36bff};
	gfx::rect(14, plat::H - 40, 150, 26, 0x00000088);
	gfx::text(22, plat::H - 34, zn[zs], 1.8f, zc[zs]);
	std::string status = p.mode == Player::HIDDEN ? "HIDDEN" : (p.sneaking ? "SNEAKING" : "");
	if (!p.disguise.empty()) status += (status.empty() ? "" : "  ") + std::string("DISGUISE");
	status += std::string(status.empty() ? "" : "  ") + "TRIANGLE: PHONE";
	if (items.count("soda_can")) status += std::string(status.empty() ? "" : "  ") + "O: THROW CAN";
	if (!status.empty()) gfx::text(plat::W - 16 - tw(status, 1.6f), plat::H - 34, status, 1.6f, 0xffffffcc);
	if (!prompt.empty() && mode == PLAY) centered(plat::W * 0.5f, plat::H - 92, "X  " + prompt, 2.0f, 0xffffffff);
	draw_photo_ui();
	if (toast_time > 0) centered(plat::W * 0.5f, plat::H - 130, toast, 1.8f, 0xffffffff);

	if (mode == CAUGHT) {
		float a = clampf(mode_time / 0.6f, 0, 1) * 0.55f + clampf((mode_time - 1.8f) / 0.6f, 0, 1) * 0.45f;
		gfx::rect(0, 0, plat::W, plat::H, (unsigned)(a * 255));
		centered(plat::W * 0.5f, plat::H * 0.40f, "CAUGHT!", 5.0f, 0xff3b30ff, false);
		if (!caught_quip.empty()) centered(plat::W * 0.5f, plat::H * 0.40f + 60, caught_quip, 1.6f, 0xffffffff, false);
	}
	if (mode == READING) {
		gfx::rect(0, 0, plat::W, plat::H, 0x0b0e14aa);
		gfx::rect(230, 90, 500, 360, 0xf4f0e2ff);
		gfx::text(256, 112, reading_title, 2.4f, 0x2a1606ff);
		std::vector<std::string> lines = wrap_text(reading_body, 38);
		for (size_t i = 0; i < lines.size() && i < 11; i++) gfx::text(256, 160 + i * 22, lines[i], 1.8f, 0x222222ff);
		centered(plat::W * 0.5f, 420, "X  close", 1.6f, 0x2a1606ff, false);
	}
	if (mode == PHONE) draw_phone();
	if (mode == PAUSED) {
		gfx::rect(0, 0, plat::W, plat::H, 0x0b0e14bb);
		centered(plat::W * 0.5f, 150, "PAUSED", 4.0f, 0xf2c94cff, false);
		std::string opts[] = {"RESUME", "RESTART FROM CHECKPOINT", std::string("DIFFICULTY: ") + (g_settings.relaxed ? "RELAXED" : "NORMAL"), "QUIT TO TITLE"};
		for (int i = 0; i < 4; i++) centered(plat::W * 0.5f, 230 + i * 46, (menu == i ? "> " : "  ") + opts[i], 2.2f, menu == i ? 0xffffffff : 0xffffff88, false);
		centered(plat::W * 0.5f, 440, "UP/DOWN choose   X confirm   O / START resume", 1.5f, 0xffffff99, false);
	}
	if (mode == DONE) {
		gfx::rect(0, 0, plat::W, plat::H, (unsigned)(clampf(mode_time / 0.8f, 0, 1) * 0xdd));
		if (mode_time > 0.6f) {
			auto upper = [](std::string t) { for (char& c : t) c = (char)std::toupper((unsigned char)c); return t; };
			char head[48];
			std::snprintf(head, sizeof(head), "LEVEL %d COMPLETE", level_no);
			centered(plat::W * 0.5f, 100, head, 4.0f, 0xf2c94cff, false);
			centered(plat::W * 0.5f, 150, upper(story->title()) + "   " + upper(story->when()), 1.8f, 0xffffffcc, false);
			// Stars as in the original: three for no alarm and never caught.
			int alarms = alarms_total + alert.alerts;
			int stars = (alarms == 0 && times_caught == 0) ? 3 : (alarms <= 2 && times_caught <= 1 ? 2 : 1);
			// A fourth, apart: the photo of the level, taken unseen.
			bool has_photo = !photo_spots.empty();
			float sx0 = plat::W * 0.5f - (has_photo ? 90 : 60);
			for (int i = 0; i < 3; i++) {
				float x = sx0 + i * 60;
				unsigned c = i < stars ? 0xf2c94cff : 0xffffff33;
				gfx::rect(x - 16, 188, 32, 32, c);
			}
			if (has_photo) {
				float x = sx0 + 3 * 60 + 12;
				gfx::rect(x - 16, 188, 32, 32, photo_this_run ? 0x9fd3ffff : 0xffffff33);
				gfx::rect(x - 8, 197, 16, 12, photo_this_run ? 0x1b2a3aff : 0xffffff22);   // a little camera
				gfx::rect(x - 3, 200, 6, 6, photo_this_run ? 0x9fd3ffff : 0xffffff33);
				centered(x, 226, "PHOTO", 1.1f, photo_this_run ? 0x9fd3ffff : 0xffffff55, false);
			}
			char buf[96];
			int mins = (int)(level_time / 60), secs = (int)level_time % 60;
			std::snprintf(buf, sizeof(buf), "TIME %d:%02d     ALARMS %d     CAUGHT %d", mins, secs, alarms, times_caught);
			centered(plat::W * 0.5f, 250, buf, 2.0f, 0xffffffff, false);
			static const std::map<std::string, std::string> ROUTES = {
				{"ingrid", "As Tim de Vries, with a visitor pass"}, {"barrier", "Under the barrier, behind a car"},
				{"wim", "Through the side gate, in the groundsman's jacket"}, {"side_gate", "Through the side gate, in the groundsman's jacket"},
				{"card", "With the kit man's staff card"},
				{"cleaner", "As the cleaner"}, {"sneak", "Unseen"}, {"ticket", "With a ticket, like everybody else"},
				{"steward", "In a steward's vest"}, {"mascot", "As Dommie the Lion"}};
			auto r = ROUTES.find(story->route);
			if (r != ROUTES.end()) centered(plat::W * 0.5f, 290, "YOUR WAY: " + upper(r->second), 1.8f, 0x9fd3ffff, false);
			if (level_no < 4) centered(plat::W * 0.5f, 390, "X  next level     O  title screen", 1.8f, 0xffffffaa, false);
			else {
				centered(plat::W * 0.5f, 350, "THE END. THANKS FOR PLAYING!", 2.2f, 0xf2c94cff, false);
				centered(plat::W * 0.5f, 400, "X  title screen", 1.8f, 0xffffffaa, false);
			}
		}
	}
	gfx::end_2d();
}

// ------------------------------------------------------------------ the phone

static const char* PHONE_TABS[] = {"CHAT", "NOTES", "GOALS", "BAG", "PHOTOS"};
static const int TABS = 5;

static std::string item_name(const std::string& id) {
	if (id == "soda_can") return "Domstad Cola (throw it: O)";
	if (id == "trial_letter") return "Trial letter for Tim de Vries";
	if (id == "visitor_pass") return "Visitor pass";
	if (id == "shed_key") return "Side gate key";
	return id;
}

void Game::update_phone(const plat::Input& in) {
	if (in.pressed[plat::CIRCLE] || in.pressed[plat::TRIANGLE] || in.pressed[plat::START]) { mode = PLAY; return; }
	if (in.pressed[plat::L] || in.pressed[plat::LEFT]) { phone_tab = (phone_tab + TABS - 1) % TABS; phone_sel = 0; }
	if (in.pressed[plat::R] || in.pressed[plat::RIGHT]) { phone_tab = (phone_tab + 1) % TABS; phone_sel = 0; }
	if (in.pressed[plat::UP]) phone_sel = std::max(phone_sel - 1, 0);
	if (in.pressed[plat::DOWN]) phone_sel++;
	if (phone_tab == 1 && in.pressed[plat::CROSS] && phone_sel < (int)notes_read.size()) {
		auto it = texts.notes.find(notes_read[phone_sel]);
		if (it != texts.notes.end()) { reading_title = it->second.title; reading_body = it->second.body; mode = READING; read_from_phone = true; }
	}
}

void Game::draw_phone() {
	// A smartphone in Milan's hand: rounded black body with thin bezels and side
	// buttons, a camera pill in the status bar, rounded screen, home bar at the bottom.
	const float X = 300, Y = 30, W = 360, H = 484;
	const float B = 12;   // bezel
	gfx::rect(0, 0, plat::W, plat::H, 0x0b0e1488);
	gfx::rect(X - B - 3, Y + 70, 3, 34, 0x2a2d33ff);          // volume up
	gfx::rect(X - B - 3, Y + 112, 3, 34, 0x2a2d33ff);         // volume down
	gfx::rect(X + W + B, Y + 96, 3, 52, 0x2a2d33ff);          // power
	gfx::round_rect(X - B, Y - B, W + 2 * B, H + 2 * B, 40, 40, 0x15171cff);
	gfx::round_rect(X - B + 2, Y - B + 2, W + 2 * B - 4, H + 2 * B - 4, 38, 38, 0x050608ff);
	gfx::round_rect(X, Y, W, 44, 28, 0, 0xdc1a22ff);
	gfx::round_rect(X, Y + 44, W, H - 44, 0, 28, 0xf2f2f5ff);
	gfx::round_rect(X + W * 0.5f - 46, Y + 9, 92, 24, 12, 12, 0x050608ff);   // camera pill
	gfx::round_rect(X + W * 0.5f + 26, Y + 16, 10, 10, 5, 5, 0x1d2430ff);   // its lens
	char clock[16];
	int mins = 11 * 60 + (int)(level_time / 60);
	std::snprintf(clock, sizeof(clock), "%02d:%02d", mins / 60, mins % 60);
	gfx::text(X + 26, Y + 14, clock, 1.5f, 0xffffffff);
	// Signal bars, 4G and the battery on the right.
	float sx = X + W - 112;
	for (int i = 0; i < 4; i++) gfx::rect(sx + i * 6, Y + 27 - (i + 1) * 3.5f, 4, (i + 1) * 3.5f, 0xffffffff);
	gfx::text(sx + 28, Y + 15, "4G", 1.15f, 0xffffffff);
	float bat = X + W - 56;
	gfx::round_rect(bat, Y + 14, 28, 14, 4, 4, 0xffffffaa);
	gfx::round_rect(bat + 2, Y + 16, 24, 10, 3, 3, 0xdc1a22ff);
	gfx::round_rect(bat + 2, Y + 16, 18, 10, 3, 3, 0xffffffff);
	gfx::rect(bat + 29, Y + 18, 2, 6, 0xffffffaa);
	const float TOP = 44;   // the tabs start under the status bar
	for (int t = 0; t < TABS; t++) {
		float tx = X + t * (W / TABS);
		gfx::rect(tx, Y + TOP, W / TABS, 30, t == phone_tab ? 0xffffffff : 0xdcdce2ff);
		gfx::text(tx + (W / TABS - tw(PHONE_TABS[t], 1.1f)) * 0.5f, Y + TOP + 11, PHONE_TABS[t], 1.1f, t == phone_tab ? 0xdc1a22ff : 0x555560ff);
	}
	float y = Y + 86;
	const float bottom = Y + H - 48;
	if (phone_tab == 0) {
		// The thread, newest at the bottom; UP/DOWN scrolls back.
		std::vector<std::pair<const Message*, std::vector<std::string>>> rows;
		for (const Message& m : history) rows.push_back({&m, wrap_text(m.text, 34)});
		int skip = std::min(phone_sel, (int)rows.size());
		float yy = bottom;
		for (int i = (int)rows.size() - 1 - skip; i >= 0 && yy > Y + 94; i--) {
			const Message& m = *rows[i].first;
			const auto& lines = rows[i].second;
			float h = 24 + lines.size() * 17;
			yy -= h + 8;
			if (yy < Y + 80) break;
			bool me = m.who == "Milan";
			float bx = me ? X + 70 : X + 10, bw = W - 80;
			gfx::rect(bx, yy, bw, h, me ? 0x2f80edff : 0xe4e4eaff);
			gfx::text(bx + 8, yy + 5, m.who, 1.2f, me ? 0xdbe9ffff : 0xdc1a22ff);
			for (size_t k = 0; k < lines.size(); k++) gfx::text(bx + 8, yy + 22 + k * 17, lines[k], 1.35f, me ? 0xffffffff : 0x1a1a1aff);
		}
		if (history.empty()) gfx::text(X + 20, y, "No messages yet.", 1.5f, 0x777777ff);
	} else if (phone_tab == 1) {
		if (notes_read.empty()) gfx::text(X + 20, y, "No notes found yet.", 1.5f, 0x777777ff);
		phone_sel = std::min(phone_sel, std::max((int)notes_read.size() - 1, 0));
		for (size_t i = 0; i < notes_read.size(); i++) {
			auto it = texts.notes.find(notes_read[i]);
			std::string t = it != texts.notes.end() ? it->second.title : notes_read[i];
			if ((int)i == phone_sel) gfx::rect(X + 10, y - 6, W - 20, 26, 0xdc1a2222);
			gfx::text(X + 20, y, t, 1.6f, 0x1a1a1aff);
			y += 30;
		}
		if (!notes_read.empty()) gfx::text(X + 20, bottom, "X  read", 1.3f, 0x777777ff);
	} else if (phone_tab == 2) {
		for (const std::string& o : objectives_active) {
			auto it = texts.objectives.find(o);
			gfx::rect(X + 20, y + 2, 10, 10, 0xf2c94cff);
			gfx::text(X + 40, y, it != texts.objectives.end() ? it->second : o, 1.5f, 0x1a1a1aff);
			y += 28;
		}
		for (const std::string& o : objectives_done) {
			auto it = texts.objectives.find(o);
			gfx::rect(X + 20, y + 2, 10, 10, 0x3bb273ff);
			gfx::text(X + 40, y, it != texts.objectives.end() ? it->second : o, 1.5f, 0x888888ff);
			y += 28;
		}
	} else if (phone_tab == 4) {
		draw_gallery(X, y, W, bottom);
	} else {
		if (items.empty()) gfx::text(X + 20, y, "Pockets empty. Just the boots.", 1.5f, 0x777777ff);
		gfx::text(X + 20, y, items.empty() ? "" : "In Milan's bag:", 1.4f, 0x777777ff);
		y += items.empty() ? 30 : 26;
		if (!flags.count("boots_given")) gfx::text(X + 20, y, "- Leon Goldsmit's golden boots", 1.5f, 0x1a1a1aff);
		y += 26;
		for (const std::string& it : items) {
			auto nm = item_names.find(it);
			std::string n = nm != item_names.end() && !nm->second.empty() ? nm->second : item_name(it);
			if (!n.empty()) n[0] = (char)std::toupper((unsigned char)n[0]);
			if (it == "soda_can") n += " (O: throw)";
			gfx::text(X + 20, y, "- " + n, 1.5f, 0x1a1a1aff);
			y += 26;
		}
		if (!p.disguise.empty()) { y += 10; gfx::text(X + 20, y, "Wearing: " + p.disguise, 1.5f, 0x2f80edff); }
	}
	gfx::rect(X, Y + H - 44, W, 18, 0xf2f2f5ff);
	gfx::text(X + (W - tw("L/R tabs   UP/DOWN scroll   O close", 1.15f)) * 0.5f, Y + H - 40, "L/R tabs   UP/DOWN scroll   O close", 1.15f, 0x8a8a94ff);
	gfx::round_rect(X + W * 0.5f - 60, Y + H - 14, 120, 5, 2.5f, 2.5f, 0x1a1a1fff);   // home bar
}

// ------------------------------------------------------------------ sound

// A wall between Milan's ears and the spot: quieter and duller (AudioDirector.is_blocked).
bool Game::sound_blocked(V3 at) const {
	V3 from = p.pos + V3(0, 1.5f, 0);
	V3 to(at.x, clampf(at.y, 1.0f, 2.0f), at.z);
	float d = len(to - from);
	if (d < 1.0f) return false;
	return ray_boxes(level, from, to, 1.0f, 2.0f) < d - 0.8f;
}

// One shots around Milan: [sound, weight, dB, min distance, max distance] (LevelLife.sounds).
struct LifeSound { const char* name; float weight, db, near_m, far_m; };
static const std::vector<LifeSound> LIFE_SOUNDS[4] = {
	{{"bird_0", 3.0f, -14, 6, 16}, {"bird_1", 2.0f, -15, 8, 18}, {"bird_2", 2.0f, -14, 8, 18},
	 {"bird_3", 1.5f, -13, 6, 14}, {"bird_4", 1.5f, -16, 8, 18}, {"bird_5", 1.0f, -16, 8, 18},
	 {"dog_far", 0.4f, -16, 16, 22}, {"bike_bell", 0.3f, -15, 14, 20}, {"car_pass", 0.6f, -12, 14, 20}},
	// Indoors: far sounds of a training ground.
	{{"ball_kick", 2.0f, -18, 14, 20}, {"whistle", 1.0f, -20, 16, 22}, {"door", 1.0f, -18, 10, 16},
	 {"bird_1", 0.8f, -22, 16, 20}, {"car_pass", 0.5f, -18, 16, 22}},
	// The square before a match.
	{{"crowd_cheer", 2.0f, -16, 16, 24}, {"pa_chime", 1.0f, -16, 14, 22}, {"whistle", 0.6f, -20, 16, 22},
	 {"bike_bell", 0.5f, -16, 12, 18}, {"car_pass", 0.6f, -14, 14, 20}, {"bird_3", 0.5f, -18, 10, 18}},
	// Under the stands.
	{{"crowd_cheer", 3.0f, -15, 12, 20}, {"pa_chime", 1.5f, -15, 12, 20}, {"whistle", 1.0f, -18, 14, 20},
	 {"door", 0.8f, -18, 10, 16}, {"ball_kick", 1.0f, -18, 14, 20}},
};
static const float LIFE_GAP[4][2] = {{2.5f, 8.0f}, {5.0f, 12.0f}, {4.0f, 10.0f}, {4.0f, 9.0f}};

static float frand(float a, float b) { return a + (b - a) * (std::rand() / (float)RAND_MAX); }

void Game::update_sound(float dt, float speed) {
	audio::set_listener(p.pos + V3(0, 1.5f, 0), V3(std::cos(cam_yaw), 0, -std::sin(cam_yaw)));

	// The three music layers (AudioDirector._process): tension when a guard is suspicious
	// or during CAUTION, alert while hostile, and the base a bit lower under the alert.
	const float music_db = -8.0f, SILENT = -60.0f;
	float worst = 0;
	for (const Guard& g : guards) worst = std::fmax(worst, g.suspicion);
	bool hostile = alert.hostile();
	float base = music_db - (hostile ? 6.0f : 0.0f);
	float tension = ((worst > 0.3f || alert.phase == Alert::CAUTION) && !hostile) ? music_db : SILENT;
	float alarm = hostile ? music_db + 2.0f : SILENT;
	if (mode == PAUSED) base = music_db - 10.0f;
	audio::set_layers(base, tension, alarm);

	if (mode != PLAY) { step_timer = 0; return; }

	// Footsteps by floor: soft on purpose, only running is clearly audible.
	bool running = speed > 3.2f;
	if (p.mode != Player::FREE || speed < 0.4f) step_timer = 0;
	else {
		step_timer -= dt;
		if (step_timer <= 0) {
			step_timer = running ? 0.33f : (p.sneaking ? 0.62f : 0.5f);
			float db = running ? -11.0f : (p.sneaking ? -29.0f : -21.0f);
			audio::play("step_" + surface_at(p.pos) + "_" + std::to_string(std::rand() % 4), db, 0.06f);
		}
	}

	// Birds, a dog, a bike bell: never the same twice in a row, and quiet during an alarm.
	life_sound_timer -= dt;
	if (life_sound_timer <= 0) {
		int li = std::min(std::max(level_no - 1, 0), 3);
		life_sound_timer = frand(LIFE_GAP[li][0], LIFE_GAP[li][1]);
		if (!hostile) {
			float total = 0;
			for (const LifeSound& s : LIFE_SOUNDS[li]) if (last_life_sound != s.name) total += s.weight;
			float pick = frand(0, total);
			for (const LifeSound& s : LIFE_SOUNDS[li]) {
				if (last_life_sound == s.name) continue;
				pick -= s.weight;
				if (pick > 0) continue;
				last_life_sound = s.name;
				float a = frand(0, 2 * PI), dist = frand(s.near_m, s.far_m);
				V3 at = p.pos + V3(std::cos(a) * dist, frand(2, 5), std::sin(a) * dist);
				audio::play_at(s.name, at, s.db, s.far_m + 14, frand(0.9f, 1.12f), sound_blocked(at));
				break;
			}
		}
	}
}

// ------------------------------------------------------------------ crowds and television

// Where somebody of a crowd is right now: there and back with a pause at each end (Crowd.position_of).
V3 Game::crowd_pos(const CrowdMember& m, bool& walking, float& yaw) const {
	const float PAUSE = 3.0f;
	V3 d = m.b - m.a;
	float length = std::sqrt(d.x * d.x + d.z * d.z);
	walking = false;
	yaw = m.facing;
	if (length <= 0.05f) return m.a;
	float walk_t = length / std::fmax(m.speed, 0.1f);
	float leg = walk_t + PAUSE;
	float k = std::fmod(crowd_time + m.phase * 2.0f * leg, 2.0f * leg);
	if (k < 0) k += 2.0f * leg;
	bool back = k >= leg;
	float local = back ? k - leg : k;
	float u = clampf(local / walk_t, 0, 1);
	walking = local < walk_t;
	V3 dir = back ? d * -1.0f : d;
	yaw = std::atan2(-dir.x, -dir.z);
	return m.a + d * (back ? 1 - u : u);
}

bool Game::crowd_covers(V3 at) const {
	for (const Crowd& c : level.crowds) {
		int n = 0;
		for (const CrowdMember& m : c.people) {
			bool w; float y;
			V3 q = crowd_pos(m, w, y);
			if ((q.x - at.x) * (q.x - at.x) + (q.z - at.z) * (q.z - at.z) < 2.4f * 2.4f && ++n >= 3) return true;
		}
	}
	return false;
}

void Game::draw_crowds() {
	for (const Crowd& c : level.crowds)
		for (const CrowdMember& m : c.people) {
			if (m.look < 0 || m.look >= (int)c.looks.size()) continue;
			gfx::SpriteSheet& sh = sheets[c.looks[m.look]];
			gfx::Billboard b;
			bool walking;
			b.pos = crowd_pos(m, walking, b.yaw);
			b.clip = walking ? "Walk" : "Idle";
			b.time = crowd_time + m.phase * 7.0f;
			if (walking) b.time *= gfx::clip_rate("Walk", m.speed);
			put_sprite(sh, b, b.pos.y);
		}
	// The television crew: the cameraman turns with his camera, the reporter stands by.
	for (size_t i = 0; i < level.objects.size(); i++) {
		const Object& o = level.objects[i];
		if (o.type != "tv_crew") continue;
		float pan = tv.count((int)i) ? tv[(int)i].pan : 0.0f;
		gfx::Billboard man;
		man.pos = o.pos; man.yaw = o.yaw + pan; man.clip = "Idle"; man.time = crowd_time;
		put_sprite(sheets[o.s("cameraman")], man, man.pos.y);
		gfx::Billboard rep;
		rep.pos = o.pos + o.right() * -1.0f + o.forward() * -0.3f; rep.yaw = o.yaw; rep.clip = "Idle"; rep.time = crowd_time + 1.3f;
		put_sprite(sheets[o.s("reporter")], rep, rep.pos.y);
	}
}

// The camera crew in level 4: pans to and fro; whoever walks through the picture
// is on air (TvCrew). The mascot it follows around: good television.
void Game::update_tv(float dt) {
	for (size_t i = 0; i < level.objects.size(); i++) {
		const Object& o = level.objects[i];
		if (o.type != "tv_crew") continue;
		Tv& t = tv[(int)i];
		float reach = o.f("reach", 8.0f), half = o.f("angle_deg", 44.0f) * PI / 180.0f * 0.5f;
		t.t += dt;
		t.quiet = std::fmax(t.quiet - dt, 0.0f);
		float want = std::sin(t.t * 2 * PI / o.f("sweep_time", 8.0f)) * o.f("sweep_deg", 38.0f) * PI / 180.0f;
		V3 to = p.pos - o.pos;
		bool mascot = p.disguise == "mascot" && p.mode == Player::FREE && len(to) < reach + 4.0f;
		if (mascot) want = wrap_pi(std::atan2(-to.x, -to.z) - o.yaw);
		t.pan += wrap_pi(want - t.pan) * std::fmin(dt * (mascot ? 2.5f : 6.0f), 1.0f);
		float yaw = o.yaw + t.pan;
		bool sees = false;
		if (p.mode == Player::FREE) {
			float d = std::sqrt(to.x * to.x + to.z * to.z);
			float ang = std::fabs(wrap_pi(std::atan2(-to.x, -to.z) - yaw));
			sees = d <= reach && ang <= half && ray_boxes(level, o.pos, p.pos, 0.8f, 1.6f) >= d - 0.3f;
		}
		t.seen = sees ? std::fmin(t.seen + dt, 2.0f) : std::fmax(t.seen - dt * 2.0f, 0.0f);
		t.on_air = t.seen > 0.45f;
		if (t.on_air && t.quiet <= 0) {
			t.quiet = 8.0f;
			if (p.disguise == "mascot") story->on_trigger("tv_mascot");
			else {
				audio::play("sting", -8);
				report_sighting(p.pos);
				story->on_trigger("tv_caught");
			}
		}
	}
}

void Game::draw_tv() {
	for (auto& kv : tv) {
		const Object& o = level.objects[kv.first];
		const Tv& t = kv.second;
		float reach = o.f("reach", 8.0f), half = o.f("angle_deg", 44.0f) * PI / 180.0f * 0.5f;
		float yaw = o.yaw + t.pan;
		float r = 1.0f, g = t.on_air ? 0.3f : 0.95f, b = t.on_air ? 0.2f : 0.75f;
		glBegin(GL_TRIANGLES);
		for (int i = 0; i < 16; i++) {
			float a0 = yaw + lerpf(-half, half, i / 16.0f), a1 = yaw + lerpf(-half, half, (i + 1) / 16.0f);
			V3 c(o.pos.x, o.pos.y + 0.06f, o.pos.z);
			V3 e0 = c + V3(-std::sin(a0), 0, -std::cos(a0)) * reach, e1 = c + V3(-std::sin(a1), 0, -std::cos(a1)) * reach;
			glColor4f(r, g, b, 0.22f); glVertex3f(c.x, c.y, c.z);
			glColor4f(r, g, b, 0.0f); glVertex3f(e1.x, e1.y, e1.z); glVertex3f(e0.x, e0.y, e0.z);
		}
		glEnd();
	}
}

// ------------------------------------------------------------------ lamps

// When lamp i comes on follows from the level clock alone, so a checkpoint or
// Continue later in the evening finds them on already.
void Game::update_lamps(float dt) {
	(void)dt;
	static const float FLICKER[] = {0.7f, 0.1f, 0.9f, 0.3f, 1.0f};
	for (size_t i = 0; i < lamps.size(); i++) {
		Lamp& l = lamps[i];
		float since = level_time - (dusk_start + i * dusk_spread);
		if (since < 0) { l.glow = 0; continue; }
		int step = (int)(since / 0.09f);
		l.glow = step < 5 ? FLICKER[step] : 1.0f;
		if (l.lit_at < 0) {
			l.lit_at = level_time;
			if (since < 1.0f) audio::play_at("click", l.pos, -20);
		}
	}
}

void Game::draw_lamps() {
	if (lamps.empty()) return;
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	// Light on the ground: a warm pool, added on top.
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glBegin(GL_TRIANGLES);
	for (const Lamp& l : lamps) {
		if (l.glow <= 0) continue;
		float rad = l.reach * 0.55f, a = std::fmin(0.32f * l.glow * l.energy, 0.45f);
		V3 c(l.pos.x, 0.04f, l.pos.z);
		for (int k = 0; k < 20; k++) {
			float a0 = k * 2 * PI / 20, a1 = (k + 1) * 2 * PI / 20;
			glColor4f(l.r, l.g, l.b, a); glVertex3f(c.x, c.y, c.z);
			glColor4f(l.r, l.g, l.b, 0); glVertex3f(c.x + std::cos(a1) * rad, c.y, c.z + std::sin(a1) * rad);
			glVertex3f(c.x + std::cos(a0) * rad, c.y, c.z + std::sin(a0) * rad);
		}
	}
	glEnd();
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	// The bulbs: grey until they glow.
	glDepthMask(GL_TRUE);
	for (const Lamp& l : lamps) {
		float k = l.glow;
		float r = 0.5f + (std::fmin(l.r * 1.4f, 1.0f) - 0.5f) * k, g = 0.5f + (std::fmin(l.g * 1.4f, 1.0f) - 0.5f) * k, b = 0.48f + (std::fmin(l.b * 1.4f, 1.0f) - 0.48f) * k;
		cube(l.pos, V3(0.13f, 0.13f, 0.13f), 0.0f, r, g, b);
	}
	glDepthMask(GL_FALSE);
}

// ------------------------------------------------------------------ atmosphere
// Three cheap effects instead of real lighting, which the Vita cannot afford:
// pools of light and halos round the level's lamps, cloud shadows drifting
// over the ground outside, and the colour of the room Milan is in.

int Game::room_at(V3 at) const {
	for (size_t i = 0; i < level.buildings.size(); i++)
		if (level.buildings[i].r.has(at)) return (int)i;
	return -1;
}

// High lamps outside (street lamps) only matter after dark.
static float lamp_presence(const Game::RoomLight& l, float night) {
	return l.pos.y > 4.0f && l.room < 0 ? clampf((night - 0.25f) * 2.0f, 0.0f, 1.0f) : 1.0f;
}

void Game::update_mood(float dt) {
	int room = room_at(p.pos);
	float sw = 0, sr = 0, sg = 0, sb = 0;
	for (const RoomLight& l : room_lights) {
		if (l.room != room) continue;
		float pres = lamp_presence(l, night);
		if (pres <= 0) continue;
		float dx = p.pos.x - l.pos.x, dz = p.pos.z - l.pos.z;
		float d = std::sqrt(dx * dx + dz * dz);
		float w = clampf(1.0f - d / (l.range * 0.7f), 0.0f, 1.0f);
		// Inside a room its lamps colour all of it, a little.
		if (room >= 0) w = std::fmax(w, 0.6f);
		w *= std::fmin(l.energy / 2.0f, 1.0f) * pres;
		sw += w; sr += w * l.r; sg += w * l.g; sb += w * l.b;
	}
	float t[3] = {1, 1, 1};
	if (sw > 0.001f) {
		float k = std::fmin(sw, 1.0f) * 0.5f;
		t[0] = 1 - (1 - sr / sw) * k; t[1] = 1 - (1 - sg / sw) * k; t[2] = 1 - (1 - sb / sw) * k;
	} else if (night > 0.5f) {
		// Outside at night: a touch of moonlight blue.
		float k = (night - 0.5f) * 2.0f;
		t[0] = 1 - 0.1f * k; t[1] = 1 - 0.06f * k;
	}
	float e = 1.0f - std::exp(-1.5f * dt);
	for (int i = 0; i < 3; i++) mood[i] += (t[i] - mood[i]) * e;
}

void Game::draw_mood() {
	if (mood[0] > 0.995f && mood[1] > 0.995f && mood[2] > 0.995f) return;
	gfx::begin_2d();
	glBlendFunc(GL_DST_COLOR, GL_ZERO);
	glColor4f(mood[0], mood[1], mood[2], 1);
	glBegin(GL_TRIANGLE_STRIP);
	glVertex2f(0, 0); glVertex2f((float)plat::W, 0); glVertex2f(0, (float)plat::H); glVertex2f((float)plat::W, (float)plat::H);
	glEnd();
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	gfx::end_2d();
	glMatrixMode(GL_PROJECTION);
	glLoadMatrixf(proj.m);
	glMatrixMode(GL_MODELVIEW);
	glLoadMatrixf(view.m);
}

// A soft disc that faces the camera: the glow round a bulb.
static void halo(V3 c, V3 right, V3 up, float rad, float r, float g, float b, float a) {
	const int N = 14;
	for (int k = 0; k < N; k++) {
		float a0 = k * 2 * PI / N, a1 = (k + 1) * 2 * PI / N;
		V3 p0 = c + right * (std::cos(a0) * rad) + up * (std::sin(a0) * rad);
		V3 p1 = c + right * (std::cos(a1) * rad) + up * (std::sin(a1) * rad);
		V3 q0 = c + right * (std::cos(a0) * rad * 0.3f) + up * (std::sin(a0) * rad * 0.3f);
		V3 q1 = c + right * (std::cos(a1) * rad * 0.3f) + up * (std::sin(a1) * rad * 0.3f);
		// Bright core, then a soft ring.
		glColor4f(r, g, b, a); glVertex3f(c.x, c.y, c.z);
		glColor4f(r, g, b, a * 0.55f); glVertex3f(q0.x, q0.y, q0.z); glVertex3f(q1.x, q1.y, q1.z);
		glVertex3f(q0.x, q0.y, q0.z);
		glColor4f(r, g, b, 0); glVertex3f(p0.x, p0.y, p0.z); glVertex3f(p1.x, p1.y, p1.z);
		glColor4f(r, g, b, a * 0.55f); glVertex3f(q0.x, q0.y, q0.z);
		glColor4f(r, g, b, 0); glVertex3f(p1.x, p1.y, p1.z);
		glColor4f(r, g, b, a * 0.55f); glVertex3f(q1.x, q1.y, q1.z);
	}
}

void Game::draw_room_lights() {
	if (room_lights.empty() && lamps.empty()) return;
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_FOG);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(-1.0f, -4.0f);
	V3 right(view.m[0], view.m[4], view.m[8]), up(view.m[1], view.m[5], view.m[9]);
	glBegin(GL_TRIANGLES);
	for (const RoomLight& l : room_lights) {
		float pres = lamp_presence(l, night);
		if (pres <= 0.02f) continue;
		float strength = clampf(l.energy / 2.0f, 0.4f, 1.2f) * (0.5f + 0.5f * night) * pres;
		// The pool on the floor, kept inside the lamp's own room.
		float rad = l.range * 0.42f, a = std::fmin(0.22f * strength, 0.38f);
		Rect clip{-1e6f, -1e6f, 2e6f, 2e6f};
		if (l.room >= 0) {
			clip = level.buildings[l.room].r;
			clip.x += 0.1f; clip.z += 0.1f; clip.w -= 0.2f; clip.d -= 0.2f;
		}
		auto at = [&](float ang) {
			float x = clampf(l.pos.x + std::cos(ang) * rad, clip.x, clip.x + clip.w);
			float z = clampf(l.pos.z + std::sin(ang) * rad, clip.z, clip.z + clip.d);
			return V3(x, 0.035f, z);
		};
		V3 c(clampf(l.pos.x, clip.x, clip.x + clip.w), 0.035f, clampf(l.pos.z, clip.z, clip.z + clip.d));
		for (int k = 0; k < 20; k++) {
			V3 p0 = at(k * 2 * PI / 20), p1 = at((k + 1) * 2 * PI / 20);
			glColor4f(l.r, l.g, l.b, a); glVertex3f(c.x, c.y, c.z);
			glColor4f(l.r, l.g, l.b, 0); glVertex3f(p1.x, p1.y, p1.z); glVertex3f(p0.x, p0.y, p0.z);
		}
		// The glow round the lamp itself, stronger in the dark.
		halo(l.pos - V3(0, 0.12f, 0), right, up, 0.35f + 0.25f * strength, l.r, l.g, l.b, 0.35f * strength * (0.35f + 0.65f * night));
	}
	// The evening lamps of level 3 glow as they come on.
	for (const Lamp& l : lamps)
		if (l.glow > 0) halo(l.pos, right, up, 0.9f, l.r, l.g, l.b, 0.5f * l.glow);
	glEnd();
	glDisable(GL_POLYGON_OFFSET_FILL);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_FOG);
	glColor4f(1, 1, 1, 1);
}

// A tiling cloud shape (value noise in three octaves), stored as how much light gets through.
static unsigned make_cloud_texture() {
	const int S = 128;
	auto grid = [](int n, unsigned seed) {
		std::vector<float> g(n * n);
		for (int i = 0; i < n * n; i++) { seed = seed * 1103515245u + 12345u; g[i] = ((seed >> 16) & 0x7fff) / 32767.0f; }
		return g;
	};
	auto sample = [](const std::vector<float>& g, int n, float x, float y) {
		int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
		float fx = x - x0, fy = y - y0;
		fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
		auto at = [&](int xx, int yy) { return g[((yy % n + n) % n) * n + ((xx % n + n) % n)]; };
		float a = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * fx;
		float b = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * fx;
		return a + (b - a) * fy;
	};
	std::vector<float> g1 = grid(4, 7), g2 = grid(8, 99), g3 = grid(16, 1234);
	std::vector<unsigned char> px(S * S * 4);
	for (int y = 0; y < S; y++)
		for (int x = 0; x < S; x++) {
			float u = x / (float)S, v = y / (float)S;
			float n = sample(g1, 4, u * 4, v * 4) * 0.55f + sample(g2, 8, u * 8, v * 8) * 0.3f + sample(g3, 16, u * 16, v * 16) * 0.15f;
			float shape = clampf((n - 0.5f) / 0.2f, 0.0f, 1.0f);
			shape = shape * shape * (3 - 2 * shape);
			unsigned char c = (unsigned char)(255 * (1.0f - 0.2f * shape));
			unsigned char* o = &px[(y * S + x) * 4];
			o[0] = c; o[1] = c; o[2] = (unsigned char)std::fmin(255, c + 6 * shape); o[3] = 255;
		}
	unsigned id = 0;
	glGenTextures(1, &id);
	glBindTexture(GL_TEXTURE_2D, id);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, S, S, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	return id;
}

// The ground near the camera outside: 3 m squares, with the rooms cut out exactly
// (a rectangle minus a rectangle is at most four). Clouds and shadows lie on these.
std::vector<Rect> Game::ground_cells() const {
	const float CELL = 3.0f;
	float ox = std::floor(cam_focus.x / CELL) * CELL, oz = std::floor(cam_focus.z / CELL) * CELL;
	std::vector<Rect> todo, keep;
	for (int iz = -8; iz < 8; iz++)
		for (int ix = -9; ix < 9; ix++) todo.push_back(Rect{ox + ix * CELL, oz + iz * CELL, CELL, CELL});
	for (const AreaRect& b : level.buildings) {
		const Rect& h = b.r;
		keep.clear();
		for (const Rect& c : todo) {
			float x0 = std::fmax(c.x, h.x), x1 = std::fmin(c.x + c.w, h.x + h.w);
			float z0 = std::fmax(c.z, h.z), z1 = std::fmin(c.z + c.d, h.z + h.d);
			if (x0 >= x1 || z0 >= z1) { keep.push_back(c); continue; }
			if (z0 > c.z) keep.push_back(Rect{c.x, c.z, c.w, z0 - c.z});
			if (z1 < c.z + c.d) keep.push_back(Rect{c.x, z1, c.w, c.z + c.d - z1});
			if (x0 > c.x) keep.push_back(Rect{c.x, z0, x0 - c.x, z1 - z0});
			if (x1 < c.x + c.w) keep.push_back(Rect{x1, z0, c.x + c.w - x1, z1 - z0});
		}
		todo.swap(keep);
	}
	return todo;
}

// Cloud shadows: a darker patch drifting over the ground outside.
void Game::draw_clouds() {
	if (night > 0.45f) return;
	if (!cloud_tex) cloud_tex = make_cloud_texture();
	cloud_time = level_time;
	const float TILE = 38.0f;
	std::vector<Rect> todo = ground_cells();
	float du = cloud_time * 0.9f / TILE, dv = cloud_time * 0.45f / TILE;
	glDisable(GL_FOG);
	glEnable(GL_BLEND);
	glBlendFunc(GL_DST_COLOR, GL_ZERO);
	glDepthMask(GL_FALSE);
	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(-1.0f, -4.0f);
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, cloud_tex);
	glColor4f(1, 1, 1, 1);
	glBegin(GL_TRIANGLES);
	const float Y = 0.05f;
	for (const Rect& c : todo) {
		float u0 = c.x / TILE - du, u1 = (c.x + c.w) / TILE - du, v0 = c.z / TILE - dv, v1 = (c.z + c.d) / TILE - dv;
		glTexCoord2f(u0, v0); glVertex3f(c.x, Y, c.z);
		glTexCoord2f(u1, v0); glVertex3f(c.x + c.w, Y, c.z);
		glTexCoord2f(u1, v1); glVertex3f(c.x + c.w, Y, c.z + c.d);
		glTexCoord2f(u0, v0); glVertex3f(c.x, Y, c.z);
		glTexCoord2f(u1, v1); glVertex3f(c.x + c.w, Y, c.z + c.d);
		glTexCoord2f(u0, v1); glVertex3f(c.x, Y, c.z + c.d);
	}
	glEnd();
	glDisable(GL_POLYGON_OFFSET_FILL);
	glDisable(GL_TEXTURE_2D);
	glDepthMask(GL_TRUE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_BLEND);
	glEnable(GL_FOG);
}

// A doorway into the stand at the top of a flight of steps: concrete frame, a dark
// passage that gets lighter towards the far end, where the floodlit stand shows.
void Game::draw_openings() {
	if (openings.empty()) return;
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(-1.0f, -6.0f);
	glBegin(GL_TRIANGLES);
	for (const Opening& o : openings) {
		V3 r(std::cos(o.yaw), 0, -std::sin(o.yaw)), n(std::sin(o.yaw), 0, std::cos(o.yaw));
		auto quad = [&](float x0, float y0, float x1, float y1, float push, float cr, float cg, float cb, float tr, float tg, float tb) {
			V3 a = o.pos + r * x0 + V3(0, y0, 0) + n * push, b = o.pos + r * x1 + V3(0, y0, 0) + n * push;
			V3 c = o.pos + r * x1 + V3(0, y1, 0) + n * push, d = o.pos + r * x0 + V3(0, y1, 0) + n * push;
			glColor4f(cr, cg, cb, 1); glVertex3f(a.x, a.y, a.z); glVertex3f(b.x, b.y, b.z);
			glColor4f(tr, tg, tb, 1); glVertex3f(c.x, c.y, c.z);
			glColor4f(cr, cg, cb, 1); glVertex3f(a.x, a.y, a.z);
			glColor4f(tr, tg, tb, 1); glVertex3f(c.x, c.y, c.z); glVertex3f(d.x, d.y, d.z);
		};
		float hw = o.w * 0.5f, f = 0.14f;   // frame width
		// Concrete frame: two jambs and the lintel, standing a little proud of the wall.
		quad(-hw - f, 0, -hw, o.h + f, 0.02f, 0.62f, 0.62f, 0.64f, 0.7f, 0.7f, 0.72f);
		quad(hw, 0, hw + f, o.h + f, 0.02f, 0.62f, 0.62f, 0.64f, 0.7f, 0.7f, 0.72f);
		quad(-hw, o.h, hw, o.h + f, 0.02f, 0.66f, 0.66f, 0.68f, 0.72f, 0.72f, 0.74f);
		// The passage: dark, a little lighter at the top where the light falls in.
		quad(-hw, 0, hw, o.h, 0.0f, 0.05f, 0.055f, 0.07f, 0.13f, 0.14f, 0.18f);
		// The far end: the stand under the floodlights, seen through the passage.
		float iw = hw * 0.55f, ib = o.h * 0.18f, it = o.h * 0.78f;
		quad(-iw, ib, iw, it, 0.005f, 0.32f, 0.34f, 0.4f, 0.85f, 0.86f, 0.8f);
		// Rows of seats in it, in club red.
		for (int k = 0; k < 3; k++) {
			float y0 = ib + (it - ib) * (0.12f + k * 0.22f);
			quad(-iw, y0, iw, y0 + (it - ib) * 0.07f, 0.008f, 0.6f, 0.08f, 0.1f, 0.7f, 0.1f, 0.12f);
		}
	}
	glEnd();
	glDisable(GL_POLYGON_OFFSET_FILL);
	glColor4f(1, 1, 1, 1);
}

// The window light: brightest where it comes in, gone by the floor, breathing a little.
void Game::draw_shafts() {
	if (shafts.empty()) return;
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_FOG);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);
	glBegin(GL_TRIANGLES);
	for (const Shaft& s : shafts) {
		float a = 0.22f * (0.85f + 0.15f * std::sin(level_time * 0.7f + s.phase));
		const float R = 1.0f, G = 0.93f, B = 0.78f;
		// Split down the middle so the sides fade out too.
		V3 tm = (s.c[0] + s.c[1]) * 0.5f, bm = (s.c[2] + s.c[3]) * 0.5f;
		auto v = [&](const V3& q, float alpha) { glColor4f(R, G, B, alpha); glVertex3f(q.x, q.y, q.z); };
		v(s.c[0], 0); v(tm, a); v(bm, 0);
		v(s.c[0], 0); v(bm, 0); v(s.c[3], 0);
		v(tm, a); v(s.c[1], 0); v(s.c[2], 0);
		v(tm, a); v(s.c[2], 0); v(bm, 0);
	}
	glEnd();
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_FOG);
	glColor4f(1, 1, 1, 1);
}
