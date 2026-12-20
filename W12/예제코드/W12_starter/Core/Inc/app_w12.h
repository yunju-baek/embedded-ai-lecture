#ifndef APP_W12_H
#define APP_W12_H
#include "FreeRTOS.h"
#include "task.h"

/* debugger Expressions 확인용 변수. 정의 위치는 app_w12.c */
extern volatile int32_t app_status;       /* 실행 상태 */
extern volatile uint32_t app_infer_count; /* 주기 추론 횟수 */
extern volatile int32_t app_out[2];       /* output tensor 값 */
extern volatile uint32_t app_class;       /* 판정 class */
extern volatile uint32_t app_correct;     /* 정답 횟수 */
extern volatile uint32_t app_arena_used;  /* arena 사용량(B) */
extern volatile uint32_t app_ticks_100;   /* 추론 100회 합계 tick */

void App_CreateTasks(void);   /* main.c에서 scheduler 시작 전 1회 */

#endif
