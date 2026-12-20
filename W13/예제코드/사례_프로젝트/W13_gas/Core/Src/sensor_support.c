#include "sensor_support.h"
#if USE_ADC
#include <math.h>
extern ADC_HandleTypeDef hadc1;
#endif
#if USE_PWM
extern TIM_HandleTypeDef htim4;
#endif
#if USE_US
extern TIM_HandleTypeDef htim5;
#endif
#if USE_CAPTURE
extern TIM_HandleTypeDef htim2;
uint32_t g_edges[128]; /* DMA-accessible SRAM1/2/3, never CCM RAM */
static TaskHandle_t capture_owner;
static TaskHandle_t volatile capture_task;
#define CAP_DONE  1U
#define CAP_ERROR 2U
#endif
#if USE_I2C
extern I2C_HandleTypeDef hi2c1;
#ifndef MPU_RATE_DIV
#define MPU_RATE_DIV 0x09   /* 기본 100 Hz 출력, sensor_config.h에서 변경 */
#endif
static SemaphoreHandle_t i2c_mutex;
#endif
#if USE_EVENT
static TaskHandle_t event_task;
#endif
#if USE_US || USE_PWM || USE_I2C
static void Check(int ok)
{
    if (!ok) { Error_Handler(); for (;;) {} }
}
#endif
void SupportInit(void)
{
#if USE_US
    Check(HAL_TIM_Base_Start(&htim5) == HAL_OK);
#endif
#if USE_PWM
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, 0);
    Check(HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_3) == HAL_OK);
#endif
#if USE_I2C
    i2c_mutex = xSemaphoreCreateMutex();
    Check(i2c_mutex != NULL);
#endif
#if USE_OD
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_15, GPIO_PIN_SET);
#endif
#if USE_EVENT
    event_task = xTaskGetCurrentTaskHandle();
