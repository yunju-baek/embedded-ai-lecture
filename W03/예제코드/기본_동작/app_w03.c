/* W03 기본 동작: HAL_Delay로 LD2(PB7) 점멸, B1(PC13) 상태를 LD1(PB0)에 반영(polling)
 * 실행 흐름: App_Init(1회, LED 3개 1초 켜짐) → while(1) 안 App_Step 반복: B1 읽기 → LD1 → LD2 반전 → 대기
 * 결과 확인: LD1·LD2 + debugger Expressions(app_led_count, app_button, app_gpiob_odr, app_gpioc_idr) */
#include "app_w03.h"
#include "main.h"

#define BLINK_MS  500U    /* LD2 반전 간격 500 ms */
#define START_MS  1000U   /* 시작 표시 시간 1000 ms */

volatile uint32_t app_led_count;   /* LD2 반전 횟수 */
volatile uint32_t app_button;      /* B1 읽은 값: 0 놓음, 1 누름 */
volatile uint32_t app_gpiob_odr;   /* GPIOB ODR 사본: bit 0 LD1, bit 7 LD2, bit 14 LD3 */
volatile uint32_t app_gpioc_idr;   /* GPIOC IDR 사본의 B1 bit(bit 13): 0 또는 0x2000 */

/* main.c USER CODE 2에서 1회 호출: LD1·LD2·LD3를 START_MS 동안 켠 뒤 끔(시작 표시) */
void App_Init(void)
{
    HAL_GPIO_WritePin(GPIOB, APP_LED1_Pin | APP_LED2_Pin | APP_LED3_Pin, GPIO_PIN_SET);
    app_gpiob_odr = GPIOB->ODR;                    /* LED 3개 켜짐: 0x4081(bit 0·7·14) */
    HAL_Delay(START_MS);                           /* START_MS 동안 대기 */
    HAL_GPIO_WritePin(GPIOB, APP_LED1_Pin | APP_LED2_Pin | APP_LED3_Pin, GPIO_PIN_RESET);
    app_gpiob_odr = GPIOB->ODR;                    /* LED 3개 꺼짐: 0x0000 */
}

/* main.c while(1) 안 USER CODE 3에서 반복 호출: B1 읽기 → LD1 출력 → LD2 반전 → register 사본 → 대기 */
void App_Step(void)
{
    app_button = (uint32_t)HAL_GPIO_ReadPin(APP_BUTTON_GPIO_Port, APP_BUTTON_Pin);   /* B1 읽기(polling) */
    if (app_button == 1U) {
        HAL_GPIO_WritePin(APP_LED1_GPIO_Port, APP_LED1_Pin, GPIO_PIN_SET);      /* 누름 → LD1 켜짐 */
    } else {
        HAL_GPIO_WritePin(APP_LED1_GPIO_Port, APP_LED1_Pin, GPIO_PIN_RESET);    /* 놓음 → LD1 꺼짐 */
    }
    HAL_GPIO_TogglePin(APP_LED2_GPIO_Port, APP_LED2_Pin);   /* LD2 반전 */
    ++app_led_count;
    app_gpiob_odr = GPIOB->ODR;                    /* ODR 사본: LED 출력 bit */
    app_gpioc_idr = GPIOC->IDR & APP_BUTTON_Pin;   /* IDR 사본: bit 13(B1)만 남김(AND) */
    HAL_Delay(BLINK_MS);                           /* BLINK_MS 동안 대기 */
}
