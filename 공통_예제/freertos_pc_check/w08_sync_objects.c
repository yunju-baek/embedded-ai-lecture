/* W08 PC check: semaphores, event groups, barriers and mutex rules.
 * Runner (priority 40) starts each case, waits a fixed number of ticks and
 * prints afterwards, so the output depends only on tick counts. Native API. */
#include <stdio.h>
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "event_groups.h"

#define RES(x) ((x) == pdPASS ? "ok" : "FAIL")
#define BIT0 0x1U
#define BIT1 0x2U
#define BOTH (BIT0 | BIT1)
#define ALL3 0x7U

static TickType_t t0;
static unsigned long Now(void) { return (unsigned long)(xTaskGetTickCount() - t0); }
static void Align(void) { vTaskDelay(1); t0 = xTaskGetTickCount(); }
static void Spin(unsigned long until) { while (Now() < until) { } }   /* busy */
static TaskHandle_t Spawn(TaskFunction_t f, intptr_t arg, UBaseType_t prio)
{
    TaskHandle_t h = NULL;
    BaseType_t rc = xTaskCreate(f, "t", configMINIMAL_STACK_SIZE, (void *)arg,
                                prio, &h);
    configASSERT(rc == pdPASS);
    return h;
}

/* [1] [2] binary and counting semaphores */
static void Semaphores(void)
{
    SemaphoreHandle_t b = xSemaphoreCreateBinary();        /* created empty */
    SemaphoreHandle_t c = xSemaphoreCreateCounting(3, 0);  /* max 3, init 0 */
    configASSERT(b != NULL && c != NULL);
    printf("[1] binary: give");
    for (int i = 0; i < 3; ++i) printf(" %s", RES(xSemaphoreGive(b)));
    printf(", take");
    for (int i = 0; i < 2; ++i) printf(" %s", RES(xSemaphoreTake(b, 0)));
    printf("\n[2] counting(max 3, init 0): give %s", RES(xSemaphoreGive(c)));
    printf(" %s", RES(xSemaphoreGive(c)));
    printf(", take %s", RES(xSemaphoreTake(c, 0)));
    printf(" -> count %lu\n    give", (unsigned long)uxSemaphoreGetCount(c));
    for (int i = 0; i < 3; ++i) printf(" %s", RES(xSemaphoreGive(c)));
    printf(" -> count %lu, take", (unsigned long)uxSemaphoreGetCount(c));
    for (int i = 0; i < 4; ++i) printf(" %s", RES(xSemaphoreTake(c, 0)));
    printf(" -> count %lu\n", (unsigned long)uxSemaphoreGetCount(c));
    vSemaphoreDelete(b);
    vSemaphoreDelete(c);
}

/* [3] ANY / ALL, timeout return value, clear on exit */
static void EventBits(void)
{
    EventGroupHandle_t g = xEventGroupCreate();
    configASSERT(g != NULL);
    unsigned long r = xEventGroupSetBits(g, BIT0);
    printf("[3] set bit0 -> 0x%lx", r);
    r = xEventGroupWaitBits(g, BOTH, pdFALSE, pdFALSE, 0);          /* ANY */
    printf(", ANY 0x%lx (%s)", r, (r & BOTH) != 0U ? "met" : "not met");
    r = xEventGroupWaitBits(g, BOTH, pdFALSE, pdTRUE, 0);           /* ALL */
    printf(", ALL 0x%lx (%s)\n", r, (r & BOTH) == BOTH ? "met" : "not met");
    TickType_t s = xTaskGetTickCount();
    r = xEventGroupWaitBits(g, BOTH, pdFALSE, pdTRUE, 5);
    printf("    ALL, timeout 5: 0x%lx after %lu ticks\n", r,
           (unsigned long)(xTaskGetTickCount() - s));
    (void)xEventGroupSetBits(g, BIT1);
    r = xEventGroupWaitBits(g, BOTH, pdFALSE, pdTRUE, 0);           /* keep */
    printf("    set bit1; ALL keep 0x%lx -> bits 0x%lx", r,
           (unsigned long)xEventGroupGetBits(g));
    r = xEventGroupWaitBits(g, BOTH, pdTRUE, pdTRUE, 0);            /* clear */
    printf(", ALL clear 0x%lx -> bits 0x%lx\n", r,
           (unsigned long)xEventGroupGetBits(g));
    vEventGroupDelete(g);
}

