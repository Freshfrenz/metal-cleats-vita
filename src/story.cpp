#include "story.h"
#include "audio.h"
#include "game.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

static const float PI_F = 3.14159265f;

static void translate(float* m, V3 t) {
	for (int i = 0; i < 16; i++) m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
	m[12] = t.x; m[13] = t.y; m[14] = t.z;
}

// A small box in the world, lit from above like the rest (for boots and confetti).
static void box(V3 c, V3 h, float r, float g, float b) {
	const float v[8][3] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1}, {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}};
	const int f[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 4, 7, 3}, {1, 2, 6, 5}, {3, 7, 6, 2}, {0, 1, 5, 4}};
	const float shade[6] = {0.8f, 0.8f, 0.7f, 0.9f, 1.0f, 0.5f};
	glBegin(GL_TRIANGLES);
	for (int k = 0; k < 6; k++) {
		glColor4f(std::fmin(r * shade[k], 1), std::fmin(g * shade[k], 1), std::fmin(b * shade[k], 1), 1);
		const int order[6] = {0, 1, 2, 0, 2, 3};
		for (int q : order) { const float* p = v[f[k][q]]; glVertex3f(c.x + p[0] * h.x, c.y + p[1] * h.y, c.z + p[2] * h.z); }
	}
	glEnd();
}

// A queue of things to do after a while: the Godot timers and tweens of the level scripts.
struct Timeline {
	struct Step { float at; std::function<void()> fn; };
	std::vector<Step> steps;
	float t = 0;
	void after(float s, std::function<void()> fn) { steps.push_back({t + s, fn}); }
	void update(float dt) {
		t += dt;
		for (size_t i = 0; i < steps.size();) {
			if (steps[i].at <= t) { auto fn = steps[i].fn; steps.erase(steps.begin() + i); fn(); i = 0; }
			else i++;
		}
	}
	void clear() { steps.clear(); }
};

// ================================================================== level 1: the parking
// Saturday 11:00. In through the barrier behind a car, as Tim de Vries with
// Ingrid's visitor pass, or through the groundsman's side gate.

struct Level1 : Story {
	static constexpr float LANE_X = 4.0f, BARRIER_Z = 12.5f;
	struct Arrival { float at; std::string id; V3 spot; float t = -1; bool parked = false; };
	std::vector<Arrival> arrivals;
	float barrier_hold = 0;
	int leon_walk = -1;
	Timeline later;

	explicit Level1(Game& game) : Story(game) {
		arrivals = {{70.0f, "ArriveLeonal", V3(5.0f, 0, 4.5f)}, {190.0f, "ArriveStaff", V3(7.8f, 0, 4.5f)}, {310.0f, "ArriveVan", V3(2.2f, 0, 4.5f)}};
	}
	const char* title() const override { return "The parking"; }
	const char* when() const override { return "Saturday 11:00"; }
	const char* first_objective() const override { return "through_gate"; }

	void start(bool fresh) override {
		for (Extra& e : g.level.extras) if (e.look.rfind("leonal", 0) == 0) e.hidden = true;
		if (fresh) later.after(1.5f, [this] { g.conversation("l1_intro"); });
	}
	void restore_after_load() override {
		later.clear();
		// Cars that already came are parked.
		for (Arrival& a : arrivals) if (g.level_time > a.at + 10) a.t = 100;
	}

