// Radios (levelN.radio): Milan can turn one on with X. It plays a club jingle
// and muffled sports talk (tools/make_radio.py) and every few seconds makes a
// noise like a thrown can: a guard close enough walks over, says something
// about it and turns it off. A way to pull a guard away from a door.
#include "game.h"
#include "audio.h"
#include <cmath>
#include <cstdio>
void cube(V3 c, V3 h, float yaw, float r, float g, float b);   // game.cpp

void Game::load_radios(const std::string& base) {
	radios.clear();
	std::FILE* f = std::fopen(plat::data_path(base + ".radio").c_str(), "r");
	if (!f) return;
	char kind[32];
	while (std::fscanf(f, " %31s", kind) == 1) {
		if (kind[0] == '#' || std::string(kind) != "radio") { int c; while ((c = std::fgetc(f)) != '\n' && c != EOF) {} continue; }
		V3 m, use;
		if (std::fscanf(f, "%f %f %f %f %f", &m.x, &m.y, &m.z, &use.x, &use.z) != 5) break;
		Object o;
		o.type = "radio";
		o.name = "Radio" + std::to_string(radios.size());
		o.pos = use;
		o.size = V3(1.0f, 0, 1.0f);
		level.objects.push_back(o);
		Radio r;
		r.obj = (int)level.objects.size() - 1;
		r.model = m;
		r.yaw = std::atan2(use.x - m.x, use.z - m.z);   // the speaker towards where Milan stands
		radios.push_back(r);
	}
	std::fclose(f);
}

Game::Radio* Game::radio_of(int obj) {
	for (Radio& r : radios) if (r.obj == obj) return &r;
	return nullptr;
}

void Game::toggle_radio(Radio& r) {
	r.on = !r.on;
	r.seg = 0;
	r.seg_left = 0;
	r.noise_left = 0.6f;
	audio::play_at("click", r.model, -2, 10);
}

void Game::update_radios(float dt) {
	for (Radio& r : radios) {
		if (!r.on) continue;
		// The pieces one after another: the jingle, then the talk.
		r.seg_left -= dt;
		if (r.seg_left <= 0) {
			audio::play_at("radio_" + std::to_string(r.seg), r.model, -3, 16, 1, sound_blocked(r.model));
			r.seg_left = r.seg == 0 ? 3.0f : 3.2f;
			r.seg = r.seg % 4 + 1;
		}
		r.noise_left -= dt;
		if (r.noise_left <= 0) { noise(r.model, 8.0f); r.noise_left = 3.0f; }
		// A guard who gets there turns it off.
		for (Guard& g : guards) {
			if (g.state == Guard::CHASE) continue;
			if (len(V3(g.pos.x - r.model.x, 0, g.pos.z - r.model.z)) < 1.4f) {
				static const char* LINES[] = {"Who left this on?", "Not during a match, lads.", "Radio Domstad. Again.", "Off you go."};
				g.line = LINES[std::rand() % 4];
				g.line_time = 2.5f;
				r.on = false;
				audio::play_at("click", r.model, -2, 10);
				std::printf("radio: %s turned it off\n", g.def->name.c_str());
				break;
			}
		}
	}
}

// A little red radio: body, speaker, dial, aerial; a green light and a beating
// speaker while it plays.
void Game::draw_radios() {
	for (const Radio& r : radios) {
		V3 c = r.model + V3(0, 0.12f, 0);
		float cs = std::cos(r.yaw), sn = std::sin(r.yaw);
		auto at = [&](float x, float y, float z) { return c + V3(x * cs + z * sn, y, -x * sn + z * cs); };
		float yaw_deg_rad = r.yaw;
		float beat = r.on ? 0.02f * std::fabs(std::sin(level_time * 9.0f)) : 0.0f;
		cube(c, V3(0.21f, 0.12f, 0.11f), yaw_deg_rad, 0.72f, 0.1f, 0.12f);
		cube(at(-0.07f, 0, 0.112f), V3(0.075f + beat, 0.075f + beat, 0.005f), yaw_deg_rad, 0.12f, 0.12f, 0.14f);
		cube(at(0.11f, 0.03f, 0.112f), V3(0.05f, 0.025f, 0.005f), yaw_deg_rad, 0.9f, 0.85f, 0.6f);
		cube(at(0.11f, -0.05f, 0.112f), V3(0.018f, 0.018f, 0.006f), yaw_deg_rad, r.on ? 0.2f : 0.25f, r.on ? 1.0f : 0.3f, r.on ? 0.3f : 0.25f);
		cube(at(0.17f, 0.3f, -0.05f), V3(0.008f, 0.2f, 0.008f), yaw_deg_rad, 0.75f, 0.75f, 0.78f);
	}
}
