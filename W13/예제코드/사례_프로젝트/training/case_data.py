"""W13 사례 4개의 합성 학습 data(연습·검증용).

class 정의·sampling 주기·window 길이에 맞춰 만든 합성 raw 신호에서 feature를 계산한다.
feature 식과 사례 표는 case_features.py에 있다. 보드로 수집한 기록의 학습은 session_data.py가 맡는다.
"""
import numpy as np

from case_features import (F32, VIB_CLASSES, VIB_FS, VIB_N, SHOCK_CLASSES, SHOCK_FS, SHOCK_N,
                           SHOCK_PRE, GAS_CLASSES, GAS_WIN, GAS_WARMUP, SEAT_CLASSES,
                           POSTURE_CLASSES, SEAT_N, POSTURE_N, POSTURE_FS, CASES, vib_features,
                           shock_features, gas_session_windows, seat_features, posture_features)

# ---------------------------------------------------------------- 공통 도우미

def _gravity(rng, max_deg=5.0):
    """작은 기울기를 넣은 중력 벡터(mg), z 위쪽 기준."""
    ax, ay = np.radians(rng.uniform(-max_deg, max_deg, 2))
    return np.array([1000 * np.sin(ax), 1000 * np.sin(ay),
                     1000 * np.cos(ax) * np.cos(ay)])


def _to_i16(x):
    return np.clip(np.rint(x), -2000, 2000).astype(np.int16)


def _damped(n, start, fs, freq, tau, amp, rng):
    """start sample부터 감쇠 진동(mg)."""
    t = (np.arange(n) - start) / fs
    out = np.zeros(n)
    on = t >= 0
    ph = rng.uniform(0, 2 * np.pi)
    out[on] = amp * np.exp(-t[on] / tau) * np.sin(2 * np.pi * freq * t[on] + ph)
    return out

# ---------------------------------------------------------------- 진동 사례


def vib_window(cls, rng):
    t = np.arange(VIB_N) / VIB_FS
    w = np.tile(_gravity(rng), (VIB_N, 1))
    if cls == 0:
        w += rng.normal(0, rng.uniform(2, 6), (VIB_N, 3))
        return _to_i16(w)
    fr = rng.uniform(25, 95) if cls != 3 else rng.uniform(20, 70)
    ph = rng.uniform(0, 2 * np.pi)
    if cls == 1:
        amp, sigma = rng.uniform(15, 50), rng.uniform(6, 14)
    elif cls == 2:
        amp, sigma = rng.uniform(110, 320), rng.uniform(8, 18)
    else:
        amp, sigma = rng.uniform(20, 70), rng.uniform(35, 90)
    w[:, 0] += amp * np.sin(2 * np.pi * fr * t + ph)
    w[:, 1] += amp * np.cos(2 * np.pi * fr * t + ph)
    w[:, 2] += 0.35 * amp * np.sin(2 * np.pi * fr * t + 2 * ph)
    if cls == 2:
        w[:, :2] += 0.15 * amp * np.sin(4 * np.pi * fr * t)[:, None]
    w += rng.normal(0, sigma, (VIB_N, 3))
    if cls == 3:                     # 마찰 접촉: 짧은 충격 펄스
        for _ in range(rng.integers(3, 9)):
            i, a = rng.integers(0, VIB_N - 3), rng.integers(0, 3)
            v = rng.uniform(120, 400) * rng.choice([-1, 1])
            w[i:i + 3, a] += v * np.array([1.0, 0.5, 0.2])
    return _to_i16(w)


# ---------------------------------------------------------------- 충격 사례


