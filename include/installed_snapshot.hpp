#pragma once
#include "ultra_core.hpp"
namespace ultra {
// A last-seen view only. It never grants permission to launch a title.
bool loadInstalledSnapshot(const std::string& path,std::vector<Entry>& entries);
bool saveInstalledSnapshot(const std::string& path,const std::vector<Entry>& entries);
// Native SD/NAND title types in the existing installed catalog.
bool validInstalledKey(std::uint64_t id,unsigned media);
Entry makeInstalledEntry(std::uint64_t id,unsigned media,const std::string& name);
}
