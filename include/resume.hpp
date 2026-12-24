#pragma once
#include <cstdint>
#include <string>
namespace ultra {
// A single last-watched bookmark. Numeric identity protects against applying a
// stale position to a replaced movie, and there are no media-file writes.
struct MovieBookmark {
    std::string path;
    std::uint64_t size=0;
    std::int64_t modified=0;
    unsigned frame=0,total=0,fps=0;
};
bool movieIdentity(const std::string& path,MovieBookmark& bookmark);
unsigned resumeFrame(const MovieBookmark& saved,const MovieBookmark& current);
bool loadMovieBookmark(const std::string& file,MovieBookmark& bookmark);
bool saveMovieBookmark(const std::string& file,const MovieBookmark& bookmark);
}
