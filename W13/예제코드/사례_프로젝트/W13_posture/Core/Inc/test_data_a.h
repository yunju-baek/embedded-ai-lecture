/* train_case.py posture_a 결과(자동 생성) · model SHA256 a4d7eb207f73
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 부재 · 1 정지 · 2 움직임 */
#ifndef TEST_DATA_A_H
#define TEST_DATA_A_H
#include <stdint.h>
#include "model_params_a.h"
#define TEST_A_COUNT 8
/* 시험 data의 INT8 입력과 PC INT8 model 판정 class(보드 self-test 기준) */
static const int8_t kTestInputA[8][MODEL_A_IN] = {
    {59, -37, 57, 60, -57, -58, -66},
    {17, -35, 17, 16, -8, -58, -66},
    {43, -36, 42, 43, -73, -58, -66},
    {-49, -43, -43, -54, 30, -49, -4},
    {-45, -41, -40, -50, -14, -33, -4},
    {-39, -39, -35, -43, 19, -46, -4},
    {-39, 17, -42, -34, -19, 36, -4},
    {-43, 72, -52, -33, -68, 29, -4}
};
static const uint8_t kTestClassA[8] = {0, 0, 0, 1, 1, 1, 2, 2};
#endif
