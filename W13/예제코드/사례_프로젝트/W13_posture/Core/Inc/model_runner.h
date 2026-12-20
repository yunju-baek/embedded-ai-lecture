/* TFLM wrapper(model 2개): C 코드(app_posture.c)에서 호출
 * 구현: model_runner.cc(C++), 입력·출력 길이: model_params_a.h·model_params_b.h */
#ifndef MODEL_RUNNER_H
#define MODEL_RUNNER_H
#include <stdbool.h>
#include <stdint.h>
#include "model_params_a.h"
#include "model_params_b.h"

#ifdef __cplusplus
extern "C" {          /* C++ 함수를 C 함수 이름 규칙으로 공개 */
#endif

bool ModelA_Init(void);           /* model A(착석) 초기화, 성공 시 true */
bool ModelB_Init(void);           /* model B(자세) 초기화, 성공 시 true */
bool ModelA_Run(const int8_t input[MODEL_A_IN], int8_t output[MODEL_A_OUT]);
bool ModelB_Run(const int8_t input[MODEL_B_IN], int8_t output[MODEL_B_OUT]);
uint32_t Model_ArenaUsed(int which);  /* 0 = arena A, 1 = arena B 사용량(B) */

#ifdef __cplusplus
}
#endif

#endif
