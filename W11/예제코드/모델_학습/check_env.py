"""W11 local CPU training environment check. Run with the venv Python."""
import importlib.metadata
import os
import platform
import struct
import sys

USE_GPU = os.environ.get("W11_USE_GPU") == "1"
if not USE_GPU:
    os.environ["CUDA_VISIBLE_DEVICES"] = "-1"
os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "2")
os.environ.setdefault("TF_NUM_INTRAOP_THREADS", "2")
os.environ.setdefault("TF_NUM_INTEROP_THREADS", "2")


def check_versions():
    if USE_GPU and sys.platform == "win32":
        raise SystemExit("Use Linux or Windows WSL2 for the NVIDIA GPU environment.")
    if sys.version_info[:2] != (3, 12) or struct.calcsize("P") != 8:
        raise SystemExit("Use 64-bit Python 3.12 for this training package.")
    if sys.platform == "darwin" and platform.machine() != "arm64":
        raise SystemExit("This pinned macOS environment requires Apple Silicon.")
    print("Python", platform.python_version(), platform.machine(), "64-bit")
    for package, expected in (
        ("tensorflow", "2.21.0"), ("numpy", "2.5.3"), ("keras", "3.15.1")
    ):
        try:
            actual = importlib.metadata.version(package)
        except importlib.metadata.PackageNotFoundError:
            raise SystemExit("Missing package: " + package + ". Run setup first.")
        print(package, actual)
        if actual != expected:
            raise SystemExit("Expected " + package + "==" + expected)


def main():
    check_versions()
    import tensorflow as tf
    if USE_GPU:
        gpus = tf.config.list_physical_devices("GPU")
        if not gpus:
            raise SystemExit("No TensorFlow GPU detected. Check driver and CUDA libraries.")
        print("TensorFlow GPUs:", gpus)
    else:
        tf.config.set_visible_devices([], "GPU")
    with tf.device("/GPU:0" if USE_GPU else "/CPU:0"):
        result = tf.matmul([[1.0, 2.0]], [[3.0], [4.0]])
    if float(result.numpy()[0, 0]) != 11.0:
        raise SystemExit("Tensor calculation failed.")
    print(("GPU" if USE_GPU else "CPU") + " tensor calculation: 11.0")
    print("Tensor device:", result.device)
    print("Environment OK. Next: edit and run train_model.py")


if __name__ == "__main__":
    main()
