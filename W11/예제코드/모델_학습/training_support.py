"""Provided W11 support: train-only preprocessing, INT8 export, W12 file set.

The dataset is synthetic vibration data. It contains no physical sensor record.
Students write the model and compile/fit calls in train_model.py.
"""
import csv
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import tempfile
import time

USE_GPU = os.environ.get("W11_USE_GPU") == "1"
if not USE_GPU:
    os.environ["CUDA_VISIBLE_DEVICES"] = "-1"
os.environ.setdefault("CUBLAS_WORKSPACE_CONFIG", ":4096:8")
os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "2")
os.environ.setdefault("TF_NUM_INTRAOP_THREADS", "2")
os.environ.setdefault("TF_NUM_INTEROP_THREADS", "2")
import numpy as np
import tensorflow as tf

ROOT = Path(__file__).resolve().parent


@dataclass
class TrainingData:
    x_train: np.ndarray
    y_train: np.ndarray
    x_val: np.ndarray
    y_val: np.ndarray
    x_test: np.ndarray
    y_test: np.ndarray
    mean: np.ndarray
    std: np.ndarray


def load_data():
    if USE_GPU:
        gpus = tf.config.list_physical_devices("GPU")
        if not gpus:
            raise RuntimeError("W11_USE_GPU=1 but TensorFlow detected no GPU.")
        for gpu in gpus:
            tf.config.experimental.set_memory_growth(gpu, True)
        print("Training device: NVIDIA GPU", gpus)
    else:
        tf.config.set_visible_devices([], "GPU")
        print("Training device: CPU")
    tf.keras.utils.set_random_seed(439)
    tf.config.experimental.enable_op_determinism()
    with np.load(ROOT / "dataset.npz", allow_pickle=False) as d:
        features = d["features"].astype(np.float32)
        labels, split, trials = d["labels"], d["split"], d["trial"]
    masks = {name: split == name for name in ("train", "val", "test")}
    trial_ids = {name: set(trials[mask]) for name, mask in masks.items()}
    if features.shape != (480, 4) or not np.isfinite(features).all():
        raise ValueError("Expected 480 finite windows with 4 features each.")
    if set(labels.tolist()) != {0, 1}:
        raise ValueError("Expected two classes: 0 normal, 1 anomaly.")
    if [int(m.sum()) for m in masks.values()] != [320, 80, 80]:
        raise ValueError("Expected train/validation/test counts 320/80/80.")
    if any(trial_ids[a] & trial_ids[b]
           for a, b in (("train", "val"), ("train", "test"), ("val", "test"))):
        raise ValueError("A trial appears in more than one data split.")
    mean = features[masks["train"]].mean(axis=0)
    std = features[masks["train"]].std(axis=0)
    std = np.where(std < 1e-6, 1.0, std).astype(np.float32)
    z = ((features - mean) / std).astype(np.float32)
    print("Data: synthetic vibration; 4 features, 2 classes")
    print("train 320 / validation 80 / test 80; disjoint trials")
    print("Normalization statistics: train set only")
    return TrainingData(z[masks["train"]], labels[masks["train"]],
                        z[masks["val"]], labels[masks["val"]],
                        z[masks["test"]], labels[masks["test"]], mean, std)


def quantize(x, scale, zero_point):
    scaled = np.asarray(x, dtype=np.float32) / np.float32(scale)
    rounded = np.copysign(np.floor(np.abs(scaled) + 0.5), scaled)
    return np.clip(rounded + zero_point, -128, 127).astype(np.int8)


def _inspect_model(model_bytes):
    from tensorflow.lite.python import schema_py_generated as schema
    flat = schema.Model.GetRootAsModel(model_bytes, 0)
    names = {v: k for k, v in vars(schema.BuiltinOperator).items()
             if isinstance(v, int)}
    ops = [{"name": names.get(flat.OperatorCodes(i).BuiltinCode(), "UNKNOWN"),
            "version": flat.OperatorCodes(i).Version()}
           for i in range(flat.OperatorCodesLength())]
    supported = {("FULLY_CONNECTED", 4), ("SOFTMAX", 2)}
    if not ops or any((o["name"], o["version"]) not in supported for o in ops):
        raise ValueError("W12 supports INT8 FullyConnected v4 and Softmax v2: " + str(ops))
    if flat.Version() != 3 or len(model_bytes) > 64 * 1024:
        raise ValueError("W12 requires schema 3 and a model at most 64 KiB.")
    return ops


