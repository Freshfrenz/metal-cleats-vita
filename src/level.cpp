#include "level.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>

static const float CHUNK = 12.0f;   // metres per chunk side

template <typename T> static bool rd(FILE* f, T& v) { return std::fread(&v, sizeof(T), 1, f) == 1; }

// Reads n batches; chunked cuts them into squares of the level so only what
// is on screen gets drawn. Returns the number of triangles.
static int read_batches(FILE* f, unsigned nb, std::vector<Chunk>& chunks, bool chunked) {
	int tris_total = 0;
	for (unsigned b = 0; b < nb; b++) {
		int tex; unsigned flags, n;
		rd(f, tex); rd(f, flags); rd(f, n);
		if (n > 4000000) return -1;   // a broken file, not a level
		std::vector<Vertex> v(n);
		if (std::fread(v.data(), sizeof(Vertex), n, f) != n) return -1;
		// Cut the batch into chunks by the centre of each triangle.
		std::map<long long, int> cell_to_chunk;
		for (unsigned i = 0; i + 2 < n; i += 3) {
			float cx = (v[i].x + v[i + 1].x + v[i + 2].x) / 3, cz = (v[i].z + v[i + 1].z + v[i + 2].z) / 3;
			long long key = !chunked ? 0 : (long long)(((unsigned long long)(unsigned)(int)std::floor(cx / CHUNK) << 32) ^ (unsigned)(int)std::floor(cz / CHUNK));
			auto it = cell_to_chunk.find(key);
			int ci;
			if (it == cell_to_chunk.end()) {
				ci = (int)chunks.size();
				cell_to_chunk[key] = ci;
				Chunk c; c.tex = tex; c.flags = flags;
				c.lo = V3(1e9f, 1e9f, 1e9f); c.hi = V3(-1e9f, -1e9f, -1e9f);
				chunks.push_back(c);
			} else ci = it->second;
			Chunk& c = chunks[ci];
			for (int k = 0; k < 3; k++) {
				const Vertex& p = v[i + k];
				c.verts.push_back(p);
				c.lo = V3(std::fmin(c.lo.x, p.x), std::fmin(c.lo.y, p.y), std::fmin(c.lo.z, p.z));
				c.hi = V3(std::fmax(c.hi.x, p.x), std::fmax(c.hi.y, p.y), std::fmax(c.hi.z, p.z));
			}
		}
		tris_total += n / 3;
	}
	return tris_total;
}

static void upload(std::vector<Chunk>& chunks) {
	for (Chunk& c : chunks) {
		glGenBuffers(1, &c.vbo);
		glBindBuffer(GL_ARRAY_BUFFER, c.vbo);
		glBufferData(GL_ARRAY_BUFFER, c.verts.size() * sizeof(Vertex), c.verts.data(), GL_STATIC_DRAW);
		c.count = (int)c.verts.size();
		c.verts.clear();
		c.verts.shrink_to_fit();
	}
	glBindBuffer(GL_ARRAY_BUFFER, 0);
}

