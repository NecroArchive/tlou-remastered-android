#include <assert.h>
#include <stdint.h>
#include <stdio.h>
extern void validate0(void),validate1(void);
typedef uint64_t Run(unsigned,unsigned,unsigned,unsigned,double*);
extern Run run0,run1;
int main(void) {
    validate0(); validate1();
    puts("VMA parity: 12000 remap/reservation/boundary fixtures per variant plus sparse gap and 4096 ordered cross-thread remaps");
    Run *fn[]={run0,run1};
    for(unsigned width=16384;width<=1048576;width*=8)
    for(unsigned count=1;count<=32;count*=32)
    for(unsigned pct=0;pct<=100;pct+=25)
    for(int r=0;r<13;r++) {
        uint64_t ref=0;
        for(int j=0;j<2;j++){
            int m=(r+j)%2;
            double ns;
            uint64_t sum=fn[m](count,width,pct,30000,&ns);
            if(j==0)ref=sum;else assert(ref==sum);
            printf("vma,%u,%u,%u,%d,%d,%.4f\n",width,count,pct,r,m,ns);
        }
    }
}