def export_model(model, data, history):
    """Validate first; publish each model and its matching input vectors together."""
    started = time.perf_counter()
    if tuple(model.input_shape) != (None, 4) or tuple(model.output_shape) != (None, 2):
        raise ValueError("W12 model contract: Input(4) and output classes(2).")
    if (tf.as_dtype(model.inputs[0].dtype) != tf.float32
            or tf.as_dtype(model.outputs[0].dtype) != tf.float32):
        raise ValueError("Construct the Keras model with float32 input and output.")
    if history is None or not getattr(history, "history", {}).get("loss"):
        raise ValueError("Return the History object from model.fit().")
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    float_bytes = converter.convert()
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    converter.representative_dataset = lambda: (
        [row.reshape(1, 4)] for row in data.x_train[::2]
    )
    converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    converter.inference_input_type = tf.int8
    converter.inference_output_type = tf.int8
    model_bytes = converter.convert()
    ops = _inspect_model(model_bytes)
    interpreter = tf.lite.Interpreter(model_content=model_bytes, num_threads=1)
    interpreter.allocate_tensors()
    inp = interpreter.get_input_details()[0]
    out = interpreter.get_output_details()[0]
    if (inp["dtype"] != np.int8 or out["dtype"] != np.int8
            or inp["shape"].tolist() != [1, 4] or out["shape"].tolist() != [1, 2]):
        raise ValueError("Expected full INT8 input[1,4] and output[1,2].")
    scale, zero = inp["quantization"]
    output_scale, output_zero = out["quantization"]
    if scale <= 0 or output_scale != 1 / 256 or output_zero != -128:
        raise ValueError("Expected positive input scale and INT8 softmax output.")
    if any(t["dtype"] == np.float32 for t in interpreter.get_tensor_details()):
        raise ValueError("A float32 tensor remains in the INT8 graph.")
    q = quantize(data.x_test, scale, zero)
    outputs = []
    for row in q:
        interpreter.set_tensor(inp["index"], row.reshape(1, 4))
        interpreter.invoke()
        outputs.append(interpreter.get_tensor(out["index"])[0].copy())
    outputs = np.asarray(outputs)
    predictions = outputs.argmax(axis=1)
    float_predictions = np.asarray(model(data.x_test, training=False)).argmax(axis=1)
    chosen = np.r_[np.where(data.y_test == 0)[0][:4], np.where(data.y_test == 1)[0][:4]]
    golden = [{"index": i, "test_row": int(j), "label": int(data.y_test[j]),
               "input_int8": q[j].tolist(), "output_int8": outputs[j].tolist(),
               "predicted": int(predictions[j])} for i, j in enumerate(chosen)]
    model_hash = hashlib.sha256(model_bytes).hexdigest()
    manifest = {
        "data_origin": "synthetic vibration; no physical sensor recordings",
        "python": platform.python_version(), "tensorflow": tf.__version__,
        "numpy": np.__version__, "keras": tf.keras.__version__, "seed": 439,
        "training_device": "GPU" if USE_GPU else "CPU",
        "parameters": model.count_params(), "model_sha256": model_hash,
        "feature_order": ["mean", "std_population", "rms", "abs_peak"],
        "split_windows": {"train": 320, "val": 80, "test": 80},
        "normalization_fit": "train only", "mean": data.mean.tolist(),
        "std": data.std.tolist(), "input_shape": [1, 4], "output_shape": [1, 2],
        "input_dtype": "int8", "output_dtype": "int8",
        "input_scale": scale, "input_zero_point": zero,
        "output_scale": output_scale, "output_zero_point": output_zero,
        "operators": ops, "float_tflite_bytes": len(float_bytes),
        "int8_tflite_bytes": len(model_bytes),
        "float_test_accuracy": float(np.mean(float_predictions == data.y_test)),
        "int8_test_accuracy": float(np.mean(predictions == data.y_test)),
        "int8_confusion_matrix": np.bincount(
            data.y_test * 2 + predictions, minlength=4).reshape(2, 2).tolist(),
        "golden_correct": sum(g["label"] == g["predicted"] for g in golden),
        "physical_board_tested": False,
    }
    # A fresh run directory keeps the model and matching vectors in one set.
    staging = Path(tempfile.mkdtemp(prefix=".export-", dir=ROOT))
    try:
        w12 = staging / "w12"
        w12.mkdir()
        model.save(staging / "vibration.keras")
        (staging / "vibration_float.tflite").write_bytes(float_bytes)
        (staging / "vibration_int8.tflite").write_bytes(model_bytes)
        (staging / "manifest.json").write_text(
            json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        (staging / "golden.json").write_text(json.dumps(golden, indent=2) + "\n")
        (w12 / "model_data.h").write_text(
            "#pragma once\n#include <stdint.h>\nextern const unsigned char g_model[];\n"
            "extern const unsigned int g_model_len;\n", encoding="utf-8")
        body = ",\n".join("  " + ", ".join(f"0x{b:02x}" for b in model_bytes[i:i+16])
                            for i in range(0, len(model_bytes), 16))
        (w12 / "model_data.cc").write_text(
            '#include "model_data.h"\n'
            f'/* Model SHA256: {model_hash} */\n'
            "alignas(16) const unsigned char g_model[] = {\n" + body
            + "\n};\nconst unsigned int g_model_len = sizeof(g_model);\n")
        # test_data.h: W12 기본_동작/test_data.h와 같은 22행 배치(9–16행 = 기준 입력 idx 0–7)
        names = ("정상", "이상")
        rows = []
        for g in golden:
            head = "    {" + ", ".join(map(str, g["input_int8"])) + "},"
            out = ", ".join(map(str, g["output_int8"]))
            rows.append(f"{head:<30}/* {g['index']} {names[g['label']]}. PC 출력 {{{out}}} */")
        labels = ", ".join(str(g["label"]) for g in golden)
        header = [
            f"/* 기준 입력 8개: W11 Colab export, model SHA256 {model_hash[:12]}(model_data.cc 2행과 같은 실행)",
            " * feature 순서 mean·std·rms·peak",
            f" * 정규화 → INT8 양자화(scale {scale:.4g}, zero_point {zero}) 결과 */",
            "#ifndef TEST_DATA_H", "#define TEST_DATA_H", "#include <stdint.h>", "",
            "static const int8_t kTestInput[8][4] = {"]
        footer = ["};", "", "/* 정답 class(label): 0 정상, 1 이상 */",
                  "static const uint8_t kTestLabel[8] = {" + labels + "};", "", "#endif"]
        text_lines = header + rows + footer
        if len(text_lines) != 22 or not text_lines[8].startswith("    {"):
            raise ValueError("test_data.h layout: 22 lines, idx 0 on line 9.")
        (w12 / "test_data.h").write_text("\n".join(text_lines) + "\n", encoding="utf-8")
        lines = ["PC reference for the student model", "Model SHA256: " + model_hash,
                 "index label input_INT8 output_INT8 predicted_class anomaly_ratio"]
        lines += [f"{g['index']} {g['label']} {g['input_int8']} {g['output_int8']} {g['predicted']} "
                  f"{(g['output_int8'][1] + 128) / 256:.4f}" for g in golden]
        lines += [f"Golden label matches: {manifest['golden_correct']}/8",
                  f"INT8 test accuracy: {manifest['int8_test_accuracy']:.4f}",
                  "Board check: app_status=1, infer_count increases; compare class with this table.",
                  "app_correct counts label matches, so it may be less than app_infer_count."]
        (staging / "pc_results.txt").write_text("\n".join(lines) + "\n")
        columns = list(history.history)
        with (staging / "history.csv").open("w", newline="") as f:
            writer = csv.writer(f)
            writer.writerow(["epoch"] + columns)
            for i in range(len(history.history["loss"])):
                writer.writerow([i + 1] + [history.history[k][i] for k in columns])
        destination = ROOT / "artifacts"
        if destination.exists():
            archive = ROOT / "previous_runs"
            archive.mkdir(exist_ok=True)
            stamp = time.strftime("%Y%m%d-%H%M%S") + "-" + str(time.time_ns())[-6:]
            destination.rename(archive / stamp)
        staging.rename(destination)
    except BaseException:
        shutil.rmtree(staging, ignore_errors=True)
        raise
    print("\nExport OK:", destination)
    print("INT8 test accuracy:", manifest["int8_test_accuracy"])
    print("INT8 confusion matrix:", manifest["int8_confusion_matrix"])
    print("Input scale / zero_point:", scale, zero)
    print("Model bytes:", len(model_bytes), "; parameters:", model.count_params())
    print("Operators:", ops)
    print("Read artifacts/pc_results.txt; copy all 3 files in artifacts/w12 to W12_starter.")
    print("Conversion/export seconds:", round(time.perf_counter() - started, 2))
    return destination
