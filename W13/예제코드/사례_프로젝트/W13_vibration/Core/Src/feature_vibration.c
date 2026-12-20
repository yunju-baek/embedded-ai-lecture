/* 진동 window 전처리: raw 128 × 3축 → feature 12개 → 정규화 → INT8
 * 상수 출처: model_params.h(train_case.py vibration 학습 결과) */
#include <math.h>
#include "feature_vibration.h"
#include "model_params.h"

static const float kMean[MODEL_IN] = FEATURE_MEAN_INIT;
static const float kStd[MODEL_IN] = FEATURE_STD_INIT;
static const float kInScale = MODEL_IN_SCALE;     /* input scale */
static const int32_t kInZero = MODEL_IN_ZERO;     /* input zero_point */

/* 축마다 mean·std·rms·peak(단위 g) → f[4 × 축 + k] */
void Feature_Compute(const int16_t w[WIN_LEN][3], float f[MODEL_IN])
{
    for (int a = 0; a < 3; a++) {
        float sum = 0.0f, sq = 0.0f, peak = 0.0f, var = 0.0f;
        float x, mean, d;

        for (int i = 0; i < WIN_LEN; i++) {
            x = (float)w[i][a] / 1000.0f;   /* mg → g */
            sum += x;                       /* 합: mean */
            sq += x * x;                    /* 제곱합: rms */
            if (fabsf(x) > peak) {
                peak = fabsf(x);            /* 절댓값 최대: peak */
            }
        }
        mean = sum / (float)WIN_LEN;
        for (int i = 0; i < WIN_LEN; i++) {
            d = (float)w[i][a] / 1000.0f - mean;
            var += d * d;                   /* 편차 제곱합: std */
        }
        f[4 * a + 0] = mean;
        f[4 * a + 1] = sqrtf(var / (float)WIN_LEN);
        f[4 * a + 2] = sqrtf(sq / (float)WIN_LEN);
        f[4 * a + 3] = peak;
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

/* feature 12개 → (값 - 평균) / 표준편차 → INT8 12개 */
void Feature_Quantize(const float f[MODEL_IN], int8_t q[MODEL_IN])
{
    for (int i = 0; i < MODEL_IN; i++) {
        float z = (f[i] - kMean[i]) / kStd[i];   /* 정규화 */
        q[i] = ToInt8(z / kInScale);
    }
}
