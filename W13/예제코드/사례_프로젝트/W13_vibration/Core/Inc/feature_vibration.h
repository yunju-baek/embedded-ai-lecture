/* 진동 window 전처리: 구현 feature_vibration.c, PC 학습 코드와 같은 식 */
#ifndef FEATURE_VIBRATION_H
#define FEATURE_VIBRATION_H
#include <stdint.h>
#include "model_params.h"

#define WIN_LEN 128   /* window 1개 = 128 sample(200 Hz, 640 ms) */

/* window 128 × 3축(mg) → feature 12개: 축마다 mean·std·rms·peak(g) */
void Feature_Compute(const int16_t w[WIN_LEN][3], float f[MODEL_IN]);
/* feature 12개 → 정규화 → INT8 12개(model 입력) */
void Feature_Quantize(const float f[MODEL_IN], int8_t q[MODEL_IN]);

#endif
