#include "save.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#ifdef __vita__
#include <psp2/io/stat.h>
#endif

Settings g_settings;
SaveFile g_save;

static std::string path() {
#ifdef __vita__
	sceIoMkdir("ux0:data/MetalCleats", 0777);
	return "ux0:data/MetalCleats/save.txt";
#else
	const char* p = std::getenv("MC_SAVE");
	return p ? p : "save.txt";
#endif
}

std::string save_file(const std::string& name) {
	std::string p = path();
	size_t slash = p.find_last_of("/\\");
	return slash == std::string::npos ? name : p.substr(0, slash + 1) + name;
}

bool SaveFile::load() {
	v.clear();
	std::ifstream f(path());
	if (!f) return false;
	std::string line;
	while (std::getline(f, line)) {
		size_t eq = line.find('=');
		if (eq != std::string::npos) v[line.substr(0, eq)] = line.substr(eq + 1);
	}
	return true;
}

bool SaveFile::save() const {
	// Write next to it first, then swap: a crash never leaves half a save.
	std::string p = path(), tmp = p + ".tmp";
	{
		std::ofstream f(tmp, std::ios::trunc);
		if (!f) return false;
		for (auto& kv : v) f << kv.first << "=" << kv.second << "\n";
	}
	std::remove(p.c_str());
	return std::rename(tmp.c_str(), p.c_str()) == 0;
}

std::string SaveFile::get(const std::string& k, const std::string& def) const {
	auto it = v.find(k);
	return it == v.end() ? def : it->second;
}

void SaveFile::erase_prefix(const std::string& prefix) {
	for (auto it = v.begin(); it != v.end();) it = it->first.rfind(prefix, 0) == 0 ? v.erase(it) : std::next(it);
}

void load_settings() {
	g_save.load();
	g_settings.relaxed = g_save.get("opt_relaxed", "0") == "1";
	g_settings.show_fps = g_save.get("opt_fps", "0") == "1";
	g_settings.music = std::atoi(g_save.get("opt_music", "8").c_str());
	g_settings.sound = std::atoi(g_save.get("opt_sound", "10").c_str());
}

void store_settings() {
	g_save.set("opt_relaxed", g_settings.relaxed ? "1" : "0");
	g_save.set("opt_fps", g_settings.show_fps ? "1" : "0");
	g_save.set("opt_music", std::to_string(g_settings.music));
	g_save.set("opt_sound", std::to_string(g_settings.sound));
	g_save.save();
}
