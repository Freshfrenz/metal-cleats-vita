// Settings and the save file: plain "key=value" lines, so a save can be read
// (and fixed) by hand. On the Vita it lives in ux0:data/MetalCleats/.
#pragma once
#include <map>
#include <string>

struct Settings {
	bool relaxed = false;     // Relaxed: guards see less far and get suspicious slower
	bool show_fps = false;    // frame counter, off unless switched on in Options
	int music = 8, sound = 10;  // volume steps 0..10, as the original sliders (music 0.8)
};

struct SaveFile {
	std::map<std::string, std::string> v;
	bool load();
	bool save() const;
	bool has(const std::string& k) const { return v.count(k) > 0; }
	std::string get(const std::string& k, const std::string& def = "") const;
	void set(const std::string& k, const std::string& val) { v[k] = val; }
	void erase_prefix(const std::string& prefix);
};

extern Settings g_settings;
extern SaveFile g_save;
// A file next to the save (ux0:data/MetalCleats/<name> on the Vita), e.g. the photos.
std::string save_file(const std::string& name);
void load_settings();
void store_settings();
