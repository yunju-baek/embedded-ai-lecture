/* train_case.py shock 결과(자동 생성) · model SHA256 3c50fc5d58e9
 * data: synthetic (case_data.py); no physical sensor recording
 * class: 0 노크 · 1 들어 올림 · 2 강한 타격 · 3 단순 진동 */
#ifndef TEST_DATA_H
#define TEST_DATA_H
#include <stdint.h>
#include "model_params.h"
#define TEST_COUNT 8
/* 시험 data의 INT8 입력과 PC INT8 model 판정 class(보드 self-test 기준) */
static const int8_t kTestInput[8][MODEL_IN] = {
    {-17, -33, -23, -30, -32, -50, -43, -41, -41, -51, -46, -41, 34},
    {-14, -55, -49, -45, -20, -47, -40, -40, -38, -54, -50, -43, -42},
    {-42, -38, -45, -45, 56, -13, -39, -45, 7, -21, -35, -44, 9},
    {-40, -44, -45, -40, 51, -4, -35, -42, 69, 8, -21, -41, -11},
    {-8, 17, 23, 8, -28, 48, 53, 40, -30, 21, 24, 20, -45},
    {-53, -13, -11, -5, -4, 23, 27, 33, -51, 7, 19, 24, -62},
    {-18, -44, -44, -44, -31, -48, -47, -45, -39, -48, -48, -44, -59},
    {2, -50, -47, -45, -41, -43, -43, -43, -42, -41, -41, -40, -45}
};
static const uint8_t kTestClass[8] = {0, 0, 1, 1, 2, 2, 3, 3};
#endif
