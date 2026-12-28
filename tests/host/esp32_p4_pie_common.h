#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
static inline void pie_ensure_enabled(void){}
static inline int32_t pie_fpu_round_i32(float x){return (int32_t)lrintf(x);}
int32_t pie_sum_s8_aligned16(const int8_t*x,int c16);
void pie_gemm_mblk16_s8_vsmulas(const int8_t*a,const int8_t*b,int32_t k16,int32_t m,int32_t*acc,int32_t stride);
