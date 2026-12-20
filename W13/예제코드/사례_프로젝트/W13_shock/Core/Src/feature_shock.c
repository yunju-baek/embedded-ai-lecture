/* 충격 사건 구간 전처리: raw 100 × 3축 → feature 13개 → 정규화 → INT8
 * 상수 출처: model_params.h(train_case.py shock 학습 결과) */
#include <math.h>
#include "feature_shock.h"
#include "model_params.h"

static const float kMean[MODEL_IN] = FEATURE_MEAN_INIT;
static const float kStd[MODEL_IN] = FEATURE_STD_INIT;
static const float kInScale = MODEL_IN_SCALE;     /* input scale */
static const int32_t kInZero = MODEL_IN_ZERO;     /* input zero_point */

/* 축마다 mean·std·peak-to-peak·최대 차분(g) 12개 + 크기 최대 위치 1개 */
void Feature_Compute(const int16_t w[EVENT_LEN][3], float f[MODEL_IN])
{
    float mag[EVENT_LEN];
    float msum = 0.0f, mmean, best = -1.0f;
    int pos = 0;

    for (int a = 0; a < 3; a++) {
        float sum = 0.0f, var = 0.0f, lo, hi, dmax = 0.0f;
        float x, prev, mean, d;

        lo = hi = prev = (float)w[0][a] / 1000.0f;
        for (int i = 0; i < EVENT_LEN; i++) {
            x = (float)w[i][a] / 1000.0f;   /* mg → g */
            sum += x;
            if (x < lo) lo = x;             /* 최솟값 */
            if (x > hi) hi = x;             /* 최댓값 */
            if (fabsf(x - prev) > dmax) {
                dmax = fabsf(x - prev);     /* 이웃 sample 차이 최대 */
            }
            prev = x;
        }
        mean = sum / (float)EVENT_LEN;
        for (int i = 0; i < EVENT_LEN; i++) {
            d = (float)w[i][a] / 1000.0f - mean;
            var += d * d;
        }
        f[4 * a + 0] = mean;
        f[4 * a + 1] = sqrtf(var / (float)EVENT_LEN);
        f[4 * a + 2] = hi - lo;             /* peak-to-peak */
        f[4 * a + 3] = dmax;
    }
    /* 크기 |a| 가 window 평균에서 가장 멀어진 위치 → 0–1 */
    for (int i = 0; i < EVENT_LEN; i++) {
        float x = (float)w[i][0] / 1000.0f;
        float y = (float)w[i][1] / 1000.0f;
        float z = (float)w[i][2] / 1000.0f;
        mag[i] = sqrtf(x * x + y * y + z * z);
        msum += mag[i];
    }
    mmean = msum / (float)EVENT_LEN;
    for (int i = 0; i < EVENT_LEN; i++) {
        if (fabsf(mag[i] - mmean) > best) {
            best = fabsf(mag[i] - mmean);
            pos = i;
        }
    }
    f[12] = (float)pos / (float)(EVENT_LEN - 1);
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

/* feature 13개 → (값 - 평균) / 표준편차 → INT8 13개 */
void Feature_Quantize(const float f[MODEL_IN], int8_t q[MODEL_IN])
{
    for (int i = 0; i < MODEL_IN; i++) {
        float z = (f[i] - kMean[i]) / kStd[i];   /* 정규화 */
        q[i] = ToInt8(z / kInScale);
    }
}
