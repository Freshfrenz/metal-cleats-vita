// METAL CLEATS for the PS Vita.
// The loop: read the buttons, run the game, draw it, keep time.
// On the PC build the environment variables MC_TEST (screenshot prefix),
// MC_WALK, MC_START, MC_FRAMES, MC_SHOTS and MC_PRESS drive automatic tests.
#include "game.h"
#include "save.h"
#include "audio.h"
#include <algorithm>
#include "plat.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

int main(int argc, char** argv) {
	(void)argc; (void)argv;
	if (!plat::init("Metal Cleats")) return 1;
	const char* test = std::getenv("MC_TEST");

	load_settings();
	plat::mark("start: settings");
	audio::init();
	plat::mark("start: audio");
	audio::set_volumes(g_settings.music / 10.0f, g_settings.sound / 10.0f);
	static Game game;
	if (!game.init()) { plat::mark("stop: game data could not be loaded"); return 2; }
	plat::mark("start: game ready, title screen");

	// Title, comic intro, game.
	enum App { TITLE, OPTIONS, LEVELS, INTRO, GAME } app = TITLE;
	if (test && !std::getenv("MC_TITLE")) { app = GAME; audio::set_level_music(game.level_no); }
	gfx::Texture logo = gfx::load_texture(plat::data_path("ui/logo.png"), false, false);
	gfx::Texture panels[6];
	for (int i = 0; i < 6; i++) panels[i] = gfx::load_texture(plat::data_path("ui/intro_" + std::to_string(i + 1) + ".png"), false, false);
	int title_sel = 0, opt_sel = 0, panel = 0, level_sel = 0;
	float app_time = 0;
	const char* intro_text[] = {"", "", "", "", "", ""};
	(void)intro_text;

	glEnable(GL_DEPTH_TEST);
	if (!std::getenv("MC_NOCULL")) glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	const float haze[4] = {0.80f, 0.85f, 0.91f, 1.0f};
	glFogi(GL_FOG_MODE, GL_LINEAR);
	glFogfv(GL_FOG_COLOR, haze);
	glFogf(GL_FOG_START, 34.0f);
	glFogf(GL_FOG_END, 62.0f);

	plat::Input in;
	double last = plat::now(), fps_t = last;
	int frames = 0, test_frame = 0;
	float fps = 0, worst_ms = 0;
	double cpu_ms_sum = 0;
	int max_frames = std::getenv("MC_FRAMES") ? std::atoi(std::getenv("MC_FRAMES")) : 300;

	while (!in.quit) {
		double t0 = plat::now();
		float dt = (float)(t0 - last);
		last = t0;
		// A level load or a suspended Vita leaves a long gap: never step the world
		// more than a tenth of a second at once (guards would walk through walls).
		if (dt > 0.1f) dt = 0.1f;
		if (dt < 0) dt = 0;
		if (dt > 0.1f) dt = 0.1f;
		if (test) dt = 1.0f / 30.0f;
		audio::update(dt);
		plat::poll(in);
#ifndef __vita__
		if (in.pressed[plat::SELECT] && !test) break;   // Backspace closes the PC version
#endif
		if (test) {
			// Scripted input: MC_WALK "x,y" holds the stick, MC_PRESS "frame:button,..." presses buttons.
			float k = test_frame / 30.0f;
			in.lx = std::sin(k * 0.6f) * 0.9f;
			in.ly = -std::cos(k * 0.6f) * 0.9f;
			if (const char* w = std::getenv("MC_WALK")) std::sscanf(w, "%f,%f", &in.lx, &in.ly);
			if (const char* steps = std::getenv("MC_STEPS")) {
				// "frame:x,y;frame:x,y": the stick from that frame on.
				std::string s = steps;
				size_t a = 0;
				while (a < s.size()) {
					size_t b = s.find(';', a);
					if (b == std::string::npos) b = s.size();
					int fr = 0; float x = 0, y = 0;
					if (std::sscanf(s.substr(a, b - a).c_str(), "%d:%f,%f", &fr, &x, &y) == 3 && test_frame >= fr) { in.lx = x; in.ly = y; }
					a = b + 1;
				}
			}
			for (bool& b : in.pressed) b = false;
			// MC_FILM "x,z;x,z;..." (trailer shots): Milan follows one smooth line through the
			// points at a steady pace, looking ahead along it like a player walking with purpose.
			// A point may end in actions: ! press X, l press L, s toggle sneak, r run, w<sec> wait.
			// FILM lines in the log report bumps (slower than the stick asks) and drift off the line.
			if (const char* fm = std::getenv("MC_FILM")) {
				struct Way { V3 p; std::string act; };
				static std::vector<Way> ways;
				static std::vector<V3> line;      // smoothed path
				static std::vector<int> way_at;   // index in line of each way point
				static size_t prog = 0, next_way = 1;
				static float wait = 0, speed = 0.62f, last_d = 0;
				static bool built = false;
				static V3 last;
				if (!built && game.mode == Game::PLAY) {
					built = true;
					std::string s = fm;
					size_t a = 0;
					while (a < s.size()) {
						size_t b = s.find(';', a); if (b == std::string::npos) b = s.size();
						Way w; float x = 0, z = 0; int n = 0;
						std::sscanf(s.substr(a, b - a).c_str(), "%f,%f%n", &x, &z, &n);
						w.p = V3(x, 0, z); w.act = s.substr(a + n, b - a - n);
						ways.push_back(w); a = b + 1;
					}
					// The route: grid paths between the points, then rounded (Chaikin) and resampled.
					std::vector<V3> raw{game.p.pos};
					std::vector<int> raw_way{0};
					for (size_t i = 0; i < ways.size(); i++) {
						V3 goal = game.nav.nearest(ways[i].p);
						std::vector<V3> seg = game.nav.path(raw.back(), goal);
						if (seg.empty()) seg.push_back(goal);
						for (V3 q : seg) raw.push_back(q);
						raw_way.push_back((int)raw.size() - 1);
					}
					std::vector<V3> sm = raw;
					for (int it = 0; it < 3; it++) {
						std::vector<V3> o{sm.front()};
						for (size_t i = 0; i + 1 < sm.size(); i++) {
							V3 A = sm[i], B = sm[i + 1];
							o.push_back(V3(A.x * 0.75f + B.x * 0.25f, 0, A.z * 0.75f + B.z * 0.25f));
							o.push_back(V3(A.x * 0.25f + B.x * 0.75f, 0, A.z * 0.25f + B.z * 0.75f));
						}
						o.push_back(sm.back());
						sm = o;
					}
					line.clear(); line.push_back(sm[0]);
					for (size_t i = 1; i < sm.size(); i++) {
						V3 A = line.back(), B = sm[i];
						float l = std::sqrt((B.x - A.x) * (B.x - A.x) + (B.z - A.z) * (B.z - A.z));
						int k = (int)(l / 0.1f);
						for (int j = 1; j <= k; j++) line.push_back(V3(A.x + (B.x - A.x) * j / (k + 1e-3f) , 0, A.z + (B.z - A.z) * j / (k + 1e-3f)));
					}
					line.push_back(sm.back());
					// Where each way point falls on the line: the nearest sample after the previous one.
					way_at.assign(ways.size() + 1, 0);
					size_t from = 0;
					for (size_t i = 0; i < ways.size(); i++) {
						V3 g = game.nav.nearest(ways[i].p);
						size_t best = from; float bd = 1e9f;
						for (size_t j = from; j < line.size(); j++) {
							float d = (line[j].x - g.x) * (line[j].x - g.x) + (line[j].z - g.z) * (line[j].z - g.z);
							if (d < bd) { bd = d; best = j; }
						}
						way_at[i + 1] = (int)best; from = best;
					}
					int blocked = 0;
					for (V3 q : line) if (!game.nav.walkable(q.x, q.z)) blocked++;
					std::printf("FILM line %zu samples, %d not walkable\n", line.size(), blocked);
					last = game.p.pos;
				}
				in.lx = in.ly = 0;
				if (built && game.mode == Game::PLAY) {
					float moved = std::sqrt((game.p.pos.x - last.x) * (game.p.pos.x - last.x) + (game.p.pos.z - last.z) * (game.p.pos.z - last.z));
					last = game.p.pos;
					if (wait > 0) { wait -= dt; last_d = 0; }
					else if (next_way <= ways.size() && game.p.mode == Player::FREE) {
						// Progress: the nearest line sample in a short window ahead.
						size_t best = prog; float bd = 1e9f;
						for (size_t j = prog; j < std::min(line.size(), prog + 40); j++) {
							float d = (line[j].x - game.p.pos.x) * (line[j].x - game.p.pos.x) + (line[j].z - game.p.pos.z) * (line[j].z - game.p.pos.z);
							if (d < bd) { bd = d; best = j; }
						}
						prog = best;
						if (std::sqrt(bd) > 0.35f) std::printf("FILM off %.2f m at frame %d (%.1f %.1f)\n", std::sqrt(bd), test_frame, game.p.pos.x, game.p.pos.z);
						if (last_d > 0.02f && moved < last_d * 0.6f) std::printf("FILM bump at frame %d (%.1f %.1f) %.3f/%.3f\n", test_frame, game.p.pos.x, game.p.pos.z, moved, last_d);
						int target = way_at[next_way];
						if ((int)prog >= target - 2) {
							const std::string& act = ways[next_way - 1].act;
							if (act.find('!') != std::string::npos) in.pressed[plat::CROSS] = true;
							if (act.find('l') != std::string::npos) in.pressed[plat::L] = true;
							if (act.find('s') != std::string::npos) in.pressed[plat::SQUARE] = true;
							speed = act.find('r') != std::string::npos ? 1.0f : 0.62f;
							size_t w = act.find('w');
							if (w != std::string::npos) wait = (float)std::atof(act.c_str() + w + 1);
							std::printf("TEST reached way %zu at frame %d (%.1f %.1f)\n", next_way, test_frame, game.p.pos.x, game.p.pos.z);
							next_way++;
							last_d = 0;
						} else {
							// Aim 1.1 m ahead along the line (never past the next way point).
							size_t aim = std::min<size_t>(prog + 11, (size_t)target);
							V3 d(line[aim].x - game.p.pos.x, 0, line[aim].z - game.p.pos.z);
							float dl = std::fmax(std::sqrt(d.x * d.x + d.z * d.z), 1e-3f);
							float sp = speed;
							float rest = (target - (int)prog) * 0.1f;
							if (rest < 0.6f) sp *= std::fmax(0.45f, rest / 0.6f);
							float cy = game.cam_yaw;
							V3 fwd(-std::sin(cy), 0, -std::cos(cy)), right(std::cos(cy), 0, -std::sin(cy));
							in.lx = (d.x * right.x + d.z * right.z) / dl * sp;
							in.ly = -(d.x * fwd.x + d.z * fwd.z) / dl * sp;
							last_d = moved > 0.005f ? moved : last_d;
						}
					}
				}
			} else
			{
			// MC_GOTO "x,z;x,z!;..." walks to each point in turn (! = press X there, w = wait 2 s).
			static size_t wp = 0;
			static float wait = 0;
			if (const char* gt = std::getenv("MC_GOTO")) {
				std::vector<std::string> pts;
				std::string s = gt;
				size_t a = 0;
				while (a < s.size()) { size_t b = s.find(';', a); if (b == std::string::npos) b = s.size(); pts.push_back(s.substr(a, b - a)); a = b + 1; }
				in.lx = in.ly = 0;
				if (wait > 0) wait -= dt;
				else if (wp < pts.size() && game.mode == Game::PLAY) {
					float x = 0, z = 0;
					std::sscanf(pts[wp].c_str(), "%f,%f", &x, &z);
					V3 goal = game.nav.nearest(V3(x, 0, z));
					V3 d(goal.x - game.p.pos.x, 0, goal.z - game.p.pos.z);
					float l = std::sqrt(d.x * d.x + d.z * d.z);
					static int stuck = 0;
					static V3 last_pos;
					stuck = (std::fabs(last_pos.x - game.p.pos.x) + std::fabs(last_pos.z - game.p.pos.z) < 0.01f) ? stuck + 1 : 0;
					last_pos = game.p.pos;
					if (l > 0.35f && game.p.mode == Player::FREE) {
						// Around obstacles: steer at the next point of a path over the walk grid.
						std::vector<V3> path = game.nav.path(game.p.pos, goal);
						if (!path.empty()) { d = V3(path[0].x - game.p.pos.x, 0, path[0].z - game.p.pos.z); }
					}
					if (l < 0.35f || game.p.mode != Player::FREE || (stuck > 20 && l < 1.5f)) {
						if (pts[wp].find('!') != std::string::npos) in.pressed[plat::CROSS] = true;
						if (pts[wp].find('w') != std::string::npos) wait = 2.0f;
						std::printf("TEST reached %s at frame %d (%.1f %.1f)\n", pts[wp].c_str(), test_frame, game.p.pos.x, game.p.pos.z);
						wp++;
					} else {
						float cy = game.cam_yaw;
						V3 fwd(-std::sin(cy), 0, -std::cos(cy)), right(std::cos(cy), 0, -std::sin(cy));
						float sp = l < 1.0f ? 0.5f : 0.7f;
						float dl = std::fmax(std::sqrt(d.x * d.x + d.z * d.z), 1e-3f);
						in.lx = (d.x * right.x + d.z * right.z) / dl * sp;
						in.ly = -(d.x * fwd.x + d.z * fwd.z) / dl * sp;
					}
				}
			}
			}
			if (const char* pr = std::getenv("MC_PRESS")) {
				std::string s = std::string(",") + pr + ",";
				const char* names[] = {"X", "O", "SQ", "TR", "L", "R", "START", "SELECT", "UP", "DOWN", "LEFT", "RIGHT"};
				for (int bi = 0; bi < plat::BUTTON_COUNT; bi++) {
					char key[32];
					std::snprintf(key, sizeof(key), ",%d:%s,", test_frame, names[bi]);
					if (s.find(key) != std::string::npos) in.pressed[bi] = true;
				}
			}
		}

		app_time += dt;
		bool has_save = g_save.get("continue") == "1";
		auto text_c = [](float x, float y, const std::string& t, float sc, unsigned c) { gfx::text(x - gfx::text_width(t, sc) * 0.5f, y, t, sc, c); };
		if (app == TITLE || app == OPTIONS || app == LEVELS) {
			game.idle(dt);
			game.draw(false);
			gfx::begin_2d();
			gfx::rect(0, 0, plat::W, plat::H, 0x0b0e1499);
			gfx::rect(0, 0, 420, plat::H, 0x0b0e14bb);
			gfx::image(logo, 30, 40, 360, 240);
			if (app == TITLE) {
				std::vector<std::string> items;
				std::vector<int> ids;
				if (has_save) { items.push_back("CONTINUE"); ids.push_back(0); }
				items.push_back("NEW GAME"); ids.push_back(1);
				items.push_back("LEVEL SELECT"); ids.push_back(2);
				items.push_back("OPTIONS"); ids.push_back(3);
#ifndef __vita__
				items.push_back("QUIT"); ids.push_back(4);
#endif
				int n = (int)items.size();
				if (in.pressed[plat::UP]) title_sel = (title_sel + n - 1) % n;
				if (in.pressed[plat::DOWN]) title_sel = (title_sel + 1) % n;
				title_sel = std::min(title_sel, n - 1);
				for (int i = 0; i < n; i++) {
					bool on = i == title_sel;
					if (on) gfx::rect(50, 300 + i * 40 - 6, 320, 30, 0xdc1a22dd);
					gfx::text(70, 300 + i * 40, items[i], 2.2f, on ? 0xffffffff : 0xffffffaa);
				}
				gfx::text(50, plat::H - 30, "X  choose", 1.4f, 0xffffff88);
				if (in.pressed[plat::CROSS]) {
					int id = ids[title_sel];
					if (id == 0) { game.continue_saved(); app = GAME; }
					else if (id == 1) { game.new_game(1); app = INTRO; panel = 0; app_time = 0; audio::intro_music(true); audio::play("whoosh", -14); }
					else if (id == 2) { app = LEVELS; level_sel = 0; }
					else if (id == 3) { app = OPTIONS; opt_sel = 0; }
					else if (id == 4) in.quit = true;
				}
			} else if (app == LEVELS) {
				// The four levels of the Saturday; a level opens when the one before is done.
				const char* names[] = {"1  THE PARKING", "2  THE TRAINING COMPLEX", "3  THE STADIUM", "4  KICK OFF"};
				const char* whens[] = {"SATURDAY 11:00", "SATURDAY 13:00", "SATURDAY 18:45", "SATURDAY 20:30"};
				if (in.pressed[plat::UP]) level_sel = (level_sel + 3) % 4;
				if (in.pressed[plat::DOWN]) level_sel = (level_sel + 1) % 4;
				for (int i = 0; i < 4; i++) {
					bool on = i == level_sel, open = game.unlocked(i + 1);
					if (on) gfx::rect(30, 300 + i * 46 - 6, 370, 40, 0xdc1a22dd);
					gfx::text(46, 300 + i * 46, names[i], 1.9f, open ? (on ? 0xffffffff : 0xffffffcc) : 0xffffff55);
					gfx::text(46, 300 + i * 46 + 22, open ? whens[i] : "LOCKED", 1.1f, open ? 0xf2c94cff : 0xffffff55);
				}
				gfx::text(30, 510, "X  play     O  back", 1.2f, 0xffffffaa);
				if (in.pressed[plat::CROSS] && game.unlocked(level_sel + 1)) { game.new_game(level_sel + 1); app = GAME; }
				if (in.pressed[plat::CIRCLE]) app = TITLE;
			} else {
				auto bar = [](int v) { return std::string(v, '|') + std::string(10 - v, '.'); };
				std::string opts[] = {std::string("DIFFICULTY: ") + (g_settings.relaxed ? "RELAXED" : "NORMAL"),
					"MUSIC  " + bar(g_settings.music), "SOUND  " + bar(g_settings.sound),
					std::string("FRAME COUNTER: ") + (g_settings.show_fps ? "ON" : "OFF"), "BACK"};
				const int N = 5;
				if (in.pressed[plat::UP]) opt_sel = (opt_sel + N - 1) % N;
				if (in.pressed[plat::DOWN]) opt_sel = (opt_sel + 1) % N;
				for (int i = 0; i < N; i++) {
					bool on = i == opt_sel;
					if (on) gfx::rect(30, 278 + i * 36 - 6, 370, 30, 0xdc1a22dd);
					gfx::text(46, 278 + i * 36, opts[i], 1.9f, on ? 0xffffffff : 0xffffffaa);
				}
				const char* help[] = {"Relaxed: guards see less far and take longer to notice you.", "LEFT / RIGHT", "LEFT / RIGHT", "The FPS counter in the top right corner.", ""};
				gfx::text(30, 510, help[opt_sel], 1.2f, 0xffffffaa);
				bool change = in.pressed[plat::CROSS] || in.pressed[plat::LEFT] || in.pressed[plat::RIGHT];
				int step = in.pressed[plat::LEFT] ? -1 : (in.pressed[plat::RIGHT] ? 1 : 0);
				if (change && opt_sel == 0) { g_settings.relaxed = !g_settings.relaxed; store_settings(); }
				if (step && (opt_sel == 1 || opt_sel == 2)) {
					int& v = opt_sel == 1 ? g_settings.music : g_settings.sound;
					v = std::min(std::max(v + step, 0), 10);
					audio::set_volumes(g_settings.music / 10.0f, g_settings.sound / 10.0f);
					if (opt_sel == 2) audio::play("pickup", -6);
					store_settings();
				}
				if (change && opt_sel == 3) { g_settings.show_fps = !g_settings.show_fps; store_settings(); }
				if ((in.pressed[plat::CROSS] && opt_sel == 4) || in.pressed[plat::CIRCLE]) app = TITLE;
			}
			if (g_save.get("done_level1") == "1") {
				float best = (float)std::atof(g_save.get("best_level1", "0").c_str());
				char b[64];
				std::snprintf(b, sizeof(b), "LEVEL 1 BEST %d:%02d", (int)best / 60, (int)best % 60);
				gfx::text(plat::W - 16 - gfx::text_width(b, 1.2f), plat::H - 30, b, 1.2f, 0xf2c94cff);
			}
			gfx::end_2d();
		} else if (app == INTRO) {
			// The comic: one panel at a time, as large as the screen allows. Any button turns the page.
			plat::viewport();
			glClearColor(0.975f, 0.965f, 0.94f, 1);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			gfx::begin_2d();
			gfx::text(30, 18, "METAL CLEATS", 2.2f, 0xdc1a22ff);
			gfx::text(30 + gfx::text_width("METAL CLEATS", 2.2f) + 16, 22, "TACTICAL AUTOGRAPH OPERATIONS", 1.3f, 0x262629ff);
			float a = clampf(app_time / 0.35f, 0, 1);
			float w = 880, h = 464;
			gfx::image(panels[panel], (plat::W - w) * 0.5f, 46 + (1 - a) * 12, w, h, a);
			std::string pg = std::to_string(panel + 1) + "/6   X NEXT   START SKIP";
			text_c(plat::W * 0.5f, plat::H - 26, pg, 1.4f, 0x262629aa);
			gfx::end_2d();
			bool next = in.pressed[plat::CROSS] || in.pressed[plat::CIRCLE] || app_time > 5.5f;
			if (next) { panel++; app_time = 0; if (panel < 6) audio::play("whoosh", -14); }
			if (panel >= 6 || in.pressed[plat::START]) { app = GAME; glClearColor(0.80f, 0.85f, 0.91f, 1); audio::intro_music(false); audio::set_level_music(game.level_no); }
		} else {
			audio::set_level_music(game.level_no);
			game.update(in, dt);
			game.draw();
			if (game.want_title) { game.want_title = false; app = TITLE; title_sel = 0; g_save.load(); audio::set_level_music(0); }
		}

		// Frame counter, top right.
		if (g_settings.show_fps) {
			gfx::begin_2d();
			char buf[96];
			std::snprintf(buf, sizeof(buf), "%.0f FPS  %d tris", fps, game.drawn);
			gfx::rect(plat::W - 170, 8, 160, 20, 0x00000077);
			gfx::text(plat::W - 164, 12, buf, 1.3f, 0xffffffcc);
			gfx::end_2d();
		}

		cpu_ms_sum += (plat::now() - t0) * 1000.0;
		if (test) {
			const char* shots = std::getenv("MC_SHOTS");
			char key[16];
			std::snprintf(key, sizeof(key), ",%d,", test_frame);
			std::string list = std::string(",") + (shots ? shots : "20,140,260") + ",";
			if (list.find(key) != std::string::npos) {
				glFinish();
				plat::screenshot(std::string(test) + "_" + std::to_string(test_frame) + ".png");
			}
		}
		plat::swap();
		frames++;
		float ms = (float)((plat::now() - t0) * 1000.0);
		if (ms > worst_ms) worst_ms = ms;
		if (plat::now() - fps_t >= 1.0) {
			fps = frames / (float)(plat::now() - fps_t);
			frames = 0;
			fps_t = plat::now();
			std::printf("fps %.1f worst %.1f ms pos %.1f %.1f alert %d mode %d items %zu\n", fps, worst_ms, game.p.pos.x, game.p.pos.z, (int)game.alert.phase, (int)game.mode, game.items.size());
			worst_ms = 0;
		}
		if (test && ++test_frame > max_frames) break;
	}
	if (test) std::printf("TEST frames %d avg cpu %.2f ms end %.2f %.2f mode %d caught %d\n", test_frame, cpu_ms_sum / test_frame, game.p.pos.x, game.p.pos.z, (int)game.mode, game.times_caught);
	audio::shutdown();
	plat::shutdown();
	return 0;
}
