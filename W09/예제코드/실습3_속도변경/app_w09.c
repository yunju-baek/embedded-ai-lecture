/* W09 실습 3 시작 코드: 기본 동작 + LD1 주기 변수 app_blink_ms.
 * 「실습 3」 표시 2곳 수정 → B1 입력마다 LD1 속도 변경
 * 결과 확인: LED + debugger Expressions(app_blink_ms, app_isr_count, app_button_count) */
#include "app_w09.h"
#include "main.h"
#include "semphr.h"

static SemaphoreHandle_t button_sem;   /* ISR이 Give, ButtonTask가 Take */
volatile uint32_t app_isr_count;       /* ISR 실행 횟수 */
volatile uint32_t app_button_count;    /* ButtonTask 처리 횟수 */
volatile uint32_t app_blink_ms = 500;  /* LD1 주기(ms). 갱신은 ButtonTask, 참조는 BlinkTask */

/* ISR 측: B1 입력 시 HAL이 호출. Give 후 즉시 종료 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    BaseType_t woken = pdFALSE;        /* 상위 우선순위 task의 Ready 전환 여부 기록 */

    if (GPIO_Pin != APP_BUTTON_Pin || button_sem == NULL) {
        return;                        /* 다른 pin의 신호, 생성 전 입력은 즉시 종료 */
    }
    app_isr_count++;
    xSemaphoreGiveFromISR(button_sem, &woken);   /* ButtonTask에 Give */
    portYIELD_FROM_ISR(woken);         /* pdTRUE면 ISR 종료 직후 ButtonTask로 context switch */
}

/* task 측(우선순위 2): Give 수신까지 대기 후 실제 처리 */
static void ButtonTask(void *argument)
{
    (void)argument;
    for (;;) {
        xSemaphoreTake(button_sem, portMAX_DELAY);   /* Give 수신까지 Blocked 대기 */
        app_button_count++;
        HAL_GPIO_TogglePin(APP_LED_GPIO_Port, APP_LED_Pin);   /* LD2(PB7) 반전 */

        /* 실습 3-1: 통지 1회에 1단계 변경. 500 → 250, 250 → 100, 그 외 → 500(if · else if · else 단일 구문). */
    }
}

/* 우선순위 1: LD1을 500 ms 주기로 반전 */
static void BlinkTask(void *argument)
{
    (void)argument;
    for (;;) {
        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_0);   /* LD1(PB0) 반전 */
        vTaskDelay(pdMS_TO_TICKS(500));   /* 실습 3-2: 500 대신 app_blink_ms 사용 */
    }
}

/* main.c에서 vTaskStartScheduler() 전 1회 호출 */
void App_CreateTasks(void)
{
    GPIO_InitTypeDef led1 = {0};

    led1.Pin = GPIO_PIN_0;             /* LD1(PB0)을 출력 pin으로 설정 */
    led1.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(GPIOB, &led1);

    button_sem = xSemaphoreCreateBinary();   /* 생성 직후 값 0(빈 상태) */
    xTaskCreate(ButtonTask, "button", 256, NULL, 2, NULL);
    xTaskCreate(BlinkTask, "blink", 256, NULL, 1, NULL);
}
