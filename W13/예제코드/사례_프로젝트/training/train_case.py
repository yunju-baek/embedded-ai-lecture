r"""W13 사례 model 학습·INT8 변환·보드 파일 export(명령행).

사용:
  python train_case.py vibration                          # 합성 data로 학습(제공 model 재현)
  python train_case.py shock --sessions W13_shock_*.csv   # 수집기 CSV로 학습
사례: vibration · shock · gas · posture_a · posture_b

--sessions: PC 수집기(collector/W13_collector.html)가 저장한 CSV 1개 이상.
            보드 raw sample로 보드와 같은 window·feature를 다시 만들고, 라벨(la·lb)을 class로 쓴다.
            posture_a는 la(착석), posture_b는 lb(자세) 열을 쓴다.
결과: <out>/<사례>/board 폴더의 파일을 project Core/Src·Core/Inc에 복사한다.
  model_data.cc(.h) · model_params.h · test_data.h  (posture_a·posture_b는 이름 끝 _a·_b)
Colab notebook(W13_Colab_수집데이터_학습.ipynb)도 같은 함수(case_export·session_data)를 쓴다.
"""
import argparse
import json
import os
from pathlib import Path

os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "2")
os.environ.setdefault("CUDA_VISIBLE_DEVICES", "-1")
import numpy as np
import tensorflow as tf

from case_features import CASES
from case_data import synthetic_dataset
from case_export import SEED, train_export


def split_groups(y, g, rng):
    """합성 data: 측정 묶음(group) 단위 무작위 70% 학습 · 15% 검증 · 15% 시험."""
    groups = rng.permutation(np.unique(g))
    n = len(groups)
    tr = set(groups[: int(round(0.7 * n))])
    va = set(groups[int(round(0.7 * n)): int(round(0.85 * n))])
    is_tr = np.isin(g, list(tr))
    is_va = np.isin(g, list(va))
    return is_tr, is_va, ~(is_tr | is_va)


def load_sessions(paths, case):
    """수집기 CSV → (x, y, 분할 3개, 분할 방식, class weight, origin)."""
    import session_data as sd
    sessions = []
    for p in paths:
        sessions += sd.read_sessions(p)
    for s in sessions:
        print("session", json.dumps(s.summary(), ensure_ascii=False))
        m = sd.CASE_MODELS[case]
        if s.case == sd.BOARD_CASE[case] and m in s.feat:
            r = sd.parity(s, m)
            print(f"  parity {m}: 비교 {r['compared']} · 불일치 {r['mismatch']} · 최대 차 {r['max_abs']:.2e}")
            if r["mismatch"]:
                raise SystemExit("보드 feature와 Python feature 불일치 → 보드 code·수집 형식 확인")
    x, y, info = sd.build_dataset(sessions, case)
    if len(y) == 0:
        raise SystemExit(f"{case}: 라벨이 붙은 window 0개 → 수집기 라벨·사례 확인")
    n_sess = len({d['session'] for d in info})
    is_tr, is_va, is_te, how = sd.split_dataset(y, info, case, n_sess)
    keep = is_tr | is_va | is_te                  # 분할 경계에 걸친 window 제외
    x, y = x[keep], y[keep]
    is_tr, is_va, is_te = is_tr[keep], is_va[keep], is_te[keep]
    n_cls = len(CASES[case]["classes"])
    cw = sd.class_weights(y, is_tr, n_cls)
    names = ", ".join(Path(p).name for p in paths)
    return x, y, is_tr, is_va, is_te, how, cw, f"collector CSV: {names}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("case", choices=list(CASES))
    ap.add_argument("--sessions", nargs="+", default=None, help="수집기 CSV 파일")
    ap.add_argument("--out", default="artifacts")
    ap.add_argument("--epochs", type=int, default=60)
    ap.add_argument("--golden", default=None, help="host 검증용 raw window 저장 폴더(합성 data)")
    a = ap.parse_args()

    rng = np.random.default_rng(SEED)
    tf.keras.utils.set_random_seed(SEED)
    raws, cw = None, None
    if a.sessions:
        x, y, is_tr, is_va, is_te, how, cw, origin = load_sessions(a.sessions, a.case)
        names = CASES[a.case]["classes"]
        for nm, mk in (("학습", is_tr), ("검증", is_va), ("시험", is_te)):
            cnt = " · ".join(f"{names[c]} {int(np.sum(y[mk] == c))}" for c in range(len(names)))
            print(f"{nm}({how}) {int(mk.sum())}: {cnt}")
    else:
        x, y, g, raws = synthetic_dataset(a.case, rng)
        origin = "synthetic (case_data.py); no physical sensor recording"
        is_tr, is_va, is_te = split_groups(y, g, rng)

    try:
        r = train_export(a.case, x, y, is_tr, is_va, is_te, origin, a.out,
                         epochs=a.epochs, class_weight=cw)
    except ValueError as e:
        raise SystemExit(str(e))
    man = r["manifest"]
    print(json.dumps({k: man[k] for k in ("case", "parameters", "model_bytes",
                      "int8_test_accuracy", "int8_confusion")}, ensure_ascii=False))
    print("보드 파일:", r["board_dir"], " ".join(r["board_files"]))

    if a.golden and raws is not None:
        gd = Path(a.golden)
        gd.mkdir(parents=True, exist_ok=True)
        te_idx, q_all, m8 = r["te_idx"], r["q_all"], r["int8"]
        pick = list(r["chosen"]) + [int(i) for i in rng.permutation(te_idx)[:56]]
        np.savez(gd / f"{a.case}.npz",
                 idx=np.array(pick), feat=x[pick], q=q_all[pick],
                 out=np.array([m8.run(q_all[i]) for i in pick]), y=y[pick],
                 raw=np.array([raws[i] if a.case != "gas" else 0 for i in pick], dtype=object),
                 gas=np.array([raws[i] if a.case == "gas" else 0 for i in pick], dtype=object),
                 allow_pickle=True)


if __name__ == "__main__":
    main()
