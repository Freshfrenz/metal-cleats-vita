// Shadows and small life, made to cost next to nothing on the Vita:
//  - characters lay their own sprite frame flat on the ground, away from the sun;
//  - objects get a shadow shape worked out once per level from their collision
//    boxes, drawn from one buffer, where overlaps never get darker;
//  - leaves blowing about outside, dust in the lamp light, camera flashes in the
//    stands, and birds that fly up when Milan comes too close.
#include "game.h"
#include "audio.h"
#include <algorithm>
#include <cmath>

static const float PI = 3.14159265f;

// A small fixed random sequence: the same level always gets the same birds.
static unsigned g_seed = 12345;
static float rnd() { g_seed = g_seed * 1103515245u + 12345u; return ((g_seed >> 8) & 0xffff) / 65535.0f; }
static float rnd(float a, float b) { return a + (b - a) * rnd(); }

// ------------------------------------------------------------------ shadows

V3 Game::shadow_off() const {
	float y = std::fmax(sun_dir.y, 0.35f);
	V3 o(-sun_dir.x / y, 0, -sun_dir.z / y);
	// Long evening shadows read badly from this camera: at most as long as tall.
	float l = std::sqrt(o.x * o.x + o.z * o.z);
	float cap = night > 0.5f ? 0.6f : 1.0f;
	if (l > cap) { o = o * (cap / l); l = cap; }
	if (l < 0.001f) return o;
	// A character's shadow is his own picture projected on the ground: along the
	// camera's right it would shrink to a line. Keep the direction at least 50
	// degrees away from that axis (objects use the same direction, so all agree).
	const float YAW = 45.0f * PI / 180.0f;
	V3 right(std::cos(YAW), 0, -std::sin(YAW)), fwd(-right.z, 0, right.x);
	float a = std::atan2(o.x * fwd.x + o.z * fwd.z, o.x * right.x + o.z * right.z);   // angle from right
	const float MIN = 50.0f * PI / 180.0f;
	float sign = a < 0 ? -1.0f : 1.0f, m = std::fabs(a);
	m = clampf(m, MIN, PI - MIN);
	a = sign * m;
	return (right * std::cos(a) + fwd * std::sin(a)) * l;
}

float Game::shadow_alpha() const {
	float a = 0.34f * clampf(sun_energy / 2.0f, 0.55f, 1.0f);
	return night > 0.5f ? a * 0.55f : a;
}

void Game::put_sprite(gfx::SpriteSheet& sh, const gfx::Billboard& b, float ground_y) {
	if (!shadow_pass) { gfx::draw_sprite(sh, b); return; }
	// Indoors the light comes from the lamp overhead: a short, softer shadow.
	if (!level.buildings.empty() && room_at(b.pos) >= 0) {
		V3 o = shadow_now;
		float l = std::sqrt(o.x * o.x + o.z * o.z);
		if (l > 0.001f) o = o * (0.3f / l);
		gfx::draw_sprite_shadow(sh, b, o, shadow_a * 0.7f, ground_y);
		return;
	}
	gfx::draw_sprite_shadow(sh, b, shadow_now, shadow_a, ground_y);
}

// Convex hull (monotone chain) of points on the ground.
static std::vector<V3> hull(std::vector<V3> pts) {
	std::sort(pts.begin(), pts.end(), [](const V3& a, const V3& b) { return a.x < b.x || (a.x == b.x && a.z < b.z); });
	auto cross2 = [](const V3& o, const V3& a, const V3& b) { return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x); };
	std::vector<V3> h(pts.size() * 2);
	size_t k = 0;
	for (size_t i = 0; i < pts.size(); i++) {
		while (k >= 2 && cross2(h[k - 2], h[k - 1], pts[i]) <= 0) k--;
		h[k++] = pts[i];
	}
	for (size_t i = pts.size() - 1, t = k + 1; i > 0; i--) {
		while (k >= t && cross2(h[k - 2], h[k - 1], pts[i - 1]) <= 0) k--;
		h[k++] = pts[i - 1];
	}
	h.resize(k > 0 ? k - 1 : 0);
	return h;
}

