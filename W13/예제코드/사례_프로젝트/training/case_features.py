"""W13 사례 feature 계산(보드 feature_*.c와 같은 식) + 사례 표.

합성 data(case_data.py), 수집 기록(session_data.py), 보드 파일 export(case_export.py)가 함께 쓴다.
모든 식은 float32로 보드와 같은 순서·같은 단위로 계산한다.
"""
import numpy as np

F32 = np.float32

# ---------------------------------------------------------------- 진동 사례
VIB_CLASSES = ["정지", "정상 회전", "불균형", "마찰 부하"]
VIB_FS, VIB_N = 200, 128


def vib_features(w):
    """feature_vibration.c Feature_Compute와 같은 식: 축마다 mean·std·rms·peak(g)."""
    x = w.astype(F32) / F32(1000.0)
    mean = x.mean(axis=0, dtype=F32)
    std = np.sqrt(((x - mean) ** 2).mean(axis=0, dtype=F32))
    rms = np.sqrt((x * x).mean(axis=0, dtype=F32))
    peak = np.abs(x).max(axis=0)
    return np.stack([mean, std, rms, peak], axis=1).reshape(-1).astype(F32)

# ---------------------------------------------------------------- 충격 사례
SHOCK_CLASSES = ["노크", "들어 올림", "강한 타격", "단순 진동"]
SHOCK_FS, SHOCK_N, SHOCK_PRE = 100, 100, 30


def shock_features(w):
    """feature_shock.c와 같은 식: 축마다 mean·std·p-p·최대 차분 + 크기 최대 위치."""
    x = w.astype(F32) / F32(1000.0)
    mean = x.mean(axis=0, dtype=F32)
    std = np.sqrt(((x - mean) ** 2).mean(axis=0, dtype=F32))
    ptp = x.max(axis=0) - x.min(axis=0)
    dmax = np.abs(np.diff(x, axis=0)).max(axis=0)
    mag = np.sqrt((x * x).sum(axis=1, dtype=F32))
    pos = int(np.argmax(np.abs(mag - mag.mean(dtype=F32))))
    f = np.stack([mean, std, ptp, dmax], axis=1).reshape(-1)
    return np.concatenate([f, [F32(pos) / F32(SHOCK_N - 1)]]).astype(F32)

# ---------------------------------------------------------------- 가스 사례
GAS_CLASSES = ["정상", "일시 교란", "지속 이상"]
GAS_WIN, GAS_RECENT, GAS_WARMUP, TEMP_DEV_TH = 30, 5, 120, F32(40.0)


def gas_window_features(agg_mean, agg_do, base):
    """feature_gas.c와 같은 식. agg_mean: (30,3), agg_do: (30,2), base: (3,)"""
    f = np.zeros(12, dtype=F32)
    t = np.arange(GAS_WIN, dtype=F32) - F32((GAS_WIN - 1) / 2.0)
    for c in range(3):
        x = agg_mean[:, c].astype(F32)
        mean = x.mean(dtype=F32)
        recent = x[-GAS_RECENT:].sum(dtype=F32) / F32(GAS_RECENT)
        slope = (t * (x - mean)).sum(dtype=F32) / (t * t).sum(dtype=F32)
        if c < 2:
            ratio = agg_do[:, c].sum(dtype=F32)
        else:
            ratio = F32(np.count_nonzero(np.abs(x - base[c]) > TEMP_DEV_TH))
        f[4 * c:4 * c + 4] = [recent - base[c], slope, x.max() - x.min(),
                              ratio / F32(GAS_WIN)]
    return f


def gas_session_windows(agg_mean, agg_do, label):
    """보드 InferenceTask 순서: 집계 수신 → (예열 끝 집계면 기준선 재설정) → (30개 이상이면) feature → 기준선 갱신."""
    base = agg_mean[0].astype(F32).copy()
    feats, labels, wins = [], [], []
    for k in range(len(agg_mean)):
        if k == GAS_WARMUP - 1:                       # 보드 BASELINE_RESET_N: 예열 끝 집계로 기준선 재설정
            base = agg_mean[k].astype(F32).copy()
        if k >= GAS_WIN - 1:
            lo = k - GAS_WIN + 1
            f = gas_window_features(agg_mean[lo:k + 1], agg_do[lo:k + 1], base)
            feats.append(f)
            labels.append(label[k])
            wins.append((agg_mean[lo:k + 1].copy(), agg_do[lo:k + 1].copy(), base.copy()))
        base = base + (agg_mean[k] - base) / F32(128.0)
        base = base.astype(F32)
    return np.array(feats, dtype=F32), np.array(labels), wins

# ---------------------------------------------------------------- 착석·자세 사례
SEAT_CLASSES = ["부재", "정지", "움직임"]
POSTURE_CLASSES = ["바른 자세", "앞으로 숙임", "옆으로 기울임"]
SEAT_N, POSTURE_N, POSTURE_FS = 60, 100, 50


def seat_features(s):
    """feature_posture.c FeatureA_Compute와 같은 식."""
    mm, valid, pir = s[:, 0], s[:, 1].astype(bool), s[:, 2]
    n = int(valid.sum())
    if n > 0:
        m = mm[valid].astype(F32) / F32(1000.0)
        mean = m.mean(dtype=F32)
        std = np.sqrt(((m - mean) ** 2).mean(dtype=F32))
        lo, hi = m.min(), m.max()
    else:
        mean = std = lo = hi = F32(0)
    flips = int(np.count_nonzero(pir[1:] != pir[:-1]))
    return np.array([mean, std, lo, hi, F32(n) / F32(SEAT_N),
                     F32(int(pir.sum())) / F32(SEAT_N), F32(flips)], dtype=F32)


def posture_features(w):
    """feature_posture.c FeatureB_Compute와 같은 식: 축마다 mean·std(g)."""
    x = w.astype(F32) / F32(1000.0)
    mean = x.mean(axis=0, dtype=F32)
    std = np.sqrt(((x - mean) ** 2).mean(axis=0, dtype=F32))
    return np.stack([mean, std], axis=1).reshape(-1).astype(F32)

# ---------------------------------------------------------------- 사례 표
# tag: 보드 feature 줄의 model 글자, prefix: model_params*.h의 이름 앞부분
CASES = {
    "vibration": dict(classes=VIB_CLASSES, n_in=12, tag="V", prefix="MODEL", feat=vib_features),
    "shock": dict(classes=SHOCK_CLASSES, n_in=13, tag="S", prefix="MODEL", feat=shock_features),
    "gas": dict(classes=GAS_CLASSES, n_in=12, tag="G", prefix="MODEL", feat=None),
    "posture_a": dict(classes=SEAT_CLASSES, n_in=7, tag="A", prefix="MODEL_A", feat=seat_features),
    "posture_b": dict(classes=POSTURE_CLASSES, n_in=6, tag="B", prefix="MODEL_B", feat=posture_features),
}
