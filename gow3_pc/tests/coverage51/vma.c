// Compile this file twice with the two real runtime_memory.c sources.
// Keep separate TLS, backing and VMA tables, using local symbols at link time.
#include "runtime_memory.c"
#include <assert.h>
static unsigned char test_pool[32*1024*1024];
static Vma map[512];
static uintptr_t origin=0x1100000000ULL;
static void setup(unsigned regions, unsigned width) {
    write_lock();
    backing_base=test_pool;
    vmas=map;
    vma_count=regions;
    for (unsigned i=0;i<regions;i++)
        map[i]=(Vma){.start=origin+i*width,.end=origin+(i+1)*width,
                     .kind=KIND_DIRECT,.phys=(regions-1-i)*width};
    write_unlock();
}
static pthread_barrier_t sync_point;
static void *remap(void *unused) {
    for(unsigned i=0;i<4096;i++){
        pthread_barrier_wait(&sync_point);
        write_lock();
        map[0].phys=(i%16)<<20;
        map[0].kind=i%3?KIND_DIRECT:KIND_RESERVED;
        write_unlock();
        pthread_barrier_wait(&sync_point);
    }
    return NULL;
}
__attribute__((visibility("default"))) void validate(void) {
    for(unsigned i=0;i<sizeof(test_pool);++i)test_pool[i]=(i*197u+(i>>14)*31u+(i>>20)*7u)&255;
    setup(16,1<<20);
    unsigned char dst[257];
    for(unsigned i=0;i<12000;++i){
        unsigned idx=i%15;
        uintptr_t a=map[idx].start+((i*139u)%((1<<20)-256));
        runtime_memory_clamp(a,256);
        runtime_memory_clamp(a,256);
        if(i%3==0) {
            write_lock();
            map[idx].phys=(i%16)<<20;
            map[idx].kind=i%2?KIND_DIRECT:KIND_RESERVED;
            write_unlock();
        }
        if(i%5==0)a=map[idx].end-3;
        runtime_disabled_optimizations=(i%7==0);
        if(i%11==0)write_lock();
        runtime_memory_copy_backing(a,dst,257);
        if(i%11==0)write_unlock();
        for(unsigned j=0;j<257;j++) {
            Vma *v=&map[(a+j-origin)>>20];
            assert(dst[j]==(v->kind==KIND_RESERVED?0:test_pool[v->phys+a+j-v->start]));
        }
    }
    runtime_disabled_optimizations=0;
    pthread_t worker;
    assert(!pthread_barrier_init(&sync_point,NULL,2));
    assert(!pthread_create(&worker,NULL,remap,NULL));
    for(unsigned i=0;i<4096;i++){
        runtime_memory_clamp(origin,257);
        runtime_memory_clamp(origin,257);
        pthread_barrier_wait(&sync_point);
        pthread_barrier_wait(&sync_point);
        runtime_memory_copy_backing(origin,dst,257);
        for(unsigned j=0;j<257;j++)
            assert(dst[j]==(i%3?test_pool[((i%16)<<20)+j]:0));
    }
    assert(!pthread_join(worker,NULL));
    pthread_barrier_destroy(&sync_point);
    setup(2,1<<20);
    write_lock();map[0].end-=128;write_unlock();
    assert(runtime_memory_clamp(map[0].end-4,257)==4);
    runtime_memory_copy_backing(map[0].end-4,dst,257);
    for(int i=4;i<132;i++)assert(!dst[i]);
}
__attribute__((visibility("default"))) uint64_t run(unsigned count,unsigned width,unsigned copy_pct,unsigned repeat,double *elapsed) {
    setup(count,width);
    unsigned char dst[256];
    uint64_t sum=0;
    unsigned x=1532;
    uint64_t t=mono_ns();
    for(unsigned i=0;i<repeat;i++){
        x=x*1664525u+1013904223u;
        uintptr_t a=origin+((x>>8)%count)*width+((x>>3)&(width-256));
        unsigned size=16u<<((x>>20)%5);
        sum+=runtime_memory_clamp(a,size);
        if((x>>24)%100<copy_pct) {
            runtime_memory_copy_backing(a,dst,size);
            sum=sum*31+dst[x&(size-1)];
        }
    }
    *elapsed=(mono_ns()-t)/(double)repeat;
    return sum;
}
