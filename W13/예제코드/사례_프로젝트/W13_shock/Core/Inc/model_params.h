/* train_case.py shock 결과(자동 생성) · model SHA256 3c50fc5d58e9
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 노크 · 1 들어 올림 · 2 강한 타격 · 3 단순 진동 */
#ifndef MODEL_PARAMS_H
#define MODEL_PARAMS_H
#define MODEL_IN 13            /* feature 수 = model 입력 */
#define MODEL_OUT 4           /* class 수 = model 출력 */
#define MODEL_IN_SCALE 3.502800316e-02f   /* input scale */
#define MODEL_IN_ZERO (-28)        /* input zero_point */
/* 정규화 기준: 학습 data feature의 평균·표준편차 */
#define FEATURE_MEAN_INIT {-1.097456203e-03f, 8.402739465e-02f, 6.109523773e-01f, 4.933515787e-01f, -1.009348314e-03f, 8.468501270e-02f, 6.192865372e-01f, 5.058544874e-01f, 1.007796526e+00f, 8.402857184e-02f, 6.013695598e-01f, 4.527033865e-01f, 3.826666176e-01f}
#define FEATURE_STD_INIT {7.674860954e-02f, 7.785868645e-02f, 7.236051559e-01f, 7.021525502e-01f, 7.769643515e-02f, 8.110622317e-02f, 7.486891150e-01f, 7.322432995e-01f, 2.019287646e-02f, 7.768685371e-02f, 6.668786407e-01f, 6.753687859e-01f, 1.022920981e-01f}
#endif
