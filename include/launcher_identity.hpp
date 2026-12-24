#pragma once
#include <cstdint>
namespace ultra {
// Stable project-specific application ID, ordinary SD user title (not system).
// packaging/solis.rsf and tools/build_cia.py are checked against this constant.
constexpr std::uint64_t SolisTitleId = 0x000400000F5A7100ULL;
constexpr bool isSolisTitle(std::uint64_t id){return id==SolisTitleId;}
}
