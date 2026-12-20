#include "case_board.h"
#if EXAMPLE_CASE == 1 || EXAMPLE_CASE == 2
extern TIM_HandleTypeDef htim2;
/* DMA-accessible system SRAM (SRAM1/2/3); never place this buffer in CCM. */
static uint32_t edges[84];
static TaskHandle_t capture_owner;
static TaskHandle_t volatile capture_waiter;
#define CAP_DONE  1U
#define CAP_ERROR 2U
#endif
#if EXAMPLE_CASE == 1 || EXAMPLE_CASE == 2 || EXAMPLE_CASE == 4
extern TIM_HandleTypeDef htim4;
#endif
#if EXAMPLE_CASE == 2
extern TIM_HandleTypeDef htim5;
#endif
#if EXAMPLE_CASE == 3
extern I2C_HandleTypeDef hi2c1;
#endif
#if EXAMPLE_CASE == 4
static volatile uint32_t hall_edges, hall_last_ms;
static volatile bool hall_enabled, hall_seen;
#endif
#if EXAMPLE_CASE != 3
static void Check(bool ok) { if (!ok) Error_Handler(); }
#endif
void CaseBoardStart(void)
{
#if EXAMPLE_CASE == 1 || EXAMPLE_CASE == 2 || EXAMPLE_CASE == 4
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, 0);
#if EXAMPLE_CASE == 2
    __HAL_TIM_SET_AUTORELOAD(&htim4, 19999U);
#else
    __HAL_TIM_SET_AUTORELOAD(&htim4, 999U);
#endif
    htim4.Instance->EGR = TIM_EGR_UG;
    Check(HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_3) == HAL_OK);
