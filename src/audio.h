#pragma once
// Sound, as the original AudioDirector does it.
//   Music: one club theme, three layers in sync (base, tension, alert) that fade, never switch.
//   Ambience: a quiet bed under the level.
//   Effects: by name (data/audio/<name>.ogg), flat or placed in the world around Milan.
// Mixed by hand at 48 kHz stereo: SDL on the PC, sceAudioOut on the Vita.
#include <string>
#include "mathx.h"

namespace audio {

bool init();
void shutdown();

// Volumes 0..1, as the Music and Sound sliders.
void set_volumes(float music, float sfx);

// Effects. pitch_spread: random +/- around 1.
void play(const std::string& name, float db = 0, float pitch_spread = 0.05f);
// In the world: louder close by, gone past max_distance, duller behind a wall.
void play_at(const std::string& name, V3 pos, float db = 0, float max_distance = 18, float pitch = 1, bool blocked = false);

// Decode a sound now (at a level load) so its first play does not stall a frame.
void preload(const std::string& name);

// Where Milan's ears are, and which way is right on screen.
void set_listener(V3 ears, V3 right);

// The level arrangement (1..4); 0 stops music and ambience.
void set_level_music(int arrangement);
// Target volume per layer in dB (-60 = silent); update() fades towards them.
void set_layers(float base_db, float tension_db, float alert_db);
// The plain club theme under the comic intro.
void intro_music(bool on);
void update(float dt);

}
