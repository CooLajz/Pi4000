/* Host validation and native shared-library comparison. SPDX-License-Identifier: MIT */
#include "vm.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <dlfcn.h>

static double ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return 1e9 * t.tv_sec + t.tv_nsec;
}
int main(int argc, char **argv)
{
    assert(argc == 4);
    double t = ns();
    void *lib = dlopen(argv[1], RTLD_LOCAL|RTLD_NOW);
    assert(lib);
    uint32_t (*native)(uint32_t) = (uint32_t (*)(uint32_t))dlsym(lib, "m1_native");
    assert(native);
    printf("native load %.0f ns, program %zu bytes, stack payload %zu bytes\n",
           ns()-t, sizeof(m1_program), M1_STACK * sizeof(uint32_t));
    m1_program p;
    uint8_t bytes[M1_MAX + 1];
    uint32_t y = 0;
    for (int a=2; a<=3; ++a) {
        t = ns();
        FILE *f = fopen(argv[a], "rb");
        assert(f);
        size_t n = fread(bytes,1,sizeof bytes,f);
        fclose(f);
        assert(!m1_load(&p, bytes, n));
        printf("wasm %zu load %.0f ns\n", n, ns()-t);
        for (size_t i=0; i<n; i++) assert(m1_load(&p,bytes,i)==M1_FORMAT);
        assert(m1_run(&p, 0, &y)==M1_FORMAT);
        assert(m1_load(&p,bytes,sizeof bytes)==M1_FORMAT);
        for (size_t pos=0;pos<n;pos++) {
            uint8_t save = bytes[pos];
            for (int j=0;j<256;j++) {
                bytes[pos]=(uint8_t)j;
                if (!m1_load(&p,bytes,n)) assert(m1_run(&p,17,&y)!=M1_FORMAT);
            }
            bytes[pos]=save;
        }
        assert(!m1_load(&p,bytes,n));
        for (uint32_t i=0;i<65536;i++) {
            assert(!m1_run(&p,i,&y));
            assert(y==(a==2 ? (i&1) : native(i)));
        }
    }
    volatile uint32_t sum=0;
    t=ns();
    for(uint32_t i=0;i<1000000;i++) sum += native(i);
    printf("native %.1f ns/call\n",(ns()-t)/1e6);
    t=ns();
    for(uint32_t i=0;i<1000000;i++) { assert(!m1_run(&p,i,&y)); sum+=y; }
    printf("wasm %.1f ns/call\n",(ns()-t)/1e6);
    assert(sum==3000000);
    uint8_t loop[]={3,64,12,0,11,32,0,11};
    memcpy(bytes+35,loop,sizeof loop);
    bytes[31]=11; bytes[33]=9;
    assert(!m1_load(&p,bytes,43) && m1_run(&p,0,&y)==M1_LIMIT);
    bytes[16]=2; /* import section instead of function section */
    assert(m1_load(&p,bytes,43)==M1_FORMAT);
    bytes[16]=3;
    bytes[18]=2;
    assert(m1_load(&p,bytes,43)==M1_FORMAT);
    bytes[18]=1;
    bytes[35]=0x28;
    assert(m1_load(&p,bytes,43)==M1_FORMAT);
    bytes[35]=0x10;
    assert(m1_load(&p,bytes,43)==M1_FORMAT);
    memset(bytes+35,0,19);
    for(int i=0;i<9;i++) bytes[35+2*i]=0x20;
    memset(bytes+53,0x6a,8);
    bytes[61]=11; bytes[31]=30; bytes[33]=28;
    assert(m1_load(&p,bytes,62)==M1_FORMAT); /* nine values, otherwise valid */
    memmove(bytes+35,bytes+37,23);
    bytes[58]=11; bytes[31]=27; bytes[33]=25;
    assert(m1_load(&p,bytes,59)==M1_OK);
    assert(m1_run(&p,1,&y)==M1_OK && y==8);
    dlclose(lib);
    puts("M1 OK");
}
