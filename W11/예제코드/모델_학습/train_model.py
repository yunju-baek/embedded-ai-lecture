r"""W11: construct a model, configure learning, and train it on the local PC.

Windows: .venv\Scripts\python.exe train_model.py
macOS:   .venv/bin/python train_model.py
Complete the two functions below. See the usage guide for API explanations.
"""
from check_env import check_versions

check_versions()
from training_support import load_data, export_model
import tensorflow as tf


def build_model():
    # TODO 1: return tf.keras.Sequential([ ... ]) with these 3 lines, then delete these comments and the raise line.
    #     tf.keras.layers.Input(shape=(4,)),
    #     tf.keras.layers.Dense(8, activation="relu"),
    #     tf.keras.layers.Dense(2, activation="softmax"),
    raise NotImplementedError("TODO 1: write the Sequential model in build_model()")


def compile_and_fit(model, data):
    # TODO 2: write the 2 statements after "#", then delete these comments and the raise line.
    # model.compile(optimizer=tf.keras.optimizers.Adam(0.01), loss="sparse_categorical_crossentropy", metrics=["accuracy"])
    # return model.fit(data.x_train, data.y_train, epochs=35, batch_size=32,
    #                  validation_data=(data.x_val, data.y_val), verbose=2)
    raise NotImplementedError("TODO 2: write model.compile() and return model.fit()")


if __name__ == "__main__":
    data = load_data()
    model = build_model()
    model.summary()
    history = compile_and_fit(model, data)
    export_model(model, data, history)
