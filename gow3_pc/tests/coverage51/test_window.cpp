#include "window.h"
#include <thread>
#include <cassert>
int main() {
    using namespace TlouWindow;
    std::array<std::thread,4> producers;
    std::atomic<int> finished{};
    for (auto& p:producers) p=std::thread([&]{
        for(unsigned i=0;i<100000;i++) {
            Note(InFlight);
            Note(PendingBytes,4096);
            if (i%2) Note(FetchScanned);
        }
        ++finished;
    });
    auto sums=Drain();
    auto collect=[&]{
        auto v=Drain();
        for(unsigned i=0;i<Count;i++) sums[i]+=v[i];
    };
    while (finished<4) {collect();std::this_thread::yield();}
    for(auto& p:producers)p.join();
    collect();
    assert(sums[InFlight]==400000 && sums[PendingBytes]==400000ULL*4096 &&
           sums[FetchScanned]==200000);
    for(auto n:Drain())assert(n==0);
    Note(FetchBytes,1ULL<<34);
    Report(193);
}
