/* TFLM wrapper: C 코드(app_w12.c)에서 호출하는 함수 3개
 * 초기화: model → op resolver → interpreter → AllocateTensors
 * 추론: input tensor 기록 → Invoke → output tensor 읽기 */
#include "model_runner.h"
#include "model_data.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"

/* tensor arena: tensor 값·TFLM 관리 정보를 두는 RAM 배열 */
constexpr int kArenaSize = 2 * 1024;   /* 크기(B), compile 시 상수 */
alignas(16) static uint8_t tensor_arena[kArenaSize];
static tflite::MicroInterpreter *interpreter = nullptr;

bool Model_Init(void)
{
    /* Flash의 C array(g_model)를 model 구조로 해석 */
    const tflite::Model *model = tflite::GetModel(g_model);

    /* operator 2종 등록: FullyConnected, Softmax */
    static tflite::MicroMutableOpResolver<2> resolver;
    if (resolver.AddFullyConnected() != kTfLiteOk ||
        resolver.AddSoftmax() != kTfLiteOk) {
        return false;
    }

    /* interpreter 생성. static: 함수 종료 후에도 객체 유지 */
    static tflite::MicroInterpreter static_interpreter(
        model, resolver, tensor_arena, kArenaSize);
    if (static_interpreter.AllocateTensors() != kTfLiteOk) {
        return false;              /* arena 부족 등 할당 실패 */
    }
    interpreter = &static_interpreter;
    return true;
}

bool Model_Run(const int8_t input[4], int8_t output[2])
{
    if (interpreter == nullptr) {
        return false;              /* Model_Init 성공 전 호출 */
    }
    TfLiteTensor *in = interpreter->input(0);     /* input tensor */
    for (int i = 0; i < 4; i++) {
        in->data.int8[i] = input[i];
    }
    if (interpreter->Invoke() != kTfLiteOk) {     /* 연산 실행 */
        return false;
    }
    TfLiteTensor *out = interpreter->output(0);   /* output tensor */
    output[0] = out->data.int8[0];
    output[1] = out->data.int8[1];
    return true;
}

uint32_t Model_ArenaUsed(void)
{
    if (interpreter == nullptr) {
        return 0;
    }
    return (uint32_t)interpreter->arena_used_bytes();
}
