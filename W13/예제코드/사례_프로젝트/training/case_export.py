"""W13 사례 model 학습 → INT8 변환 → 보드 파일(model_data·model_params·test_data) 생성.

train_case.py(명령행)와 W13 Colab notebook이 같은 함수를 쓴다.
보드 model 구조: Input n → Dense 8(ReLU) → Dense class 수(softmax), 입력·출력 INT8.
"""
import hashlib
import json
import platform
from pathlib import Path

import numpy as np
import tensorflow as tf

from case_features import CASES

SEED = 439
TEST_COUNT = 8
BOARD_OPS = {"FULLY_CONNECTED", "SOFTMAX"}     # 보드 model_runner의 op resolver 목록


def quantize(z, scale, zero):
    """feature_*.c ToInt8와 같은 반올림(0에서 먼 쪽) + zero_point + 포화."""
    s = np.asarray(z, dtype=np.float32) / np.float32(scale)
    r = np.copysign(np.floor(np.abs(s) + 0.5), s)
    return np.clip(r + zero, -128, 127).astype(np.int8)


def build_model(n_in, n_out, hidden=8):
    model = tf.keras.Sequential([
        tf.keras.Input(shape=(n_in,)),
        tf.keras.layers.Dense(hidden, activation="relu"),
        tf.keras.layers.Dense(n_out, activation="softmax"),
    ])
    model.compile(optimizer=tf.keras.optimizers.Adam(0.01),
                  loss="sparse_categorical_crossentropy", metrics=["accuracy"])
    return model


def convert_int8(model, z_rep, n_in):
    conv = tf.lite.TFLiteConverter.from_keras_model(model)
    conv.optimizations = [tf.lite.Optimize.DEFAULT]
    conv.representative_dataset = lambda: ([r.reshape(1, n_in)] for r in z_rep)
    conv.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    conv.inference_input_type = tf.int8
    conv.inference_output_type = tf.int8
    return conv.convert()


class Int8Model:
    """TFLite interpreter로 INT8 model 실행(보드 TFLM과 같은 입력·출력 형식)."""

    def __init__(self, model_bytes, n_in, n_out):
        self.it = tf.lite.Interpreter(model_content=model_bytes, num_threads=1)
        self.it.allocate_tensors()
        self.inp, self.out = self.it.get_input_details()[0], self.it.get_output_details()[0]
        assert self.inp["shape"].tolist() == [1, n_in] and self.out["shape"].tolist() == [1, n_out]
        assert self.inp["dtype"] == np.int8 and self.out["dtype"] == np.int8
        self.scale, self.zero = self.inp["quantization"]
        o_scale, o_zero = self.out["quantization"]
        assert abs(o_scale - 1 / 256) < 1e-9 and o_zero == -128
        self.n_in = n_in
        try:                       # op 목록: CPU 가속 delegate를 끈 interpreter로 원래 op 이름 확인
            plain = tf.lite.Interpreter(
                model_content=model_bytes,
                experimental_op_resolver_type=tf.lite.experimental.OpResolverType.BUILTIN_WITHOUT_DEFAULT_DELEGATES)
            plain.allocate_tensors()
            self.ops = sorted({d["op_name"] for d in plain._get_ops_details()})
        except Exception:          # TensorFlow 판에 따라 op 목록 함수가 없으면 검사 생략
            self.ops = []

    def run(self, q):
        self.it.set_tensor(self.inp["index"], np.asarray(q, dtype=np.int8).reshape(1, self.n_in))
        self.it.invoke()
        return self.it.get_tensor(self.out["index"])[0].copy()


def c_array(values, fmt):
    return "{" + ", ".join(fmt(v) for v in values) + "}"


def write_board_files(case, board, model_bytes, scale, zero, mean, std, test_q, test_cls,
                      origin, tool="train_case.py"):
    """보드 project에 복사할 파일 4개. posture_a·posture_b는 이름 끝 _a·_b."""
    spec = CASES[case]
    n_in, n_out = spec["n_in"], len(spec["classes"])
    sha = hashlib.sha256(model_bytes).hexdigest()
    pre = spec["prefix"]                    # MODEL · MODEL_A · MODEL_B
    sfx = "" if pre == "MODEL" else "_" + pre[-1].lower()
    fpre = "FEATURE" if pre == "MODEL" else "FEATURE_" + pre[-1]
    arr = "g_model" + sfx
    names = " · ".join(f"{i} {c}" for i, c in enumerate(spec["classes"]))
    board = Path(board)
    board.mkdir(parents=True, exist_ok=True)
    head = (f"/* {tool} {case} 결과(자동 생성) · model SHA256 {sha[:12]}\n"
            f" * data: {origin[:60]}\n * class: {names} */\n")
    g_ = f"MODEL_PARAMS{sfx.upper()}_H"
    (board / f"model_params{sfx}.h").write_text(
        head + f"#ifndef {g_}\n#define {g_}\n"
        f"#define {pre}_IN {n_in}            /* feature 수 = model 입력 */\n"
        f"#define {pre}_OUT {n_out}           /* class 수 = model 출력 */\n"
        f"#define {pre}_IN_SCALE {scale:.9e}f   /* input scale */\n"
        f"#define {pre}_IN_ZERO ({int(zero)})        /* input zero_point */\n"
        f"/* 정규화 기준: 학습 data feature의 평균·표준편차 */\n"
        f"#define {fpre}_MEAN_INIT {c_array(mean, lambda v: f'{v:.9e}f')}\n"
        f"#define {fpre}_STD_INIT {c_array(std, lambda v: f'{v:.9e}f')}\n#endif\n",
        encoding="utf-8")
    body = ",\n".join("  " + ", ".join(f"0x{b:02x}" for b in model_bytes[i:i + 16])
                      for i in range(0, len(model_bytes), 16))
    (board / f"model_data{sfx}.h").write_text(
        f"#pragma once\nextern const unsigned char {arr}[];\n"
        f"extern const unsigned int {arr}_len;\n")
    (board / f"model_data{sfx}.cc").write_text(
        f'#include "model_data{sfx}.h"\n/* {case} INT8 model · SHA256 {sha} */\n'
        f"alignas(16) const unsigned char {arr}[] = {{\n{body}\n}};\n"
        f"const unsigned int {arr}_len = sizeof({arr});\n")
    tsfx = sfx.upper()[1:] if sfx else ""
    tname = "kTestInput" + tsfx
    rows = ",\n".join("    " + c_array(q, str) for q in test_q)
    (board / f"test_data{sfx}.h").write_text(
        head + f"#ifndef TEST_DATA{sfx.upper()}_H\n#define TEST_DATA{sfx.upper()}_H\n"
        f"#include <stdint.h>\n#include \"model_params{sfx}.h\"\n"
        f"#define TEST{('_' + tsfx) if tsfx else ''}_COUNT {len(test_q)}\n"
        f"/* 시험 data의 INT8 입력과 PC INT8 model 판정 class(보드 self-test 기준) */\n"
        f"static const int8_t {tname}[{len(test_q)}][{pre}_IN] = {{\n{rows}\n}};\n"
        f"static const uint8_t kTestClass{tsfx}[{len(test_q)}] = "
        f"{c_array(test_cls, str)};\n#endif\n", encoding="utf-8")
    return sha, sorted(p.name for p in board.iterdir())


