#include "world.h"
#include <algorithm>
#include <cmath>
#include <queue>

static bool in_band(const Box& b, float lo, float hi) {
	return !(b.c.y + b.size.y * 0.5f < lo || b.c.y - b.size.y * 0.5f > hi);
}

void Nav::build(const Level& level, float radius) {
	float minx = 1e9f, maxx = -1e9f, minz = 1e9f, maxz = -1e9f;
	for (const Box& b : level.boxes) {
		if (!in_band(b, 0.15f, 1.6f)) continue;
		minx = std::fmin(minx, b.c.x); maxx = std::fmax(maxx, b.c.x);
		minz = std::fmin(minz, b.c.z); maxz = std::fmax(maxz, b.c.z);
	}
	x0 = std::fmax(minx - 10, -90.0f); z0 = std::fmax(minz - 10, -90.0f);
	w = (int)((std::fmin(maxx + 10, 90.0f) - x0) / cell) + 1;
	h = (int)((std::fmin(maxz + 10, 90.0f) - z0) / cell) + 1;
	blocked.assign(w * h, 0);
	for (const Box& b : level.boxes) {
		if (!in_band(b, 0.15f, 1.6f)) continue;
		float hx = b.size.x * 0.5f + radius, hz = b.size.z * 0.5f + radius;
		float r = std::sqrt(hx * hx + hz * hz);
		int cx0 = std::max(0, (int)((b.c.x - r - x0) / cell)), cx1 = std::min(w - 1, (int)((b.c.x + r - x0) / cell) + 1);
		int cz0 = std::max(0, (int)((b.c.z - r - z0) / cell)), cz1 = std::min(h - 1, (int)((b.c.z + r - z0) / cell) + 1);
		float cs = std::cos(b.yaw), sn = std::sin(b.yaw);
		for (int cz = cz0; cz <= cz1; cz++)
			for (int cx = cx0; cx <= cx1; cx++) {
				float px = x0 + (cx + 0.5f) * cell - b.c.x, pz = z0 + (cz + 0.5f) * cell - b.c.z;
				float lx = px * cs - pz * sn, lz = px * sn + pz * cs;
				if (std::fabs(lx) < hx && std::fabs(lz) < hz) blocked[cz * w + cx] = 1;
			}
	}
}

bool Nav::walkable(float x, float z) const {
	return cell_ok((int)((x - x0) / cell), (int)((z - z0) / cell));
}

bool Nav::line_clear(V3 a, V3 b) const {
	float dx = b.x - a.x, dz = b.z - a.z;
	float d = std::sqrt(dx * dx + dz * dz);
	int steps = (int)(d / (cell * 0.5f)) + 1;
	for (int i = 0; i <= steps; i++) {
		float t = i / (float)steps;
		if (!walkable(a.x + dx * t, a.z + dz * t)) return false;
	}
	return true;
}

V3 Nav::nearest(V3 p) const {
	int cx = (int)((p.x - x0) / cell), cz = (int)((p.z - z0) / cell);
	if (cell_ok(cx, cz)) return p;
	for (int r = 1; r < 30; r++)
		for (int dz = -r; dz <= r; dz++)
			for (int dx = -r; dx <= r; dx++) {
				if (std::abs(dx) != r && std::abs(dz) != r) continue;
				if (cell_ok(cx + dx, cz + dz)) return V3(x0 + (cx + dx + 0.5f) * cell, p.y, z0 + (cz + dz + 0.5f) * cell);
			}
	return p;
}

