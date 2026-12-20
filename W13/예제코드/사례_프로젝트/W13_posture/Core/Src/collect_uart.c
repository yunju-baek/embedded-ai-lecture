/* 제공 helper: 학습 data 수집용 송신(collect 모드)
 * 측정·추론 task는 줄을 글자로 만들어 stream buffer에 넣기만 하고(대기 0),
 * 우선순위 0의 CollectTask가 buffer → USART3로 송신한다.
 * 여러 task가 쓰므로 buffer 쓰기 쪽은 tx_mutex로 보호, buffer가 가득 차면 줄 단위로 버리고 개수를 기록 */
#include <string.h>
#include "collect_uart.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "stream_buffer.h"

extern UART_HandleTypeDef huart3;      /* main.c의 USART3 handle */

volatile uint32_t app_collect_drop;
volatile uint32_t app_collect_lines;

static StreamBufferHandle_t tx_sb;
static SemaphoreHandle_t tx_mutex;

/* ---------------------------------------------------------------- 글자 변환(printf 대체) */

static int PutU64(char *p, uint64_t u)
{
    char t[20];
    int k = 0, n = 0;

    do {                                /* 낮은 자리부터 추출 */
        t[k++] = (char)('0' + (int)(u % 10U));
        u /= 10U;
    } while (u > 0U);
    while (k > 0) {
        p[n++] = t[--k];
    }
    return n;
}

static int PutI32(char *p, int32_t v)
{
    if (v < 0) {
        p[0] = '-';
        return 1 + PutU64(p + 1, (uint64_t)(-(int64_t)v));
    }
    return PutU64(p, (uint64_t)v);
}

/* 실수 → 「-12.34567」(소수 5자리 반올림) */
static int PutFixed5(char *p, float v)
{
    double d = (double)v * 100000.0;
    int n = 0;
    uint64_t m, ip;
    uint32_t fr;

    if (d < 0.0) {
        p[n++] = '-';
        d = -d;
    }
    m = (uint64_t)(d + 0.5);
    ip = m / 100000U;
    fr = (uint32_t)(m % 100000U);
    if (n == 1 && m == 0U) {
        n = 0;                          /* -0.00000 → 0.00000 */
    }
    n += PutU64(p + n, ip);
    p[n++] = '.';
    for (uint32_t div = 10000U; div > 0U; div /= 10U) {
        p[n++] = (char)('0' + (int)((fr / div) % 10U));
    }
    return n;
}

/* ---------------------------------------------------------------- buffer 쓰기 */

/* 줄 1개를 통째로 넣는다. 자리가 모자라면 줄 전체를 버리고 app_collect_drop 증가 */
static void Push(const char *s, uint32_t n)
{
    if (tx_sb == NULL) {
        return;
    }
    xSemaphoreTake(tx_mutex, portMAX_DELAY);
    if (xStreamBufferSpacesAvailable(tx_sb) >= n) {
        (void)xStreamBufferSend(tx_sb, s, n, 0);
        app_collect_lines++;
    } else {
        app_collect_drop++;
    }
    xSemaphoreGive(tx_mutex);
}

void Collect_Raw(char tag, uint32_t seq, const int32_t *v, uint32_t n)
{
    char line[96];
    int k = 0;

    if (n > 6U) {
        return;
    }
    line[k++] = tag;
    line[k++] = ',';
    k += PutU64(&line[k], seq);
    for (uint32_t i = 0; i < n; i++) {
        line[k++] = ',';
        k += PutI32(&line[k], v[i]);
    }
    line[k++] = '\n';
    Push(line, (uint32_t)k);
}

void Collect_Window(char model, uint32_t id, uint32_t end_seq)
{
    char line[32];
    int k = 0;

    line[k++] = 'W';
    line[k++] = ',';
    line[k++] = model;
    line[k++] = ',';
    k += PutU64(&line[k], id);
    line[k++] = ',';
    k += PutU64(&line[k], end_seq);
    line[k++] = '\n';
    Push(line, (uint32_t)k);
}

void Collect_Feature(char model, uint32_t id, const float *f, uint32_t n)
{
    char line[16 + 16 * 28];
    int k = 0;

    if (n > 16U) {
        return;
    }
    line[k++] = 'F';
    line[k++] = ',';
    line[k++] = model;
    line[k++] = ',';
    k += PutU64(&line[k], id);
    for (uint32_t i = 0; i < n; i++) {
        line[k++] = ',';
        k += PutFixed5(&line[k], f[i]);
    }
    line[k++] = '\n';
    Push(line, (uint32_t)k);
}

void Collect_Event(uint32_t seq)
{
    char line[16];
    int k = 0;

    line[k++] = 'K';
    line[k++] = ',';
    k += PutU64(&line[k], seq);
    line[k++] = '\n';
    Push(line, (uint32_t)k);
}

/* ---------------------------------------------------------------- 송신 task */

/* 우선순위 0: buffer → USART3. 버린 줄이 생기면 1 s 안에 「#drop,누계」 줄을 보낸다 */
static void CollectTask(void *argument)
{
    static uint8_t chunk[128];
    char line[24];
    uint32_t reported = 0;

    (void)argument;
    for (;;) {
        size_t n = xStreamBufferReceive(tx_sb, chunk, sizeof(chunk), pdMS_TO_TICKS(1000));
        if (n > 0U) {
            (void)HAL_UART_Transmit(&huart3, chunk, (uint16_t)n, 1000);
        }
        uint32_t drop = app_collect_drop;
        if (drop != reported) {
            int k = 6;
            memcpy(line, "#drop,", 6);
            k += PutU64(&line[k], drop);
            line[k++] = '\n';
            xSemaphoreTake(tx_mutex, portMAX_DELAY);
            if (xStreamBufferSpacesAvailable(tx_sb) >= (size_t)k) {
                (void)xStreamBufferSend(tx_sb, line, (size_t)k, 0);
                reported = drop;       /* 자리가 없으면 다음 회차에 다시 시도 */
            }
            xSemaphoreGive(tx_mutex);
        }
    }
}

void Collect_Init(const char *const *header, uint32_t lines)
{
    tx_mutex = xSemaphoreCreateMutex();
    tx_sb = xStreamBufferCreate(COLLECT_BUF_BYTES, 1);
    if (tx_mutex == NULL || tx_sb == NULL) {
        tx_sb = NULL;                  /* 생성 실패: 송신 생략, app 동작은 유지 */
        return;
    }
    for (uint32_t i = 0; i < lines; i++) {      /* scheduler 시작 전: 대기 없이 buffer에 적재 */
        size_t n = strlen(header[i]);
        (void)xStreamBufferSend(tx_sb, header[i], n, 0);
        (void)xStreamBufferSend(tx_sb, "\n", 1, 0);
    }
    (void)xStreamBufferSend(tx_sb, "#ready\n", 7, 0);
    if (xTaskCreate(CollectTask, "CollectTask", COLLECT_STACK_WORDS, NULL,
                    COLLECT_PRIO, NULL) != pdPASS) {
        tx_sb = NULL;
    }
}
