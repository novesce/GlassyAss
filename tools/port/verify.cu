// SPDX-License-Identifier: GPL-3.0-only
#include <cuda_runtime.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "eval.h"
extern "C" int cpu_errors(const int *, int);
#define CHECK(op) do { cudaError_t rc=(op); if (rc != cudaSuccess) { \
    fprintf(stderr,"%s: %s\n",#op,cudaGetErrorString(rc)); exit(1); } } while(0)

__global__ void verify(const int *data, int *errors, int rows) {
    int row=blockIdx.x*blockDim.x+threadIdx.x;
    if (row>=rows) return;
    int failures=mismatch(data+row*WIDTH);
    if (failures) atomicAdd(errors,failures);
}

int main() {
    // The full app scan can have thousands of columns. Stream at most
    // 256 rows at a time through the same host and device allocations.
    constexpr int chunk=256;
    std::vector<int> samples(chunk*WIDTH);
    int cpu=0, gpu, *data, *errors;
    CHECK(cudaMalloc(&data,samples.size()*sizeof(int)));
    CHECK(cudaMalloc(&errors,sizeof gpu));
    CHECK(cudaMemset(errors,0,sizeof gpu));
    for (int start=0; start<ROWS; start+=chunk) {
        int n=ROWS-start < chunk ? ROWS-start : chunk;
        size_t bytes=(size_t)n*WIDTH*sizeof(int);
        if (fread(samples.data(),1,bytes,stdin)!=bytes) return 1;
        cpu+=cpu_errors(samples.data(), n);
        CHECK(cudaMemcpy(data,samples.data(),bytes,cudaMemcpyHostToDevice));
        verify<<<(n+127)/128,128>>>(data,errors,n);
        CHECK(cudaGetLastError());
    }
    if (fgetc(stdin)!=EOF || ferror(stdin)) return 1;
    CHECK(cudaMemcpy(&gpu,errors,sizeof gpu,cudaMemcpyDeviceToHost));
    CHECK(cudaFree(data));
    CHECK(cudaFree(errors));
    printf("Java reference, %d results. GCC mismatches %d, CUDA mismatches %d\n",ROWS*RESULTS,cpu,gpu);
    return cpu || gpu;
}
