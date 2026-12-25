// SPDX-License-Identifier: GPL-3.0-only
// Feed fixed 320x480 RGB565 framebuffer captures from the Android 1.0
// HVGA-P emulator in landscape. Compare only the bottom dock while paging
// Home. The capture is column-major when viewed in this orientation.
// nvcc -O2 -arch=native tools/bench-legacy.cu -o build/bench-legacy
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cuda_runtime.h>

constexpr int W=464, H=36+20, TOP=320-8-H, N=W*H, CASES=64;
#define CHECK(expr) do { cudaError_t err=(expr); if (err!=cudaSuccess) { \
    fprintf(stderr,"%s\n",cudaGetErrorString(err)); return 1; } } while(0)

// Test reusing the first frame with nearest-sample blocks 1x1 .. 8x8.
// Count unequal output pixels, including any unexpected motion in the strip.
__global__ void compare(const uint16_t *base,const uint16_t *frame,unsigned *errors) {
    int candidate=blockIdx.y, i=blockIdx.x*blockDim.x+threadIdx.x;
    if (i>=N) return;
    int sx=1+candidate%8, sy=1+candidate/8;
    int pos=(i/W/sy*sy)*W+(i%W/sx*sx);
    if (base[pos]!=frame[i]) atomicAdd(errors+candidate,1u);
}

int main(int argc,char **argv) {
    if (argc<3 || argc>1000) {
        fprintf(stderr,"Pass at least two unpacked RGB565 frames from the same Legacy layout\n");
        return 2;
    }
    static uint16_t screen[480*320], strip[N];
    uint16_t *base, *frame;
    unsigned *errors, result[CASES];
    CHECK(cudaMalloc(&base,sizeof strip));
    CHECK(cudaMalloc(&frame,sizeof strip));
    CHECK(cudaMalloc(&errors,sizeof result));
    CHECK(cudaMemset(errors,0,sizeof result));
    for(int f=1; f<argc; ++f) {
        FILE *in=fopen(argv[f],"rb");
        if (!in || fread(screen,1,sizeof screen,in)!=sizeof screen || fgetc(in)!=EOF) return 2;
        fclose(in);
        for(int y=0;y<H;++y)
            for(int x=0;x<W;++x)
                strip[y*W+x]=screen[(x+8)*320+319-(y+TOP)];
        CHECK(cudaMemcpy(frame,strip,sizeof strip,cudaMemcpyHostToDevice));
        if(f==1) CHECK(cudaMemcpy(base,frame,sizeof strip,cudaMemcpyDeviceToDevice));
        compare<<<dim3((N+255)/256,CASES),256>>>(base,frame,errors);
        CHECK(cudaGetLastError());
    }
    CHECK(cudaMemcpy(result,errors,sizeof result,cudaMemcpyDeviceToHost));
    int best=0;
    for(int i=0;i<CASES;++i)
        if(!result[i] && (1+i%8)*(1+i/8)>(1+best%8)*(1+best/8)) best=i;
    printf("%d frames, %d candidate block sizes, %d comparisons, %u mismatches at 1x1, %u at 2x2\n",
            argc-1,CASES,(argc-1)*N*CASES,result[0],result[9]);
    if (!result[0]) printf("Largest exact reuse block %dx%d\n",1+best%8,1+best/8);
    CHECK(cudaFree(errors));
    CHECK(cudaFree(frame));
    CHECK(cudaFree(base));
    return result[0]!=0;
}
