#pragma once
#include <array>
#include <atomic>
#include <utility>
namespace ultra {
// One producer, one consumer. A full queue never blocks the GUI.
template<class Packet,unsigned Slots=8>
class ScanMailbox {
    static_assert(Slots>1,"at least two slots");
    std::array<Packet,Slots> data_{};
    std::atomic<unsigned> write_{0},read_{0};
public:
    bool canPush() const { return (write_.load(std::memory_order_relaxed)+1)%Slots!=read_.load(std::memory_order_acquire); }
    bool push(Packet& value){
        unsigned w=write_.load(std::memory_order_relaxed),next=(w+1)%Slots;
        if(next==read_.load(std::memory_order_acquire))return false;
        data_[w]=std::move(value);write_.store(next,std::memory_order_release);return true;
    }
    bool pop(Packet& value){
        unsigned r=read_.load(std::memory_order_relaxed);
        if(r==write_.load(std::memory_order_acquire))return false;
        value=std::move(data_[r]);read_.store((r+1)%Slots,std::memory_order_release);return true;
    }
};
}
