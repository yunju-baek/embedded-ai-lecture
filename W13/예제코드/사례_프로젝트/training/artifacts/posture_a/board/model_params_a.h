/* train_case.py posture_a 결과(자동 생성) · model SHA256 a4d7eb207f73
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 부재 · 1 정지 · 2 움직임 */
#ifndef MODEL_PARAMS_A_H
#define MODEL_PARAMS_A_H
#define MODEL_A_IN 7            /* feature 수 = model 입력 */
#define MODEL_A_OUT 3           /* class 수 = model 출력 */
#define MODEL_A_IN_SCALE 2.792522125e-02f   /* input scale */
#define MODEL_A_IN_ZERO (-17)        /* input zero_point */
/* 정규화 기준: 학습 data feature의 평균·표준편차 */
#define FEATURE_A_MEAN_INIT {8.959912062e-01f, 4.712669179e-02f, 8.041263819e-01f, 9.878869653e-01f, 8.564516306e-01f, 2.984986007e-01f, 1.578815699e+00f}
#define FEATURE_A_STD_INIT {6.381870508e-01f, 5.326316878e-02f, 6.766583920e-01f, 6.133475304e-01f, 1.098080873e-01f, 2.620893121e-01f, 1.144406080e+00f}
#endif
