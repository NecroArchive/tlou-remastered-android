"""Host regressions for the Android Bachata paths, no Android SDK required."""
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VK = ROOT / 'gpu/shadps4/video_core/renderer_vulkan'


def run(code):
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(['g++', '-std=c++20', '-O2', '-pthread', '-fsanitize=undefined',
                        '-fno-sanitize-recover=all', '-I', str(VK), '-I', str(ROOT / 'src'),
                        '-x', 'c++', '-', '-o', d+'/test'], input=code, text=True, check=True)
        subprocess.run([d+'/test'], check=True, timeout=30)


class Bachata(unittest.TestCase):
    def test_pacing_and_rgba(self):
        run(r"""
#define __ANDROID__ 1
#include "tlou_panvk.h"
#include <cassert>
#include <vector>
using P = Vulkan::TlouPanvk;
int main(){
    setenv("TLOU_BACHATA_CSF","1",1);
    assert(!P::Bachata(0x5143) && P::Bachata(0x13b5));
    for(unsigned next=1; next<=1024; ++next) for(unsigned done=0;done<next;++done){
        auto target=P::WaitBeforeSubmit(next,done);
        if(next-done>2)assert(target==next-2 && target>done && target<next);
        else assert(!target);
    }
    for(unsigned w : {1,15,640,1279,1280,1920})for(unsigned h : {1,3,720})for(unsigned pad:{0,1,17,64}){
        unsigned stride=w+pad;
        std::vector<unsigned> src(w*h),dst(stride*h+2,0xdeadbeef);
        for(unsigned i=0;i<src.size();++i)src[i]=i*2654435761u;
        P::CopyRgba(dst.data()+1,src.data(),w,h,stride);
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<stride;++x)
            assert(dst[1+y*stride+x]==(x<w?src[y*w+x]:0xdeadbeef));
        assert(dst.front()==0xdeadbeef && dst.back()==0xdeadbeef);
    }
}
""")

    def test_fifo_resize_and_drain(self):
        s=(VK/'vk_swapchain_ahb.cpp').read_text()
        methods=s[s.index('void Swapchain::StartWorker'):s.index('void Swapchain::Deliver')]
        run(r"""
#include <thread>
#include <deque>
#include <condition_variable>
#include <mutex>
#include <cassert>
struct Swapchain {
    struct Job { unsigned id; };
    std::thread worker;
    std::deque<Job> jobs;
    std::condition_variable cv;
    std::mutex queue_mutex;
    bool stopping{};
    unsigned count{};
    void StartWorker();
    void StopWorker();
    void Deliver(const Job& job) { assert(job.id==count++); }
};
""" + methods + r"""
int main(){
    Swapchain s;
    for(unsigned j=0;j<128;++j){
        s.StartWorker();
        for(unsigned i=0;i<128;++i){
            {std::lock_guard lock{s.queue_mutex};s.jobs.push_back({128*j+i});}
            s.cv.notify_one();
        }
        s.StopWorker();
        s.StopWorker();
        assert(s.count==128*(j+1) && s.jobs.empty());
    }
}
""")

    def test_mask_shrink(self):
        run(r"""
#include <sched.h>
#include <cassert>
#include <cerrno>
#include <cstring>
#include <pthread.h>
cpu_set_t allowed{},received{};
int calls=0;
int query(int,size_t,cpu_set_t* out){*out=allowed;return 0;}
int apply(int,size_t,const cpu_set_t* in){
    ++calls; CPU_AND(&received, in, &allowed);
    if(CPU_COUNT(&received))return 0;
    errno=EINVAL;return -1;
}
#define sched_setaffinity apply
#define sched_getaffinity query
#include "android_cpu_policy.h"
int main(){
    setenv("TLOU_FAST_RENDER_CORES","1",1);
    setenv("TLOU_BASE_CPU_SET","0,1,2,3,4,5,6,7",1);
    setenv("TLOU_FAST_CPU_SET","6,7",1);
    setenv("TLOU_BACHATA_CSF","1",1);
    for(int mask=1;mask<=255;++mask){
        CPU_ZERO(&allowed);
        for(int i=0;i<8;i++)if(mask&(1<<i))CPU_SET(i,&allowed);
        CPU_SET(8,&allowed); // not granted at launch
        calls=0;tlou_cpu_policy_apply(nullptr,1);
        assert(calls==((mask&192)?1:2));
        assert(!CPU_ISSET(8,&received) && CPU_COUNT(&received)>0);
        for(int i=0;i<8;++i)assert(!!CPU_ISSET(i,&received)==!!((mask&192?mask&192:mask)&(1<<i)));
    }
    unsetenv("TLOU_BACHATA_CSF");
    CPU_ZERO(&allowed);CPU_SET(1,&allowed);
    calls=0;tlou_cpu_policy_apply(nullptr,1);assert(calls==1);
}
""")

    def test_both_presentation_paths(self):
        s=(VK/'vk_presenter.cpp').read_text()
        self.assertEqual(s.count('swapchain.RecordReadback(cmdbuf)'),2)
        self.assertEqual(s.count('GetWorkSemaphore()->Handle(), output_tick'),2)
        s=(VK/'vk_swapchain_ahb.cpp').read_text()
        delivery=s[s.index('void Swapchain::Deliver'):]
        sequence=['waitSemaphores(', 'vmaInvalidateAllocation(', 'AHardwareBuffer_lock(',
                  'CopyRgba(', 'AHardwareBuffer_unlock(', 'client.SendFrame(']
        indices=[delivery.index(x) for x in sequence]
        self.assertEqual(indices,sorted(indices))
        self.assertIn('job.offset, job.extent',delivery)
        self.assertIn('if (cpu_output) return CreateLocal(buffer);',s)
        self.assertIn('if (cpu_output) return {VK_QUEUE_FAMILY_IGNORED',s)


if __name__ == '__main__':
    unittest.main()
