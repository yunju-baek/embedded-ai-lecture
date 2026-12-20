/* window 전처리: feature 4개 → 정규화 → INT8 양자화
 * 구현: feature_w13.c. W11 Colab 전처리와 동일 식 */
#ifndef FEATURE_W13_H
#define FEATURE_W13_H
#include <stdint.h>

/* sample n개 → feature 4개(f[0] mean, [1] std, [2] rms, [3] peak) */
void Feature_Compute(const float *x, uint32_t n, float f[4]);
/* feature 4개 → 정규화 → INT8 4개(model 입력) */
void Feature_Quantize(const float f[4], int8_t q[4]);

#endif
