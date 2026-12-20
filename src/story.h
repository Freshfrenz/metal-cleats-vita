// What happens in each level: the Godot level scripts (scripts/levels/*.gd)
// ported one by one. The engine (game.cpp) calls these hooks; a level only
// answers the ones it cares about.
#pragma once
#include "mathx.h"
#include <memory>
#include <string>

struct Game;

struct Story {
	Game& g;
	explicit Story(Game& game) : g(game) {}
	virtual ~Story() {}

	// Shown on the results screen and in the level list.
	virtual const char* title() const = 0;      // "The parking"
	virtual const char* when() const = 0;       // "Saturday 11:00"
	virtual const char* first_objective() const = 0;

	// fresh: a new start of the level (not back from a checkpoint or Continue).
	virtual void start(bool fresh) { (void)fresh; }
	virtual void update(float dt) { (void)dt; }
	virtual void on_trigger(const std::string& id) { (void)id; }
	virtual void on_item(const std::string& id) { (void)id; }
	virtual void on_ally(const std::string& id) { (void)id; }
	virtual void on_note(const std::string& id) { (void)id; }
	virtual void on_disguise(const std::string& id) { (void)id; }
	virtual void on_gate_opened(const std::string& id) { (void)id; }
	// Milan stands at a gate that will not let him through.
	virtual void on_gate_refused(const std::string& id) { (void)id; }
	// The barrier in level 1 lifts for an arriving car.
	virtual bool barrier_lifted() const { return false; }
	// Where Milan comes back for a checkpoint he walked through (pos is the checkpoint itself).
	virtual V3 respawn_point(V3 pos) const { return pos; }
	// Milan is back at the checkpoint after being caught: a level can put him somewhere special.
	virtual void after_restart() {}
	// Extra things in the world (cars arriving, golden boots, confetti), and on screen (a clock).
	virtual void draw_world() {}
	virtual void draw_ui() {}
	// The level's own sound to fill the air (LevelLife.sounds and sound_gap).
	virtual void restore_after_load() {}

	std::string route;   // how Milan got in: shown on the results screen
};

std::unique_ptr<Story> make_story(int level, Game& g);
