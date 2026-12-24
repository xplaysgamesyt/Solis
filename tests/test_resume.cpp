#include "resume.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <chrono>
using namespace ultra;
namespace fs=std::filesystem;
int main(){
    auto dir=fs::temp_directory_path()/("solis-resume-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directory(dir);
    auto movie=(dir/"movie.mp4").string(),bookmark=(dir/"resume.bin").string();
    {std::ofstream f(movie,std::ios::binary);f<<"test movie fingerprint";}
    MovieBookmark current;assert(movieIdentity(movie,current));
    current.total=1800;current.fps=30;
    auto saved=current;saved.frame=300;
    assert(resumeFrame(saved,current)==300);
    saved.frame=149;assert(!resumeFrame(saved,current));
    saved.frame=1500;assert(!resumeFrame(saved,current));
    saved.frame=300;
    assert(saveMovieBookmark(bookmark,saved));
    MovieBookmark loaded;assert(loadMovieBookmark(bookmark,loaded));
    assert(resumeFrame(loaded,current)==300);
    saved.frame=450;assert(saveMovieBookmark(bookmark,saved));assert(loadMovieBookmark(bookmark,loaded)&&loaded.frame==450);
    auto modified=current;modified.size++;assert(!resumeFrame(loaded,modified));
    modified=current;modified.modified++;assert(!resumeFrame(loaded,modified));
    modified=current;modified.total++;assert(!resumeFrame(loaded,modified));
    modified=current;modified.fps=0;assert(!resumeFrame(loaded,modified));
    modified=current;modified.path+="2";assert(!resumeFrame(loaded,modified));
    {std::ofstream f(bookmark,std::ios::binary|std::ios::app);f.put('x');}
    assert(!loadMovieBookmark(bookmark,loaded)&&loaded.path.empty());
    {std::ofstream f(bookmark,std::ios::binary|std::ios::trunc);f<<"SLR1";}
    assert(!loadMovieBookmark(bookmark,loaded));
    saved.path=std::string(2000,'x');assert(!saveMovieBookmark(bookmark,saved));
    fs::remove_all(dir);
    std::cout<<"PASS: movie bookmark round trip, update, identity and bounds, stale/truncated/oversize refusal\n";
}
