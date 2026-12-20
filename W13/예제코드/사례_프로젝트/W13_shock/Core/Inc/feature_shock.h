/* 충격 사건 구간 전처리: 구현 feature_shock.c, PC 학습 코드와 같은 식 */
#ifndef FEATURE_SHOCK_H
#define FEATURE_SHOCK_H
#include <stdint.h>
#include "model_params.h"

#define EVENT_PRE  30   /* 사건 전 sample(10 ms 간격, 300 ms) */
#define EVENT_POST 70   /* 사건 뒤 sample(700 ms) */
#define EVENT_LEN  100  /* 사건 구간 = 30 + 70 sample, item 600 B */

/* 사건 구간 100 × 3축(mg) → feature 13개 */
void Feature_Compute(const int16_t w[EVENT_LEN][3], float f[MODEL_IN]);
/* feature 13개 → 정규화 → INT8 13개(model 입력) */
void Feature_Quantize(const float f[MODEL_IN], int8_t q[MODEL_IN]);

#endif
