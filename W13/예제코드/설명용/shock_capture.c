/* 설명용 코드: 충격 ISR → CaptureTask 구간 복사(build 제외) */
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

extern TaskHandle_t capture_task;       /* 통지 수신 task */
extern SemaphoreHandle_t ring_mutex;    /* 원형 buffer 보호 */
extern QueueHandle_t event_queue;       /* 길이 2, item 600 B */
extern volatile uint32_t app_merged_events, app_drop_events;
extern void Ring_CopyLast(int16_t w[100][3]);   /* 제공 helper */

/* ISR 측: 충격 EXTI 입력 시 호출. 통지 1회 후 즉시 종료 */
void Shock_EXTI_Callback(void)
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(capture_task, &woken);
    portYIELD_FROM_ISR(woken);     /* pdTRUE → CaptureTask로 전환 */
}

/* 우선순위 4: 사건 통지 → 사건 뒤 70 sample 대기 → 복사 → 송신 */
void CaptureTask(void *argument)
{
    static int16_t win[100][3];    /* 사건 전 30 + 뒤 70 sample */
    (void)argument;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);   /* 사건 대기 */
        vTaskDelay(pdMS_TO_TICKS(700));   /* 70 sample × 10 ms */
        /* 대기 중 누적된 추가 통지 수 → 사건 병합 계수 */
        app_merged_events += ulTaskNotifyTake(pdTRUE, 0);
        xSemaphoreTake(ring_mutex, portMAX_DELAY);
        Ring_CopyLast(win);        /* 원형 buffer 최근 100 sample */
        xSemaphoreGive(ring_mutex);
        if (xQueueSend(event_queue, win, 0) != pdPASS) {
            app_drop_events++;     /* queue 포화: 이번 사건 폐기 */
        }
    }
}
