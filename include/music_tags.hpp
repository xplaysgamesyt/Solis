#pragma once
#include <string>
namespace ultra {
struct MusicTags {std::string title,artist,album;};
// Bounded ID3v2.3/v2.4 text reader. Unsupported tags simply fall back to filenames.
MusicTags readMusicTags(const std::string& path);
}
