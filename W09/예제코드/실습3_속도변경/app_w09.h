#ifndef APP_W09_H
#define APP_W09_H
#include "FreeRTOS.h"
#include "task.h"

/* debugger Expressions 확인용 변수. 정의 위치는 app_w09.c */
extern volatile uint32_t app_isr_count;      /* ISR 실행 횟수 */
extern volatile uint32_t app_button_count;   /* ButtonTask 처리 횟수 */
extern volatile uint32_t app_blink_ms;       /* LD1 반전 주기(ms) */

void App_CreateTasks(void);   /* main.c에서 scheduler 시작 전 1회 호출 */

#endif
