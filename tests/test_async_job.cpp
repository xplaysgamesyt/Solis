#include "async_job.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>
struct MockThread {std::thread t;std::atomic<bool> done{false};};
Thread threadCreate(void(*entry)(void*),void* data,std::size_t,int,int,bool){
    auto* out=new MockThread;
    out->t=std::thread([=]{entry(data);out->done.store(true);});
    return out;
}
Result threadJoin(Thread t,s64 timeout){
    auto end=std::chrono::steady_clock::now()+std::chrono::nanoseconds(timeout);
    while(!t->done.load()&&std::chrono::steady_clock::now()<end)std::this_thread::sleep_for(std::chrono::milliseconds(1));
    if(!t->done.load())return -1;
    t->t.join();return 0;
}
void threadFree(Thread t){delete t;}
void threadDetach(Thread t){std::thread([t]{t->t.join();delete t;}).detach();}
namespace {
std::atomic<bool> releaseJob{false},entered{false},finished{false};
void slow(int& value,const std::atomic<bool>&){
    entered=true;
    while(!releaseJob.load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
    value=42;finished=true;
}
}
int main(){
    using namespace std::chrono;
    ultra::AsyncJob<int> startup,battery;
    auto start=steady_clock::now();
    assert(startup.begin(slow));assert(!startup.begin(slow));
    assert(battery.begin([](int& v,const std::atomic<bool>&){v=71;}));
    int value=0;
    for(int frames=0;frames<120;++frames)assert(!startup.take(value));
    assert(steady_clock::now()-start<milliseconds(500));
    auto deadline=steady_clock::now()+seconds(1);
    while(!battery.take(value)&&steady_clock::now()<deadline)std::this_thread::sleep_for(milliseconds(1));
    assert(value==71);
    // A held native call does not prevent polling another job or exiting.
    while(!entered.load())std::this_thread::yield();
    start=steady_clock::now();assert(!startup.shutdown());
    assert(steady_clock::now()-start<milliseconds(500));
    releaseJob=true;
    while(!finished.load())std::this_thread::yield();
    ultra::AsyncJob<int> regular;assert(regular.begin(slow));
    value=0;deadline=steady_clock::now()+seconds(1);
    while(!regular.take(value)&&steady_clock::now()<deadline)std::this_thread::sleep_for(milliseconds(1));
    assert(value==42&&!regular.busy());
    assert(regular.begin([](int& v,const std::atomic<bool>&){v+=2;},40,64*1024));
    value=0;deadline=steady_clock::now()+seconds(1);
    while(!regular.take(value)&&steady_clock::now()<deadline)std::this_thread::sleep_for(milliseconds(1));
    assert(value==42&&!regular.busy());
    std::cout<<"PASS: stalled startup job and independent battery job, nonblocking polling, bounded shutdown, result publication\n";
}
