/* train_case.py gas 결과(자동 생성) · model SHA256 23599bd66353
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 정상 · 1 일시 교란 · 2 지속 이상 */
#ifndef MODEL_PARAMS_H
#define MODEL_PARAMS_H
#define MODEL_IN 12            /* feature 수 = model 입력 */
#define MODEL_OUT 3           /* class 수 = model 출력 */
#define MODEL_IN_SCALE 9.932529181e-02f   /* input scale */
#define MODEL_IN_ZERO (24)        /* input zero_point */
/* 정규화 기준: 학습 data feature의 평균·표준편차 */
#define FEATURE_MEAN_INIT {3.179111481e+01f, 9.008693099e-01f, 8.552782440e+01f, 7.673231512e-02f, -6.682332611e+01f, -1.395046830e+00f, 2.105996552e+02f, 4.233255982e-02f, -3.577056408e+00f, -9.254909307e-02f, 8.363292694e+00f, 4.737267271e-02f}
#define FEATURE_STD_INIT {1.561694336e+02f, 5.887203217e+00f, 1.879804230e+02f, 2.340133786e-01f, 4.088357849e+02f, 1.229552650e+01f, 5.128510132e+02f, 1.813236773e-01f, 2.405891609e+01f, 7.071477175e-01f, 1.851456833e+01f, 2.021284699e-01f}
#endif
