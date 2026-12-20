/* train_case.py vibration 결과(자동 생성) · model SHA256 86c461c5b71a
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 정지 · 1 정상 회전 · 2 불균형 · 3 마찰 부하 */
#ifndef MODEL_PARAMS_H
#define MODEL_PARAMS_H
#define MODEL_IN 12            /* feature 수 = model 입력 */
#define MODEL_OUT 4           /* class 수 = model 출력 */
#define MODEL_IN_SCALE 3.678347915e-02f   /* input scale */
#define MODEL_IN_ZERO (-13)        /* input zero_point */
/* 정규화 기준: 학습 data feature의 평균·표준편차 */
#define FEATURE_MEAN_INIT {2.889252210e-04f, 6.636718661e-02f, 8.856775612e-02f, 1.895956248e-01f, 4.832013656e-05f, 6.644156575e-02f, 8.795776963e-02f, 1.899186671e-01f, 9.974961281e-01f, 3.625764325e-02f, 9.986197948e-01f, 1.093087792e+00f}
#define FEATURE_STD_INIT {5.018536374e-02f, 6.355483085e-02f, 5.584120750e-02f, 1.325314492e-01f, 5.003479496e-02f, 6.349266320e-02f, 5.668084323e-02f, 1.356207877e-01f, 3.920799121e-03f, 3.051827289e-02f, 4.153708927e-03f, 1.027336940e-01f}
#endif
