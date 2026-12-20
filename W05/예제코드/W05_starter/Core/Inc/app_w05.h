#ifndef APP_W05_H
#define APP_W05_H
#include "FreeRTOS.h"
#include "task.h"

/* debugger Expressions 확인용 변수. 정의 위치는 예제 폴더의 app_w05.c */
extern TaskHandle_t app_led_id;                /* LedTask handle(TCB 주소) */
extern volatile uint32_t app_led_count;        /* LD2 반전 횟수 */
extern volatile uint32_t app_tick_hz;          /* tick 주파수: 1000 */
extern volatile uint32_t app_led_tick;         /* 최근 반전 시각(tick 수) */
extern volatile eTaskState app_led_state;      /* MonitorTask가 읽은 LedTask 상태 */
extern volatile uint32_t app_led_stack_free;   /* LedTask stack 최소 여유(words) */
extern volatile uint32_t app_heap_after_led;   /* LedTask 생성 뒤 heap 여유(B) */
extern volatile uint32_t app_heap_after_mon;   /* MonitorTask 생성 뒤 heap 여유(B) */

void App_CreateTasks(void);   /* main.c에서 scheduler 시작 전 1회 호출 */

#endif
