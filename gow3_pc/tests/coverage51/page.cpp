#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>
#include "page.h"
int main(){
    verify_pages();
    std::mt19937 rng(51);
    std::vector<Run> out;
    out.reserve(2048);
    for(bool f:{false,true}) for(unsigned width:{1,4,16,64,128,1024,4096}) {
        std::vector<Page> pages;
        for(int i=0;i<128;i++) pages.push_back(make_page(rng,width,4,f));
        for(int r=0;r<11;r++) {
            std::uint64_t expected=0;
            for(int j=0;j<2;j++){
                bool opt=(r+j)%2;
                auto start=std::chrono::steady_clock::now();
                std::uint64_t s=0;
                for(int rep=0;rep<16;rep++) for(auto& p:pages)
                    s=s*31+(opt?process<Words>(p,out):process<Scalar>(p,out));
                auto ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/2048;
                if(!j)expected=s;else assert(expected==s);
                printf("page,%d,%u,%d,%d,%.3f\n",f,width,r,opt,ns);
            }
        }
    }
}