#endif
#if EXAMPLE_CASE == 1
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_15, GPIO_PIN_SET);
#endif
#if EXAMPLE_CASE == 1 || EXAMPLE_CASE == 4
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_12, GPIO_PIN_RESET);
#endif
#if EXAMPLE_CASE == 2
    Check(HAL_TIM_Base_Start(&htim5) == HAL_OK);
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_13, GPIO_PIN_RESET);
#endif
}
void CaseLed(bool on)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
bool CaseButtonPressed(void)
{
    static bool stable, candidate;
    static unsigned consecutive;
    bool raw = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_SET;
    if (raw != candidate) { candidate = raw; consecutive = 1U; }
    else if (consecutive < 3U) ++consecutive;
    bool pressed = false;
    if (consecutive == 3U && stable != candidate) {
        stable = candidate; pressed = stable;
    }
    return pressed;
}
#if EXAMPLE_CASE == 1
bool CaseWindowOpen(void)
{
    static bool stable = true, candidate = true;
    static unsigned consecutive;
    bool raw = HAL_GPIO_ReadPin(GPIOF, GPIO_PIN_14) == GPIO_PIN_SET;
    if (raw != candidate) { candidate = raw; consecutive = 1U; }
    else if (consecutive < 3U) ++consecutive;
    if (consecutive == 3U) stable = candidate;
    return stable;
}
#endif
#if EXAMPLE_CASE == 1 || EXAMPLE_CASE == 4
void CaseMotor(bool on)
{
    /* PWM frequency remains 1 kHz. AIN2 stays LOW. */
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3,
                         (CASE_MOTOR_OUTPUT && on) ? 500U : 0U);
}
#endif
#if EXAMPLE_CASE == 2
void CaseServo(bool open)
{
    /* Update CCR only; do not restart the shared timer period. */
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, open ? 1000U : 1500U);
}
static void DelayUs(uint32_t us)
{
    uint32_t start = __HAL_TIM_GET_COUNTER(&htim5);
    while ((uint32_t)(__HAL_TIM_GET_COUNTER(&htim5) - start) < us) {}
}
#endif
#if EXAMPLE_CASE == 1 || EXAMPLE_CASE == 2
static bool CaptureCallerOwnsIdle(void)
{
    TaskHandle_t caller = xTaskGetCurrentTaskHandle();
    taskENTER_CRITICAL();
    if (capture_owner == NULL) capture_owner = caller;
    bool owned = caller != NULL && capture_owner == caller && capture_waiter == NULL;
    taskEXIT_CRITICAL();
    return owned;
}
/* Only DMA1 Stream5/Channel3 and TIM2 CH1 belong to this capture task. */
static bool CaptureStop(void)
{
    DMA_HandleTypeDef *dma = htim2.hdma[TIM_DMA_ID_CC1];
    /* Mask this DMA IRQ only: HAL_DMA_Abort needs the TIM6 HAL tick. */
    bool irq_was_enabled = NVIC_GetEnableIRQ(DMA1_Stream5_IRQn) != 0U;
    HAL_NVIC_DisableIRQ(DMA1_Stream5_IRQn);
    capture_waiter = NULL;
    __HAL_TIM_DISABLE_DMA(&htim2, TIM_DMA_CC1);
    HAL_StatusTypeDef timer_status = HAL_TIM_IC_Stop(&htim2, TIM_CHANNEL_1);
    HAL_StatusTypeDef dma_status = HAL_OK;
    if (HAL_DMA_GetState(dma) == HAL_DMA_STATE_BUSY) dma_status = HAL_DMA_Abort(dma);
    /* HAL_TIM_IC_Stop_DMA uses Abort_IT and does not wait for quiescence. */
    bool stopped = timer_status == HAL_OK && dma_status == HAL_OK
        && HAL_DMA_GetState(dma) == HAL_DMA_STATE_READY
        && (dma->Instance->CR & DMA_SxCR_EN) == 0U;
    if (stopped) {
        __HAL_DMA_DISABLE_IT(dma, DMA_IT_TC | DMA_IT_HT | DMA_IT_TE | DMA_IT_DME);
        __HAL_DMA_DISABLE_IT(dma, DMA_IT_FE);
        __HAL_DMA_CLEAR_FLAG(dma, __HAL_DMA_GET_TC_FLAG_INDEX(dma)
            | __HAL_DMA_GET_HT_FLAG_INDEX(dma) | __HAL_DMA_GET_TE_FLAG_INDEX(dma)
            | __HAL_DMA_GET_DME_FLAG_INDEX(dma) | __HAL_DMA_GET_FE_FLAG_INDEX(dma));
        __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_CC1 | TIM_FLAG_CC1OF);
        HAL_NVIC_ClearPendingIRQ(DMA1_Stream5_IRQn);
        __DSB();
        if (irq_was_enabled) HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
    }
    /* On an abort failure the IRQ stays masked and future starts are refused.
     * The static buffer stays alive; the control task receives invalid data. */
    return stopped;
}
static bool CaptureBegin(uint16_t count)
{
    TaskHandle_t caller = xTaskGetCurrentTaskHandle();
    if (count == 0U || count > sizeof(edges) / sizeof(edges[0])) return false;
    if (!CaptureCallerOwnsIdle()) return false;
    DMA_HandleTypeDef *dma = htim2.hdma[TIM_DMA_ID_CC1];
    if (NVIC_GetEnableIRQ(DMA1_Stream5_IRQn) == 0U
        || HAL_DMA_GetState(dma) != HAL_DMA_STATE_READY
        || (dma->Instance->CR & DMA_SxCR_EN) != 0U
        || HAL_TIM_GetChannelState(&htim2, TIM_CHANNEL_1) != HAL_TIM_CHANNEL_STATE_READY)
        return false;
    /* This task uses notification index 0 exclusively for this DMA transfer. */
    uint32_t old;
    (void)xTaskNotifyWait(0U, UINT32_MAX, &old, 0U);
    __HAL_TIM_SET_COUNTER(&htim2, 0U);
    __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_CC1 | TIM_FLAG_CC1OF);
    capture_waiter = caller;
    HAL_StatusTypeDef status = HAL_TIM_IC_Start_DMA(&htim2, TIM_CHANNEL_1, edges, count);
    if (status != HAL_OK) {
        /* HAL can leave the TIM channel BUSY when its DMA start fails. */
        (void)CaptureStop();
        return false;
    }
    return true;
}
static bool CaptureFinish(uint16_t requested, uint32_t timeout_ms)
{
    uint32_t flags = 0;
    BaseType_t notified = xTaskNotifyWait(0U, UINT32_MAX, &flags, pdMS_TO_TICKS(timeout_ms));
    bool overcapture = __HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_CC1OF) != RESET;
    bool stopped = CaptureStop();
    uint32_t remaining = __HAL_DMA_GET_COUNTER(htim2.hdma[TIM_DMA_ID_CC1]);
    return notified == pdTRUE && flags == CAP_DONE && remaining == 0U
        && requested > 0U && requested <= 84U && stopped && !overcapture;
}
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != TIM2 || htim->Channel != HAL_TIM_ACTIVE_CHANNEL_1
        || capture_waiter == NULL) return;
    BaseType_t wake = pdFALSE;
    xTaskNotifyFromISR(capture_waiter, CAP_DONE, eSetBits, &wake);
    portYIELD_FROM_ISR(wake);
}
void HAL_TIM_ErrorCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != TIM2 || htim->Channel != HAL_TIM_ACTIVE_CHANNEL_1
        || capture_waiter == NULL) return;
    BaseType_t wake = pdFALSE;
    xTaskNotifyFromISR(capture_waiter, CAP_ERROR, eSetBits, &wake);
    portYIELD_FROM_ISR(wake);
}
#endif
#if EXAMPLE_CASE == 1
bool CaseReadDht11(int32_t *temperature_centi_c, int32_t *humidity_centi_pct)
{
    uint8_t data[5] = {0};
    /* Claim before driving DATA LOW; another task must not alter an active bus. */
    if (!CaptureCallerOwnsIdle()) return false;
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_15, GPIO_PIN_RESET);
    vTaskDelay(pdMS_TO_TICKS(20));
    if (!CaptureBegin(84)) {
        HAL_GPIO_WritePin(GPIOF, GPIO_PIN_15, GPIO_PIN_SET); return false;
    }
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_15, GPIO_PIN_SET);
    if (!CaptureFinish(84, 20)) return false;
    uint32_t low = edges[2] - edges[1], high = edges[3] - edges[2];
    if (low < 60 || low > 110 || high < 60 || high > 110) return false;
    for (unsigned b = 0; b < 40; ++b) {
        low = edges[4+2*b] - edges[3+2*b];
        high = edges[5+2*b] - edges[4+2*b];
        if (low < 30 || low > 80 || high < 10 || high > 100) return false;
        data[b/8] = (uint8_t)((data[b/8] << 1) | (high > 50));
    }
    if ((uint8_t)(data[0]+data[1]+data[2]+data[3]) != data[4]) return false;
    /* DHT11 positive-temperature format, not DHT22 16-bit encoding. */
    if (data[0] > 100 || data[1] > 9 || data[2] > 50 || data[3] > 9) return false;
    int32_t humidity = (int32_t)data[0]*100 + (int32_t)data[1]*10;
    int32_t temperature = (int32_t)data[2]*100 + (int32_t)data[3]*10;
    if (humidity > 10000 || temperature > 5000) return false;
    *humidity_centi_pct = humidity;
    *temperature_centi_c = temperature;
    return true;
}
#endif
#if EXAMPLE_CASE == 2
bool CaseReadDistance(uint32_t *distance_mm)
{
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) != GPIO_PIN_RESET) return false;
    if (!CaptureBegin(2)) return false;
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_13, GPIO_PIN_SET);
    DelayUs(10);
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_13, GPIO_PIN_RESET);
    if (!CaptureFinish(2, 35)) return false;
    uint32_t pulse_us = edges[1] - edges[0];
    if (pulse_us < 116U || pulse_us > 23200U) return false;
    /* 343 m/s reference sound speed; round to the nearest millimetre. */
    *distance_mm = (pulse_us * 343U + 1000U) / 2000U;
    return true;
}
#endif
#if EXAMPLE_CASE == 3
static bool RegRead(uint8_t reg, uint8_t *data, uint16_t count)
{
    return HAL_I2C_Mem_Read(&hi2c1, 0x68U << 1, reg, I2C_MEMADD_SIZE_8BIT,
                            data, count, 20) == HAL_OK;
}
static bool RegWrite(uint8_t reg, uint8_t value)
{
    return HAL_I2C_Mem_Write(&hi2c1, 0x68U << 1, reg, I2C_MEMADD_SIZE_8BIT,
                            &value, 1, 20) == HAL_OK;
}
bool CaseMpuInit(void)
{
    uint8_t id;
    if (!RegRead(0x75, &id, 1) || id != 0x68) return false;
    if (!RegWrite(0x6b, 0x00)) return false;
    vTaskDelay(pdMS_TO_TICKS(101));
    return RegWrite(0x1a, 0x03) && RegWrite(0x19, 0x09)
        && RegWrite(0x1b, 0x00) && RegWrite(0x1c, 0x00);
}
bool CaseMpuRead(int32_t accel_mg[3])
{
    uint8_t data[6];
    if (!RegRead(0x3b, data, 6)) return false;
    for (unsigned i = 0; i < 3; ++i) {
        int16_t raw = (int16_t)(((uint16_t)data[2*i] << 8) | data[2*i+1]);
        accel_mg[i] = (int32_t)raw * 1000 / 16384;
    }
    return true;
}
#endif
#if EXAMPLE_CASE == 4
void CaseHallEnable(void)
{
    taskENTER_CRITICAL();
    hall_edges = 0; hall_last_ms = 0; hall_seen = false; hall_enabled = true;
    taskEXIT_CRITICAL();
}
void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
    if (pin != GPIO_PIN_15 || !hall_enabled) return;
    uint32_t now = (uint32_t)xTaskGetTickCountFromISR();
    if (hall_seen && (uint32_t)(now - hall_last_ms) < 2U) return;
    hall_seen = true; hall_last_ms = now; ++hall_edges;
}
void CaseHallSnapshot(uint32_t *count, uint32_t *last_ms, uint32_t *now_ms)
{
    taskENTER_CRITICAL();
    *count = hall_edges; *last_ms = hall_last_ms;
    *now_ms = (uint32_t)xTaskGetTickCount();
    taskEXIT_CRITICAL();
}
#endif
