/* 가스·불꽃·온도 window 전처리: 구현 feature_gas.c, PC 학습 코드와 같은 식 */
#ifndef FEATURE_GAS_H
#define FEATURE_GAS_H
#include <stdint.h>
#include "model_params.h"

#define WIN_SEC      30      /* window = 1 s 집계 30개(30 s) */
#define RECENT_SEC   5       /* 기준선 편차에 쓰는 최근 집계 수 */
#define TEMP_DEV_TH  40.0f   /* 서미스터 감지 기준: 기준선 ± 40 raw */

/* 1 s 집계 1개: 채널 평균(0 MQ-2 · 1 불꽃 · 2 서미스터)과 DO 감지 비율 */
typedef struct {
    float mean[3];        /* ADC raw 평균(0–4095) */
    float do_ratio[2];    /* 10 sample 중 감지 비율(0 가스 · 1 불꽃) */
} agg_val_t;

/* 집계 30개 + 기준선 3개 → feature 12개 */
void Feature_Compute(const agg_val_t h[WIN_SEC], const float base[3],
                     float f[MODEL_IN]);
/* 정규화·INT8 양자화. 반환값 = 연속값 feature 9개(편차·기울기·max−min)의 |z| 최대 */
float Feature_Quantize(const float f[MODEL_IN], int8_t q[MODEL_IN]);

#endif
