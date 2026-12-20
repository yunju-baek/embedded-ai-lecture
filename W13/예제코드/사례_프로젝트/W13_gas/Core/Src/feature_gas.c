/* 가스·불꽃·온도 30 s window 전처리: 1 s 집계 30개 → feature 12개 → 정규화 → INT8
 * 상수 출처: model_params.h(train_case.py gas 학습 결과) */
#include <math.h>
#include "feature_gas.h"
#include "model_params.h"

static const float kMean[MODEL_IN] = FEATURE_MEAN_INIT;
static const float kStd[MODEL_IN] = FEATURE_STD_INIT;
static const float kInScale = MODEL_IN_SCALE;     /* input scale */
static const int32_t kInZero = MODEL_IN_ZERO;     /* input zero_point */

/* 채널마다 기준선 편차·30 s 기울기·max−min·DO 감지 비율 → f[4 × 채널 + k]
 * h[0] = 가장 오래된 1 s 집계, h[WIN_SEC − 1] = 최신 집계(단위 ADC raw) */
void Feature_Compute(const agg_val_t h[WIN_SEC], const float base[3],
                     float f[MODEL_IN])
{
    for (int c = 0; c < 3; c++) {
        float recent = 0.0f, sum = 0.0f, sxy = 0.0f, sxx = 0.0f;
        float lo = h[0].mean[c], hi = h[0].mean[c], mean, t, ratio = 0.0f;

        for (int i = 0; i < WIN_SEC; i++) {
            float x = h[i].mean[c];
            sum += x;
            if (x < lo) lo = x;
            if (x > hi) hi = x;
            if (i >= WIN_SEC - RECENT_SEC) {
                recent += x;                 /* 최근 5 s 합 */
            }
        }
        mean = sum / (float)WIN_SEC;
        for (int i = 0; i < WIN_SEC; i++) {
            t = (float)i - (float)(WIN_SEC - 1) / 2.0f;
            sxy += t * (h[i].mean[c] - mean);
            sxx += t * t;
            if (c < 2) {
                ratio += h[i].do_ratio[c];   /* DO 감지 비율(가스·불꽃) */
            } else if (fabsf(h[i].mean[c] - base[c]) > TEMP_DEV_TH) {
                ratio += 1.0f;               /* 서미스터: 기준선 ± 임계값 초과 */
            }
        }
        f[4 * c + 0] = recent / (float)RECENT_SEC - base[c];  /* 기준선 편차 */
        f[4 * c + 1] = sxy / sxx;            /* 기울기(raw/s, 최소제곱) */
        f[4 * c + 2] = hi - lo;              /* max − min */
        f[4 * c + 3] = ratio / (float)WIN_SEC;
    }
}

/* 실수 → 반올림 + zero_point → INT8 범위(-128–127) 제한 */
static int8_t ToInt8(float a)
{
    float r;

    if (a <= (float)(-128 - kInZero)) {
        return -128;
    }
    if (a >= (float)(127 - kInZero)) {
        return 127;
    }
    r = (a >= 0.0f) ? floorf(a + 0.5f) : ceilf(a - 0.5f);
    return (int8_t)((int32_t)r + kInZero);
}

/* feature 12개 → 정규화 → INT8 12개. 반환값 = 정규화 값 절댓값 최대 */
float Feature_Quantize(const float f[MODEL_IN], int8_t q[MODEL_IN])
{
    float zmax = 0.0f;

    for (int i = 0; i < MODEL_IN; i++) {
        float z = (f[i] - kMean[i]) / kStd[i];   /* 정규화 */
        if (i % 4 != 3 && fabsf(z) > zmax) {   /* 입력 분포 확인: 연속값 feature 9개 */
            zmax = fabsf(z);                     /* 비율 feature(4번째)는 0–1 범위라 제외 */
        }
        q[i] = ToInt8(z / kInScale);
    }
    return zmax;
}