std::vector<V3> Nav::path(V3 from, V3 to) const {
	std::vector<V3> out;
	from = nearest(from);
	to = nearest(to);
	if (line_clear(from, to)) { out.push_back(to); return out; }
	int sx = (int)((from.x - x0) / cell), sz = (int)((from.z - z0) / cell);
	int tx = (int)((to.x - x0) / cell), tz = (int)((to.z - z0) / cell);
	if (!cell_ok(sx, sz) || !cell_ok(tx, tz)) return out;
	const int N = w * h;
	std::vector<float> g(N, 1e30f);
	std::vector<int> came(N, -1);
	using Item = std::pair<float, int>;
	std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
	auto hfn = [&](int x, int z) { float dx = std::fabs((float)(x - tx)), dz = std::fabs((float)(z - tz)); return (dx + dz) + (1.4142f - 2) * std::fmin(dx, dz); };
	int s = sz * w + sx, t = tz * w + tx;
	g[s] = 0;
	open.push({hfn(sx, sz), s});
	int expanded = 0;
	while (!open.empty() && expanded < 40000) {
		int cur = open.top().second;
		open.pop();
		if (cur == t) break;
		expanded++;
		int cx = cur % w, cz = cur / w;
		for (int dz = -1; dz <= 1; dz++)
			for (int dx = -1; dx <= 1; dx++) {
				if (!dx && !dz) continue;
				int nx = cx + dx, nz = cz + dz;
				if (!cell_ok(nx, nz)) continue;
				if (dx && dz && (!cell_ok(cx + dx, cz) || !cell_ok(cx, cz + dz))) continue;   // no corner cutting
				int ni = nz * w + nx;
				float ng = g[cur] + ((dx && dz) ? 1.4142f : 1.0f);
				if (ng < g[ni]) {
					g[ni] = ng;
					came[ni] = cur;
					open.push({ng + hfn(nx, nz), ni});
				}
			}
	}
	if (came[t] < 0) return out;
	std::vector<V3> raw;
	for (int c = t; c != s && c >= 0; c = came[c]) raw.push_back(V3(x0 + (c % w + 0.5f) * cell, to.y, z0 + (c / w + 0.5f) * cell));
	std::reverse(raw.begin(), raw.end());
	raw.back() = to;
	// Straighten: walk ahead as far as a straight line stays clear (one pass).
	V3 at = from;
	size_t i = 0;
	while (i < raw.size()) {
		size_t far = i;
		while (far + 1 < raw.size() && line_clear(at, raw[far + 1])) far++;
		out.push_back(raw[far]);
		at = raw[far];
		i = far + 1;
	}
	return out;
}

float ray_boxes(const Level& level, V3 a, V3 b, float lo, float hi) {
	float dx = b.x - a.x, dz = b.z - a.z;
	float len = std::sqrt(dx * dx + dz * dz);
	if (len < 1e-4f) return 0;
	float best = 1.0f;
	for (const Box& bx : level.boxes) {
		if (!in_band(bx, lo, hi)) continue;
		float hx = bx.size.x * 0.5f, hz = bx.size.z * 0.5f;
		// Quick reject: the segment's distance to the box centre.
		float r = std::sqrt(hx * hx + hz * hz);
		float t0 = clampf(((bx.c.x - a.x) * dx + (bx.c.z - a.z) * dz) / (len * len), 0, 1);
		float qx = a.x + dx * t0 - bx.c.x, qz = a.z + dz * t0 - bx.c.z;
		if (qx * qx + qz * qz > r * r) continue;
		float cs = std::cos(bx.yaw), sn = std::sin(bx.yaw);
		float ax = (a.x - bx.c.x) * cs - (a.z - bx.c.z) * sn, az = (a.x - bx.c.x) * sn + (a.z - bx.c.z) * cs;
		float ddx = dx * cs - dz * sn, ddz = dx * sn + dz * cs;
		float tmin = 0, tmax = best;
		bool hit = true;
		float o[2] = {ax, az}, d[2] = {ddx, ddz}, e[2] = {hx, hz};
		for (int k = 0; k < 2 && hit; k++) {
			if (std::fabs(d[k]) < 1e-7f) {
				if (o[k] < -e[k] || o[k] > e[k]) hit = false;
			} else {
				float t1 = (-e[k] - o[k]) / d[k], t2 = (e[k] - o[k]) / d[k];
				if (t1 > t2) std::swap(t1, t2);
				tmin = std::fmax(tmin, t1);
				tmax = std::fmin(tmax, t2);
				if (tmin > tmax) hit = false;
			}
		}
		if (hit && tmin < best) best = tmin;
	}
	return best * len;
}