/* [4] two waiters released by one set, a late waiter misses the bit */
static EventGroupHandle_t eg;
static volatile unsigned long w_bits[3], w_time[3];
static void Waiter(void *arg)
{
    int id = (int)(intptr_t)arg;
    if (id == 2) vTaskDelay(10);                     /* starts waiting late */
    w_bits[id] = xEventGroupWaitBits(eg, BIT0, pdTRUE, pdFALSE, 20);
    w_time[id] = Now();
    vTaskDelete(NULL);
}
static void ManyWaiters(void)
{
    eg = xEventGroupCreate();
    configASSERT(eg != NULL);
    Align();
    for (intptr_t i = 0; i < 3; ++i) (void)Spawn(Waiter, i, 20);
    vTaskDelay(5);
    unsigned long r = xEventGroupSetBits(eg, BIT0);  /* tick 5 */
    vTaskDelay(40);
    printf("[4] set bit0 at tick 5 -> SetBits returned 0x%lx\n", r);
    for (int i = 0; i < 3; ++i) {
        printf("    waiter %d: 0x%lx at tick %lu\n", i, w_bits[i], w_time[i]);
    }
    vEventGroupDelete(eg);
}

/* [5] [6] barrier with xEventGroupSync */
static EventGroupHandle_t bg;
static TickType_t b_delay[3], b_timeout;
static volatile unsigned long b_in[3], b_out[3], b_ret[3];
static void Party(void *arg)
{
    int id = (int)(intptr_t)arg;
    vTaskDelay(b_delay[id]);
    b_in[id] = Now();
    b_ret[id] = xEventGroupSync(bg, 1U << id, ALL3, b_timeout);
    b_out[id] = Now();
    vTaskDelete(NULL);
}
static void Barrier(int no, TickType_t d0, TickType_t d1, TickType_t d2,
                    TickType_t timeout)
{
    bg = xEventGroupCreate();
    configASSERT(bg != NULL);
    b_delay[0] = d0; b_delay[1] = d1; b_delay[2] = d2; b_timeout = timeout;
    Align();
    for (intptr_t i = 0; i < 3; ++i) (void)Spawn(Party, i, 20);
    vTaskDelay(25);
    unsigned long mid = xEventGroupGetBits(bg);      /* tick 25 */
    vTaskDelay(35);
    printf("[%d] barrier, timeout %lu:", no, (unsigned long)timeout);
    for (int i = 0; i < 3; ++i) {
        printf(" P%d %lu->%lu 0x%lx%s", i, b_in[i], b_out[i], b_ret[i],
               (b_ret[i] & ALL3) == ALL3 ? "" : " abort");
    }
    printf("\n    bits at tick 25: 0x%lx, at tick 60: 0x%lx\n", mid,
           (unsigned long)xEventGroupGetBits(bg));
    vEventGroupDelete(bg);
}

/* [7] recursive mutex held twice; a normal mutex taken again by its holder */
static SemaphoreHandle_t rm;
static TaskHandle_t owner;
static volatile unsigned long fail_at, got_at;
static volatile int owner_held;
static void Owner(void *arg)
{
    (void)arg;
    (void)xSemaphoreTakeRecursive(rm, portMAX_DELAY);  /* depth 1 */
    (void)xSemaphoreTakeRecursive(rm, 0);              /* depth 2 (nested) */
    vTaskDelay(5);
    (void)xSemaphoreGiveRecursive(rm);                 /* tick 5: depth 1 */
    vTaskDelay(5);
    (void)xSemaphoreGiveRecursive(rm);                 /* tick 10: free */
    vTaskDelete(NULL);
}
static void Other(void *arg)
{
    (void)arg;
    vTaskDelay(1);
    if (xSemaphoreTakeRecursive(rm, 6) != pdPASS) fail_at = Now();
    owner_held = (xSemaphoreGetMutexHolder(rm) == owner);
    (void)xSemaphoreTakeRecursive(rm, portMAX_DELAY);
    got_at = Now();
    (void)xSemaphoreGiveRecursive(rm);
    vTaskDelete(NULL);
}
static void Recursive(void)
{
    rm = xSemaphoreCreateRecursiveMutex();
    configASSERT(rm != NULL);
    Align();
    owner = Spawn(Owner, 0, 20);
    (void)Spawn(Other, 0, 20);
    vTaskDelay(20);
    printf("[7] recursive: owner takes twice at 0, gives at 5 and 10\n"
           "    other: timeout 6 failed at tick %lu (holder: %s), got it at %lu\n",
           fail_at, owner_held ? "owner" : "?", got_at);
    SemaphoreHandle_t m = xSemaphoreCreateMutex();
    configASSERT(m != NULL);
    TickType_t s = xTaskGetTickCount();
    BaseType_t first = xSemaphoreTake(m, 0);
    BaseType_t again = xSemaphoreTake(m, 5);           /* same task, again */
    printf("    normal mutex, same task takes twice: %s, %s after %lu ticks\n",
           RES(first), RES(again), (unsigned long)(xTaskGetTickCount() - s));
    vSemaphoreDelete(m);
    vSemaphoreDelete(rm);
}

