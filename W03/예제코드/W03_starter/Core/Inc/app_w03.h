#ifndef APP_W03_H
#define APP_W03_H
#include <stdint.h>

/* debugger Expressions 확인용 변수. 정의 위치는 예제 폴더의 app_w03.c */
extern volatile uint32_t app_led_count;   /* LD2 반전 횟수 */
extern volatile uint32_t app_button;      /* B1 읽은 값: 0 놓음, 1 누름 */
extern volatile uint32_t app_gpiob_odr;   /* GPIOB ODR 사본: bit 0 LD1, bit 7 LD2, bit 14 LD3 */
extern volatile uint32_t app_gpioc_idr;   /* GPIOC IDR 사본의 B1 bit(bit 13): 0 또는 0x2000 */

void App_Init(void);   /* main.c USER CODE 2: while(1) 전 1회 호출 */
void App_Step(void);   /* main.c USER CODE 3: while(1) 안에서 반복 호출 */

#endif
