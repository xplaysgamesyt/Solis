#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace ultra {
constexpr unsigned MAX_FILES = 256;
enum class Page { Home, Games, Media, Settings };
enum class Media { Movies, Music, Photos };
struct Entry {
    std::string name, detail, path;
    std::uint64_t size = 0;
    std::uint64_t titleId = 0;
    unsigned mediaType = 0;
    std::vector<std::uint16_t> icon;
};
struct ScanResult {
    std::vector<Entry> entries;
    bool available = false;
    bool capped = false;
};
std::string extension(std::string path);
std::string formatSize(std::uint64_t bytes);
std::string uiText(const std::string& value, std::size_t limit = 100);
ScanResult scanFiles(const std::string& directory, const std::vector<std::string>& extensions, unsigned depth = 1);
void sortEntries(std::vector<Entry>& entries);
bool loadLightTheme(const std::string& path);
bool saveLightTheme(const std::string& path, bool light);
// Finite, time-based easing for an animated menu position.
struct Motion {
    float value = 0, target = 0, start = 0, elapsed = 140;
    static constexpr float DurationMs = 140.0f;
    void snap(float position);
    void retarget(float position);
    bool advance(float milliseconds);
};
struct Cursor {
    int selected = 0;
    int first = 0;
    void clamp(int count, int visible);
    void move(int delta, int count, int visible);
    void select(int index, int count, int visible);
};
struct WavInfo {
    std::uint32_t rate = 0, bytes = 0, offset = 0;
    std::uint16_t channels = 0, bits = 0;
    std::uint32_t frames() const { return channels ? bytes / (channels * 2u) : 0; }
};
// Reads RIFF/WAVE PCM16 metadata; leaves file positioned at data on success.
bool readWavInfo(std::FILE* file, WavInfo& info, std::string& error);
}