def train_export(case, x, y, is_tr, is_va, is_te, origin, out_dir, epochs=60, hidden=8,
                 class_weight=None, tool="train_case.py", verbose=0):
    """정규화 → 학습 → INT8 변환 → 시험 → 보드 파일·manifest. 결과 dict 반환."""
    spec = CASES[case]
    n_in, n_out = spec["n_in"], len(spec["classes"])
    for name, m in (("학습", is_tr), ("검증", is_va), ("시험", is_te)):
        missing = [spec["classes"][c] for c in range(n_out) if not np.any(y[m] == c)]
        if missing:
            raise ValueError(f"{name} 분할에 class 없음: {', '.join(missing)} → 해당 class 기록을 더 수집")

    mean = x[is_tr].mean(axis=0).astype(np.float32)
    std = x[is_tr].std(axis=0).astype(np.float32)
    std = np.where(std < 1e-6, np.float32(1.0), std).astype(np.float32)
    z = ((x - mean) / std).astype(np.float32)

    model = build_model(n_in, n_out, hidden)
    hist = model.fit(z[is_tr], y[is_tr], epochs=epochs, batch_size=32,
                     validation_data=(z[is_va], y[is_va]), verbose=verbose,
                     class_weight=class_weight)

    model_bytes = convert_int8(model, z[is_tr][::2], n_in)
    m8 = Int8Model(model_bytes, n_in, n_out)
    if m8.ops and not set(m8.ops) <= BOARD_OPS:
        raise ValueError(f"보드 op resolver 밖의 op 사용: {m8.ops}")
    scale, zero = m8.scale, m8.zero

    q_all = quantize(z, scale, zero)
    te_idx = np.where(is_te)[0]
    outs = np.array([m8.run(q_all[i]) for i in te_idx])
    pred = outs.argmax(axis=1)
    acc = float(np.mean(pred == y[te_idx]))
    conf = np.zeros((n_out, n_out), dtype=int)
    for t_, p_ in zip(y[te_idx], pred):
        conf[t_, p_] += 1
    float_pred = np.argmax(model.predict(z[te_idx], verbose=0), 1)
    float_acc = float(np.mean(float_pred == y[te_idx]))

    # 보드 self-test용 시험 vector: class마다 차례로 골라 8개
    chosen, per = [], -(-TEST_COUNT // n_out)
    for c in range(n_out):
        chosen += [i for i in te_idx if y[i] == c][:per]
    chosen = chosen[:TEST_COUNT]
    test_q = [q_all[i] for i in chosen]
    test_cls = [int(np.argmax(m8.run(q_all[i]))) for i in chosen]

    dst = Path(out_dir) / case
    sha, files = write_board_files(case, dst / "board", model_bytes, scale, zero, mean, std,
                                   test_q, test_cls, origin, tool)
    (dst / f"{case}_int8.tflite").write_bytes(model_bytes)
    model.save(dst / f"{case}_float.keras")          # 변환 전 float model(재학습·비교용)
    np.savez(dst / f"{case}_norm.npz", mean=mean, std=std)   # 정규화 값(model_params*.h와 같음)
    manifest = {
        "case": case, "data_origin": origin, "seed": SEED,
        "classes": spec["classes"], "windows": int(len(y)),
        "split": {"train": int(is_tr.sum()), "val": int(is_va.sum()), "test": int(is_te.sum())},
        "parameters": int(model.count_params()), "model_bytes": len(model_bytes),
        "model_sha256": sha, "input_scale": float(scale), "input_zero_point": int(zero),
        "float_test_accuracy": float_acc, "int8_test_accuracy": acc,
        "int8_confusion": conf.tolist(), "val_accuracy_last": float(hist.history["val_accuracy"][-1]),
        "python": platform.python_version(), "tensorflow": tf.__version__,
    }
    (dst / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n")
    return dict(manifest=manifest, model=model, history=hist, int8=m8, q_all=q_all, z=z,
                mean=mean, std=std, te_idx=te_idx, chosen=chosen, pred=pred,
                float_pred=float_pred, board_dir=dst / "board", board_files=files)
