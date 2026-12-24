#include "ultra_core.hpp"
#include <algorithm>
#include <cctype>
#include <climits>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>

namespace ultra {
static std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string extension(std::string path) {
    auto dot = path.find_last_of('.');
    auto slash = path.find_last_of('/');
    return (dot == std::string::npos || (slash != std::string::npos && dot < slash)) ? "" : lower(path.substr(dot));
}
std::string formatSize(std::uint64_t n) {
    char buf[40];
    if (n >= 1024ull * 1024 * 1024) std::snprintf(buf, sizeof buf, "%.1f GiB", static_cast<double>(n) / (1024.0*1024*1024));
    else if (n >= 1024ull * 1024) std::snprintf(buf, sizeof buf, "%.1f MiB", static_cast<double>(n) / (1024.0*1024));
    else if (n >= 1024) std::snprintf(buf, sizeof buf, "%.1f KiB", static_cast<double>(n) / 1024.0);
    else std::snprintf(buf, sizeof buf, "%llu B", static_cast<unsigned long long>(n));
    return buf;
}
std::string uiText(const std::string& s, std::size_t limit) {
    // The font varies by console region. Preserve actual file paths separately.
    std::string out;
    for (unsigned char c : s) {
        if ((c & 0xC0) == 0x80) continue;
        if (out.size() == limit) { if (limit >= 3) out.replace(limit-3, 3, "..."); break; }
        out += (c >= 32 && c <= 126) ? static_cast<char>(c) : '?';
    }
    return out;
}
void sortEntries(std::vector<Entry>& entries) {
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        auto x = lower(a.name), y = lower(b.name);
        if (x != y) return x < y;
        return a.path < b.path;
    });
}
static void walk(const std::string& dir, const std::vector<std::string>& exts, unsigned depth, ScanResult& out, bool root) {
    DIR* folder = opendir(dir.c_str());
    if (!folder) return;
    if (root) out.available = true;
    while (dirent* d = readdir(folder)) {
        std::string name = d->d_name;
        if (name.empty() || name[0] == '.') continue;
        std::string path = dir + "/" + name;
        struct stat st{};
        if (stat(path.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth) walk(path, exts, depth-1, out, false);
        } else if (S_ISREG(st.st_mode) && std::find(exts.begin(), exts.end(), extension(name)) != exts.end()) {
            if (out.entries.size() >= MAX_FILES) { out.capped = true; break; }
            auto ext = extension(name);
            Entry e;
            e.name = name.substr(0, name.size()-ext.size());
            e.detail = ext + "  /  " + formatSize(static_cast<std::uint64_t>(st.st_size));
            e.path = path;
            e.size = static_cast<std::uint64_t>(st.st_size);
            out.entries.push_back(std::move(e));
        }
        if (out.capped) break;
    }
    closedir(folder);
}
ScanResult scanFiles(const std::string& dir, const std::vector<std::string>& exts, unsigned depth) {
    ScanResult out;
    walk(dir, exts, std::min(depth, 2u), out, true);
    sortEntries(out.entries);
    return out;
}
bool loadLightTheme(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char line[16]{};
    const bool light = std::fgets(line, sizeof line, f) && (std::strcmp(line, "light\n") == 0 || std::strcmp(line, "light") == 0);
    std::fclose(f);
    return light;
}
bool saveLightTheme(const std::string& path, bool light) {
    const std::string tmp = path + ".tmp";
    auto* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = std::fputs(light ? "light\n" : "dark\n", f) >= 0;
    if (std::fclose(f) != 0) ok = false;
    if (ok && std::rename(tmp.c_str(), path.c_str()) == 0) return true;
    // FAT/newlib may not replace an existing destination using rename.
    // Fall back to replacing only our own theme preference file.
    if (ok) {
        f = std::fopen(path.c_str(), "wb");
        if (f) { ok = std::fputs(light ? "light\n" : "dark\n", f) >= 0; if (std::fclose(f) != 0) ok = false; }
        else ok = false;
    }
    std::remove(tmp.c_str());
    return ok;
}
void Motion::snap(float position) { value=target=start=position; elapsed=DurationMs; }
void Motion::retarget(float position) {
    if (position==target) return;
    start=value; target=position; elapsed=0;
}
bool Motion::advance(float milliseconds) {
    if (elapsed>=DurationMs) return false;
    const float previous=value;
    elapsed=std::min(DurationMs,elapsed+std::max(0.0f,milliseconds));
    const float t=elapsed/DurationMs;
    value=elapsed>=DurationMs ? target : start+(target-start)*t*t*(3.0f-2.0f*t);
    return value!=previous;
}
void Cursor::clamp(int count, int visible) {
    visible = std::max(1, visible);
    selected = std::clamp(selected, 0, std::max(0, count-1));
    first = std::clamp(first, 0, std::max(0, count-visible));
    if (selected < first) first = selected;
    if (selected >= first+visible) first = selected-visible+1;
}
void Cursor::move(int delta, int count, int visible) { selected += delta; clamp(count, visible); }
void Cursor::select(int index, int count, int visible) { selected = index; clamp(count, visible); }
static std::uint16_t le16(const unsigned char* p) { return static_cast<std::uint16_t>(p[0] | (p[1]<<8)); }
static std::uint32_t le32(const unsigned char* p) { return p[0] | (std::uint32_t(p[1])<<8) | (std::uint32_t(p[2])<<16) | (std::uint32_t(p[3])<<24); }
bool readWavInfo(std::FILE* f, WavInfo& info, std::string& err) {
    info = {}; err.clear();
    auto fail = [&](const char* reason) { err=reason; return false; };
    if (!f || std::fseek(f, 0, SEEK_END) != 0) return fail("Cannot open WAV");
    long fileSize = std::ftell(f);
    if (fileSize < 12 || std::fseek(f, 0, SEEK_SET) != 0) return fail("Invalid WAV header");
    unsigned char riff[12];
    if (std::fread(riff, 1, 12, f) != 12 || std::memcmp(riff,"RIFF",4) || std::memcmp(riff+8,"WAVE",4)) return fail("Not a RIFF WAV file");
    std::uint64_t end = std::uint64_t(le32(riff+4))+8;
    if (end > std::uint64_t(fileSize) || end < 12) return fail("Truncated WAV");
    bool fmt = false, data = false;
    std::uint64_t pos = 12;
    while (pos+8 <= end && !(fmt && data)) {
        if (pos > LONG_MAX || std::fseek(f, static_cast<long>(pos), SEEK_SET)) return fail("WAV seek failed");
        unsigned char h[8]; if (std::fread(h,1,8,f)!=8) return fail("WAV chunk error");
        std::uint32_t len = le32(h+4); std::uint64_t start = pos+8;
        if (start+len > end) return fail("Truncated WAV chunk");
        if (!fmt && !std::memcmp(h,"fmt ",4)) {
            unsigned char b[16]; if (len<16 || std::fread(b,1,16,f)!=16) return fail("Invalid format chunk");
            info.channels=le16(b+2); info.rate=le32(b+4); info.bits=le16(b+14);
            if (le16(b)!=1 || info.bits!=16 || (info.channels!=1 && info.channels!=2) || info.rate<8000 || info.rate>48000 || le16(b+12)!=info.channels*2 || le32(b+8)!=info.rate*info.channels*2) return fail("PCM16 mono/stereo, 8-48 kHz only");
            fmt = true;
        } else if (!data && !std::memcmp(h,"data",4)) {
            if (start > UINT32_MAX || start > LONG_MAX) return fail("WAV offset too large");
            info.offset=static_cast<std::uint32_t>(start); info.bytes=len; data=true;
        }
        pos=start+len+(len&1u);
    }
    if (!fmt || !data || !info.bytes || info.bytes % (info.channels*2u)) return fail("Missing or invalid PCM data");
    if (std::fseek(f, static_cast<long>(info.offset), SEEK_SET)) return fail("WAV data seek failed");
    return true;
}
}
