/* 기준 입력 8개: 공통_예제 artifacts/preprocessing.h의 kGoldenInput
 * feature 순서 mean·std·rms·peak
 * 정규화 → INT8 양자화(scale 0.01647, zero_point 15) 결과 */
#ifndef TEST_DATA_H
#define TEST_DATA_H
#include <stdint.h>

static const int8_t kTestInput[8][4] = {
    {33, 1, 1, -21},          /* 0 정상. PC 출력 {127, -127} */
    {85, 6, 8, -20},          /* 1 정상. PC 출력 {127, -127} */
    {40, 5, 5, -30},          /* 2 정상. PC 출력 {127, -128} */
    {46, 1, 1, -25},          /* 3 정상. PC 출력 {127, -128} */
    {65, 121, 121, 114},      /* 4 이상. PC 출력 {-128, 127} */
    {23, 123, 122, 97},       /* 5 이상. PC 출력 {-128, 127} */
    {74, 127, 127, 109},      /* 6 이상. PC 출력 {-128, 127} */
    {20, 116, 115, 106},      /* 7 이상. PC 출력 {-128, 127} */
};

/* 정답 class(label): 0 정상, 1 이상 */
static const uint8_t kTestLabel[8] = {0, 0, 0, 0, 1, 1, 1, 1};

#endif
