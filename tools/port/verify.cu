// SPDX-License-Identifier: GPL-3.0-only
#include <cuda_runtime.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "eval.h"
extern "C" int cpu_errors(const int *);
#define CHECK(op) do { cudaError_t rc=(op); if (rc != cudaSuccess) { \
    fprintf(stderr,"%s: %s\n",#op,cudaGetErrorString(rc)); exit(1); } } while(0)

__global__ void verify(const int *data, int *errors) {
    int row=blockIdx.x*blockDim.x+threadIdx.x;
    if (row>=ROWS) return;
    int failures=mismatch(data+row*WIDTH);
    if (failures) atomicAdd(errors,failures);
}
int main() {
    std::vector<int> samples(ROWS*WIDTH);
    size_t bytes=samples.size()*sizeof(int);
    if (fread(samples.data(),1,bytes,stdin)!=bytes || fgetc(stdin)!=EOF) return 1;
    int cpu=cpu_errors(samples.data()), gpu, *data, *errors;
    CHECK(cudaMalloc(&data,bytes));
    CHECK(cudaMalloc(&errors,sizeof gpu));
    CHECK(cudaMemset(errors,0,sizeof gpu));
    CHECK(cudaMemcpy(data,samples.data(),bytes,cudaMemcpyHostToDevice));
    verify<<<(ROWS+127)/128,128>>>(data,errors);
    CHECK(cudaGetLastError());
    CHECK(cudaMemcpy(&gpu,errors,sizeof gpu,cudaMemcpyDeviceToHost));
    CHECK(cudaFree(data));
    CHECK(cudaFree(errors));
    printf("Java reference, %d results. GCC mismatches %d, CUDA mismatches %d\n",ROWS*RESULTS,cpu,gpu);
    return cpu || gpu;
}
