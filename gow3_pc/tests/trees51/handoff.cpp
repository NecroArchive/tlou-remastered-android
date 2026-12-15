// Synthetic FIFO sensitivity only. CPU burn and payload distribution are
// assumptions. Profiles 0/1 use the 750 direct/parallel work volumes and
// profile 2 uses the two clean 840 direct windows. No added frame credit.
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <random>
#include <thread>
#include <vector>
#include "video_core/renderer_vulkan/tlou_copy_publish.h"
#include "video_core/renderer_vulkan/tlou_host_copy_wait.h"
using namespace Vulkan::Detail;
using U=std::uint64_t;
using namespace std::chrono;
struct Command {unsigned bytes,work,copy_slot,copy_bytes;U seq;};
struct Result {double ms,wait; U chunks,check;};
static U burn(U seed,unsigned work) {
    for(unsigned i=0;i<work;++i)seed=(seed*6364136223846793005ull+1442695040888963407ull)^(seed>>27);
    return seed;
}
Result run(unsigned light,unsigned locality,unsigned cost,unsigned candidate,unsigned reps){
    const unsigned count=light==1?1814:light==2?3622:3635, fences=light==1?2:light==2?4:7, copy_n=light==1?15:18;
    std::vector<Command> cmd;cmd.reserve(count);
    std::mt19937 rng(42+light+locality);
    for(unsigned i=0;i<count;++i) {
        unsigned bytes=64+(rng()%4)*64;
        bool copy=(i%(count/copy_n)==0);
        cmd.push_back({bytes,unsigned(8+rng()%24),unsigned(rng()%64),copy?unsigned(256u*(1+rng()%8)):0u,0});
    }
    std::array<std::array<unsigned char,2048>,64> src{},dst{};
    for(unsigned i=0;i<64;++i)for(unsigned j=0;j<2048;++j)src[i][j]=i*31+j;
    std::mutex lock;
    std::condition_variable cv;
    std::deque<std::vector<Command>> queue;
    std::atomic<U> done{0}, finished{0};
    std::atomic<bool> outstanding{false};
    std::atomic<unsigned> depth{}; U published=0;
    U issued=0,producer=1,consumer=1,chunks=0,submitted=0;
    bool stop=false;
    std::thread recorder([&]{
        while(true){
            std::vector<Command> batch;
            {std::unique_lock lk(lock);cv.wait(lk,[&]{return stop||!queue.empty();});if(queue.empty()&&stop)break;batch=std::move(queue.front());queue.pop_front();depth.store(queue.size(),std::memory_order_release);}
            for(auto c:batch){
                consumer=burn(consumer,c.work*cost);
                if(c.copy_bytes){std::memcpy(dst[c.copy_slot].data(),src[c.copy_slot].data(),c.copy_bytes);done.store(c.seq,std::memory_order_release);done.notify_all();}
            }
            {std::unique_lock lk(lock);++finished;if(queue.empty())outstanding.store(false,std::memory_order_release);}
        }
    });
    std::vector<Command> local;local.reserve(256);
    unsigned bytes=0;
    auto publish=[&]{
        if(local.empty())return;
        {std::scoped_lock lk(lock);queue.push_back(std::move(local));published=issued;depth.store(queue.size(),std::memory_order_release);outstanding.store(true,std::memory_order_release);}
        local={};local.reserve(256);bytes=0;++chunks;++submitted;cv.notify_one();
    };
    double waits=0;
    const auto start=steady_clock::now();
    for(unsigned frame=0;frame<reps;++frame){
        for(unsigned i=0;i<count;++i){
            Command c=cmd[i];if(c.copy_bytes)c.seq=++issued;
            producer=burn(producer,c.work*(locality==0?1:3));
            bytes+=c.bytes;local.push_back(c);
            if(bytes>=32768||(candidate?PublishCopyChunk(bytes,issued,published,[&]{return depth.load(std::memory_order_acquire);}):
              (bytes>=4096&&done.load(std::memory_order_acquire)<issued&&!outstanding.load(std::memory_order_acquire))))publish();
            if(((i+1)*fences)/count != (i*fences)/count){
                const auto t=steady_clock::now();if(done.load(std::memory_order_acquire)<issued){publish();WaitForHostCopySequence(done,issued,true);}waits+=duration<double,std::milli>(steady_clock::now()-t).count();
            }
        }
        publish();
    }
    {std::scoped_lock lk(lock);stop=true;}cv.notify_one();recorder.join();
    assert(done.load()==issued&&finished.load()==submitted);
    for(auto c:cmd)if(c.copy_bytes)assert(std::equal(dst[c.copy_slot].begin(),dst[c.copy_slot].begin()+c.copy_bytes,src[c.copy_slot].begin()));
    return {duration<double,std::milli>(steady_clock::now()-start).count()/reps,waits/reps,chunks,consumer^producer};
}
int main(){

    for(unsigned light:{0,1,2})for(unsigned loc:{0,1})for(unsigned cost:{1,3,8}){
        U expected=0;
        for(unsigned pair=0;pair<16;++pair)for(unsigned j=0;j<2;++j){
            unsigned candidates[]={0,1};
            unsigned candidate=candidates[(pair%2?1-j:j)];
            auto r=run(light,loc,cost,candidate,20);
            if(pair==0&&j==0)expected=r.check;else assert(expected==r.check);
            printf("copy,%u,%u,%u,%u,%u,%.6f,%.6f,%llu,%llu\n",light,loc,cost,pair,candidate,r.ms,r.wait,(unsigned long long)r.chunks,(unsigned long long)r.check);
        }
    }
}
