/* train_case.py posture_b 결과(자동 생성) · model SHA256 a8247f420ffa
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 바른 자세 · 1 앞으로 숙임 · 2 옆으로 기울임 */
#ifndef MODEL_PARAMS_B_H
#define MODEL_PARAMS_B_H
#define MODEL_B_IN 6            /* feature 수 = model 입력 */
#define MODEL_B_OUT 3           /* class 수 = model 출력 */
#define MODEL_B_IN_SCALE 3.953066096e-02f   /* input scale */
#define MODEL_B_IN_ZERO (-65)        /* input zero_point */
/* 정규화 기준: 학습 data feature의 평균·표준편차 */
#define FEATURE_B_MEAN_INIT {-3.224534914e-03f, 1.741228998e-02f, 8.648967743e-01f, 1.905309595e-02f, 2.268624902e-01f, 2.475306578e-02f}
#define FEATURE_B_STD_INIT {3.196006417e-01f, 1.037956215e-02f, 1.185060069e-01f, 1.029115729e-02f, 2.908577919e-01f, 1.009026077e-02f}
#endif
