#pragma once
#include "file_tools.hpp"
namespace ultra {
// SD-installed 3DS USER save archive only. Never opens a NAND or system save.
std::unique_ptr<CopySource> openUserSave(std::uint64_t title,std::string& error);
// Normal Rosalina homebrew loader handoff, only in a compatible launch context.
bool homebrewLaunchContext();
bool handoffHomebrew(const std::string& executable,const std::string& rom,std::string& error);
}