	void update(float dt) override {
		later.update(dt);
		// Cars at the barrier: Leon at about 1:10, staff at 3:10, a van at 5:10.
		for (Arrival& a : arrivals) {
			if (a.t < 0 && g.level_time >= a.at) {
				a.t = 0;
				audio::play_at("whoosh", V3(LANE_X, 0, 26.0f), -8, 40);
				if (a.id == "ArriveLeonal") {
					g.conversation("l1_leonal");
					for (const char* fan : {"Fan1", "Fan2", "Fan3"})
						if (Extra* e = g.extra(fan)) { e->cheer(11.0f); e->face(V3(LANE_X, 0, BARRIER_Z + 2.0f)); }
					audio::play_at("crowd_cheer", V3(LANE_X, 0, BARRIER_Z + 2.0f), -14, 40, 1.25f);
				}
			}
			if (a.t >= 0 && !a.parked) {
				a.t += dt;
				if (a.t > 3.6f && a.t < 3.6f + dt * 1.5f) barrier_hold = 12.0f - 3.6f;
				if (a.t > 3.6f + 1.6f + 1.8f + 2.4f) {
					a.parked = true;
					audio::play_at("door", a.spot, -6, 25);
					// A parked car is something to walk around.
					Box b; b.c = a.spot + V3(0, 0.7f, 0); b.size = V3(1.8f, 1.4f, 4.4f); b.yaw = 0;
					g.level.boxes.push_back(b);
					if (a.id == "ArriveLeonal") {
						for (size_t i = 0; i < g.level.extras.size(); i++)
							if (g.level.extras[i].look.rfind("leonal", 0) == 0) {
								Extra& e = g.level.extras[i];
								e.hidden = false;
								e.pos = a.spot + V3(-1.5f, 0, 0);
								e.go({e.pos, V3(0, 0, -1.3f)}, 1.3f);
								e.index = 1;
								leon_walk = (int)i;
							}
					}
				}
			}
		}
		if (barrier_hold > 0) barrier_hold -= dt;
		if (leon_walk >= 0) {
			Extra& e = g.level.extras[leon_walk];
			if (e.points.empty() || len(e.pos - V3(0, 0, -1.3f)) < 0.2f) { e.hidden = true; leon_walk = -1; }
		}
	}
	bool barrier_lifted() const override { return barrier_hold > 0; }
	// The checkpoint inside the fence sends Milan back to just before the barrier,
	// beside the car lane, so getting in has to be done again.
	V3 respawn_point(V3 pos) const override {
		if (pos.z < BARRIER_Z) return V3(LANE_X - 1.5f, 0, BARRIER_Z + 3.0f);
		return pos;
	}

	// Where an arriving car is now: from the street to the barrier, through, to its spot.
	static bool arrival_pos(const Arrival& a, V3& out) {
		if (a.t < 0) return false;
		V3 p0(LANE_X, 0, 40.0f), p1(LANE_X, 0, BARRIER_Z + 3.4f), p2(LANE_X, 0, 9.0f), p3 = a.spot;
		float t = a.parked ? 1e9f : a.t;
		auto ease_out = [](float x) { return 1 - (1 - x) * (1 - x); };
		auto ease_sine = [](float x) { return 0.5f - 0.5f * std::cos(x * PI_F); };
		if (t < 3.6f) out = p0 + (p1 - p0) * ease_out(t / 3.6f);
		else if (t < 5.2f) out = p1;
		else if (t < 7.0f) out = p1 + (p2 - p1) * ease_sine((t - 5.2f) / 1.8f);
		else if (t < 9.4f) out = p2 + (p3 - p2) * ease_sine((t - 7.0f) / 2.4f);
		else out = p3;
		return true;
	}
	void draw_world() override {
		glEnable(GL_CULL_FACE);
		for (const Arrival& a : arrivals) {
			V3 at;
			if (!arrival_pos(a, at)) continue;
			if (Movable* m = g.level_movable(a.id)) {
				float e[16];
				translate(e, at - m->origin);
				g.level.draw_movable(*m, e);
			}
		}
	}

	void on_ally(const std::string& id) override {
		if (id == "ingrid") g.bram("A VISITOR PASS. You're Tim de Vries now, trial player. Walk through the turnstile like you own it.", "Tim de Vries. Trial player. Got it.");
	}
	void on_item(const std::string& id) override {
		if (id == "trial_letter") g.bram("\"Tim de Vries, trial, 11:15, report to reception.\" Milan. You are Tim now. Ingrid's window.", "I don't even look like a Tim.");
		if (id == "shed_key") g.bram("The groundsman's key! The side gate by his van. Wear his jacket, nobody questions a man with a rake.", "A man with a rake. Understood.");
	}
	void on_gate_opened(const std::string& id) override {
		if (id == "turnstile") route = "ingrid";
		else if (id == "side_gate") route = "side_gate";
	}
	void on_gate_refused(const std::string& id) override {
		if (id == "turnstile") g.show_toast("Bram: \"Visitors only. You need a pass from Ingrid's window.\"");
		else if (id == "side_gate") g.show_toast("Bram: \"Locked. The groundsman must have a key somewhere.\"");
	}
	void on_trigger(const std::string& id) override {
		if (id == "inside_fence") {
			if (route.empty()) route = "barrier";
			if (!g.completed("through_gate")) {
				g.complete("through_gate");
				g.activate("enter_building");
				g.flags.insert("l1_route_" + route);
				g.conversation("l1_inside");
			}
		} else if (id == "front_door") {
			g.complete("through_gate");
			g.complete("enter_building");
			g.bram("You're IN. Inside the training complex. I'm genuinely shaking.", "Breathe, Bram.");
			g.complete_level();
		}
	}
};

