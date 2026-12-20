/* window 전처리: feature 4개 → 정규화 → INT8 양자화
 * 상수 출처: 공통_예제 artifacts/preprocessing.h(W11 학습 결과) */
#include <math.h>
#include "feature_w13.h"

/* 정규화 기준: 학습 데이터 feature 4개의 평균·표준편차 */
static const float kMean[4] = {
    1.991586946e-02f, 6.589255929e-01f,
    6.611155272e-01f, 1.219770670e+00f};
static const float kStd[4] = {
    4.936984554e-02f, 1.016377136e-01f,
    1.013602689e-01f, 3.262799680e-01f};
static const float kInScale = 1.647377759e-02f;   /* input scale */
static const int32_t kInZero = 15;            /* input zero_point */

/* sample n개 → mean·std·rms·peak */
void Feature_Compute(const float *x, uint32_t n, float f[4])
{
    float sum = 0.0f, sq = 0.0f, peak = 0.0f, var = 0.0f;
    float mean, d;

    for (uint32_t i = 0; i < n; i++) {
        sum += x[i];                   /* 합: mean */
        sq += x[i] * x[i];             /* 제곱합: rms */
        if (fabsf(x[i]) > peak) {
            peak = fabsf(x[i]);        /* 절댓값 최대: peak */
        }
    }
    mean = sum / (float)n;
    for (uint32_t i = 0; i < n; i++) {
        d = x[i] - mean;
        var += d * d;                  /* 편차 제곱합: std */
    }
    f[0] = mean;
    f[1] = sqrtf(var / (float)n);
    f[2] = sqrtf(sq / (float)n);
    f[3] = peak;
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

/* feature 4개 → (값 - 평균) / 표준편차 → INT8 환산 */
void Feature_Quantize(const float f[4], int8_t q[4])
{
    for (int i = 0; i < 4; i++) {
        float z = (f[i] - kMean[i]) / kStd[i];   /* 정규화 */
        q[i] = ToInt8(z / kInScale);
    }
}
