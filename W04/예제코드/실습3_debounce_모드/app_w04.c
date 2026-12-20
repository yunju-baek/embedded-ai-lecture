/* W04 실습 3 시작 코드(기본 동작과 같은 동작). 수정 위치 3곳: 8행(수정 1), 11행(수정 2), 63행(수정 3)
 * 실습 3-1: DEBOUNCE_MS를 짧은 누름 시간보다 큰 값으로 바꿔 확인한 뒤 20U 복귀, 실습 3-2: FAST 모드 추가
 * 결과 확인: LD2 + debugger Expressions(app_raw_edge_count, app_press_count, app_mode, app_led_tick 등) */
#include "app_w04.h"
#include "main.h"

#define BLINK_MS     500U   /* BLINK 모드 반전 간격 500 ms(tick 1 ms) */
#define DEBOUNCE_MS  20U    /* 수정 1(실습 3-1): 20U → 짧은 누름 시간보다 큰 값 → 확인 뒤 20U */
#define MODE_OFF     0U     /* LD2 꺼짐 */
#define MODE_ON      1U     /* LD2 켜짐 */
#define MODE_BLINK   2U     /* 수정 2(실습 3-2): 이 행 아래에 MODE_FAST 3U, FAST_MS 100U 추가 */

volatile uint32_t app_mode;            /* 현재 모드(상태 변수) */
volatile uint32_t app_led_count;       /* LD2 반전 횟수 */
volatile uint32_t app_led_tick;        /* 반전 기준 시각(ms): BLINK 시작·최근 반전 */
volatile uint32_t app_button_raw;      /* B1 raw 값: 0 놓음, 1 누름 */
volatile uint32_t app_raw_edge_count;  /* raw edge 횟수: 0 → 1(bounce 포함) */
volatile uint32_t app_press_count;     /* 확정 누름 횟수 = 모드 전환 횟수 */
volatile uint32_t app_press_ms;        /* 최근 누름 시간(확정 누름 → 확정 놓음, ms) */
volatile uint32_t app_step_count;      /* App_Step 호출 횟수 */
static uint32_t raw_prev;              /* 이전 반복의 raw 값 */
static uint32_t changed_at;            /* raw 값이 마지막으로 바뀐 시각(ms) */
static uint32_t stable;                /* 확정 값: 0 놓음, 1 누름 */
static uint32_t pressed_at;            /* 확정 누름 시각(ms) */
static uint32_t interval;              /* 반전 간격(ms): BLINK 진입 때 설정 */

/* 입력: edge 검출(이전 값과 비교) → 20 ms debounce → 확정 누름이면 1 반환 */
static uint32_t Filter(uint32_t raw, uint32_t now)
{
    uint32_t pressed = 0U;
    if (raw != raw_prev) {                     /* edge: 이전 값과 현재 값이 다름 */
        if (raw == 1U) {
            ++app_raw_edge_count;              /* 0 → 1 edge(bounce 포함) */
        }
        raw_prev = raw;
        changed_at = now;
    }
    if (raw != stable && (uint32_t)(now - changed_at) >= DEBOUNCE_MS) {
        stable = raw;                          /* 20 ms 동안 같은 값 → 확정 */
        if (stable == 1U) {
            pressed_at = now;
            pressed = 1U;                      /* 확정 누름 */
        } else {
            app_press_ms = now - pressed_at;   /* 확정 놓음: 누름 시간 기록 */
        }
    }
    return pressed;
}

/* 상태: 확정 누름마다 모드 전환 OFF → ON → BLINK → OFF */
static void ChangeMode(uint32_t pressed, uint32_t now)
{
    if (pressed == 0U) {
        return;                                /* 확정 누름 0회: 모드 유지 */
    }
    ++app_press_count;
    if (app_mode == MODE_OFF) {
        app_mode = MODE_ON;
    } else if (app_mode == MODE_ON) {
        app_mode = MODE_BLINK;
        interval = BLINK_MS;
        app_led_tick = now;                    /* BLINK 시작 시각 = 경과 시간의 기준 */
    } else {                                   /* 수정 3(실습 3-2): 이 행 앞에 BLINK → FAST 분기 */
        app_mode = MODE_OFF;
    }
}

/* 출력: OFF 꺼짐, ON 켜짐, BLINK는 경과 시간이 반전 간격 이상일 때 반전 */
static void UpdateOutput(uint32_t now)
{
    if (app_mode == MODE_OFF) {
        HAL_GPIO_WritePin(APP_LED_GPIO_Port, APP_LED_Pin, GPIO_PIN_RESET);
    } else if (app_mode == MODE_ON) {
        HAL_GPIO_WritePin(APP_LED_GPIO_Port, APP_LED_Pin, GPIO_PIN_SET);
    } else if ((uint32_t)(now - app_led_tick) >= interval) {
        /* 현재 − 기준 ≥ 간격일 때만 반전, 그 밖에는 즉시 반환(non-blocking) */
        HAL_GPIO_TogglePin(APP_LED_GPIO_Port, APP_LED_Pin);
        ++app_led_count;
        app_led_tick = now;
    }
}

/* main.c USER CODE 2에서 1회 호출: B1 이전 값·확정 값 = 시작 때 핀 값, 처음 모드 OFF, LD2 꺼짐 */
void App_Init(void)
{
    uint32_t now = HAL_GetTick();
    app_button_raw = (uint32_t)HAL_GPIO_ReadPin(APP_BUTTON_GPIO_Port, APP_BUTTON_Pin);
    raw_prev = app_button_raw;
    stable = app_button_raw;                   /* B1을 누른 채 시작해도 확정 누름 0회 */
    changed_at = now;
    pressed_at = now;
    app_mode = MODE_OFF;
    HAL_GPIO_WritePin(APP_LED_GPIO_Port, APP_LED_Pin, GPIO_PIN_RESET);
}

/* main.c while(1) 안 USER CODE 3에서 반복 호출: 대기 없이 1회 처리 후 반환 */
void App_Step(void)
{
    uint32_t now = HAL_GetTick();              /* 현재 시각(ms) */
    uint32_t pressed;
    ++app_step_count;
    app_button_raw = (uint32_t)HAL_GPIO_ReadPin(APP_BUTTON_GPIO_Port, APP_BUTTON_Pin);   /* polling */
    pressed = Filter(app_button_raw, now);
    ChangeMode(pressed, now);
    UpdateOutput(now);
}