// ================================================================== level 2: the training complex
// Saturday 13:00. Seven rooms around one corridor. Into the first team's
// dressing room with Joop's staff card, as Ria's cleaner, or unseen through
// the physio room; read the tactics board; out through the back door.

struct Level2 : Story {
	Timeline later;
	explicit Level2(Game& game) : Story(game) {}
	const char* title() const override { return "The training complex"; }
	const char* when() const override { return "Saturday 13:00"; }
	const char* first_objective() const override { return "find_dressing_room"; }

	void start(bool fresh) override {
		if (!fresh) return;
		later.after(1.5f, [this] { g.conversation("l2_intro"); });
		if (g.is_ally("ingrid"))
			later.after(9.0f, [this] { g.say("Ingrid", "Tim, love, I told the hall you're expected. Nobody will ask questions at the front. Good luck with the trial!"); });
	}
	void restore_after_load() override { later.clear(); }
	void update(float dt) override { later.update(dt); }

	void on_ally(const std::string& id) override {
		if (id == "joop") g.bram("A STAFF CARD. The kit man just handed you the keys to the kingdom. Dressing room door, go!", "On my way.");
		if (id == "ria") g.bram("The cleaning cupboard key. Overall on, mop face on. Nobody ever looks at the cleaner.", "Mop face. Sure.");
	}
	void on_item(const std::string& id) override {
		if (id == "laundry_bag") g.bram("First team socks. Somebody is missing those. The kit man lives in the store room, far end of the corridor.", "They smell like the first team too.");
		if (id == "wet_sign") g.bram("A wet floor sign. The lady with the mop in the hall will want that back.", "On it.");
	}
	void on_gate_opened(const std::string& id) override {
		if (id == "dressing_door" && route.empty()) route = "card";
	}
	void on_gate_refused(const std::string& id) override {
		if (id == "dressing_door") g.show_toast("Bram: \"Card lock. Staff only. Somebody here must owe you a favour.\"");
		else if (id == "cupboard_door") g.show_toast("Bram: \"Locked. Cleaning cupboard, says the sign.\"");
	}
	void on_trigger(const std::string& id) override {
		if (id == "dressing_room") {
			if (route.empty()) route = g.p.disguise == "cleaner" ? "cleaner" : "sneak";
			if (!g.completed("find_dressing_room")) {
				g.complete("find_dressing_room");
				g.activate("read_board");
				g.flags.insert("l2_route_" + route);
				g.conversation("l2_dressing");
			}
		} else if (id == "front_door") {
			// Not in the first seconds: Milan starts right inside this door.
			if (g.level_time > 6.0f) g.show_toast("Bram: \"You only just got IN. The dressing room is the other way.\"");
		} else if (id == "back_door") {
			if (g.completed("read_board")) {
				g.complete("leave");
				g.bram("18:30, players' entrance. We have five hours. WE. I mean you. I'm on the sofa.", "Stay on the sofa. I've got this.");
				g.complete_level();
			} else g.show_toast("Bram: \"Not yet! We still don't know where the players went.\"");
		}
	}
	void on_note(const std::string& id) override {
		if (id == "l2_board") {
			g.complete("find_dressing_room");
			g.complete("read_board");
			g.activate("leave");
			g.flags.insert("knows_arrival_time");
			g.conversation("l2_board");
		}
	}
};

// ================================================================== level 3: the stadium
// Saturday 18:45. Inside through a turnstile with Cor's ticket, or through the
// service yard in a steward's vest or unseen; then to the players' entrance,
// through the press gate with Lotte's pass, or past the stewards.

