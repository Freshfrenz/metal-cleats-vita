// The game itself: Milan, the guards, everything he can use, the story of
// the level and what is on screen. main.cpp only runs the loop.
#pragma once
#include "gfx.h"
#include "guards.h"
#include "level.h"
#include "plat.h"
#include "world.h"
#include "save.h"
#include "story.h"
#include <memory>
#include <map>
#include <set>
#include <string>
#include <vector>

struct Texts {
	struct Note { std::string title, body; };
	struct Conv { std::string title; std::vector<std::pair<std::string, std::string>> lines; };
	std::map<std::string, Note> notes;
	std::map<std::string, std::string> objectives;
	std::map<std::string, Conv> convs;
	std::vector<std::string> quips;
	void load(const std::string& path);
};

struct Message { std::string who, text; float time = 0; };

struct Player {
	enum Mode { FREE, HIDDEN, DISABLED };
	Mode mode = FREE;
	V3 pos, vel;
	float yaw = 0, anim = 0;
	bool sneaking = false;
	std::string clip = "Idle";
	std::string disguise, look = "teen_hoodie_hair_buzzed_n_8c6140";
	int hide_spot = -1;
};

struct Thrown { V3 from, to; float t = 0, dur = 0.6f; bool active = false; };

struct Game {
	enum Mode { PLAY, CAUGHT, PAUSED, READING, DONE, PHONE };

	int level_no = 1;
	std::unique_ptr<Story> story;
	Level level;
	Nav nav;
	Texts texts;
	std::map<std::string, gfx::SpriteSheet> sheets;
	std::vector<Guard> guards;
	Alert alert;
	Player p;
	std::set<std::string> items, allies, flags;
	std::set<std::string> lasting_allies;              // friends made in earlier levels (Ingrid, Joop)
	std::map<std::string, std::string> item_names;     // for the bag on the phone
	std::vector<std::string> objectives_active, objectives_done;
	std::vector<Message> messages;   // still to show
	std::vector<Message> history;    // the whole thread, for the phone
	std::vector<std::string> notes_read;
	int phone_tab = 0, phone_sel = 0;
	bool want_title = false, read_from_phone = false;
	struct Surface { float x, z, w, d; std::string kind; };
	std::vector<Surface> surfaces;      // floors, for the footsteps
	float step_timer = 0, life_sound_timer = 3;
	std::string last_life_sound;
	std::string surface_at(V3 at) const;
	bool sound_blocked(V3 at) const;
	void update_sound(float dt, float speed);
	Thrown can;

	Mode mode = PLAY;
	float mode_time = 0, level_time = 0, toast_time = 0, noise_time = 0, fence_time = -1;
	V3 climb_dir;   // towards the fence, flat
	float climb_gap = 0.25f;   // how far he steps in to reach the mesh
	std::string toast, reading_title, reading_body, caught_quip;
	int menu = 0, last_cp = -1, times_caught = 0, alarms_total = 0;
	V3 respawn;
	int focus_obj = -1;
	std::string prompt;
	float haze[3] = {0.80f, 0.85f, 0.91f};
	// Level 3: as evening falls the lamps on the square come on one by one (Dusk).
	struct Lamp { V3 pos; float r, g, b, energy, reach; float glow = 0, lit_at = -1; };
	std::vector<Lamp> lamps;
	// The level's own lamps (OmniLight3D in Godot, tools/export_lights.py): no real light on the
	// Vita, but a glowing pool on the floor, a halo and the colour of the air round them.
	struct RoomLight { V3 pos; float r, g, b, energy, range; int room = -1; };
	std::vector<RoomLight> room_lights;
	// Sunlight falling in through a high window (levelN.env "shaft"): four corners,
	// the top two at the window, drawn as soft light fading towards the floor.
	struct Shaft { V3 c[4]; float phase = 0; };
	std::vector<Shaft> shafts;
	void draw_shafts();
	float night = 0;                       // 0 by day, towards 1 at night (from the fog colour)
	float mood[3] = {1, 1, 1};             // the tint of where Milan is, eased
	unsigned cloud_tex = 0;
	float cloud_time = 0;
	void update_mood(float dt);
	void draw_room_lights();
	void draw_clouds();
	void draw_mood();
	int room_at(V3 at) const;

