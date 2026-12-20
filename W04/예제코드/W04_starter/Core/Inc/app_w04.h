#ifndef APP_W04_H
#define APP_W04_H
#include <stdint.h>

/* debugger Expressions 확인용 변수. 정의 위치는 예제 폴더의 app_w04.c */
extern volatile uint32_t app_mode;            /* 현재 모드(상태 변수): 값은 app_w04.c의 MODE_ 상수 */
extern volatile uint32_t app_led_count;       /* LD2 반전 횟수 */
extern volatile uint32_t app_led_tick;        /* 반전 기준 시각(ms): BLINK 시작·최근 반전 */
extern volatile uint32_t app_button_raw;      /* B1 raw 값: 0 놓음, 1 누름 */
extern volatile uint32_t app_raw_edge_count;  /* raw edge 횟수: 0 → 1(bounce 포함) */
extern volatile uint32_t app_press_count;     /* 확정 누름 횟수(debounce 뒤) */
extern volatile uint32_t app_press_ms;        /* 최근 누름 시간(ms) */
extern volatile uint32_t app_step_count;      /* App_Step 호출 횟수 */

void App_Init(void);   /* main.c USER CODE 2: while(1) 전 1회 호출 */
void App_Step(void);   /* main.c USER CODE 3: while(1) 안에서 반복 호출 */

#endif
