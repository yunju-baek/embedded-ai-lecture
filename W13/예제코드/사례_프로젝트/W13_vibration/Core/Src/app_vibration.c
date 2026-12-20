/* 진동 → 모터 상태 분류: task 4개 + ISR 1개
 * ImuTask(3) → window_queue(768 B 값 복사) → InferenceTask(1) → control_queue → ControlTask(2)
 * B1 → ISR → button_sem → ButtonTask(4) → control_queue {BUTTON, 단계 명령}
 * 결과 확인: RGB LED·부저·모터 + 보드 LD1(녹)·LD2(청)·LD3(적) + Expressions */
#include "app_vibration.h"
#include "main.h"
#include "queue.h"
#include "semphr.h"
#include "sensor_support.h"
#include "feature_vibration.h"
#include "model_runner.h"
#include "test_data.h"
#include "collect_uart.h"

enum { SRC_BUTTON = 0, SRC_INFER = 1 };   /* control_queue 출처 tag */

typedef struct {               /* control_queue item 4 B */
    uint8_t src;               /* 출처: BUTTON · INFER */
    uint8_t value;             /* BUTTON: 단계 전환 1 · INFER: class */
    uint8_t score;             /* INFER: 판정 class 출력 q + 128(0–255) */
    uint8_t rule;              /* INFER: 1 = RMS 규칙 판정 */
} ctrl_msg_t;

static SemaphoreHandle_t button_sem;   /* B1 ISR Give → ButtonTask */
static QueueHandle_t window_queue;     /* ImuTask → InferenceTask */
static QueueHandle_t control_queue;    /* Button·Inference → ControlTask */
static int16_t ring[WIN_LEN][3];       /* 원형 buffer 128 sample(768 B), ImuTask 전용 */
static int16_t win_tx[WIN_LEN][3];     /* 송신용 window 사본 */
static int16_t win_rx[WIN_LEN][3];     /* 수신용 window */

/* 관찰 변수: 의미는 app_vibration.h */
volatile int32_t app_status;
volatile float app_score, app_feature[12];
volatile uint32_t app_selftest, app_class, app_infer_count, app_infer_ticks;
volatile uint32_t app_imu_err, app_imu_fault, app_imu_stall, app_queue_full;
volatile uint32_t app_ctrl_drop, app_period_miss, app_motor_step, app_motor_duty;
volatile uint32_t app_alarm, app_alarm_class, app_motor_trip;
volatile uint32_t g_error;             /* sensor_support.c 오류 계수 */

#if APP_COLLECT
/* collect 모드 머리말: 사례 · raw stream(tag, Hz, 열) · model(tag, feature 수, stream, window 길이) */
static const char *const kCollectHeader[] = {
    "#W13,ver=1,case=vibration",
    "#stream,R,200,ax,ay,az",
    "#model,V,12,R,128",
};
#endif

/* ---------------------------------------------------------------- 취득 */

/* 원형 buffer 최근 128 sample → 시간 순서 window(head = 다음 기록 칸) */
static void Ring_CopyWindow(uint32_t head, int16_t w[WIN_LEN][3])
{
    for (uint32_t i = 0; i < WIN_LEN; i++) {
        uint32_t k = (head + i) % WIN_LEN;   /* 가장 오래된 칸부터 */
        w[i][0] = ring[k][0];
        w[i][1] = ring[k][1];
        w[i][2] = ring[k][2];
    }
}