struct Level3 : Story {
	Timeline later;
	bool vest_said = false;
	explicit Level3(Game& game) : Story(game) {}
	const char* title() const override { return "The stadium"; }
	const char* when() const override { return "Saturday 18:45"; }
	const char* first_objective() const override { return "get_inside"; }

	void start(bool fresh) override {
		if (fresh) later.after(1.5f, [this] { g.conversation("l3_intro"); });
	}
	void restore_after_load() override { later.clear(); }
	void update(float dt) override { later.update(dt); }

	void on_disguise(const std::string& id) override {
		if (id == "steward" && !vest_said) {
			vest_said = true;
			g.bram("A STEWARD. You are now the least noticed person in the stadium. Service door, east side. Walk slowly, look bored.", "Bored is my natural face.");
		}
	}
	void on_ally(const std::string& id) override {
		if (id == "cor") g.bram("A real ticket! Block C! Milan, you could just... watch the match. No. NO. Autograph first.", "Autograph first.");
		if (id == "lotte") g.bram("PRESS. You're press. Ask Leon a question! No, don't. Just get to that door.", "No questions. Got it.");
	}
	void on_item(const std::string& id) override {
		if (id == "lucky_scarf") g.bram("That scarf is older than both of us together. Somebody on this square is having a terrible evening without it.", "The old man by the turnstiles.");
		if (id == "lens_cap") g.bram("A lens cap. Photographers are inside, with the press. Keep it, it might buy you something.", "Keeping it.");
	}
	void on_gate_refused(const std::string& id) override {
		if (id.rfind("turnstile", 0) == 0) g.show_toast("Bram: \"No ticket, no click. Somebody here has one to spare. Or find another door.\"");
		else if (id == "press_gate") g.show_toast("Bram: \"Press only. You are many things, Milan. Press is not one of them. Yet.\"");
	}
	void on_gate_opened(const std::string& id) override {
		if (!route.empty()) return;
		if (id.rfind("turnstile", 0) == 0) route = "ticket";
		else if (id == "service_door") route = g.p.disguise == "steward" ? "steward" : "sneak";
	}
	void on_trigger(const std::string& id) override {
		if (id == "inside_stadium") {
			if (!g.completed("get_inside")) {
				if (route.empty()) route = "sneak";
				g.complete("get_inside");
				g.activate("reach_entrance");
				g.flags.insert("l3_route_" + route);
				g.conversation("l3_inside");
			}
		} else if (id == "players_entrance") {
			if (g.completed("get_inside") && !g.completed("reach_entrance")) {
				g.complete("reach_entrance");
				g.bram("THE PLAYERS' ENTRANCE. Milan. MILAN. Kick off is at 20:30. He walks through that tunnel. Be there.", "I'm going in.");
				g.complete_level();
			}
		}
	}
};

// ================================================================== level 4: kick off
// Saturday 20:10 to 20:30, the finale. Out of the locker behind the kit man's
// back; to Leon pacing the tunnel in his socks, unseen or as Dommie the Lion;
// hand over the golden boots and walk out with him.

struct Level4 : Story {
	Timeline later;
	int minutes = 10;
	bool walking_out = false, done = false, tv_said = false, mascot_said = false, joop_said = false;
	// The golden boots during the handover: where they are and how big.
	bool boots = false;
	V3 boots_at;
	float boots_scale = 0;
	struct Move { V3 from, to; float lift = 0, t = -1, dur = 0.3f; bool bounce = false; };
	std::vector<Move> boot_moves;
	// Confetti in the finale.
	struct Bit { V3 p, v; float spin; float r, g, b; };
	std::vector<Bit> confetti;

	explicit Level4(Game& game) : Story(game) {}
	const char* title() const override { return "Kick off"; }
	const char* when() const override { return "Saturday 20:30"; }
	const char* first_objective() const override { return "leave_dressing"; }

	void clock(int m) {
		if (m > minutes) { minutes = m; audio::play("click", -12); }
	}

	void start(bool fresh) override {
		if (fresh && !std::getenv("MC_START")) start_in_locker();
	}
	void restore_after_load() override {
		later.clear();
		int cp = g.checkpoint_index();
		// Back from a checkpoint the clock picks up where that was.
		if (cp == 2) minutes = 26;
		else if (cp == 1 || g.completed("leave_dressing")) minutes = 15;
		// The team has long gone to the tunnel.
		for (const char* who : {"Trainer", "Player0", "Player1", "Player2", "Player3"})
			if (Extra* e = g.extra(who)) e->hidden = true;
	}

