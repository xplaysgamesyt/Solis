#pragma once
#include <3ds.h>
#include <atomic>
#include <cstddef>
#include <new>
#include <utility>
namespace ultra {
// A single detached-safe background result. The UI never waits for a
// filesystem or service request. State never refers to the App.
template<class T> class AsyncJob {
public:
    using Task=void(*)(T&,const std::atomic<bool>&);
private:
    struct State {
        std::atomic<bool> stop{false},done{false};
        std::atomic<unsigned> refs{2};
        T result{}; Task task;
        explicit State(Task f,T initial):result(std::move(initial)),task(f){}
        void release(){if(refs.fetch_sub(1,std::memory_order_acq_rel)==1)delete this;}
    };
    Thread thread_=nullptr;
    State* state_=nullptr;
    static void run(void* data){
        auto* s=static_cast<State*>(data);
        s->task(s->result,s->stop);
        s->done.store(true,std::memory_order_release);
        s->release();
    }
public:
    AsyncJob()=default;
    AsyncJob(const AsyncJob&)=delete;
    AsyncJob& operator=(const AsyncJob&)=delete;
    ~AsyncJob(){shutdown();}
    bool busy()const{return thread_!=nullptr;}
    bool begin(Task task,T initial=T{},std::size_t stack=32*1024){
        if(busy())return false;
        state_=new(std::nothrow) State(task,std::move(initial));
        if(!state_)return false;
        thread_=threadCreate(run,state_,stack,0x33,-2,false);
        if(!thread_){delete state_;state_=nullptr;return false;}
        return true;
    }
    bool take(T& result){
        if(!busy()||!state_->done.load(std::memory_order_acquire)||R_FAILED(threadJoin(thread_,0)))return false;
        result=std::move(state_->result);
        threadFree(thread_);state_->release();state_=nullptr;thread_=nullptr;return true;
    }
    bool shutdown(){
        if(!busy())return true;
        state_->stop.store(true,std::memory_order_release);
        bool done=R_SUCCEEDED(threadJoin(thread_,100*1000*1000LL));
        if(done)threadFree(thread_);else threadDetach(thread_);
        state_->release();state_=nullptr;thread_=nullptr;return done;
    }
};
}