/* 우선순위 3: 5 ms마다 가속도 3축 → 원형 buffer, 64 sample마다 window 송신 */
static void ImuTask(void *argument)
{
    TickType_t last;
    int32_t acc[7];                    /* MpuRead 출력: 가속도 3 · 각속도 3 · 온도 */
    uint32_t head = 0, valid_run = 0, hop = 0, err_run = 0, retry = 0;
    int ready;
#if APP_COLLECT
    uint32_t seq = 0, win_id = 0;     /* 측정 주기 번호 · window 송신 순번 */
#endif

    (void)argument;
    ready = MpuInit();                 /* 200 Hz 출력(MPU_RATE_DIV 4) */
    last = xTaskGetTickCount();
    for (;;) {
        if (xTaskDelayUntil(&last, pdMS_TO_TICKS(IMU_PERIOD_MS)) == pdFALSE) {
            app_period_miss++;         /* 예정 시각 경과 */
        }
#if APP_COLLECT
        uint32_t s = seq++;            /* 이번 주기의 seq(측정 실패 주기도 증가) */
#endif
        if (!ready) {                  /* 고장·미연결: 1 s마다 초기화 재시도 */
            app_imu_fault = 1;
            valid_run = 0;
            if (++retry >= IMU_RETRY_MS / IMU_PERIOD_MS) {
                retry = 0;
                ready = MpuInit();
                last = xTaskGetTickCount();   /* 재시도 대기 시간 제외 */
            }
            continue;
        }
        if (!MpuRead(acc)) {           /* I2C 오류: sample 무효 */
            app_imu_err++;
            valid_run = 0;             /* 오류 sample이 든 window는 폐기 */
            if (++err_run >= IMU_FAULT_COUNT) {
                app_imu_fault = 1;     /* 10회 연속 → 고장, ControlTask가 모터 정지 */
                ready = 0;
            }
            continue;
        }
        err_run = 0;
        app_imu_fault = 0;
        ring[head][0] = (int16_t)acc[0];   /* mg, ±2 g 범위 */
        ring[head][1] = (int16_t)acc[1];
        ring[head][2] = (int16_t)acc[2];
#if APP_COLLECT
        int32_t v[3] = {ring[head][0], ring[head][1], ring[head][2]};
        Collect_Raw('R', s, v, 3);     /* raw sample 1개 */
#endif
        head = (head + 1) % WIN_LEN;
        if (valid_run < WIN_LEN) {
            valid_run++;
        }
        if (++hop >= WIN_HOP && valid_run >= WIN_LEN) {
            hop = 0;
            Ring_CopyWindow(head, win_tx);  /* 최근 128 sample 복사 */
            if (xQueueSend(window_queue, win_tx, 0) != pdPASS) {
                app_queue_full++;      /* queue 포화: 이번 window 폐기 */
            } else {
#if APP_COLLECT
                Collect_Window('V', ++win_id, s);   /* window 표시: 마지막 sample = s */
#endif
            }
        }
    }
}

/* ---------------------------------------------------------------- 추론 */

static uint32_t Argmax(const int8_t *out, uint32_t n)
{
    uint32_t best = 0;

    for (uint32_t i = 1; i < n; i++) {
        if (out[i] > out[best]) {
            best = i;
        }
    }
    return best;
}

/* 시험 vector 8개 → PC INT8 model 판정과 같은 수 */
static void SelfTest(void)
{
    int8_t out[MODEL_OUT];

    for (uint32_t k = 0; k < TEST_COUNT; k++) {
        if (Model_Run(kTestInput[k], out) && Argmax(out, MODEL_OUT) == kTestClass[k]) {
            app_selftest++;
        }
    }
}

/* RMS 규칙: 축별 std(f[1]·f[5]·f[9])로 정지·정상·이상 판정 */
static uint32_t RuleClass(const float f[MODEL_IN])
{
    float m = f[1];

    if (f[5] > m) m = f[5];
    if (f[9] > m) m = f[9];
    if (m < RULE_STOP_G) {
        return CLS_STOP;
    }
    if (m <= RULE_NORMAL_G) {
        return CLS_NORMAL;
    }
    return CLS_UNBALANCE;      /* 규칙은 이상 종류 구분 불가 → 경보만(모터 정지 조건 제외) */
}

