/* 착석·자세 전처리: model A(거리·PIR 7개)와 model B(가속도 6개)
 * 상수 출처: model_params_a.h·model_params_b.h(train_case.py 학습 결과) */
#include <math.h>
#include "feature_posture.h"

static const float kMeanA[MODEL_A_IN] = FEATURE_A_MEAN_INIT;
static const float kStdA[MODEL_A_IN] = FEATURE_A_STD_INIT;
static const float kMeanB[MODEL_B_IN] = FEATURE_B_MEAN_INIT;
static const float kStdB[MODEL_B_IN] = FEATURE_B_STD_INIT;

/* 거리 window 60개 → 거리 mean·std·min·max(m), 유효 비율, PIR HIGH 비율·전이 수 */
void FeatureA_Compute(const seat_sample_t s[SEAT_WIN], float f[MODEL_A_IN])
{
    float sum = 0.0f, var = 0.0f, lo = 0.0f, hi = 0.0f, mean = 0.0f, d;
    int n = 0, pir = 0, flips = 0;

    for (int i = 0; i < SEAT_WIN; i++) {
        pir += s[i].pir;
        if (i > 0 && s[i].pir != s[i - 1].pir) {
            flips++;                        /* PIR 0 ↔ 1 전이 */
        }
        if (!s[i].valid) {
            continue;                       /* 측정 실패 sample 제외 */
        }
        float m = (float)s[i].mm / 1000.0f; /* mm → m */
        if (n == 0 || m < lo) lo = m;
        if (n == 0 || m > hi) hi = m;
        sum += m;
        n++;
    }
    if (n > 0) {
        mean = sum / (float)n;
        for (int i = 0; i < SEAT_WIN; i++) {
            if (s[i].valid) {
                d = (float)s[i].mm / 1000.0f - mean;
                var += d * d;
            }
        }
        var /= (float)n;
    }
    f[0] = mean;
    f[1] = sqrtf(var);
    f[2] = lo;
    f[3] = hi;
    f[4] = (float)n / (float)SEAT_WIN;      /* 유효 비율 */
    f[5] = (float)pir / (float)SEAT_WIN;    /* PIR HIGH 비율 */
    f[6] = (float)flips;                    /* PIR 전이 수 */
}

/* 가속도 window 100 × 3축(mg) → 축마다 mean·std(g) */
void FeatureB_Compute(const int16_t w[POSTURE_WIN][3], float f[MODEL_B_IN])
{
    for (int a = 0; a < 3; a++) {
        float sum = 0.0f, var = 0.0f, mean, d;

        for (int i = 0; i < POSTURE_WIN; i++) {
            sum += (float)w[i][a] / 1000.0f;
        }
        mean = sum / (float)POSTURE_WIN;
        for (int i = 0; i < POSTURE_WIN; i++) {
            d = (float)w[i][a] / 1000.0f - mean;
            var += d * d;
        }
        f[2 * a + 0] = mean;
        f[2 * a + 1] = sqrtf(var / (float)POSTURE_WIN);
    }
}

/* 실수 → 반올림 + zero_point → INT8 범위(-128–127) 제한 */
static int8_t ToInt8(float a, int32_t zero)
{
    float r;

    if (a <= (float)(-128 - zero)) {
        return -128;
    }
    if (a >= (float)(127 - zero)) {
        return 127;
    }
    r = (a >= 0.0f) ? floorf(a + 0.5f) : ceilf(a - 0.5f);
    return (int8_t)((int32_t)r + zero);
}

/* feature → (값 - 평균) / 표준편차 → INT8(model A 7개) */
void FeatureA_Quantize(const float f[MODEL_A_IN], int8_t q[MODEL_A_IN])
{
    for (int i = 0; i < MODEL_A_IN; i++) {
        float z = (f[i] - kMeanA[i]) / kStdA[i];
        q[i] = ToInt8(z / MODEL_A_IN_SCALE, MODEL_A_IN_ZERO);
    }
}

/* feature → (값 - 평균) / 표준편차 → INT8(model B 6개) */
void FeatureB_Quantize(const float f[MODEL_B_IN], int8_t q[MODEL_B_IN])
{
    for (int i = 0; i < MODEL_B_IN; i++) {
        float z = (f[i] - kMeanB[i]) / kStdB[i];
        q[i] = ToInt8(z / MODEL_B_IN_SCALE, MODEL_B_IN_ZERO);
    }
}