	// Shadows (atmos.cpp): the sun from the Godot level; characters cast their own
	// picture flat on the ground, objects a shape worked out once from their boxes.
	V3 sun_dir = V3(0.5f, 0.7f, 0.3f);
	float sun_energy = 1.5f;
	V3 shadow_off() const;                 // ground offset per metre of height
	float shadow_alpha() const;
	// The object shadows baked into one ground texture over the level (no overlaps,
	// soft edges), laid on the ground like the clouds.
	unsigned shadow_tex = 0;
	float shadow_x0 = 0, shadow_z0 = 0, shadow_w = 1, shadow_d = 1;
	std::vector<Rect> ground_cells() const;
	// The photo of the level (levelN.photo, photo.cpp): L takes it, but only unseen.
	struct PhotoSpot { std::string id, title, person, bram, reply; V3 pos; float reach = 5; };
	std::vector<PhotoSpot> photo_spots;
	int photo_near = -1, pose_spot = -1;
	float pose_t = -1, flash_t = 0, polaroid_t = 0, photo_msg_t = -1;
	bool want_capture = false, photo_this_run = false;
	std::string polaroid_title;
	struct Shot { unsigned tex = 0; int w = 0, h = 0; bool tried = false; };
	Shot album[5];
	void load_photos(const std::string& base);
	void update_photo(float dt, const plat::Input& in);
	void capture_photo();
	void draw_photo_ui();
	void draw_gallery(float x, float y, float w, float bottom);
	Shot& shot(int lv);
	// Radios (levelN.radio, radio.cpp): on with X, a guard comes to turn it off.
	struct Radio { int obj = -1; V3 model; float yaw = 0; bool on = false; int seg = 0; float seg_left = 0, noise_left = 0; };
	std::vector<Radio> radios;
	void load_radios(const std::string& base);
	Radio* radio_of(int obj);
	void toggle_radio(Radio& r);
	void update_radios(float dt);
	void draw_radios();
	// Doorways into the stand (levelN.decor): only to look at.
	struct Opening { V3 pos; float w = 2, h = 2, yaw = 0; };
	std::vector<Opening> openings;
	void draw_openings();
	void build_shadows();
	void draw_object_shadows();

	// Small life: leaves, dust in the lamp light, camera flashes, birds.
	struct Bit { V3 p, v; float life = 0, spin = 0, size = 0.1f; float r, g, b; int kind = 0; };
	std::vector<Bit> bits;
	std::vector<std::pair<V3, V3>> stands;  // the boxes round the hopping fans, for flashes
	float flash_wait = 0, bits_wait = 0;
	struct Bird { V3 p, v, home; float yaw = 0, flap = 0, hop = 0; };
	struct Flock { V3 home; std::vector<Bird> birds; int state = 0; float t = 0; };
	std::vector<Flock> flocks;
	void build_life();
	void update_life(float dt);
	void draw_life();
	float dusk_start = 25, dusk_spread = 5;
	void update_lamps(float dt);
	void draw_lamps();
	float cam_distance = 26.0f;
	float crowd_time = 0;
	// A television crew per tv_crew object: the camera pans, whoever walks through the picture is on air.
	struct Tv { float t = 0, pan = 0, seen = 0, quiet = 0; bool on_air = false; };
	std::map<int, Tv> tv;

	// Snapshot of the checkpoint: what Milan had and did by then.
	struct Snapshot { std::set<std::string> items, allies, flags; std::vector<std::string> active, done; std::string disguise, look, route; std::vector<bool> gone, fired, unlocked; };
	Snapshot snap;

	// Camera.
	V3 cam_focus, cam_dir;
	float cam_yaw = 0;
	M4 proj, view, vp;
	int drawn = 0;

	bool init();
	bool load_level(int n);
	// The start of a level (a new game is level 1), or back to the saved checkpoint.
	void new_game(int level = 1);
	bool continue_saved();
	bool unlocked(int level) const;
	void update(const plat::Input& in, float dt);
	void draw(bool ui = true);
	// The title screen: the level carries on behind the menu, nobody sees Milan.
	void idle(float dt);
	gfx::SpriteSheet& sheet(const std::string& look);

	// For the stories.
	void say(const std::string& who, const std::string& text);
	void bram(const std::string& text, const std::string& reply = "");
	void conversation(const std::string& id);
	void activate(const std::string& obj);
	void complete(const std::string& obj);
	bool completed(const std::string& obj) const;
	bool is_ally(const std::string& id) const { return allies.count(id) || lasting_allies.count(id); }
	void show_toast(const std::string& text, float seconds = 3.0f) { toast = text; toast_time = seconds; }
	void report_sighting(V3 at);
	Extra* extra(const std::string& name);
	Object* object(const std::string& name);
	void befriend_guards(const std::string& line);
	void complete_level();
	int checkpoint_index() const { return last_cp; }
	std::string checkpoint_name() const;
	Movable* level_movable(const std::string& id) { return level.movable(id); }
	void hide_in(int object_index);

private:
	void restart();
	void take_snapshot();
	void write_save();
	void update_phone(const plat::Input& in);
	void draw_phone();
	void caught(const char* why);
	bool zone_allowed(V3 at) const;
	int zone_status(V3 at) const;   // 0 public, 1 allowed, 2 restricted
	bool gate_allows(const Object& o) const;
	void update_objects(float dt);
	void update_tv(float dt);
	void draw_crowds();
	// Every character goes through here: drawn, or (shadow_pass) laid down as a shadow.
	bool shadow_pass = false;
	V3 shadow_now;
	float shadow_a = 0;
	void put_sprite(gfx::SpriteSheet& sh, const gfx::Billboard& b, float ground_y);
	void draw_people(bool ui, gfx::Billboard& player_bb, bool& player_drawn);
	gfx::Billboard guard_billboard(const Guard& g);
	void draw_tv();
	V3 crowd_pos(const CrowdMember& m, bool& walking, float& yaw) const;
	bool crowd_covers(V3 at) const;
	void interact(int i);
	std::string prompt_for(const Object& o) const;
	bool can_use(const Object& o) const;
	void noise(V3 at, float radius);
	void collide_dynamic(V3& pos, float radius) const;
	void draw_objects();
	void draw_ui();
};