bool Level::load(const std::string& mcl, const std::string& tex_list) {
	std::ifstream tl(tex_list);
	std::string line;
	while (std::getline(tl, line)) {
		if (line.empty()) continue;
		std::string name = line.substr(6);   // drop res://
		for (char& c : name) if (c == '/') c = '_';
		name = name.substr(0, name.rfind('.')) + ".png";
		bool art = name.find("club_atlas") != std::string::npos;
		textures.push_back(gfx::load_texture(plat::data_path("tex/" + name), !art, false));
	}
	FILE* f = std::fopen(mcl.c_str(), "rb");
	if (!f) { std::printf("level missing: %s\n", mcl.c_str()); return false; }
	unsigned magic = 0, nb = 0;
	rd(f, magic); rd(f, nb);
	if (magic != 0x314C434D) { std::fclose(f); return false; }
	int got = read_batches(f, nb, chunks, true);
	if (got < 0) { std::printf("level broken: %s\n", mcl.c_str()); std::fclose(f); return false; }
	tris_total += got;
	unsigned nbox = 0;
	rd(f, nbox);
	for (unsigned i = 0; i < nbox; i++) {
		Box b;
		rd(f, b.c.x); rd(f, b.c.y); rd(f, b.c.z);
		rd(f, b.size.x); rd(f, b.size.y); rd(f, b.size.z);
		rd(f, b.yaw);
		boxes.push_back(b);
	}
	rd(f, start.x); rd(f, start.y); rd(f, start.z);
	auto rstr = [&](std::string& out) {
		unsigned n = 0;
		rd(f, n);
		if (n > 4096) n = 0;   // no name is that long: a broken file
		out.resize(n);
		if (n && std::fread(&out[0], 1, n, f) != n) out.clear();
	};
	unsigned ne = 0;
	if (rd(f, ne)) {
		for (unsigned i = 0; i < ne; i++) {
			Extra e;
			rstr(e.look);
			rd(f, e.pos.x); rd(f, e.pos.y); rd(f, e.pos.z);
			rd(f, e.yaw); rd(f, e.speed); rd(f, e.wait); rd(f, e.height);
			unsigned loop = 1; rd(f, loop); e.loop = (loop & 1) != 0; e.hidden = (loop & 2) != 0;
			rstr(e.idle); rstr(e.walk);
			unsigned np = 0; rd(f, np);
			for (unsigned k = 0; k < np; k++) { V3 q; rd(f, q.x); rd(f, q.y); rd(f, q.z); e.points.push_back(q); }
			e.timer = (i % 3) * 0.7f;
			extras.push_back(e);
		}
	}
	unsigned ng = 0;
	if (rd(f, ng)) {
		for (unsigned i = 0; i < ng; i++) {
			GuardDef g;
			rstr(g.name); rstr(g.look);
			rd(f, g.pos.x); rd(f, g.pos.y); rd(f, g.pos.z);
			rd(f, g.yaw);
			float* vals[] = {&g.height, &g.wait, &g.walk, &g.investigate, &g.run, &g.range, &g.angle_deg, &g.close, &g.suspicion_rate, &g.catch_range};
			for (float* v : vals) rd(f, *v);
			unsigned pp = 0; rd(f, pp); g.ping_pong = pp != 0;
			unsigned np = 0; rd(f, np);
			for (unsigned k = 0; k < np; k++) { V3 q; rd(f, q.x); rd(f, q.y); rd(f, q.z); g.route.push_back(q); }
			guards.push_back(g);
		}
		unsigned nz = 0; rd(f, nz);
		for (unsigned i = 0; i < nz; i++) { Rect r; rd(f, r.x); rd(f, r.z); rd(f, r.w); rd(f, r.d); public_zones.push_back(r); }
		unsigned nc = 0; rd(f, nc);
		for (unsigned i = 0; i < nc; i++) {
			CheckpointDef c;
			rd(f, c.pos.x); rd(f, c.pos.y); rd(f, c.pos.z); rd(f, c.yaw); rd(f, c.w); rd(f, c.d);
			checkpoints.push_back(c);
		}
		unsigned no = 0; rd(f, no);
		for (unsigned i = 0; i < no; i++) {
			Object o;
			rstr(o.type); rstr(o.name);
			rd(f, o.pos.x); rd(f, o.pos.y); rd(f, o.pos.z); rd(f, o.yaw);
			rd(f, o.size.x); rd(f, o.size.y); rd(f, o.size.z);
			std::string props; rstr(props);
			size_t a = 0;
			while (a < props.size()) {
				size_t b = props.find(';', a);
				if (b == std::string::npos) b = props.size();
				std::string kv = props.substr(a, b - a);
				size_t eq = kv.find('=');
				if (eq != std::string::npos) o.props[kv.substr(0, eq)] = kv.substr(eq + 1);
				a = b + 1;
			}
			objects.push_back(o);
		}
		unsigned nm = 0; rd(f, nm);
		for (unsigned i = 0; i < nm; i++) {
			Movable m;
			rstr(m.id);
			float bx[12];
			for (float& v : bx) rd(f, v);
			// Column major 4x4: basis columns x, y, z and the origin.
			float* M = m.frame;
			for (int k = 0; k < 16; k++) M[k] = 0;
			M[0] = bx[0]; M[1] = bx[1]; M[2] = bx[2];
			M[4] = bx[3]; M[5] = bx[4]; M[6] = bx[5];
			M[8] = bx[6]; M[9] = bx[7]; M[10] = bx[8];
			M[12] = bx[9]; M[13] = bx[10]; M[14] = bx[11]; M[15] = 1;
			m.origin = V3(bx[9], bx[10], bx[11]);
			m.x_axis = V3(bx[0], bx[1], bx[2]);
			unsigned mb = 0; rd(f, mb);
			if (read_batches(f, mb, m.chunks, false) < 0) break;
			upload(m.chunks);
			movables.push_back(m);
		}
		unsigned nzz = 0; rd(f, nzz);
		for (unsigned i = 0; i < nzz; i++) {
			Zone z;
			rstr(z.kind); rstr(z.id);
			rd(f, z.r.x); rd(f, z.r.z); rd(f, z.r.w); rd(f, z.r.d);
			zones.push_back(z);
		}
		// Newer files: crowds, camera zones, rooms.
		unsigned ncr = 0;
		if (rd(f, ncr)) {
			for (unsigned i = 0; i < ncr; i++) {
				Crowd c;
				unsigned nl = 0; rd(f, nl);
				for (unsigned k = 0; k < nl; k++) { std::string l; rstr(l); c.looks.push_back(l); }
				unsigned np = 0; rd(f, np);
				for (unsigned k = 0; k < np; k++) {
					CrowdMember m;
					rd(f, m.a.x); rd(f, m.a.y); rd(f, m.a.z); rd(f, m.b.x); rd(f, m.b.y); rd(f, m.b.z);
					rd(f, m.speed); rd(f, m.phase); rd(f, m.facing); rd(f, m.look);
					c.people.push_back(m);
				}
				crowds.push_back(c);
			}
			for (std::vector<AreaRect>* list : {&camera_zones, &buildings}) {
				unsigned n = 0; rd(f, n);
				for (unsigned k = 0; k < n; k++) {
					AreaRect a;
					rd(f, a.r.x); rd(f, a.r.z); rd(f, a.r.w); rd(f, a.r.d); rd(f, a.value);
					list->push_back(a);
				}
			}
			unsigned ne = 0;
			if (rd(f, ne)) for (unsigned k = 0; k < ne && k < extras.size(); k++) rstr(extras[k].name);
		}
	}
	std::fclose(f);
	upload(chunks);
	// Opaque first, then cut out, then see through: fewer state changes and correct blending.
	std::stable_sort(chunks.begin(), chunks.end(), [](const Chunk& a, const Chunk& b) {
		int pa = (a.flags & BLEND) ? 2 : (a.flags & ALPHA_TEST) ? 1 : 0;
		int pb = (b.flags & BLEND) ? 2 : (b.flags & ALPHA_TEST) ? 1 : 0;
		return pa != pb ? pa < pb : a.tex < b.tex;
	});
	std::printf("level: %d triangles in %zu chunks, %zu boxes, %zu textures\n", tris_total, chunks.size(), boxes.size(), textures.size());
	return true;
}