/* 우선순위 1: window 수신 → feature 12 → Model_Run → control_queue 송신 */
static void InferenceTask(void *argument)
{
    float f[MODEL_IN];
    int8_t q[MODEL_IN], out[MODEL_OUT];
    ctrl_msg_t msg;
    int model_ok;
#if APP_COLLECT
    uint32_t rx_id = 0;                /* window 수신 순번 = 송신 순번(FIFO) */
#endif

    (void)argument;
    model_ok = Model_Init();       /* model 준비, tensor 할당 */
    app_status = model_ok ? 1 : -1;   /* −1: 이후 RMS 규칙 판정 */
    if (model_ok) {
        SelfTest();
    }
    for (;;) {
        if (xQueueReceive(window_queue, win_rx, pdMS_TO_TICKS(WINDOW_WAIT_MS)) != pdPASS) {
            app_imu_stall++;       /* 1 s 동안 window 0개: 취득 정지 기록 */
            continue;
        }
        TickType_t start = xTaskGetTickCount();
        Feature_Compute(win_rx, f);
#if APP_COLLECT
        Collect_Feature('V', ++rx_id, f, MODEL_IN);
#endif
        msg.src = SRC_INFER;
        msg.rule = 0;
        if (model_ok) {
            Feature_Quantize(f, q);
            if (Model_Run(q, out)) {
                msg.value = (uint8_t)Argmax(out, MODEL_OUT);
                msg.score = (uint8_t)(out[msg.value] + 128);
            } else {
                model_ok = 0;      /* 실행 실패: 이후 규칙 판정 */
                app_status = -2;
            }
        }
        if (!model_ok) {
            msg.value = (uint8_t)RuleClass(f);
            msg.score = 255;
            msg.rule = 1;
        }
        app_infer_ticks = xTaskGetTickCount() - start;
        app_infer_count++;
        app_class = msg.value;
        app_score = (float)msg.score / 256.0f;
        for (int i = 0; i < MODEL_IN; i++) {
            app_feature[i] = f[i];
        }
        if (xQueueSend(control_queue, &msg, 0) != pdPASS) {
            app_ctrl_drop++;
        }
    }
}

/* ---------------------------------------------------------------- 출력 */

/* RGB module + 보드 LED(LD3 적 · LD1 녹 · LD2 청)를 같은 색으로 */
static void Rgb(int r, int g, int b)
{
    HAL_GPIO_WritePin(RGB_R_GPIO_Port, RGB_R_Pin, r ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RGB_G_GPIO_Port, RGB_G_Pin, g ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RGB_B_GPIO_Port, RGB_B_Pin, b ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, r ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD1_GPIO_Port, LD1_Pin, g ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, b ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void Buzzer(int on)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/* 모터 duty 단계 → PWM high 시간. 바뀐 경우에만 timer 갱신 */
static void SetMotor(uint32_t step)
{
    static const uint32_t duty[MOTOR_STEPS] = MOTOR_DUTY_US;

    if (step == app_motor_step && duty[step] == app_motor_duty) {
        return;
    }
    app_motor_step = step;
    app_motor_duty = duty[step];
    Pwm(MOTOR_PERIOD_US, duty[step]);   /* AIN1 = PD14 PWM, AIN2 = PF12 LOW */
}

/* 경보 정책: 최근 4 window 중 같은 이상 class 3회 → 경보, 이상 외 3회 연속 → 해제 */
static void UpdateAlarm(uint8_t cls)
{
    static uint8_t hist[HISTORY_LEN];
    static uint32_t n, pos, clear_run;
    uint32_t hits_u = 0, hits_f = 0;

    hist[pos] = cls;
    pos = (pos + 1) % HISTORY_LEN;
    if (n < HISTORY_LEN) {
        n++;
    }
    for (uint32_t i = 0; i < n; i++) {
        hits_u += (hist[i] == CLS_UNBALANCE);
        hits_f += (hist[i] == CLS_FRICTION);
    }
    clear_run = (cls == CLS_NORMAL || cls == CLS_STOP) ? clear_run + 1 : 0;
    if (hits_f >= ALARM_HITS) {
        app_alarm = 1;
        app_alarm_class = CLS_FRICTION;
    } else if (hits_u >= ALARM_HITS) {
        app_alarm = 1;
        app_alarm_class = CLS_UNBALANCE;
    } else if (app_alarm && clear_run >= CLEAR_RUN) {
        app_alarm = 0;             /* 정상(모터 정지 뒤 정지 class 포함) 3회 연속 */
    }
}

/* 우선순위 2: 명령·판정 수신 → 경보 정책 → 모터·RGB·부저 출력(단일 소유) */
static void ControlTask(void *argument)
{
    ctrl_msg_t m;
    TickType_t friction_since = 0;
    uint32_t step = 0;
    int friction_on = 0;

    (void)argument;
    HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port, MOTOR_AIN2_Pin, GPIO_PIN_RESET);
    SetMotor(0);
    for (;;) {
        if (xQueueReceive(control_queue, &m, pdMS_TO_TICKS(CONTROL_TICK_MS)) == pdPASS) {
            if (m.src == SRC_BUTTON) {
                if (!app_imu_fault) {
                    step = (step + 1) % MOTOR_STEPS;   /* 0 → 1 → 2 → 3 → 0 */
                }
            } else {
                UpdateAlarm(m.value);
            }
        }
        TickType_t now = xTaskGetTickCount();
        /* 마찰 부하 경보 5 s 지속 → 모터 정지(B1로 다시 시작) */
        if (app_alarm && app_alarm_class == CLS_FRICTION) {
            if (!friction_on) {
                friction_on = 1;
                friction_since = now;
            } else if (step != 0 && now - friction_since >= pdMS_TO_TICKS(FRICTION_STOP_MS)) {
                step = 0;
                app_motor_trip++;
            }
        } else {
            friction_on = 0;
        }
        if (app_imu_fault) {
            step = 0;              /* sensor 고장: 안전 측 = 모터 정지 */
        }
        SetMotor(step);
        if (app_imu_fault) {
            Rgb(1, 1, 0);          /* 황색: sensor 고장 */
            Buzzer(0);
        } else if (app_alarm) {
            Rgb(1, 0, 0);          /* 적색 + 부저 단속: 경보 */
            Buzzer(((now / pdMS_TO_TICKS(BEEP_HALF_MS)) % 2U) == 0U);
        } else {
            Rgb(0, step != 0, step == 0);   /* 녹색 회전 중 · 청색 정지 대기 */
            Buzzer(0);
        }
    }
}

/* ---------------------------------------------------------------- 사건 */

/* ISR 측: B1(PC13) 입력 시 HAL이 호출. Give 후 즉시 종료 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    BaseType_t woken = pdFALSE;

    if (GPIO_Pin != APP_BUTTON_Pin || button_sem == NULL) {
        return;
    }
    xSemaphoreGiveFromISR(button_sem, &woken);
    portYIELD_FROM_ISR(woken);     /* pdTRUE → ButtonTask로 전환 */
}

