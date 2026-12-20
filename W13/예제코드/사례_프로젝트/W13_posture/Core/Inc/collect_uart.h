/* 제공 helper: 학습 data 수집용 송신(USART3 = ST-LINK 가상 COM, 115200 bps)
 * 구현: collect_uart.c. app_*.h의 APP_COLLECT 1일 때만 app 코드가 호출
 * 줄 형식은 사례_프로젝트/수집_자료_형식.md(raw sample · window 표시 · feature) */
#ifndef COLLECT_UART_H
#define COLLECT_UART_H
#include <stdint.h>

#define COLLECT_BUF_BYTES   4096U   /* 송신 buffer: 측정 task → CollectTask */
#define COLLECT_STACK_WORDS 256U
#define COLLECT_PRIO        0U      /* idle과 같은 우선순위: 다른 task가 쉬는 시간에만 송신 */

extern volatile uint32_t app_collect_drop;    /* Expressions: buffer 포화로 버린 줄 수 */
extern volatile uint32_t app_collect_lines;   /* Expressions: buffer에 넣은 줄 수 */

/* App_CreateTasks에서 1회: 머리말 줄(#W13·#stream·#model) 송신 예약, CollectTask 생성 */
void Collect_Init(const char *const *header, uint32_t lines);
/* raw sample 1개: 「tag,seq,v1,…」 */
void Collect_Raw(char tag, uint32_t seq, const int32_t *v, uint32_t n);
/* window 표시: 「W,m,id,end_seq」 */
void Collect_Window(char model, uint32_t id, uint32_t end_seq);
/* feature: 「F,m,id,f1,…」(소수 5자리) */
void Collect_Feature(char model, uint32_t id, const float *f, uint32_t n);
/* 사건: 「K,seq」 */
void Collect_Event(uint32_t seq);

#endif