	// Caught before the corridor checkpoint: back inside the locker, out of the guard's sight,
	// instead of standing in the dressing room in front of him.
	void after_restart() override {
		if (g.checkpoint_index() <= 0 && !std::getenv("MC_START")) into_locker();
	}

	// The level opens inside the locker: the team talk, then everybody leaves.
	void into_locker() {
		for (size_t i = 0; i < g.level.objects.size(); i++)
			if (g.level.objects[i].name == "LockerStart") g.hide_in((int)i);
	}
	void start_in_locker() {
		into_locker();
		g.say("Trainer", "Right. Sporting Zuiderkade. They're big, they're slow, and they hate it when you smile. Where is Leon?");
		later.after(5.0f, [this] {
			g.say("Trainer", "In the tunnel, in his SOCKS? Without the golden boots he won't play? ... Everybody out. Line up. I'll talk to him.");
			const char* team[] = {"Trainer", "Player0", "Player1", "Player2", "Player3"};
			for (int n = 0; n < 5; n++) {
				later.after(0.7f * (n + 1), [this, n, team] {
					Extra* e = g.extra(team[n]);
					if (!e) return;
					e->go({V3(-17.1f, 0, -2.6f), V3(-17.1f, 0, -6.0f), V3(-2.5f + n * 0.9f, 0, -6.6f), V3(0, 0, -9.0f), V3(2.6f - n * 0.2f, 0, -12.0f - n * 1.3f)}, 1.9f);
				});
			}
			later.after(0.7f * 5 + 4.0f, [this] { g.conversation("l4_intro"); });
		});
	}

	void update(float dt) override {
		later.update(dt);
		for (Move& m : boot_moves) {
			if (m.t < 0) continue;
			m.t += dt;
			float k = std::fmin(m.t / m.dur, 1.0f);
			float e = m.bounce ? 1 - std::fabs(std::cos(k * PI_F * 1.5f)) * (1 - k) : 0.5f - 0.5f * std::cos(k * PI_F);
			boots_at = m.from + (m.to - m.from) * e + V3(0, std::sin(k * PI_F) * m.lift, 0);
			if (k >= 1) m.t = -1;
		}
		if (boots && boots_scale < 1) boots_scale = std::fmin(boots_scale + dt / 0.25f, 1.0f);
		for (Bit& b : confetti) {
			b.v.y -= 1.6f * dt * 0.3f;
			b.v.x += 0.4f * dt * 0.3f;
			b.p = b.p + b.v * dt;
			b.spin += dt * 4;
			if (b.p.y < 0.05f) { b.p.y = 6.0f; b.p.x = -12 + (std::rand() % 2400) / 100.0f; }
		}
	}

	void on_disguise(const std::string& id) override {
		if (id != "mascot") return;
		route = "mascot";
		clock(20);
		if (!mascot_said) {
			mascot_said = true;
			g.bram("You're DOMMIE THE LION. Nobody stops the lion. You can't run, you can't sneak, you can't hide. You don't need to. WALK.", "It's very hot in here.");
		}
	}
	void on_item(const std::string& id) override {
		if (id == "kit_key") {
			clock(18);
			g.bram("The kit room key. You know what lives in the kit room on match day? A lion, Milan. A two metre lion.", "You want me to be the lion.");
		}
	}
	void on_gate_refused(const std::string& id) override {
		if (id != "kit_door") return;
		if (g.is_ally("joop") && !joop_said) {
			joop_said = true;
			g.say("Joop", "The sock hero! What are you doing down... no. Don't tell me. I saw nothing. The kit room's open, lad.");
			if (Object* o = g.object("KitDoor")) o->props["unlocked"] = "true";
		} else g.show_toast("Bram: \"Kit room. Locked. The physio always has a spare key on her desk.\"");
	}
	void on_trigger(const std::string& id) override {
		if (id == "left_dressing") {
			if (!g.completed("leave_dressing")) {
				g.complete("leave_dressing");
				g.activate("find_leonal");
				clock(15);
				g.bram("You're in the catacombs of the Domstad Arena. Fifteen minutes. Tunnel is halfway down, on the left. Mind the TV crew at the far end.", "Left. Got it.");
			}
		} else if (id == "tunnel") {
			if (!done) { clock(26); g.bram("That's him. THAT'S HIM. In his socks. Four minutes, Milan.", "I see him."); }
		} else if (id == "tv_caught") {
			if (!tv_said) { tv_said = true; g.bram("MILAN. YOU ARE ON TELEVISION. Mum just said \"isn't that Milan?\" I said no. MOVE.", "Tell her it's not me."); }
		} else if (id == "tv_mascot") {
			g.flags.insert("l4_on_air_as_lion");
			g.bram("The lion is on TV. The lion is waving. The lion is YOU. This is the best day of my life.", "Don't record this.");
		} else if (id == "handover") {
			handover();
		} else if (id == "pitch") {
			if (walking_out && !g.completed("walk_out")) finale();
			else if (!done) {
				g.show_toast("Bram: \"That's the PITCH. Twenty thousand people can see you. Not without Leon!\"");
				g.report_sighting(g.p.pos);
			}
		}
	}

