// Small vector and matrix helpers. Column major, like OpenGL.
#pragma once
#include <cmath>

struct V2 { float x = 0, y = 0; };
struct V3 {
	float x = 0, y = 0, z = 0;
	V3() = default;
	V3(float a, float b, float c) : x(a), y(b), z(c) {}
	V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
	V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
	V3 operator*(float s) const { return {x * s, y * s, z * s}; }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a) { float l = len(a); return l > 1e-6f ? a * (1.0f / l) : a; }
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

struct M4 {
	float m[16];
	static M4 identity() { M4 r{}; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1; return r; }
	static M4 perspective(float fovy_deg, float aspect, float n, float f) {
		M4 r{};
		float t = 1.0f / std::tan(fovy_deg * 3.14159265f / 360.0f);
		r.m[0] = t / aspect; r.m[5] = t;
		r.m[10] = (f + n) / (n - f); r.m[11] = -1;
		r.m[14] = 2 * f * n / (n - f);
		return r;
	}
	static M4 look_at(V3 eye, V3 at, V3 up) {
		V3 f = norm(at - eye), s = norm(cross(f, up)), u = cross(s, f);
		M4 r = identity();
		r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
		r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
		r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
		r.m[12] = -dot(s, eye); r.m[13] = -dot(u, eye); r.m[14] = dot(f, eye);
		return r;
	}
	M4 operator*(const M4& o) const {
		M4 r{};
		for (int c = 0; c < 4; c++)
			for (int rr = 0; rr < 4; rr++) {
				float s = 0;
				for (int k = 0; k < 4; k++) s += m[k * 4 + rr] * o.m[c * 4 + k];
				r.m[c * 4 + rr] = s;
			}
		return r;
	}
};

// The six planes of a view: used to skip chunks of the level that are off screen.
struct Frustum {
	float p[6][4];
	void from(const M4& vp) {
		const float* m = vp.m;
		for (int i = 0; i < 3; i++) {
			for (int s = 0; s < 2; s++) {
				float sg = s ? -1.0f : 1.0f;
				float* q = p[i * 2 + s];
				q[0] = m[3] + sg * m[i]; q[1] = m[7] + sg * m[4 + i];
				q[2] = m[11] + sg * m[8 + i]; q[3] = m[15] + sg * m[12 + i];
			}
		}
	}
	bool box_visible(V3 lo, V3 hi) const {
		for (auto& q : p) {
			V3 v{q[0] >= 0 ? hi.x : lo.x, q[1] >= 0 ? hi.y : lo.y, q[2] >= 0 ? hi.z : lo.z};
			if (q[0] * v.x + q[1] * v.y + q[2] * v.z + q[3] < 0) return false;
		}
		return true;
	}
};
