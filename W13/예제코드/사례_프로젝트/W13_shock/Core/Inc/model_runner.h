/* TFLM wrapper 함수 3개: C 코드(app_*.c)에서 호출
 * 구현: model_runner.cc(C++), 입력·출력 길이: model_params.h */
#ifndef MODEL_RUNNER_H
#define MODEL_RUNNER_H
#include <stdbool.h>
#include <stdint.h>
#include "model_params.h"

#ifdef __cplusplus
extern "C" {          /* C++ 함수를 C 함수 이름 규칙으로 공개 */
#endif

bool Model_Init(void);            /* 초기화 1회. 성공 시 true */
/* 추론 1회: 입력 INT8 MODEL_IN개 → 출력 INT8 MODEL_OUT개. 성공 시 true */
bool Model_Run(const int8_t input[MODEL_IN], int8_t output[MODEL_OUT]);
uint32_t Model_ArenaUsed(void);   /* tensor arena 사용량(B) */

#ifdef __cplusplus
}
#endif

#endif