def shock_window(cls, rng):
    n, fs = SHOCK_N, SHOCK_FS
    e = SHOCK_PRE + int(rng.integers(-5, 6))      # 사건 위치 ±5 sample
    w = np.tile(_gravity(rng), (n, 1))
    w += rng.normal(0, rng.uniform(4, 10), (n, 3))
    if cls == 0:                                  # 노크 2–3회
        main = rng.integers(0, 2)
        start, amp = e, rng.uniform(150, 500)
        for k in range(rng.integers(2, 4)):
            f, tau = rng.uniform(18, 35), rng.uniform(0.02, 0.05)
            a = amp * (1.0 if k == 0 else rng.uniform(0.5, 1.0))
            for ax in range(3):
                g = 1.0 if ax == main else 0.3
                w[:, ax] += _damped(n, start, fs, f, tau, a * g, rng)
            start += int(rng.integers(12, 26))
    elif cls == 1:                                # 들어 올림: 위로 가속 + 기울기 변화
        length = int(rng.integers(25, 51))
        bump = np.zeros(n)
        end = min(n, e + length)
        bump[e:end] = np.hanning(length)[:end - e] * rng.uniform(150, 450)
        if end < n:
            tail = min(n, end + length // 2)
            bump[end:tail] = -0.5 * np.hanning(tail - end) * bump.max()
        w[:, 2] += bump
        ramp = np.clip((np.arange(n) - e) / length, 0, 1)
        w[:, 0] += ramp * rng.uniform(-400, 400)
        w[:, 1] += ramp * rng.uniform(-400, 400)
        shake = rng.normal(0, rng.uniform(15, 40), (n, 3))
        shake[:e] = 0
        w += shake
    elif cls == 2:                                # 강한 타격 1회
        weights = rng.uniform(0.3, 0.8, 3)
        weights[rng.integers(0, 3)] = 1.0
        amp, f, tau = rng.uniform(1200, 2000), rng.uniform(25, 45), rng.uniform(0.06, 0.15)
        for ax in range(3):
            w[:, ax] += _damped(n, e, fs, f, tau, amp * weights[ax], rng)
    else:                                         # 단순 진동(문 닫힘 등)
        f, tau, amp = rng.uniform(6, 15), rng.uniform(0.2, 0.6), rng.uniform(50, 180)
        for ax in range(3):
            w[:, ax] += _damped(n, e, fs, f, tau, amp * rng.uniform(0.4, 1.0), rng)
    return _to_i16(w)


# ---------------------------------------------------------------- 가스 사례


def gas_session(rng, seconds=600):
    """10 Hz 측정을 1 s 집계로 만든 세션 1개 + 초마다 label(-1 = 학습 제외)."""
    t10 = np.arange(seconds * 10) / 10.0
    base = np.array([rng.uniform(300, 900), rng.uniform(3300, 3900),
                     rng.uniform(1900, 2300)])
    drift = rng.uniform(-30, 30) * t10 / seconds
    sig = np.zeros((len(t10), 3))
    sig[:, 0] = base[0] + drift
    sig[:, 1] = base[1]
    sig[:, 2] = base[2] - 0.5 * drift
    th_gas = rng.uniform(150, 600)      # 비교기 문턱: 지속 이상의 일부는 문턱 아래(model 조기 주의 대상)
    th_flame = rng.uniform(800, 2500)
    label = np.zeros(seconds, dtype=np.int64)
    busy = np.zeros(seconds, dtype=bool)
    busy[:GAS_WARMUP] = True                          # 예열 구간에는 자극 없음
    events = []
    for _ in range(40):
        kind = rng.choice(["transient", "sustained"], p=[0.6, 0.4])
        dur = int(rng.integers(8, 20)) if kind == "transient" else int(rng.integers(50, 110))
        start = int(rng.integers(GAS_WARMUP, seconds - 5))
        span = slice(max(0, start - 35), min(seconds, start + dur + 35))
        if busy[span].any():
            continue
        busy[span] = True
        events.append((kind, start, dur))
    for kind, start, dur in events:
        ch = rng.choice([0, 1, 2], p=[0.45, 0.35, 0.2])
        tt = t10 - start
        on = (tt >= 0)
        if kind == "transient":
            rise, hold, tau = rng.uniform(1, 2), rng.uniform(0, 3), rng.uniform(4, 10)
            if ch == 0:
                amp = rng.uniform(150, 900)
            elif ch == 1:
                amp = -rng.uniform(600, 2500)
                tau = rng.uniform(0.3, 1.0)
            else:
                amp = -rng.uniform(20, 60)
            env = np.where(tt < rise, tt / rise, np.where(tt < rise + hold, 1.0,
                           np.exp(-(tt - rise - hold) / tau)))
            sig[on, ch] += amp * env[on]
            label[start:min(seconds, start + dur + GAS_WIN)] = 1
        else:
            ramp = rng.uniform(8, 20) if ch != 1 else rng.uniform(1, 3)
            if ch == 0:
                amp = th_gas * rng.uniform(0.5, 2.5)     # 문턱 아래 지속 상승 포함(model 조기 주의 대상)
            elif ch == 1:
                amp = -th_flame * rng.uniform(0.4, 1.8)
            else:
                amp = -rng.uniform(80, 250)
            env = np.clip(tt / ramp, 0, 1)
            env = np.where(tt > dur, np.exp(-(tt - dur) / 8.0), env)
            flick = 1.0 + (0.15 * rng.normal(0, 1, len(t10)) if ch == 1 else 0.0)
            sig[on, ch] += (amp * env * flick)[on]
            label[start:start + 10] = -1                    # 시작 10 s: 판정 보류
            label[start + 10:min(seconds, start + dur)] = 2
            label[start + dur:min(seconds, start + dur + GAS_WIN + 10)] = -1
    noise = np.stack([rng.normal(0, rng.uniform(4, 10), len(t10)),
                      rng.normal(0, rng.uniform(10, 30), len(t10)),
                      rng.normal(0, rng.uniform(2, 5), len(t10))], axis=1)
    raw = np.clip(np.rint(sig + noise), 1, 4094)
    do_gas = (raw[:, 0] - base[0]) > th_gas
    do_flame = raw[:, 1] < (base[1] - th_flame)
    agg_mean = raw.reshape(seconds, 10, 3).mean(axis=1).astype(F32)
    agg_do = np.stack([do_gas.reshape(seconds, 10).mean(axis=1),
                       do_flame.reshape(seconds, 10).mean(axis=1)], axis=1).astype(F32)
    label[:GAS_WARMUP] = -1
    return agg_mean, agg_do, label


# ---------------------------------------------------------------- 착석·자세 사례


def _pir_segments(n, ratio, rng):
    pir = np.zeros(n, dtype=np.uint8)
    remain = int(round(ratio * n))
    while remain > 0:
        length = min(remain, int(rng.integers(15, 40)))
        s = int(rng.integers(0, n - length + 1))
        pir[s:s + length] = 1
        remain -= length
    return pir


def seat_window(cls, rng):
    """100 ms × 60 sample: (mm, valid, pir)."""
    n = SEAT_N
    t = np.arange(n) / 10.0
    if cls == 0:
        p_valid = rng.uniform(0.6, 1.0)
        mm = np.full(n, rng.uniform(900, 2500)) + rng.normal(0, rng.uniform(5, 30), n)
        pir = _pir_segments(n, rng.uniform(0.15, 0.35), rng) if rng.random() < 0.15 \
            else np.zeros(n, dtype=np.uint8)
    elif cls == 1:
        p_valid = rng.uniform(0.85, 1.0)
        mm = rng.uniform(300, 650) + rng.uniform(5, 15) * np.sin(2 * np.pi * 0.25 * t) \
            + rng.normal(0, rng.uniform(3, 10), n)
        pir = _pir_segments(n, rng.uniform(0.0, 0.5), rng)
    else:
        p_valid = rng.uniform(0.7, 1.0)
        walk = np.cumsum(rng.normal(0, rng.uniform(15, 50), n))
        walk -= walk.mean()
        mm = rng.uniform(300, 700) + np.clip(walk, -250, 250) \
            + rng.uniform(40, 150) * np.sin(2 * np.pi * rng.uniform(0.2, 1.0) * t)
        pir = _pir_segments(n, rng.uniform(0.6, 1.0), rng)
    valid = (rng.random(n) < p_valid).astype(np.uint8)
    mm = np.clip(np.rint(mm), 20, 4000).astype(np.uint16)
    mm[valid == 0] = 0
    return np.stack([mm, valid.astype(np.uint16), pir.astype(np.uint16)], axis=1)


def posture_window(cls, rng):
    """20 ms × 100 sample, 목걸이형 MPU6050: y 위쪽 · z 앞쪽 · x 옆쪽(mg)."""
    n = POSTURE_N
    t = np.arange(n) / POSTURE_FS
    if cls == 0:
        th, ph = np.clip(rng.normal(0, 6), -12, 12), np.clip(rng.normal(0, 5), -10, 10)
    elif cls == 1:
        th, ph = rng.uniform(22, 55), rng.normal(0, 6)
    else:
        th, ph = rng.normal(5, 6), rng.uniform(18, 45) * rng.choice([-1, 1])
    sway = rng.uniform(0.5, 3.0) * np.sin(2 * np.pi * rng.uniform(0.2, 0.4) * t
                                          + rng.uniform(0, 2 * np.pi))
    th_r, ph_r = np.radians(th + sway), np.radians(ph)
    w = np.stack([1000 * np.sin(ph_r) * np.ones(n),
                  1000 * np.cos(th_r) * np.cos(ph_r),
                  1000 * np.sin(th_r) * np.cos(ph_r)], axis=1)
    w += rng.normal(0, rng.uniform(5, 25), (n, 3))
    if rng.random() < 0.2:
        s = int(rng.integers(0, n - 25))
        w[s:s + 25] += np.hanning(25)[:, None] * rng.uniform(50, 150) * rng.normal(0, 1, 3)
    return _to_i16(w)


# ---------------------------------------------------------------- 생성기 표
GEN = {"vibration": vib_window, "shock": shock_window, "gas": None,
       "posture_a": seat_window, "posture_b": posture_window}


def synthetic_dataset(case, rng, per_class=600, gas_sessions=60):
    """합성 data → (feature, label, 측정 단위 group, raw window 목록)."""
    spec = CASES[case]
    if case == "gas":
        xs, ys, gs, raws = [], [], [], []
        for s in range(gas_sessions):
            agg_mean, agg_do, label = gas_session(rng)
            f, y, wins = gas_session_windows(agg_mean, agg_do, label)
            keep = np.where(y >= 0)[0][::2]
            xs.append(f[keep]); ys.append(y[keep]); gs.append(np.full(len(keep), s))
            raws.extend(wins[i] for i in keep)
        x, y, g = np.concatenate(xs), np.concatenate(ys), np.concatenate(gs)
        # class 균형: 정상 window를 다른 class 최대 수 × 1.5로 제한
        cap = int(1.5 * max(np.sum(y == 1), np.sum(y == 2)))
        idx0 = np.where(y == 0)[0]
        drop = rng.permutation(idx0)[cap:]
        keep = np.setdiff1d(np.arange(len(y)), drop)
        return x[keep], y[keep], g[keep], [raws[i] for i in keep]
    xs, ys, gs, raws = [], [], [], []
    for cls in range(len(spec["classes"])):
        for k in range(per_class):
            r = GEN[case](cls, rng)
            if case == "posture_a" and r[:, 1].sum() < SEAT_N // 2:
                continue                           # 유효 50% 미만 = 보드에서 미확정
            raws.append(r)
            xs.append(spec["feat"](r))
            ys.append(cls)
            gs.append(k // 50)                     # 측정 1회 = window 50개 가정
    return np.array(xs, dtype=F32), np.array(ys), np.array(gs), raws
