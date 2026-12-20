/* 착석·자세 전처리: 구현 feature_posture.c, PC 학습 코드와 같은 식 */
#ifndef FEATURE_POSTURE_H
#define FEATURE_POSTURE_H
#include <stdint.h>
#include "model_params_a.h"
#include "model_params_b.h"

#define SEAT_WIN     60    /* model A window = 100 ms × 60 = 6 s */
#define POSTURE_WIN  100   /* model B window = 20 ms × 100 = 2 s */

/* 거리·PIR sample 1개(100 ms마다) */
typedef struct {
    uint16_t mm;     /* 거리(mm), 측정 실패 시 0 */
    uint8_t valid;   /* 1 = UltrasonicRead() 성공 */
    uint8_t pir;     /* PIR 출력 0 · 1 */
} seat_sample_t;

void FeatureA_Compute(const seat_sample_t s[SEAT_WIN], float f[MODEL_A_IN]);
void FeatureB_Compute(const int16_t w[POSTURE_WIN][3], float f[MODEL_B_IN]);
void FeatureA_Quantize(const float f[MODEL_A_IN], int8_t q[MODEL_A_IN]);
void FeatureB_Quantize(const float f[MODEL_B_IN], int8_t q[MODEL_B_IN]);

#endif
