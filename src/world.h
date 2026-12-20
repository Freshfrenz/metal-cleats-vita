// What the guards need to know about the level: where they can walk (a grid
// built from the collision boxes, with A* paths) and what blocks their view.
// Everything happens on the ground plane: the game is played on the floor.
#pragma once
#include "level.h"
#include <vector>

struct Nav {
	float cell = 0.4f;
	float x0 = 0, z0 = 0;
	int w = 0, h = 0;
	std::vector<unsigned char> blocked;

	void build(const Level& level, float radius);
	bool walkable(float x, float z) const;
	bool cell_ok(int cx, int cz) const { return cx >= 0 && cz >= 0 && cx < w && cz < h && !blocked[cz * w + cx]; }
	// A path over the grid, straightened where nothing is in the way. Empty when unreachable.
	std::vector<V3> path(V3 from, V3 to) const;
	// Nearest walkable point (searching outwards), for targets inside a wall.
	V3 nearest(V3 p) const;
	bool line_clear(V3 a, V3 b) const;
};

// Distance along a->b (flat) to the first box between heights lo and hi; returns len when clear.
float ray_boxes(const Level& level, V3 a, V3 b, float lo, float hi);
