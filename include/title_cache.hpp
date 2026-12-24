#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace ultra {
// Cache only local native title metadata. The title still has to appear in
// a fresh AM enumeration before it can enter the current session's library.
std::string titleCachePath(const std::string& directory,unsigned media,std::uint64_t id);
bool loadTitleMetadata(const std::string& path,std::string& name,std::vector<std::uint16_t>& icon);
bool saveTitleMetadata(const std::string& path,const std::string& name,const std::vector<std::uint16_t>& icon);
}
