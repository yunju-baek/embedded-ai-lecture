/* train_case.py gas 결과(자동 생성) · model SHA256 23599bd66353
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 정상 · 1 일시 교란 · 2 지속 이상 */
#ifndef TEST_DATA_H
#define TEST_DATA_H
#include <stdint.h>
#include "model_params.h"
#define TEST_COUNT 8
/* 시험 data의 INT8 입력과 PC INT8 model 판정 class(보드 self-test 기준) */
static const int8_t kTestInput[8][MODEL_IN] = {
    {22, 22, 20, 21, 26, 25, 20, 22, 26, 25, 22, 22},
    {22, 23, 20, 21, 26, 25, 20, 22, 26, 25, 22, 22},
    {22, 23, 20, 21, 26, 25, 20, 22, 26, 25, 22, 22},
    {28, 28, 39, 21, 26, 25, 20, 22, 26, 26, 22, 22},
    {40, 37, 46, 21, 26, 25, 20, 22, 26, 26, 22, 22},
    {49, 44, 46, 21, 26, 25, 20, 22, 26, 26, 22, 22},
    {21, 23, 20, 21, 26, 25, 20, 22, -2, -12, 68, 32},
    {21, 23, 20, 21, 26, 25, 20, 22, -7, -22, 76, 35}
};
static const uint8_t kTestClass[8] = {0, 0, 0, 1, 1, 1, 2, 2};
#endif