/* [8] inherited priority while two mutexes are held */
static SemaphoreHandle_t ma, mb;
static volatile unsigned long lp[4], h_got;
static void LowTwo(void *arg)
{
    (void)arg;
    (void)xSemaphoreTake(ma, portMAX_DELAY);
    (void)xSemaphoreTake(mb, portMAX_DELAY);
    lp[0] = uxTaskPriorityGet(NULL);                   /* holds A and B */
    Spin(3);                                           /* H asks for A at 1 */
    lp[1] = uxTaskPriorityGet(NULL);
    (void)xSemaphoreGive(ma);
    lp[2] = uxTaskPriorityGet(NULL);                   /* still holds B */
    (void)xSemaphoreGive(mb);
    lp[3] = uxTaskPriorityGet(NULL);                   /* holds nothing */
    vTaskDelete(NULL);
}
static void HighTwo(void *arg)
{
    (void)arg;
    vTaskDelay(1);
    (void)xSemaphoreTake(ma, portMAX_DELAY);
    h_got = Now();
    (void)xSemaphoreGive(ma);
    vTaskDelete(NULL);
}
static void TwoMutexes(void)
{
    ma = xSemaphoreCreateMutex();
    mb = xSemaphoreCreateMutex();
    configASSERT(ma != NULL && mb != NULL);
    Align();
    (void)Spawn(LowTwo, 0, 10);
    (void)Spawn(HighTwo, 0, 30);
    vTaskDelay(10);
    printf("[8] L priority: holds A,B %lu, H waits on A %lu, gives A %lu, "
           "gives B %lu\n    H(30) got A at tick %lu\n", lp[0], lp[1], lp[2],
           lp[3], h_got);
    vSemaphoreDelete(ma);
    vSemaphoreDelete(mb);
}

/* [9] same priority: the holder gives and takes again at once */
static SemaphoreHandle_t sm;
static int pause_after_give;
static volatile unsigned long rounds, peer_got, peer_rounds;
static void Hog(void *arg)
{
    (void)arg;
    for (int r = 0; r < 3; ++r) {
        (void)xSemaphoreTake(sm, portMAX_DELAY);
        Spin(Now() + 2);                               /* hold for 2 ticks */
        (void)xSemaphoreGive(sm);
        ++rounds;
        if (pause_after_give) vTaskDelay(1);
    }
    vTaskDelete(NULL);
}
static void Peer(void *arg)
{
    (void)arg;
    vTaskDelay(1);
    (void)xSemaphoreTake(sm, portMAX_DELAY);
    peer_got = Now();
    peer_rounds = rounds;
    (void)xSemaphoreGive(sm);
    vTaskDelete(NULL);
}
static void SamePriority(int pause)
{
    sm = xSemaphoreCreateMutex();
    configASSERT(sm != NULL);
    pause_after_give = pause;
    rounds = 0;
    Align();
    (void)Spawn(Hog, 0, 20);
    (void)Spawn(Peer, 0, 20);
    vTaskDelay(20);
    printf("%s give then %s: peer got it at tick %lu, holder rounds %lu\n",
           pause ? "   " : "[9]", pause ? "delay(1)" : "take again",
           peer_got, peer_rounds);
    vSemaphoreDelete(sm);
}

/* [10] two locks in opposite or in the same order, timeout 20 */
static SemaphoreHandle_t r1, r2;
static int same_order;
static volatile int l_ok[2];
static volatile unsigned long l_end[2];
static void Locker(void *arg)
{
    int id = (int)(intptr_t)arg;
    SemaphoreHandle_t first = (id == 0 || same_order) ? r1 : r2;
    SemaphoreHandle_t second = (first == r1) ? r2 : r1;
    (void)xSemaphoreTake(first, portMAX_DELAY);
    vTaskDelay(2);                                     /* other task runs */
    l_ok[id] = (xSemaphoreTake(second, 20) == pdPASS);
    if (l_ok[id]) {
        (void)xSemaphoreGive(second);                  /* both were owned */
    }
    (void)xSemaphoreGive(first);                       /* on both paths */
    l_end[id] = Now();
    vTaskDelete(NULL);
}
static void LockOrder(int same)
{
    same_order = same;
    Align();
    (void)Spawn(Locker, 0, 20);
    (void)Spawn(Locker, 1, 20);
    vTaskDelay(40);
    printf("%s %s order: A %s at tick %lu, B %s at tick %lu\n",
           same ? "    " : "[10]", same ? "same" : "opposite",
           l_ok[0] ? "got both" : "timed out", l_end[0],
           l_ok[1] ? "got both" : "timed out", l_end[1]);
}

static void Runner(void *argument)
{
    (void)argument;
    Semaphores();
    EventBits();
    ManyWaiters();
    Barrier(5, 5, 12, 20, 50);
    Barrier(6, 0, 0, 30, 10);
    Recursive();
    TwoMutexes();
    SamePriority(0);
    SamePriority(1);
    r1 = xSemaphoreCreateMutex();
    r2 = xSemaphoreCreateMutex();
    configASSERT(r1 != NULL && r2 != NULL);
    LockOrder(0);
    LockOrder(1);
    vTaskEndScheduler();
}

int main(void)
{
    xTaskCreate(Runner, "runner", configMINIMAL_STACK_SIZE, NULL, 40, NULL);
    vTaskStartScheduler();
    return 0;
}