	// The boots change hands: Milan holds them out, Leon takes them, puts them
	// on and cannot believe his luck. Then the cap, then out they go.
	void handover() {
		if (done) return;
		done = true;
		if (route.empty()) route = "sneak";
		g.flags.insert("l4_route_" + route);
		g.complete("find_leonal");
		g.activate("walk_out");
		clock(29);
		g.befriend_guards("He's with Leon?!");
		if (!g.p.disguise.empty()) { g.p.disguise.clear(); g.p.look = "teen_hoodie_hair_buzzed_n_8c6140"; }
		Extra* leon = g.extra("LeonalPacing");
		g.p.mode = Player::DISABLED;
		g.p.vel = V3();
		if (!leon) { after_handover(); return; }
		leon->points.clear();
		// Face each other, an arm's length apart.
		V3 to = leon->pos - g.p.pos;
		to.y = 0;
		float d = len(to);
		V3 dir = d > 0.05f ? to * (1.0f / d) : V3(-1, 0, 0);
		if (d < 0.9f || d > 1.6f) g.p.pos = leon->pos - dir * 1.25f;
		g.p.yaw = std::atan2(-dir.x, -dir.z);
		leon->face(g.p.pos);
		later.after(0.5f, [this, leon, dir] {
			// The golden boots come out of the bag.
			boots = true;
			boots_scale = 0;
			boots_at = g.p.pos + V3(0, 1.05f, 0) + dir * 0.35f;
			audio::play("whoosh", -8);
		});
		later.after(1.4f, [this, leon, dir] {
			g.say("Leon", "My boots. MY BOOTS. Where did you... the doorstep. The paper boy!");
			V3 his = leon->pos + V3(0, 1.1f, 0) - dir * 0.3f;
			Move m; m.from = boots_at; m.to = his; m.lift = 0.35f; m.t = 0; m.dur = 0.6f;
			boot_moves = {m};
			leon->play("Interact");
		});
		later.after(2.7f, [this, leon] {
			// On they go: down to his feet.
			Move m; m.from = boots_at; m.to = leon->pos + V3(0, 0.07f, 0); m.t = 0; m.dur = 0.45f; m.bounce = true;
			boot_moves = {m};
			leon->play("Interact", 0.2f);
		});
		later.after(3.3f, [this, leon] {
			// From here the boots are part of his sprite, so they walk with him.
			boots = false;
			g.flags.insert("boots_given");
			leon->look = "leonal_gold_hair_long_b_1f140f";
			audio::play("pickup", 0);
		});
		later.after(3.7f, [this, leon] {
			// And he is the happiest man in Domstad.
			leon->cheer(2.6f);
			audio::play("crowd_cheer", -6);
			for (int i = 0; i < 5; i++)
				if (Extra* kid = g.extra("Escort" + std::to_string(i))) { kid->cheer(2.6f); kid->face(leon->pos); }
			g.say("Leon", "THEY FIT! They still fit! Give me that cap, kid. Somebody get me a pen!");
		});
		later.after(6.5f, [this] { after_handover(); });
	}

