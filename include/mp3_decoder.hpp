#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <string>
namespace ultra {
// File-backed decoder: never loads an entire track into memory. No DSP or 3DS dependencies.
class Mp3Decoder {
public:
    Mp3Decoder()=default;
    ~Mp3Decoder(){close();}
    Mp3Decoder(const Mp3Decoder&)=delete;
    Mp3Decoder& operator=(const Mp3Decoder&)=delete;
    bool open(const std::string& path,std::string& error);
    void close();
    unsigned rate() const;
    unsigned channels() const;
    std::uint64_t totalFrames() const; // 0 when a stream lacks a duration tag
    std::size_t read(std::int16_t* dst,std::size_t frames);
    bool failed() const;
private:
    struct State;
    State* state_=nullptr;
};
}