void Level::unload() {
	for (Chunk& c : chunks) if (c.vbo) glDeleteBuffers(1, &c.vbo);
	for (Movable& m : movables) for (Chunk& c : m.chunks) if (c.vbo) glDeleteBuffers(1, &c.vbo);
	for (gfx::Texture& t : textures) if (t.id) glDeleteTextures(1, &t.id);
	*this = Level();
}

int Level::draw(const Frustum& fr, V3 focus) {
	int drawn = 0;
	int bound_tex = -2;
	unsigned state = 0xffffffff;
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	for (const Chunk& c : chunks) {
		static bool nocull_chunks = std::getenv("MC_NOFRUSTUM") != nullptr;
		if (!nocull_chunks && !fr.box_visible(c.lo, c.hi)) continue;
		// A roof disappears while Milan stands under it; in a room, its upper walls do.
		if (c.flags & ROOF) {
			unsigned bid = c.flags >> 8;
			if (bid > 0 && bid <= buildings.size()) { if (buildings[bid - 1].r.has(focus)) continue; }
			else if (focus.x > c.lo.x && focus.x < c.hi.x && focus.z > c.lo.z && focus.z < c.hi.z) continue;
		}
		unsigned s = c.flags & (ALPHA_TEST | BLEND);
		if (s != state) {
			state = s;
			if (s & ALPHA_TEST) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f); } else glDisable(GL_ALPHA_TEST);
			if (s & BLEND) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
			else { glDisable(GL_BLEND); glDepthMask(GL_TRUE); }
		}
		if (c.tex != bound_tex) {
			bound_tex = c.tex;
			if (c.tex >= 0 && c.tex < (int)textures.size() && textures[c.tex].id) {
				glEnable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, textures[c.tex].id);
			} else glDisable(GL_TEXTURE_2D);
		}
		glBindBuffer(GL_ARRAY_BUFFER, c.vbo);
		glVertexPointer(3, GL_FLOAT, sizeof(Vertex), (void*)0);
		glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), (void*)(3 * sizeof(float)));
		glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), (void*)(5 * sizeof(float)));
		if (c.flags & FANS) {
			// Each group hops on its own beat; nothing to compute per fan.
			int grp = (c.flags >> 12) & 3;
			float hop = std::sin(fan_time * (6.5f + grp * 0.7f) + grp * 1.7f);
			glPushMatrix();
			glTranslatef(0, hop > 0 ? hop * 0.12f : 0.0f, 0);
			glDrawArrays(GL_TRIANGLES, 0, c.count);
			glPopMatrix();
		} else glDrawArrays(GL_TRIANGLES, 0, c.count);
		drawn += c.count / 3;
	}
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);
	glDisable(GL_BLEND);
	glDisable(GL_ALPHA_TEST);
	glDepthMask(GL_TRUE);
	return drawn;
}

