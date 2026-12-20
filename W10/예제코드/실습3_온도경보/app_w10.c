/* W10 실습 3 시작 코드: 기본 동작 + 기준 온도 app_base_c10(처음 4개 유효 표본의 평균)
 * 실습 3 수정 위치 2곳: ① ALARM_RISE_C10 값 결정 ② ProcessTask 끝의 경보 if · else 작성
 * 결과 확인: LD3 + debugger Expressions(app_temp_c10, app_base_c10, app_alarm) */
#include <math.h>
#include "app_w10.h"
#include "main.h"
#include "queue.h"

#define ALARM_RISE_C10  20     /* ① 경보 상승폭(0.1 °C 단위): 2 × W ≤ 값 < R */

typedef struct {                       /* queue item 1개 = 표본 1회 */
    uint16_t ntc_raw;                  /* 온도 module raw(0–4095) */
} sample_t;

extern ADC_HandleTypeDef hadc1;        /* CubeMX 생성 ADC1 handle(main.c) */
static QueueHandle_t sample_queue;     /* SampleTask → ProcessTask, item 4개 저장 */
volatile uint32_t app_sample_count;    /* SampleTask 측정 횟수 */
volatile uint32_t app_ntc_raw;         /* 최근 raw */
volatile uint32_t app_ntc_mv;          /* PA3 입력 전압(mV) */
volatile uint32_t app_ntc_ohm;         /* NTC 저항(Ω) */
volatile int32_t app_temp_c10;         /* 온도(0.1 °C 단위, 239 = 23.9 °C) */
volatile uint32_t app_queue_full;      /* queue 포화로 폐기한 item 수 */
volatile int32_t app_base_c10;         /* 기준 온도: 처음 4개 유효 표본의 평균(0.1 °C 단위) */
volatile uint32_t app_alarm;           /* 경보 상태: 1 = LD3 점등, 0 = 소등 */

/* channel 선택 → 변환 시작 → 완료 확인 → raw 읽기 → 정지. 실패 시 0 반환 */
static uint16_t ReadChannel(uint32_t channel)
{
    ADC_ChannelConfTypeDef config = {0};
    uint16_t raw = 0;

    config.Channel = channel;
    config.Rank = 1;
    config.SamplingTime = ADC_SAMPLETIME_480CYCLES;   /* 변환 1회의 입력 포착 시간(최장값) */
    HAL_ADC_ConfigChannel(&hadc1, &config);
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {   /* 완료 반복 확인, 최대 약 10 ms */
        raw = (uint16_t)HAL_ADC_GetValue(&hadc1);
    }
    HAL_ADC_Stop(&hadc1);
    return raw;
}

/* NTC 저항(Ω) → 온도(0.1 °C 단위). B 식: R25 10 kΩ(25 °C), B 3950 K 가정 */
static int32_t NtcToTempC10(uint32_t ohm)
{
    float kelvin = 1.0f / (1.0f / 298.15f + logf(ohm / 10000.0f) / 3950.0f);
    float c10 = (kelvin - 273.15f) * 10.0f;                    /* °C × 10 */
    return (int32_t)(c10 >= 0.0f ? c10 + 0.5f : c10 - 0.5f);   /* 반올림 */
}

/* 우선순위 2: 500 ms 주기 측정 → queue 송신 */
static void SampleTask(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();   /* 주기 기준 시각 */
    sample_t item;

    (void)argument;
    for (;;) {
        item.ntc_raw = ReadChannel(ADC_CHANNEL_3);   /* PA3(A0) = ADC1 IN3 */
        app_sample_count++;
        HAL_GPIO_TogglePin(LD1_GPIO_Port, LD1_Pin);   /* LD1(PB0) 반전: 측정 1회 표시 */
        if (xQueueSend(sample_queue, &item, 0) != pdPASS) {   /* 대기 시간 0 */
            app_queue_full++;          /* queue 포화: 이번 item 폐기 */
        }
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(500));   /* 기준 + 500 ms까지 Blocked */
    }
}

/* 우선순위 1: queue 수신 → mV·Ω·온도(0.1 °C) 환산 → 온도 상승 경보(실습 3) */
static void ProcessTask(void *argument)
{
    sample_t item;
    uint32_t raw;
    uint32_t n = 0;                    /* 환산한 표본 수 */
    int32_t base_sum = 0;              /* 처음 4개 온도의 합 */

    (void)argument;
    for (;;) {
        xQueueReceive(sample_queue, &item, portMAX_DELAY);   /* item 수신까지 Blocked */
        raw = item.ntc_raw;
        app_ntc_raw = raw;
        if (raw == 0 || raw >= 4095) {
            continue;                  /* raw 0 또는 4095: 배선 오류·측정 실패, 환산 생략 */
        }
        app_ntc_mv = raw * 3300 / 4095;                 /* 입력 전압(mV) */
        if (NTC_GND_SIDE) {
            app_ntc_ohm = 10000 * raw / (4095 - raw);   /* NTC가 GND 쪽 */
        } else {
            app_ntc_ohm = 10000 * (4095 - raw) / raw;   /* NTC가 3.3 V 쪽 */
        }
        app_temp_c10 = NtcToTempC10(app_ntc_ohm);       /* 저항 → 온도 */

        n++;
        if (n <= 4) {                  /* 처음 4개 표본: 기준 온도 계산 */
            base_sum += app_temp_c10;
            if (n == 4) {
                app_base_c10 = base_sum / 4;   /* 처음 4개의 평균 = 기준 온도 */
            }
            continue;                  /* 기준 확정 전: 경보 판단 생략 */
        }
        /* ② 실습 3: app_temp_c10 >= app_base_c10 + ALARM_RISE_C10이면 app_alarm = 1, LD3 점등
         *   점등: HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, GPIO_PIN_SET)
         *   그 외: app_alarm = 0, LD3 소등(GPIO_PIN_RESET). if · else로 작성 */
    }
}

/* main.c에서 vTaskStartScheduler() 전 1회 호출 */
void App_CreateTasks(void)
{
    sample_queue = xQueueCreate(4, sizeof(sample_t));   /* queue 길이 4, item 크기 2 B */
    xTaskCreate(SampleTask, "sample", 256, NULL, 2, NULL);
    xTaskCreate(ProcessTask, "process", 256, NULL, 1, NULL);
}
