// The photo of each level: stand near the subject with a clear view, press L,
// and Milan holds the phone up for a moment. It only counts when no guard is
// looking at him: then the picture is the screen at that moment, it goes in
// the gallery on the phone (kept next to the save), Bram texts back, and the
// results get a fourth star. The shutter can be heard by guards close by.
#include "game.h"
#include "audio.h"
#include "save.h"
#include <cmath>
#include <cstdio>
#include <sstream>

static const int SHOT_W = 240, SHOT_H = 136;

void Game::load_photos(const std::string& base) {
	photo_spots.clear();
	photo_near = pose_spot = -1;
	pose_t = -1; flash_t = 0; polaroid_t = 0; photo_msg_t = -1;
	want_capture = false;
	std::FILE* f = std::fopen(plat::data_path(base + ".photo").c_str(), "r");
	if (!f) return;
	char line[1024];
	while (std::fgets(line, sizeof(line), f)) {
		if (line[0] == '#' || line[0] == '\n') continue;
		std::string l = line;
		while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
		std::vector<std::string> part;
		std::stringstream ss(l);
		std::string x;
		while (std::getline(ss, x, '|')) part.push_back(x);
		if (part.size() < 8) continue;
		PhotoSpot ps;
		ps.id = part[0]; ps.title = part[1];
		ps.pos = V3((float)std::atof(part[2].c_str()), 0, (float)std::atof(part[3].c_str()));
		ps.reach = (float)std::atof(part[4].c_str());
		ps.person = part[5]; ps.bram = part[6]; ps.reply = part[7];
		photo_spots.push_back(ps);
	}
	std::fclose(f);
}

// A photo taken in an earlier session is read back from next to the save.
Game::Shot& Game::shot(int lv) {
	Shot& s = album[lv];
	if (s.tex || s.tried) return s;
	s.tried = true;
	char name[32];
	std::snprintf(name, sizeof(name), "photo_%d.r16", lv);
	std::FILE* f = std::fopen(save_file(name).c_str(), "rb");
	if (!f) return s;
	std::vector<unsigned short> px(SHOT_W * SHOT_H);
	bool ok = std::fread(px.data(), 2, px.size(), f) == px.size();
	std::fclose(f);
	if (!ok) return s;
	glGenTextures(1, &s.tex);
	glBindTexture(GL_TEXTURE_2D, s.tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, SHOT_W, SHOT_H, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, px.data());
	s.w = SHOT_W; s.h = SHOT_H;
	return s;
}

void Game::update_photo(float dt, const plat::Input& in) {
	flash_t = std::fmax(flash_t - dt, 0.0f);
	polaroid_t = std::fmax(polaroid_t - dt, 0.0f);
	if (photo_msg_t >= 0) {
		photo_msg_t -= dt;
		if (photo_msg_t < 0 && pose_spot >= 0) bram(photo_spots[pose_spot].bram, photo_spots[pose_spot].reply);
	}
	// Subjects that walk about (Dommie) are where that person is.
	for (PhotoSpot& ps : photo_spots)
		if (!ps.person.empty())
			for (const Extra& e : level.extras) if (e.name == ps.person) ps.pos = V3(e.pos.x, 0, e.pos.z);
	photo_near = -1;
	if (mode != PLAY) return;
	if (pose_t >= 0) {
		// Phone up: still for a moment, then the shutter, then free again.
		float before = pose_t;
		pose_t += dt;
		p.vel = V3();
		if (before < 0.7f && pose_t >= 0.7f) {
			const PhotoSpot& ps = photo_spots[pose_spot];
			bool seen = alert.phase != Alert::NORMAL;
			for (const Guard& g : guards) if (g.sees || g.state == Guard::CHASE) seen = true;
			audio::play_at("click", p.pos, 0, 12);
			noise(p.pos, 6.0f);
			flash_t = 0.35f;
			if (seen) {
				show_toast("Bram: \"Not with security staring at you! Try again when nobody's looking.\"", 3.5f);
			} else {
				want_capture = true;
				polaroid_title = ps.title;
				polaroid_t = 3.8f;
				if (!photo_this_run) photo_msg_t = 1.6f;
				photo_this_run = true;
				g_save.set("photo_l" + std::to_string(level_no), "1");
				g_save.save();
			}
		}
		if (pose_t >= 1.15f) {
			pose_t = -1;
			if (p.mode == Player::DISABLED) p.mode = Player::FREE;
		}
		return;
	}
	if (p.mode != Player::FREE) return;
	for (size_t i = 0; i < photo_spots.size(); i++) {
		const PhotoSpot& ps = photo_spots[i];
		V3 d(ps.pos.x - p.pos.x, 0, ps.pos.z - p.pos.z);
		float dist = len(d);
		if (dist > ps.reach) continue;
		// A clear view at eye height.
		if (dist > 0.3f && ray_boxes(level, p.pos, ps.pos, 1.2f, 1.6f) < dist - 0.3f) continue;
		photo_near = (int)i;
	}
	if (photo_near >= 0 && in.pressed[plat::L]) {
		pose_spot = photo_near;
		pose_t = 0;
		p.mode = Player::DISABLED;
		p.clip = "Idle";
		V3 d(photo_spots[pose_spot].pos.x - p.pos.x, 0, photo_spots[pose_spot].pos.z - p.pos.z);
		if (len(d) > 0.1f) p.yaw = std::atan2(-d.x, -d.z);
	}
}