#endif
}
void Out(unsigned channel, int high)
{
    const uint16_t pins[3] = {GPIO_PIN_13, GPIO_PIN_12, GPIO_PIN_14};
    if (channel < 3)
        HAL_GPIO_WritePin(GPIOF, pins[channel],
                         high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
int In(void)
{
    return HAL_GPIO_ReadPin(GPIOF, GPIO_PIN_15) == GPIO_PIN_SET;
}
int DebouncedIn(void)
{
    static int stable;
    int candidate = In();
    for (unsigned i = 0; i < 4; ++i) {
        vTaskDelay(pdMS_TO_TICKS(5));
        if (In() != candidate) return stable;
    }
    stable = candidate;
    return stable;
}
static int32_t EncoderApplyStep(int32_t position, int8_t delta)
{
    /* A long-running encoder must not overflow a signed int32_t. */
    if (delta > 0 && position < INT32_MAX) ++position;
    if (delta < 0 && position > INT32_MIN) --position;
    return position;
}
int32_t EncoderStep(void)
{
    static uint8_t previous;
    static int initialized;
    static int32_t position;
    static const int8_t step[16] = {
        0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0
    };
    uint8_t current = (uint8_t)((In() << 1) |
        (HAL_GPIO_ReadPin(GPIOF, GPIO_PIN_14) == GPIO_PIN_SET));
    if (initialized) position = EncoderApplyStep(position, step[(previous << 2) | current]);
    previous = current;
    initialized = 1;
    return position;
}
#if USE_EVENT
void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
    static TickType_t last;
    static int seen;
    if (pin != GPIO_PIN_15 || event_task == NULL) return;
    TickType_t now = xTaskGetTickCountFromISR();
    if (seen && (TickType_t)(now - last) < pdMS_TO_TICKS(30)) return;
    last = now; seen = 1;
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(event_task, &wake);
    portYIELD_FROM_ISR(wake);
}
#endif
#if USE_ADC
int Adc(uint32_t channel)
{
    ADC_ChannelConfTypeDef cfg = {0};
    cfg.Channel = channel; cfg.Rank = 1;
    cfg.SamplingTime = ADC_SAMPLETIME_480CYCLES;
    if (HAL_ADC_ConfigChannel(&hadc1, &cfg) != HAL_OK) {
        ++g_error; return -1;
    }
    if (HAL_ADC_Start(&hadc1) != HAL_OK) {
        (void)HAL_ADC_Stop(&hadc1);
        ++g_error; return -1;
    }
    HAL_StatusTypeDef st = HAL_ADC_PollForConversion(&hadc1, 10);
    uint32_t raw = (st == HAL_OK) ? HAL_ADC_GetValue(&hadc1) : 0;
    HAL_StatusTypeDef stopped = HAL_ADC_Stop(&hadc1);
    if (st != HAL_OK || stopped != HAL_OK || raw > 4095U) {
        ++g_error; return -1;
    }
    return (int)raw;
}
int32_t NtcCentiC(int raw)
{
    /* The caller counts invalid ADC samples once. No temperature at the rails. */
    if (raw <= 0 || raw >= 4095) return INT32_MIN;
    /* 10 kohm fixed resistor to 3.3 V; NTC to GND. */
    float r = 10000.0f * (float)raw / (4095.0f - (float)raw);
    float kelvin = 1.0f / (1.0f / 298.15f + logf(r / 10000.0f) / 3950.0f);
    return (int32_t)((kelvin - 273.15f) * 100.0f);
}
#endif
#if USE_PWM
void Pwm(uint32_t period_us, uint32_t high_us)
{
    Check(period_us >= 2 && period_us <= 65536 && high_us <= period_us
          && high_us <= 65535); /* TIM4 CCR3 is 16-bit. */
    /* TIM4 counter clock = 1 MHz. Only CH3 is used in these examples. */
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, 0);
    __HAL_TIM_SET_AUTORELOAD(&htim4, period_us - 1);
    __HAL_TIM_SET_COUNTER(&htim4, 0);
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, high_us);
    htim4.Instance->EGR = TIM_EGR_UG;
}
#endif
#if USE_US
void DelayUs(uint32_t us)
{
    uint32_t start = __HAL_TIM_GET_COUNTER(&htim5);
    while ((uint32_t)(__HAL_TIM_GET_COUNTER(&htim5) - start) < us) {}
}
#endif
#if USE_CAPTURE
static int CaptureCallerOwnsIdle(void)
{
    TaskHandle_t caller = xTaskGetCurrentTaskHandle();
    taskENTER_CRITICAL();
    if (capture_owner == NULL) capture_owner = caller;
    int owned = caller != NULL && capture_owner == caller && capture_task == NULL;
    taskEXIT_CRITICAL();
    return owned;
}
/* TIM2 CH1 and DMA1 Stream5/Channel3 are dedicated to the single SensorTask. */
static int CaptureStop(uint16_t requested, uint16_t *count)
{
    DMA_HandleTypeDef *dma = htim2.hdma[TIM_DMA_ID_CC1];
    int irq_was_enabled = NVIC_GetEnableIRQ(DMA1_Stream5_IRQn) != 0U;
    /* Only this IRQ is masked: HAL_DMA_Abort still needs the TIM6 HAL tick. */
    HAL_NVIC_DisableIRQ(DMA1_Stream5_IRQn);
    capture_task = NULL;
    __HAL_TIM_DISABLE_DMA(&htim2, TIM_DMA_CC1);
    HAL_StatusTypeDef timer_status = HAL_TIM_IC_Stop(&htim2, TIM_CHANNEL_1);
    int corrupt = __HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_CC1OF) != RESET
        || HAL_DMA_GetError(dma) != HAL_DMA_ERROR_NONE
        || __HAL_DMA_GET_FLAG(dma, __HAL_DMA_GET_TE_FLAG_INDEX(dma)
            | __HAL_DMA_GET_DME_FLAG_INDEX(dma) | __HAL_DMA_GET_FE_FLAG_INDEX(dma)) != RESET;
    HAL_StatusTypeDef dma_status = HAL_OK;
    if (HAL_DMA_GetState(dma) == HAL_DMA_STATE_BUSY) dma_status = HAL_DMA_Abort(dma);
    /* Stop_DMA uses Abort_IT; it does not wait until the buffer is reusable. */
    int stopped = timer_status == HAL_OK && dma_status == HAL_OK
        && HAL_DMA_GetState(dma) == HAL_DMA_STATE_READY
        && (dma->Instance->CR & DMA_SxCR_EN) == 0U;
    uint32_t remaining = __HAL_DMA_GET_COUNTER(dma);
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
    /* If abort fails, keep the IRQ masked and refuse every new transfer.
     * The static buffer remains alive. Fix the cause and reinitialize/reset. */
    if (!stopped || corrupt || remaining > requested) return 0;
    *count = (uint16_t)(requested - remaining);
    return 1;
}
static int CaptureStart(uint16_t edges)
{
    if (edges == 0 || edges > 128 || !CaptureCallerOwnsIdle()) return 0;
    DMA_HandleTypeDef *dma = htim2.hdma[TIM_DMA_ID_CC1];
    if (dma == NULL || dma->Instance == NULL
        || NVIC_GetEnableIRQ(DMA1_Stream5_IRQn) == 0U
        || HAL_DMA_GetState(dma) != HAL_DMA_STATE_READY
        || (dma->Instance->CR & DMA_SxCR_EN) != 0U
        || HAL_TIM_GetChannelState(&htim2, TIM_CHANNEL_1) != HAL_TIM_CHANNEL_STATE_READY)
        return 0;
    /* Notification index 0 is used only for this capture transfer. */
    uint32_t old;
    (void)xTaskNotifyWait(0U, UINT32_MAX, &old, 0U);
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_CC1 | TIM_FLAG_CC1OF);
    capture_task = capture_owner;
    if (HAL_TIM_IC_Start_DMA(&htim2, TIM_CHANNEL_1, g_edges, edges) == HAL_OK) return 1;
    /* A failed HAL DMA start may have left the TIM channel BUSY. */
    uint16_t ignored;
    (void)CaptureStop(edges, &ignored);
    return 0;
}
static int CaptureFinish(uint16_t requested, uint32_t ms, int allow_partial)
{
    uint32_t flags = 0;
    BaseType_t notified = xTaskNotifyWait(0U, UINT32_MAX, &flags, pdMS_TO_TICKS(ms));
    uint16_t count = 0;
    int stopped = CaptureStop(requested, &count);
    if (!stopped || (flags & CAP_ERROR) != 0U) return -1;
    if (allow_partial) return (int)count;
    return notified == pdTRUE && flags == CAP_DONE && count == requested ? (int)count : -1;
}
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != TIM2 || htim->Channel != HAL_TIM_ACTIVE_CHANNEL_1
        || capture_task == NULL) return;
    BaseType_t wake = pdFALSE;
    xTaskNotifyFromISR(capture_task, CAP_DONE, eSetBits, &wake);
    portYIELD_FROM_ISR(wake);
}
void HAL_TIM_ErrorCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != TIM2 || htim->Channel != HAL_TIM_ACTIVE_CHANNEL_1
        || capture_task == NULL) return;
    BaseType_t wake = pdFALSE;
    xTaskNotifyFromISR(capture_task, CAP_ERROR, eSetBits, &wake);
    portYIELD_FROM_ISR(wake);
}
int CaptureWindow(uint32_t ms)
{
    if (!CaptureStart(128)) { ++g_error; return 0; }
    int count = CaptureFinish(128, ms, 1);
    if (count < 0) { ++g_error; return 0; }
    return count; /* A normal timeout may contain 0..127 valid edges. */
}
#if USE_US
int UltrasonicRead(uint32_t *us)
{
    /* Echo must be LOW before a new measurement. */
    if (us == NULL || HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) != GPIO_PIN_RESET) return 0;
    if (!CaptureStart(2)) return 0;
    Out(0, 1); DelayUs(10); Out(0, 0);
    if (CaptureFinish(2, 35, 0) != 2) return 0;
    uint32_t measured = g_edges[1] - g_edges[0];
    if (measured < 100 || measured > 25000) return 0;
    *us = measured;
    return 1;
}
#endif
#if USE_OD
int DhtRead(uint8_t data[5])
{
    uint8_t decoded[5] = {0};
    /* Reserve before driving the shared DATA wire LOW. */
    if (data == NULL || !CaptureCallerOwnsIdle()) return 0;
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_15, GPIO_PIN_RESET);
    vTaskDelay(pdMS_TO_TICKS(20));
    if (!CaptureStart(84)) {
        HAL_GPIO_WritePin(GPIOF, GPIO_PIN_15, GPIO_PIN_SET);
        return 0;
    }
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_15, GPIO_PIN_SET);
    if (CaptureFinish(84, 20, 0) != 84) return 0;
    /* Edge 0 = host release; edges 1..3 = sensor response. */
    uint32_t low = g_edges[2] - g_edges[1];
    uint32_t high = g_edges[3] - g_edges[2];
    if (low < 60 || low > 110 || high < 60 || high > 110) return 0;
    for (unsigned b = 0; b < 40; ++b) {
        low = g_edges[4 + 2*b] - g_edges[3 + 2*b];
        high = g_edges[5 + 2*b] - g_edges[4 + 2*b];
        if (low < 30 || low > 80 || high < 10 || high > 100) return 0;
        decoded[b / 8] = (uint8_t)((decoded[b / 8] << 1) | (high > 50));
    }
    if ((uint8_t)(decoded[0]+decoded[1]+decoded[2]+decoded[3]) != decoded[4]) return 0;
    /* DHT11 0..50 C format; DHT22's signed 16-bit format is not supported. */
    if (decoded[0] > 100 || decoded[1] > 9 || decoded[2] > 50 || decoded[3] > 9
        || (unsigned)decoded[0]*10U + decoded[1] > 1000U
        || (unsigned)decoded[2]*10U + decoded[3] > 500U) return 0;
    for (unsigned i = 0; i < 5; ++i) data[i] = decoded[i];
    return 1;
}
#endif
#endif
#if USE_ONEWIRE
static inline void Line(int high)
{
    GPIOF->BSRR = high ? GPIO_PIN_15 : ((uint32_t)GPIO_PIN_15 << 16);
}
static int OwReset(void)
{
    /* Bound the presence timing: interrupts masked for about 550 us. */
    uint32_t mask = __get_PRIMASK(); __disable_irq();
    Line(0); DelayUs(480); Line(1); DelayUs(70);
    int present = !In();
    __set_PRIMASK(mask); DelayUs(410);
    return present && In();
}
static void OwWriteBit(unsigned bit)
{
    uint32_t mask = __get_PRIMASK(); __disable_irq();
    Line(0);
    if (bit) { DelayUs(6); Line(1); DelayUs(64); }
    else { DelayUs(60); Line(1); DelayUs(10); }
    __set_PRIMASK(mask);
}
static unsigned OwReadBit(void)
{
    uint32_t mask = __get_PRIMASK(); __disable_irq();
    Line(0); DelayUs(2); Line(1); DelayUs(8);
    unsigned bit = (GPIOF->IDR & GPIO_PIN_15) != 0;
    __set_PRIMASK(mask); DelayUs(60);
    return bit;
}
static void OwWrite(uint8_t value)
{
    for (unsigned b = 0; b < 8; ++b) { OwWriteBit(value & 1U); value >>= 1; }
}
static uint8_t OwRead(void)
{
    uint8_t value = 0;
    for (unsigned b = 0; b < 8; ++b) value |= (uint8_t)(OwReadBit() << b);
    return value;
}
static uint8_t Crc8(const uint8_t *data, unsigned size)
{
    uint8_t crc = 0;
    for (unsigned i = 0; i < size; ++i) {
        uint8_t value = data[i];
        for (unsigned b = 0; b < 8; ++b) {
            unsigned mix = (crc ^ value) & 1U;
            crc >>= 1;
            if (mix) crc ^= 0x8c;
            value >>= 1;
        }
    }
    return crc;
}
int Ds18Read(int16_t *raw)
{
    if (raw == NULL || !OwReset()) return 0;
    OwWrite(0xcc); OwWrite(0x44); /* Skip ROM, Convert T */
    vTaskDelay(pdMS_TO_TICKS(751)); /* >=750 ms at a 1 kHz tick */
    if (!OwReset()) return 0;
    OwWrite(0xcc); OwWrite(0xbe); /* Skip ROM, Read scratchpad */
    uint8_t data[9];
    for (unsigned i = 0; i < 9; ++i) data[i] = OwRead();
    if (Crc8(data, 8) != data[8]) return 0;
    /* Reject a stuck-LOW all-zero scratchpad even though its CRC is zero. */
    if ((data[4] & 0x9fU) != 0x1fU || data[5] != 0xffU || data[7] != 0x10U) return 0;
    uint16_t value = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
    unsigned resolution = (data[4] >> 5) & 3U;
    value &= (uint16_t)~(7U >> resolution); /* Undefined low bits at 9..11 bit. */
    int16_t measured = (int16_t)value;
    if (measured < -55 * 16 || measured > 125 * 16) return 0;
    *raw = measured;
    return 1;
}
#endif
#if USE_I2C
static int RegRead(uint8_t addr7, uint8_t reg, uint8_t *data, uint16_t n)
{
    if (i2c_mutex == NULL || xSemaphoreTake(i2c_mutex, pdMS_TO_TICKS(20)) != pdTRUE) return 0;
    HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&hi2c1, (uint16_t)addr7 << 1,
                        reg, I2C_MEMADD_SIZE_8BIT, data, n, 20);
    BaseType_t released = xSemaphoreGive(i2c_mutex);
    return st == HAL_OK && released == pdTRUE;
}
static int RegWrite(uint8_t addr7, uint8_t reg, uint8_t value)
{
    if (i2c_mutex == NULL || xSemaphoreTake(i2c_mutex, pdMS_TO_TICKS(20)) != pdTRUE) return 0;
    HAL_StatusTypeDef st = HAL_I2C_Mem_Write(&hi2c1, (uint16_t)addr7 << 1,
                        reg, I2C_MEMADD_SIZE_8BIT, &value, 1, 20);
    BaseType_t released = xSemaphoreGive(i2c_mutex);
    return st == HAL_OK && released == pdTRUE;
}
static int16_t Be16(const uint8_t *p)
{ return (int16_t)(((uint16_t)p[0] << 8) | p[1]); }
static int16_t Le16(const uint8_t *p)
{ return (int16_t)(((uint16_t)p[1] << 8) | p[0]); }
int MpuInit(void)
{
    uint8_t id;
    if (!RegRead(0x68, 0x75, &id, 1) || id != 0x68) return 0;
    if (!RegWrite(0x68, 0x6b, 0x00)) return 0;
    vTaskDelay(pdMS_TO_TICKS(101));
    return RegWrite(0x68, 0x1a, 0x03) && /* DLPF */
           RegWrite(0x68, 0x19, MPU_RATE_DIV) && /* 1 kHz / (1 + 값) */
           RegWrite(0x68, 0x1b, 0x00) && /* +/-250 dps */
           RegWrite(0x68, 0x1c, 0x00);   /* +/-2 g */
}
int MpuRead(volatile int32_t *out)
{
    if (out == NULL) return 0;
    uint8_t data[14];
    if (!RegRead(0x68, 0x3b, data, 14)) return 0;
    for (unsigned i = 0; i < 3; ++i) {
        out[i] = (int32_t)Be16(data+2*i) * 1000 / 16384;
        out[i+3] = (int32_t)Be16(data+8+2*i) * 1000 / 131;
    }
    out[6] = (int32_t)Be16(data+6) * 100 / 340 + 3653;
    return 1;
}
int AdxlInit(void)
{
    uint8_t id;
    if (!RegRead(0x53, 0x00, &id, 1) || id != 0xe5) return 0;
    int ok = RegWrite(0x53, 0x2d, 0x00) &&
           RegWrite(0x53, 0x31, 0x08) && /* full-resolution, +/-2 g */
           RegWrite(0x53, 0x2c, 0x0a) && /* 100 Hz */
           RegWrite(0x53, 0x2d, 0x08);   /* measure */
    if (ok) vTaskDelay(pdMS_TO_TICKS(11));
    return ok;
}
int AdxlRead(volatile int32_t *out)
{
    if (out == NULL) return 0;
    uint8_t data[6];
    if (!RegRead(0x53, 0x32, data, 6)) return 0;
    for (unsigned i = 0; i < 3; ++i)
        out[i] = (int32_t)Le16(data+2*i) * 39 / 10;
    return 1;
}
#endif