// Every box throws its shape away from the sun; all shapes are painted into one
// texture over the whole level, so where two overlap the ground is not darker twice
// and nothing can flicker against the floor. Rooms are left out when it is drawn.
void Game::build_shadows() {
	if (shadow_tex) { glDeleteTextures(1, &shadow_tex); shadow_tex = 0; }
	V3 off = shadow_off();
	float a = shadow_alpha();
	shadow_x0 = nav.x0; shadow_z0 = nav.z0;
	shadow_w = std::fmax(nav.w * nav.cell, 1.0f); shadow_d = std::fmax(nav.h * nav.cell, 1.0f);
	// About 0.15 m a pixel, at most 512 (1 MB).
	int W = 1, H = 1;
	while (W < 512 && W * 0.15f < shadow_w) W *= 2;
	while (H < 512 && H * 0.15f < shadow_d) H *= 2;
	std::vector<float> cover(W * H, 0.0f);
	int shapes = 0;
	for (const Box& b : level.boxes) {
		float bottom = b.c.y - b.size.y * 0.5f, top = b.c.y + b.size.y * 0.5f;
		if (b.size.y < 0.25f || top < 0.2f) continue;
		float cs = std::cos(b.yaw), sn = std::sin(b.yaw);
		float hx = b.size.x * 0.5f, hz = b.size.z * 0.5f;
		V3 corner[4];
		int k = 0;
		for (float sx : {-1.0f, 1.0f})
			for (float sz : {-1.0f, 1.0f}) {
				float lx = sx * hx, lz = sz * hz;
				corner[k++] = V3(b.c.x + lx * cs + lz * sn, 0, b.c.z - lx * sn + lz * cs);
			}
		// Furniture inside a room is lit by the lamps there, not the sun.
		bool inside = false;
		for (const AreaRect& ar : level.buildings) {
			const Rect& r = ar.r;
			int in = 0;
			for (const V3& c : corner)
				if (c.x > r.x + 0.3f && c.x < r.x + r.w - 0.3f && c.z > r.z + 0.3f && c.z < r.z + r.d - 0.3f) in++;
			if (in == 4) inside = true;
		}
		if (inside) continue;
		std::vector<V3> pts;
		for (const V3& c : corner) {
			pts.push_back(c + off * std::fmax(bottom, 0.0f));
			pts.push_back(c + off * top);
		}
		std::vector<V3> h = hull(pts);
		if (h.size() < 3) continue;
		shapes++;
		// Fill the convex shape: a pixel is inside when it is left of every edge.
		float minx = 1e9f, maxx = -1e9f, minz = 1e9f, maxz = -1e9f;
		for (const V3& q : h) { minx = std::fmin(minx, q.x); maxx = std::fmax(maxx, q.x); minz = std::fmin(minz, q.z); maxz = std::fmax(maxz, q.z); }
		int px0 = std::max(0, (int)((minx - shadow_x0) / shadow_w * W)), px1 = std::min(W - 1, (int)((maxx - shadow_x0) / shadow_w * W) + 1);
		int pz0 = std::max(0, (int)((minz - shadow_z0) / shadow_d * H)), pz1 = std::min(H - 1, (int)((maxz - shadow_z0) / shadow_d * H) + 1);
		for (int pz = pz0; pz <= pz1; pz++)
			for (int px = px0; px <= px1; px++) {
				float x = shadow_x0 + (px + 0.5f) / W * shadow_w, z = shadow_z0 + (pz + 0.5f) / H * shadow_d;
				bool in = true;
				for (size_t i = 0; i < h.size() && in; i++) {
					const V3& p0 = h[i];
					const V3& p1 = h[(i + 1) % h.size()];
					if ((p1.x - p0.x) * (z - p0.z) - (p1.z - p0.z) * (x - p0.x) < 0) in = false;
				}
				if (in) cover[pz * W + px] = 1.0f;
			}
	}
	// Soft edges: two passes of a small blur.
	std::vector<float> tmp(W * H);
	for (int pass = 0; pass < 2; pass++) {
		for (int z = 0; z < H; z++)
			for (int x = 0; x < W; x++) {
				float sum = 0;
				int n = 0;
				for (int dz = -1; dz <= 1; dz++)
					for (int dx = -1; dx <= 1; dx++) {
						int xx = x + dx, zz = z + dz;
						if (xx < 0 || zz < 0 || xx >= W || zz >= H) continue;
						sum += cover[zz * W + xx];
						n++;
					}
				tmp[z * W + x] = sum / n;
			}
		cover.swap(tmp);
	}
	std::vector<unsigned char> px(W * H * 4);
	for (int i = 0; i < W * H; i++) {
		float c = cover[i] * a;
		px[i * 4 + 0] = (unsigned char)(255 * (1 - c));
		px[i * 4 + 1] = (unsigned char)(255 * (1 - c * 0.95f));
		px[i * 4 + 2] = (unsigned char)(255 * (1 - c * 0.75f));
		px[i * 4 + 3] = 255;
	}
	glGenTextures(1, &shadow_tex);
	glBindTexture(GL_TEXTURE_2D, shadow_tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	std::printf("shadows: %d shapes in %dx%d\n", shapes, W, H);
}

// The shadow texture laid over the ground outside, darkening what is under it.
void Game::draw_object_shadows() {
	if (!shadow_tex) return;
	std::vector<Rect> cells = ground_cells();
	glDisable(GL_FOG);
	glEnable(GL_BLEND);
	glBlendFunc(GL_DST_COLOR, GL_ZERO);
	glDepthMask(GL_FALSE);
	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(-1.0f, -4.0f);
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, shadow_tex);
	glColor4f(1, 1, 1, 1);
	glBegin(GL_TRIANGLES);
	const float Y = 0.03f;
	for (const Rect& c : cells) {
		float u0 = (c.x - shadow_x0) / shadow_w, u1 = (c.x + c.w - shadow_x0) / shadow_w;
		float v0 = (c.z - shadow_z0) / shadow_d, v1 = (c.z + c.d - shadow_z0) / shadow_d;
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
	glColor4f(1, 1, 1, 1);
}

// ------------------------------------------------------------------ life

void Game::build_life() {
	bits.clear();
	flocks.clear();
	stands.clear();
	flash_wait = 1.0f;
	bits_wait = 0;
	for (const Chunk& c : level.chunks)
		if (c.flags & FANS) stands.push_back({c.lo, c.hi});
	// Birds on open ground outside, away from the start; none at night.
	g_seed = 977u + (unsigned)level_no * 131u;
	int want = night > 0.5f ? 0 : (level.buildings.size() > 4 ? 1 : 3);
	float wx = nav.w * nav.cell, wz = nav.h * nav.cell;
	for (int tries = 0; tries < 600 && (int)flocks.size() < want; tries++) {
		V3 h(nav.x0 + rnd() * wx, 0, nav.z0 + rnd() * wz);
		bool ok = nav.walkable(h.x, h.z) && room_at(h) < 0 && len(h - level.start) > 10.0f;
		for (float a = 0; ok && a < 2 * PI; a += PI / 3) ok = nav.walkable(h.x + std::cos(a) * 1.8f, h.z + std::sin(a) * 1.8f);
		for (const Flock& f : flocks) if (len(f.home - h) < 12.0f) ok = false;
		if (!ok) continue;
		Flock f;
		f.home = h;
		int n = 5 + (int)(rnd() * 3);
		for (int i = 0; i < n; i++) {
			Bird b;
			b.home = h + V3(rnd(-1.2f, 1.2f), 0, rnd(-1.2f, 1.2f));
			b.p = b.home;
			b.yaw = rnd(0, 2 * PI);
			b.hop = rnd(0, 3);
			f.birds.push_back(b);
		}
		flocks.push_back(f);
	}
	for (const Flock& f : flocks) std::printf("birds: %zu at %.1f %.1f\n", f.birds.size(), f.home.x, f.home.z);
}

void Game::update_life(float dt) {
	// --- birds
	for (Flock& f : flocks) {
		f.t += dt;
		float dm = len(V3(p.pos.x - f.home.x, 0, p.pos.z - f.home.z));
		bool running = len(p.vel) > 3.5f;
		bool scared = p.mode != Player::HIDDEN && (dm < 3.2f || (running && dm < 6.5f));
		V3 from = p.pos;
		for (const Guard& g : guards)
			if (len(V3(g.pos.x - f.home.x, 0, g.pos.z - f.home.z)) < 2.4f) { scared = true; from = g.pos; }
		if (f.state == 0) {
			for (Bird& b : f.birds) {
				// Peck about: now and then a little hop and a turn.
				b.hop -= dt;
				if (b.hop < 0) {
					b.hop = rnd(0.8f, 3.5f);
					b.yaw += rnd(-1.4f, 1.4f);
					V3 step(std::sin(b.yaw) * 0.18f, 0, std::cos(b.yaw) * 0.18f);
					if (len(b.p + step - b.home) < 1.4f) b.p = b.p + step;
				}
			}
			if (scared) {
				f.state = 1;
				f.t = 0;
				for (Bird& b : f.birds) {
					V3 away = norm(V3(b.p.x - from.x, 0, b.p.z - from.z));
					float turn = rnd(-0.8f, 0.8f);
					V3 d(away.x * std::cos(turn) - away.z * std::sin(turn), 0, away.x * std::sin(turn) + away.z * std::cos(turn));
					b.v = d * rnd(3.0f, 4.5f) + V3(0, rnd(2.2f, 3.4f), 0);
					b.yaw = std::atan2(d.x, d.z);
				}
				audio::play_at("bird_" + std::to_string((int)(rnd() * 6) % 6), f.home, -10);
				audio::play_at("whoosh", f.home, -22, 14, 1.6f);
			}
		} else if (f.state == 1) {
			for (Bird& b : f.birds) {
				b.v.y += 0.7f * dt;
				b.p = b.p + b.v * dt;
				b.flap += dt * 22.0f;
			}
			if (f.t > 5.0f) { f.state = 2; f.t = 0; }
		} else if (f.state == 2) {
			// Away for a while; back once it is quiet there.
			if (f.t > 18.0f && dm > 7.0f) {
				f.state = 3;
				f.t = 0;
				float a = rnd(0, 2 * PI);
				for (Bird& b : f.birds) {
					b.v = b.home + V3(std::cos(a) * 12.0f + rnd(-1, 1), 9.0f + rnd(0, 2), std::sin(a) * 12.0f + rnd(-1, 1));   // where it comes from
					b.p = b.v;
				}
			}
		} else if (f.state == 3) {
			float k = std::fmin(f.t / 3.5f, 1.0f);
			float e = 1 - (1 - k) * (1 - k);
			for (Bird& b : f.birds) {
				V3 prev = b.p;
				b.p = b.v + (b.home - b.v) * e;
				V3 d = b.p - prev;
				if (len(d) > 0.0001f) b.yaw = std::atan2(d.x, d.z);
				b.flap += dt * (k < 0.85f ? 9.0f : 20.0f);
			}
			if (k >= 1) { f.state = 0; for (Bird& b : f.birds) b.flap = 0; }
			if (scared && k > 0.3f) { f.state = 2; f.t = 0; }
		}
	}

	// --- leaves outside by day, dust in the lamp light, flashes in the stands
	for (Bit& b : bits) {
		b.life -= dt;
		if (b.kind == 0) {
			if (b.p.y > 0.03f) {
				b.p = b.p + b.v * dt;
				b.p.x += std::sin(b.life * 3.1f + b.spin) * 0.5f * dt;
				b.spin += dt * 4.0f;
				if (b.p.y <= 0.03f) { b.p.y = 0.03f; b.life = std::fmin(b.life, 2.0f); }
			}
		} else if (b.kind == 1) {
			b.p = b.p + b.v * dt;
			b.v = b.v + V3(rnd(-0.05f, 0.05f), rnd(-0.03f, 0.03f), rnd(-0.05f, 0.05f)) * dt * 10.0f;
			b.v = b.v * (1.0f - dt * 0.5f);
		}
	}
	bits.erase(std::remove_if(bits.begin(), bits.end(), [](const Bit& b) { return b.life <= 0; }), bits.end());
	int leaves = 0, motes = 0;
	for (const Bit& b : bits) { if (b.kind == 0) leaves++; else if (b.kind == 1) motes++; }
	bits_wait -= dt;
	if (bits_wait <= 0) {
		bits_wait = 0.25f;
		if (night < 0.45f && level.buildings.size() < 5 && leaves < 16) {
			Bit b;
			b.kind = 0;
			b.p = V3(cam_focus.x + rnd(-14, 14), rnd(3.5f, 6.5f), cam_focus.z + rnd(-12, 12));
			if (room_at(b.p) < 0) {
				b.v = V3(rnd(0.5f, 1.1f), rnd(-0.75f, -0.45f), rnd(0.1f, 0.5f));
				b.life = 14.0f;
				b.spin = rnd(0, 6);
				b.size = rnd(0.08f, 0.13f);
				static const float COL[4][3] = {{0.72f, 0.42f, 0.12f}, {0.55f, 0.3f, 0.1f}, {0.6f, 0.55f, 0.18f}, {0.8f, 0.6f, 0.2f}};
				int c = (int)(rnd() * 4) % 4;
				b.r = COL[c][0]; b.g = COL[c][1]; b.b = COL[c][2];
				bits.push_back(b);
			}
		}
		// Dust where a lamp lights the air, near the camera only.
		for (const RoomLight& l : room_lights) {
			if (motes >= 48) break;
			if (l.pos.y > 4.0f || len(V3(l.pos.x - cam_focus.x, 0, l.pos.z - cam_focus.z)) > 14.0f) continue;
			if (rnd() > 0.5f) continue;
			Bit b;
			b.kind = 1;
			float a = rnd(0, 2 * PI), r = rnd(0, l.range * 0.3f);
			b.p = V3(l.pos.x + std::cos(a) * r, rnd(0.4f, 2.2f), l.pos.z + std::sin(a) * r);
			b.v = V3(rnd(-0.08f, 0.08f), rnd(-0.03f, 0.05f), rnd(-0.08f, 0.08f));
			b.life = rnd(4, 7);
			b.spin = b.life;
			b.size = rnd(0.025f, 0.045f);
			b.r = l.r; b.g = l.g; b.b = l.b;
			bits.push_back(b);
			motes++;
		}
	}
	if (!stands.empty() && level_no >= 3) {
		flash_wait -= dt;
		if (flash_wait <= 0) {
			flash_wait = rnd(0.12f, 0.7f);
			for (int tries = 0; tries < 6; tries++) {
				const auto& s = stands[(size_t)(rnd() * stands.size()) % stands.size()];
				V3 at(rnd(s.first.x, s.second.x), s.second.y - 0.2f, rnd(s.first.z, s.second.z));
				if (len(V3(at.x - cam_focus.x, 0, at.z - cam_focus.z)) > 22.0f) continue;
				Bit b;
				b.kind = 2;
				b.p = at;
				b.life = b.spin = 0.14f;
				b.size = rnd(0.35f, 0.55f);
				bits.push_back(b);
				break;
			}
		}
	}
}

void Game::draw_life() {
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_ALPHA_TEST);
	V3 right(view.m[0], view.m[4], view.m[8]), up(view.m[1], view.m[5], view.m[9]);
	// Birds: a body and two wings, beating when they fly.
	glBegin(GL_TRIANGLES);
	for (const Flock& f : flocks) {
		if (f.state == 2) continue;
		for (const Bird& b : f.birds) {
			// A little bigger than life, or they vanish at this camera distance.
			const float S = 1.4f;
			V3 fw = V3(std::sin(b.yaw), 0, std::cos(b.yaw)) * S, sd = V3(fw.z, 0, -fw.x);
			V3 c = b.p + V3(0, f.state == 0 ? 0.1f + std::fabs(std::sin(b.hop * 6.0f)) * 0.02f : 0.0f, 0);
			V3 head = c + fw * 0.13f, tail = c - fw * 0.14f;
			glColor4f(0.36f, 0.36f, 0.4f, 1);
			glVertex3f(head.x, head.y, head.z); glVertex3f(c.x + sd.x * 0.06f, c.y, c.z + sd.z * 0.06f); glVertex3f(tail.x, tail.y, tail.z);
			glVertex3f(head.x, head.y, head.z); glVertex3f(tail.x, tail.y, tail.z); glVertex3f(c.x - sd.x * 0.06f, c.y, c.z - sd.z * 0.06f);
			glColor4f(0.2f, 0.2f, 0.24f, 1);
			V3 h2 = head + fw * 0.05f + V3(0, 0.02f, 0);
			glVertex3f(h2.x, h2.y, h2.z); glVertex3f(head.x + sd.x * 0.03f, head.y, head.z + sd.z * 0.03f); glVertex3f(head.x - sd.x * 0.03f, head.y, head.z - sd.z * 0.03f);
			if (f.state != 0) {
				float lift = std::sin(b.flap) * 0.13f;
				for (float side : {-1.0f, 1.0f}) {
					V3 tip = c + sd * (0.26f * side) + V3(0, lift, 0) - fw * 0.03f;
					glColor4f(0.3f, 0.3f, 0.34f, 1);
					glVertex3f(c.x + fw.x * 0.06f, c.y, c.z + fw.z * 0.06f); glVertex3f(tip.x, tip.y, tip.z); glVertex3f(c.x - fw.x * 0.07f, c.y, c.z - fw.z * 0.07f);
				}
			}
		}
	}
	// Leaves: little tumbling cards.
	for (const Bit& b : bits) {
		if (b.kind != 0) continue;
		float fade = std::fmin(b.life, 1.0f);
		float c = std::cos(b.spin), s = std::sin(b.spin) * std::fabs(std::cos(b.spin * 0.7f));
		V3 ax = right * (c * b.size) + up * (s * b.size), ay = V3(0, 0, 0) - right * (s * b.size * 0.6f) + up * (c * b.size * 0.6f);
		if (b.p.y <= 0.031f) { ax = V3(b.size * c, 0, b.size * s); ay = V3(-b.size * 0.6f * s, 0, b.size * 0.6f * c); }
		glColor4f(b.r, b.g, b.b, fade);
		V3 p0 = b.p - ax - ay, p1 = b.p + ax - ay, p2 = b.p + ax + ay, p3 = b.p - ax + ay;
		glVertex3f(p0.x, p0.y, p0.z); glVertex3f(p1.x, p1.y, p1.z); glVertex3f(p2.x, p2.y, p2.z);
		glVertex3f(p0.x, p0.y, p0.z); glVertex3f(p2.x, p2.y, p2.z); glVertex3f(p3.x, p3.y, p3.z);
	}
	glEnd();
	// Dust and flashes give light: added on top.
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);
	glDisable(GL_FOG);
	glBegin(GL_TRIANGLES);
	for (const Bit& b : bits) {
		if (b.kind == 0) continue;
		float a;
		if (b.kind == 1) {
			float k = b.life / b.spin;
			a = std::fmin(std::fmin(k * 3.0f, (1 - k) * 3.0f), 1.0f) * (0.35f + 0.25f * night);
		} else {
			a = b.life / b.spin;
		}
		float s = b.kind == 2 ? b.size * (1.5f - a * 0.5f) : b.size;
		float r = b.kind == 2 ? 1.0f : b.r, g = b.kind == 2 ? 1.0f : b.g, bl = b.kind == 2 ? 0.95f : b.b;
		const int N = 8;
		for (int k = 0; k < N; k++) {
			float a0 = k * 2 * PI / N, a1 = (k + 1) * 2 * PI / N;
			V3 q0 = b.p + right * (std::cos(a0) * s) + up * (std::sin(a0) * s);
			V3 q1 = b.p + right * (std::cos(a1) * s) + up * (std::sin(a1) * s);
			glColor4f(r, g, bl, a); glVertex3f(b.p.x, b.p.y, b.p.z);
			glColor4f(r, g, bl, 0); glVertex3f(q0.x, q0.y, q0.z); glVertex3f(q1.x, q1.y, q1.z);
		}
	}
	glEnd();
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glEnable(GL_FOG);
	glColor4f(1, 1, 1, 1);
	glEnable(GL_TEXTURE_2D);
}