// Called with the finished picture still in the back buffer, before the flash.
void Game::capture_photo() {
	want_capture = false;
	GLint vp4[4];
	glGetIntegerv(GL_VIEWPORT, vp4);
	int W = vp4[2], H = vp4[3];
	if (W <= 0 || H <= 0) return;
	std::vector<unsigned char> full((size_t)W * H * 4);
	glReadPixels(vp4[0], vp4[1], W, H, GL_RGBA, GL_UNSIGNED_BYTE, full.data());
	// Down to 240 x 136 by averaging boxes, upside down to right way up, as RGB565.
	std::vector<unsigned short> px(SHOT_W * SHOT_H);
	for (int y = 0; y < SHOT_H; y++)
		for (int x = 0; x < SHOT_W; x++) {
			int x0 = x * W / SHOT_W, x1 = std::max(x0 + 1, (x + 1) * W / SHOT_W);
			int y0 = y * H / SHOT_H, y1 = std::max(y0 + 1, (y + 1) * H / SHOT_H);
			unsigned r = 0, g = 0, b = 0, n = 0;
			for (int yy = y0; yy < y1; yy += 2)
				for (int xx = x0; xx < x1; xx += 2) {
					const unsigned char* q = &full[((size_t)(H - 1 - yy) * W + xx) * 4];
					r += q[0]; g += q[1]; b += q[2]; n++;
				}
			r /= n; g /= n; b /= n;
			px[y * SHOT_W + x] = (unsigned short)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
		}
	Shot& s = album[level_no];
	if (!s.tex) glGenTextures(1, &s.tex);
	s.tried = true;
	glBindTexture(GL_TEXTURE_2D, s.tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, SHOT_W, SHOT_H, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, px.data());
	s.w = SHOT_W; s.h = SHOT_H;
	char name[32];
	std::snprintf(name, sizeof(name), "photo_%d.r16", level_no);
	if (std::FILE* f = std::fopen(save_file(name).c_str(), "wb")) {
		std::fwrite(px.data(), 2, px.size(), f);
		std::fclose(f);
	}
}

static void picture(unsigned tex, float x, float y, float w, float h) {
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, tex);
	glColor4f(1, 1, 1, 1);
	glBegin(GL_TRIANGLE_STRIP);
	glTexCoord2f(0, 0); glVertex2f(x, y);
	glTexCoord2f(1, 0); glVertex2f(x + w, y);
	glTexCoord2f(0, 1); glVertex2f(x, y + h);
	glTexCoord2f(1, 1); glVertex2f(x + w, y + h);
	glEnd();
	glDisable(GL_TEXTURE_2D);
}

// In the game: the hint, the flash, the polaroid sliding in.
void Game::draw_photo_ui() {
	if (photo_near >= 0 && pose_t < 0 && mode == PLAY) {
		const PhotoSpot& ps = photo_spots[photo_near];
		bool had = g_save.get("photo_l" + std::to_string(level_no)) == "1";
		std::string t = "L  Photo: " + ps.title + (had ? "  (in the gallery)" : "");
		gfx::rect(14, plat::H - 72, gfx::text_width(t, 1.6f) + 20, 26, 0x00000088);
		gfx::text(24, plat::H - 66, t, 1.6f, 0x9fd3ffff);
	}
	if (polaroid_t > 0) {
		Shot& s = album[level_no];
		float k = std::fmin((3.8f - polaroid_t) / 0.3f, 1.0f), out = std::fmin(polaroid_t / 0.5f, 1.0f);
		float w = 260, h = 186, x = 24, y = plat::H - 90 - h * k;
		unsigned a = (unsigned)(255 * out);
		gfx::rect(x + 4, y + 4, w, h, 0x00000000 | (a / 3));
		gfx::rect(x, y, w, h, 0xf7f5eb00 | a);
		if (s.tex && out > 0.99f) picture(s.tex, x + 10, y + 10, SHOT_W, SHOT_H);
		else if (s.tex) { gfx::rect(x + 10, y + 10, SHOT_W, SHOT_H, 0x22222200 | a); }
		gfx::text(x + 12, y + 154, polaroid_title, 1.5f, 0x1e1e2200 | a);
	}
	if (flash_t > 0) gfx::rect(0, 0, plat::W, plat::H, 0xffffff00 | (unsigned)(clampf(flash_t / 0.35f, 0, 1) * 220));
}

// The PHOTOS tab of the phone: one polaroid per level.
void Game::draw_gallery(float x, float y, float w, float bottom) {
	static const char* TITLES[] = {"", "The crest above the door", "The trophy cabinet", "A selfie with Dommie", "The tunnel"};
	float cw = (w - 30) * 0.5f, ch = cw * SHOT_H / SHOT_W;
	for (int l = 1; l <= 4; l++) {
		float cx = x + 10 + ((l - 1) % 2) * (cw + 10), cy = y + ((l - 1) / 2) * (ch + 46);
		if (cy + ch + 30 > bottom) break;
		gfx::rect(cx - 4, cy - 4, cw + 8, ch + 34, 0xffffffff);
		Shot& s = shot(l);
		bool have = g_save.get("photo_l" + std::to_string(l)) == "1";
		if (s.tex) picture(s.tex, cx, cy, cw, ch);
		else {
			gfx::rect(cx, cy, cw, ch, 0x2a2d33ff);
			gfx::text(cx + cw * 0.5f - 6, cy + ch * 0.5f - 12, "?", 2.4f, 0xffffff55);
		}
		char cap[64];
		std::snprintf(cap, sizeof(cap), "%d. %s", l, have || s.tex ? TITLES[l] : "...");
		gfx::text(cx, cy + ch + 6, cap, 1.05f, 0x1a1a1aff);
	}
	gfx::text(x + 10, bottom - 22, "L in a level: take the photo, unseen", 1.15f, 0x777777ff);
}