	// The cap is signed; the way to the pitch is theirs.
	void after_handover() {
		Extra* leon = g.extra("LeonalPacing");
		if (leon) leon->play("Interact");
		g.items.insert("signed_cap");
		g.item_names["signed_cap"] = "a cap, signed by Leon Goldsmit";
		audio::play("pickup", -2);
		g.show_toast("LEON SIGNED YOUR CAP", 1.5f);
		later.after(1.6f, [this, leon] {
			g.say("Leon", "The place next to me is empty. You're walking out with me. Come on!");
			g.p.mode = Player::FREE;
			walking_out = true;
			if (leon) leon->go({V3(-1.0f, 0, -18.6f), V3(-0.6f, 0, -21.0f), V3(-0.6f, 0, -24.4f)}, 2.0f);
		});
	}

	// Into the light: the stadium goes off, confetti, Bram on the sofa.
	void finale() {
		g.complete("walk_out");
		clock(30);
		audio::play("crowd_cheer", 0);
		audio::play("whistle", -6);
		const float cols[3][3] = {{0.9f, 0.1f, 0.13f}, {1, 1, 1}, {1.0f, 0.8f, 0.25f}};
		confetti.clear();
		for (int i = 0; i < 140; i++) {
			Bit b;
			b.p = V3(-12 + (std::rand() % 2400) / 100.0f, 1 + (std::rand() % 500) / 100.0f, -23.0f + (std::rand() % 600) / 100.0f - 3);
			b.v = V3(0, -0.3f - (std::rand() % 50) / 100.0f, 0);
			b.spin = (std::rand() % 628) / 100.0f;
			const float* c = cols[i % 3];
			b.r = c[0]; b.g = c[1]; b.b = c[2];
			confetti.push_back(b);
		}
		g.bram("YOU'RE ON THE PITCH. WITH LEON. IN HIS BOOTS. I'm crying. Mum is crying. The neighbours are at the window. Milan. You did it.", "Best. Saturday. Ever.");
		later.after(4.0f, [this] { g.complete_level(); });
	}

	void draw_world() override {
		glDisable(GL_TEXTURE_2D);
		glEnable(GL_CULL_FACE);
		if (boots && boots_scale > 0) {
			float k = boots_scale;
			for (float side : {-1.0f, 1.0f}) {
				V3 c = boots_at + V3(side * 0.1f * k, 0, 0);
				box(c, V3(0.06f * k, 0.05f * k, 0.15f * k), 1.0f, 0.8f, 0.22f);
				box(c + V3(0, 0.1f * k, 0.07f * k), V3(0.055f * k, 0.06f * k, 0.065f * k), 1.0f, 0.85f, 0.3f);
			}
		}
		if (!confetti.empty()) {
			glDisable(GL_CULL_FACE);
			glBegin(GL_TRIANGLES);
			for (const Bit& b : confetti) {
				float s = 0.06f, c = std::cos(b.spin) * s, sn = 0.09f;
				glColor4f(b.r, b.g, b.b, 1);
				glVertex3f(b.p.x - c, b.p.y, b.p.z + c); glVertex3f(b.p.x + c, b.p.y, b.p.z - c); glVertex3f(b.p.x + c, b.p.y + sn, b.p.z - c);
				glVertex3f(b.p.x - c, b.p.y, b.p.z + c); glVertex3f(b.p.x + c, b.p.y + sn, b.p.z - c); glVertex3f(b.p.x - c, b.p.y + sn, b.p.z + c);
			}
			glEnd();
		}
		glColor4f(1, 1, 1, 1);
	}

	// The match clock, top right: it only moves on with the story.
	void draw_ui() override {
		char buf[16];
		std::snprintf(buf, sizeof(buf), "20:%02d", minutes);
		float w = gfx::text_width(buf, 2.6f);
		gfx::rect(plat::W - w - 40, 40, w + 24, 36, 0x101620dd);
		gfx::text(plat::W - w - 28, 48, buf, 2.6f, 0xf2c94cff);
	}
};

std::unique_ptr<Story> make_story(int level, Game& g) {
	switch (level) {
		case 2: return std::unique_ptr<Story>(new Level2(g));
		case 3: return std::unique_ptr<Story>(new Level3(g));
		case 4: return std::unique_ptr<Story>(new Level4(g));
		default: return std::unique_ptr<Story>(new Level1(g));
	}
}
