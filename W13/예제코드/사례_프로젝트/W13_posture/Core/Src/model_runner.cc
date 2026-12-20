/* TFLM wrapper(model 2개): model마다 arena 1개·interpreter 1개
 * model A(착석) = SeatInferTask 전용, model B(자세) = PostureInferTask 전용
 * 입력·출력 길이: model_params_a.h·model_params_b.h(학습 결과와 한 묶음) */
#include "model_runner.h"
#include "model_data_a.h"
#include "model_data_b.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"

/* tensor arena 2개: 각 2 KB, model끼리 공유 0 */
constexpr int kArenaSize = 2 * 1024;
alignas(16) static uint8_t arena_a[kArenaSize];
alignas(16) static uint8_t arena_b[kArenaSize];
static tflite::MicroInterpreter *interp_a = nullptr;
static tflite::MicroInterpreter *interp_b = nullptr;

/* AllocateTensors 뒤 입력·출력 형식과 길이 확인 */
static bool CheckShape(tflite::MicroInterpreter &ip, int n_in, int n_out)
{
    if (ip.AllocateTensors() != kTfLiteOk) {
        return false;              /* arena 부족 등 할당 실패 */
    }
    TfLiteTensor *in = ip.input(0);
    TfLiteTensor *out = ip.output(0);
    return in->type == kTfLiteInt8 && out->type == kTfLiteInt8 &&
           in->dims->data[in->dims->size - 1] == n_in &&
           out->dims->data[out->dims->size - 1] == n_out;
}

/* 입력 기록 → Invoke → 출력 읽기 */
static bool Run(tflite::MicroInterpreter *ip, const int8_t *input, int n_in,
                int8_t *output, int n_out)
{
    if (ip == nullptr) {
        return false;              /* 초기화 성공 전 호출 */
    }
    TfLiteTensor *in = ip->input(0);
    for (int i = 0; i < n_in; i++) {
        in->data.int8[i] = input[i];
    }
    if (ip->Invoke() != kTfLiteOk) {
        return false;
    }
    TfLiteTensor *out = ip->output(0);
    for (int i = 0; i < n_out; i++) {
        output[i] = out->data.int8[i];
    }
    return true;
}

bool ModelA_Init(void)
{
    static tflite::MicroMutableOpResolver<2> resolver;
    if (resolver.AddFullyConnected() != kTfLiteOk ||
        resolver.AddSoftmax() != kTfLiteOk) {
        return false;
    }
    static tflite::MicroInterpreter ip(tflite::GetModel(g_model_a), resolver,
                                       arena_a, kArenaSize);
    if (!CheckShape(ip, MODEL_A_IN, MODEL_A_OUT)) {
        return false;
    }
    interp_a = &ip;
    return true;
}

bool ModelB_Init(void)
{
    static tflite::MicroMutableOpResolver<2> resolver;
    if (resolver.AddFullyConnected() != kTfLiteOk ||
        resolver.AddSoftmax() != kTfLiteOk) {
        return false;
    }
    static tflite::MicroInterpreter ip(tflite::GetModel(g_model_b), resolver,
                                       arena_b, kArenaSize);
    if (!CheckShape(ip, MODEL_B_IN, MODEL_B_OUT)) {
        return false;
    }
    interp_b = &ip;
    return true;
}

bool ModelA_Run(const int8_t input[MODEL_A_IN], int8_t output[MODEL_A_OUT])
{
    return Run(interp_a, input, MODEL_A_IN, output, MODEL_A_OUT);
}

bool ModelB_Run(const int8_t input[MODEL_B_IN], int8_t output[MODEL_B_OUT])
{
    return Run(interp_b, input, MODEL_B_IN, output, MODEL_B_OUT);
}

uint32_t Model_ArenaUsed(int which)
{
    tflite::MicroInterpreter *ip = (which == 0) ? interp_a : interp_b;
    return (ip == nullptr) ? 0U : (uint32_t)ip->arena_used_bytes();
}