/* 우선순위 4: Give 수신 → 200 ms 이내 재입력 무시 → 단계 전환 명령 */
static void ButtonTask(void *argument)
{
    TickType_t last = 0;
    ctrl_msg_t msg = {SRC_BUTTON, 1, 0, 0};

    (void)argument;
    for (;;) {
        xSemaphoreTake(button_sem, portMAX_DELAY);
        TickType_t now = xTaskGetTickCount();
        if (now - last < pdMS_TO_TICKS(BUTTON_IGNORE_MS)) {
            continue;              /* debounce: 재입력 무시 */
        }
        last = now;
        if (xQueueSend(control_queue, &msg, 0) != pdPASS) {
            app_ctrl_drop++;
        }
    }
}

/* main.c에서 vTaskStartScheduler() 전 1회 호출 */
void App_CreateTasks(void)
{
    SupportInit();                 /* TIM4 PWM 시작 · I2C mutex 생성 */
#if APP_COLLECT
    Collect_Init(kCollectHeader, sizeof(kCollectHeader) / sizeof(kCollectHeader[0]));
#endif
    button_sem = xSemaphoreCreateBinary();
    window_queue = xQueueCreate(WINDOW_QUEUE_LEN, sizeof(win_tx));
    control_queue = xQueueCreate(CONTROL_QUEUE_LEN, sizeof(ctrl_msg_t));
    xTaskCreate(ButtonTask, "button", BUTTON_STACK, NULL, BUTTON_PRIO, NULL);
    xTaskCreate(ImuTask, "imu", IMU_STACK, NULL, IMU_PRIO, NULL);
    xTaskCreate(InferenceTask, "infer", INFER_STACK, NULL, INFER_PRIO, NULL);
    xTaskCreate(ControlTask, "control", CONTROL_STACK, NULL, CONTROL_PRIO, NULL);
}
