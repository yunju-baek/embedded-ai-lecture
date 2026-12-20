/* train_case.py vibration 결과(자동 생성) · model SHA256 86c461c5b71a
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 정지 · 1 정상 회전 · 2 불균형 · 3 마찰 부하 */
#ifndef TEST_DATA_H
#define TEST_DATA_H
#include <stdint.h>
#include "model_params.h"
#define TEST_COUNT 8
/* 시험 data의 INT8 입력과 PC INT8 model 판정 class(보드 self-test 기준) */
static const int8_t kTestInput[8][MODEL_IN] = {
    {-3, -40, -47, -46, -19, -40, -49, -47, 3, -43, -5, -36},
    {9, -40, -36, -42, 2, -40, -42, -44, -5, -43, -12, -36},
    {-29, -31, -38, -35, -38, -31, -30, -32, -12, -33, -19, -29},
    {23, -28, -20, -25, -16, -28, -40, -38, -7, -32, -14, -30},
    {-28, 3, -4, -14, -52, 2, 5, -3, -15, -13, -18, -22},
    {-59, 17, 22, 14, -53, 16, 18, 0, -40, -2, -38, -16},
    {-17, 2, -7, 25, -28, 0, -7, 42, 36, 31, 50, 65},
    {32, -17, -7, -9, -52, -10, -6, 9, -95, 14, -83, 15}
};
static const uint8_t kTestClass[8] = {0, 0, 1, 1, 2, 2, 3, 3};
#endif
