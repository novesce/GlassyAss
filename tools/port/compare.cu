// SPDX-License-Identifier: GPL-3.0-only
// Compare the actual pixels from each GCC executable, including alpha.
#include <cuda_runtime.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(op) do { cudaError_t rc=(op); if (rc != cudaSuccess) { \
    fprintf(stderr,"%s: %s\n",#op,cudaGetErrorString(rc)); exit(1); } } while(0)

__global__ void compare(const unsigned *expected, const unsigned *got, unsigned n, unsigned *bad) {
    unsigned i=blockIdx.x*blockDim.x+threadIdx.x;
    if (i<n && expected[i]!=got[i]) atomicAdd(bad,1u);
}
int main(int argc, char **argv) {
    if (argc < 3) return 1;
    unsigned *expected=nullptr, *got=nullptr, *bad=nullptr, n=0;
    CHECK(cudaMalloc(&bad,sizeof *bad));
    for (int i=1; i<argc; ++i) {
        FILE *fp=fopen(argv[i],"rb");
        if (!fp || fseek(fp,0,SEEK_END)) return 1;
        long bytes=ftell(fp);
        if (bytes<=0 || bytes%4 || bytes>1<<27 || (i!=1 && n!=bytes/4)) return 1;
        n=bytes/4;
        rewind(fp);
        std::vector<unsigned> pixels(n);
        if (fread(pixels.data(),4,n,fp)!=n) return 1;
        fclose(fp);
        if (i==1) {
            CHECK(cudaMalloc(&expected,bytes));
            CHECK(cudaMalloc(&got,bytes));
            CHECK(cudaMemcpy(expected,pixels.data(),bytes,cudaMemcpyHostToDevice));
            continue;
        }
        CHECK(cudaMemset(bad,0,sizeof *bad));
        CHECK(cudaMemcpy(got,pixels.data(),bytes,cudaMemcpyHostToDevice));
        compare<<<(n+255)/256,256>>>(expected,got,n,bad);
        CHECK(cudaGetLastError());
        unsigned errors;
        CHECK(cudaMemcpy(&errors,bad,sizeof errors,cudaMemcpyDeviceToHost));
        printf("%u %u\n",n,errors);
    }
    CHECK(cudaFree(expected));
    CHECK(cudaFree(got));
    CHECK(cudaFree(bad));
}