V3 Level::collide(V3 from, V3 to, float radius) const {
	V3 p = to;
	for (int pass = 0; pass < 2; pass++) {
		for (const Box& b : boxes) {
			// Only what stands between the ankles and the head blocks.
			if (b.c.y + b.size.y * 0.5f < 0.15f || b.c.y - b.size.y * 0.5f > 1.6f) continue;
			float cs = std::cos(b.yaw), sn = std::sin(b.yaw);
			float dx = p.x - b.c.x, dz = p.z - b.c.z;
			float lx = dx * cs - dz * sn, lz = dx * sn + dz * cs;
			float hx = b.size.x * 0.5f, hz = b.size.z * 0.5f;
			float qx = clampf(lx, -hx, hx), qz = clampf(lz, -hz, hz);
			float ex = lx - qx, ez = lz - qz;
			float d2 = ex * ex + ez * ez;
			if (d2 >= radius * radius) continue;
			if (d2 > 1e-8f) {
				float d = std::sqrt(d2);
				lx = qx + ex / d * radius;
				lz = qz + ez / d * radius;
			} else {
				// Inside the box: out along the shortest side.
				float px = hx - std::fabs(lx), pz = hz - std::fabs(lz);
				if (px < pz) lx = (lx < 0 ? -1 : 1) * (hx + radius);
				else lz = (lz < 0 ? -1 : 1) * (hz + radius);
			}
			p.x = b.c.x + lx * cs + lz * sn;
			p.z = b.c.z - lx * sn + lz * cs;
		}
	}
	(void)from;
	return p;
}

void Extra::update(float dt) {
	anim += dt;
	if (cheer_time > 0) cheer_time -= dt;
	if (!gesture.empty()) {
		gesture_time += dt;
		if (gesture_time > 2.2f) { gesture.clear(); gesture_time = -1; }
	}
	if (points.empty()) { walking = false; return; }
	if (timer > 0) { timer -= dt; walking = false; return; }
	V3 to = points[index] - pos;
	to.y = 0;
	float d = std::sqrt(to.x * to.x + to.z * to.z);
	if (d < 0.05f) {
		// Arrived: wait a moment, then the next point (back along the route at the end).
		timer = wait;
		int next = index + dir;
		if (next >= (int)points.size() || next < 0) {
			if (!loop) { points.clear(); return; }
			dir = -dir;
			next = index + dir;
		}
		index = next < 0 ? 0 : (next >= (int)points.size() ? (int)points.size() - 1 : next);
		walking = false;
		return;
	}
	if (!walking) anim = 0;
	walking = true;
	float step = std::fmin(speed * dt, d);
	pos = pos + to * (step / d);
	float want = std::atan2(-to.x, -to.z);   // Godot convention: yaw 0 faces -z
	float dd = want - yaw;
	while (dd > 3.14159265f) dd -= 6.2831853f;
	while (dd < -3.14159265f) dd += 6.2831853f;
	yaw += dd * (1.0f - std::exp(-10.0f * dt));
}

Movable* Level::movable(const std::string& id) {
	for (Movable& m : movables) if (m.id == id) return &m;
	return nullptr;
}

void Level::draw_movable(const Movable& m, const float* extra, const float* local) {
	glPushMatrix();
	if (extra) glMultMatrixf(extra);
	glMultMatrixf(m.frame);
	if (local) glMultMatrixf(local);
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	for (const Chunk& c : m.chunks) {
		bool blend = c.flags & BLEND;
		if (blend) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
		if (c.tex >= 0 && c.tex < (int)textures.size() && textures[c.tex].id) {
			glEnable(GL_TEXTURE_2D);
			glBindTexture(GL_TEXTURE_2D, textures[c.tex].id);
		} else glDisable(GL_TEXTURE_2D);
		glBindBuffer(GL_ARRAY_BUFFER, c.vbo);
		glVertexPointer(3, GL_FLOAT, sizeof(Vertex), (void*)0);
		glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), (void*)(3 * sizeof(float)));
		glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), (void*)(5 * sizeof(float)));
		glDrawArrays(GL_TRIANGLES, 0, c.count);
		if (blend) { glDisable(GL_BLEND); glDepthMask(GL_TRUE); }
	}
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);
	glPopMatrix();
}

std::string Object::s(const std::string& k, const std::string& def) const {
	auto it = props.find(k);
	return it == props.end() ? def : it->second;
}
float Object::f(const std::string& k, float def) const {
	auto it = props.find(k);
	return it == props.end() ? def : (float)std::atof(it->second.c_str());
}
bool Object::b(const std::string& k) const { return s(k) == "true"; }
