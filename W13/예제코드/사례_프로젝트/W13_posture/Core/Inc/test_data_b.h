/* train_case.py posture_b 결과(자동 생성) · model SHA256 a8247f420ffa
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 바른 자세 · 1 앞으로 숙임 · 2 옆으로 기울임 */
#ifndef TEST_DATA_B_H
#define TEST_DATA_B_H
#include <stdint.h>
#include "model_params_b.h"
#define TEST_B_COUNT 8
/* 시험 data의 INT8 입력과 PC INT8 model 판정 class(보드 self-test 기준) */
static const int8_t kTestInputB[8][MODEL_B_IN] = {
    {-69, -56, -37, -60, -88, -59},
    {-67, -77, -39, -76, -99, -76},
    {-69, -58, -36, -53, -87, -76},
    {-75, -39, -60, -35, -47, 16},
    {-55, -85, -80, -70, -33, -77},
    {-60, -77, -90, -70, -27, -84},
    {-18, -54, -76, -59, -87, -55},
    {-113, -87, -81, -90, -80, -92}
};
static const uint8_t kTestClassB[8] = {0, 0, 0, 1, 1, 1, 2, 2};
#endif
