"""W13 수집 기록 → 보드와 같은 window·feature → 학습 data.

입력 파일 2종
  1. 수집기(W13_collector.html) CSV: 「# key=value」 머리말 + 「t_ms,la,lb,보드 줄」 행
  2. 터미널 기록: 보드 줄만 있는 text. class는 labels=[(시작 s, 끝 s, la, lb), …]로 지정
보드 줄 형식: 사례_프로젝트/수집_자료_형식.md
"""
from pathlib import Path

import numpy as np

from case_features import (F32, CASES, GAS_WIN, GAS_WARMUP, vib_features, shock_features,
                           gas_window_features, seat_features, posture_features)

# model 글자 → (사례 이름, raw stream tag, window 길이, 학습 window 간격, class 열)
MODEL_RULE = {
    "V": ("vibration", "R", 128, 64, "la"),
    "S": ("shock", "R", 100, None, "la"),
    "G": ("gas", "R", 300, 10, "la"),
    "A": ("posture_a", "D", 60, 10, "la"),
    "B": ("posture_b", "I", 100, 50, "lb"),
}
CASE_MODELS = {"vibration": "V", "shock": "S", "gas": "G", "posture_a": "A", "posture_b": "B"}
BOARD_CASE = {"vibration": "vibration", "shock": "shock", "gas": "gas",
              "posture_a": "posture", "posture_b": "posture"}
FEATURE_FN = {"V": vib_features, "S": shock_features, "A": seat_features, "B": posture_features}


class Session:
    """reset 1회(#W13 줄)부터 다음 reset 전까지의 기록."""

    def __init__(self, name, meta):
        self.name, self.meta = name, dict(meta)
        self.case, self.hz, self.cols, self.models = None, {}, {}, {}
        self._raw = {}                     # tag → [(seq, values, la, lb, t_ms)]
        self.win = {}                      # model → {id: (end_seq, la, lb, row)}
        self.feat = {}                     # model → {id: np.array}
        self.feat_meta = {}                # model → {id: (la, lb, t_ms, row)}: F 줄을 받은 시점의 라벨
        self.events = []                   # (seq, la, lb, row)
        self.drop, self.bad_lines, self.rows = 0, 0, 0
        self.streams = {}

    # ------------------------------------------------------------ 줄 해석
    def add(self, line, la, lb, t_ms):
        self.rows += 1
        row = self.rows
        p = line.split(",")
        try:
            if line.startswith("#"):
                if p[0] == "#W13":
                    kv = dict(x.split("=", 1) for x in p[1:] if "=" in x)
                    self.case = kv.get("case")
                elif p[0] == "#stream":
                    self.hz[p[1]] = float(p[2])
                    self.cols[p[1]] = p[3:]
                elif p[0] == "#model":
                    self.models[p[1]] = (int(p[2]), p[3], int(p[4]))
                elif p[0] == "#drop":
                    self.drop = int(p[1])
            elif p[0] == "W":
                self.win.setdefault(p[1], {})[int(p[2])] = (int(p[3]), la, lb, row)
            elif p[0] == "F":
                self.feat.setdefault(p[1], {})[int(p[2])] = np.array(p[3:], dtype=np.float64)
                self.feat_meta.setdefault(p[1], {})[int(p[2])] = (la, lb, t_ms, row)
            elif p[0] == "K":
                self.events.append((int(p[1]), la, lb, row))
            elif p[0] in self.hz:
                self._raw.setdefault(p[0], []).append(
                    (int(p[1]), [int(v) for v in p[2:]], la, lb, t_ms))
            elif line.strip():
                self.bad_lines += 1
        except (ValueError, IndexError):
            self.bad_lines += 1

    def finish(self):
        for tag, rows in self._raw.items():
            ncol = len(self.cols[tag])
            rows = [r for r in rows if len(r[1]) == ncol]
            self.bad_lines += len(self._raw[tag]) - len(rows)
            rows.sort(key=lambda r: r[0])
            seq = np.array([r[0] for r in rows], dtype=np.int64)
            keep = np.r_[True, np.diff(seq) > 0] if len(seq) else np.zeros(0, bool)
            st = dict(
                seq=seq[keep],
                v=np.array([r[1] for r in rows], dtype=np.int32).reshape(-1, ncol)[keep],
                la=np.array([r[2] for r in rows], dtype=np.int16)[keep],
                lb=np.array([r[3] for r in rows], dtype=np.int16)[keep],
            )
            st["t"] = st["seq"] / self.hz[tag]          # 보드 측정 시각(s), session 시작 기준
            st["gaps"] = int(np.count_nonzero(np.diff(st["seq"]) > 1))
            self.streams[tag] = st
        self._raw = {}
        return self

    def apply_label_table(self, table):
        """터미널 기록용: [(시작 s, 끝 s, la, lb)] → 행마다 class(보드 측정 시각 기준)."""
        for st in self.streams.values():
            st["la"][:] = -1
            st["lb"][:] = -1
            for t0, t1, la, lb in table:
                m = (st["t"] >= t0) & (st["t"] < t1)
                st["la"][m] = la
                st["lb"][m] = lb
        for m, wins in self.win.items():
            tag = MODEL_RULE[m][1]
            for k, (end, _, _, row) in list(wins.items()):
                la, lb = self.label_at(tag, end)
                wins[k] = (end, la, lb, row)
        self.events = [(s, *self.label_at("R", s), row) for s, _, _, row in self.events]

    def label_at(self, tag, seq):
        st = self.streams[tag]
        i = max(0, int(np.searchsorted(st["seq"], seq, side="right")) - 1)
        return int(st["la"][i]), int(st["lb"][i])

    def summary(self):
        out = dict(name=self.name, case=self.case, rows=self.rows, drop=self.drop,
                   bad_lines=self.bad_lines)
        for tag, st in self.streams.items():
            out[f"{tag}_samples"] = len(st["seq"])
            out[f"{tag}_seconds"] = round(float(st["t"][-1] - st["t"][0]), 1) if len(st["t"]) else 0
            out[f"{tag}_gaps"] = st["gaps"]
        for m in self.feat:
            out[f"F_{m}"] = len(self.feat[m])
        return out


def read_sessions(path, labels=None):
    """파일 1개 → Session 목록. #W13 줄 앞의 줄은 버린다(보드 reset 뒤부터 기록)."""
    path = Path(path)
    meta, sessions, cur, collector = {}, [], None, False
    for ln in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if not collector and ln.startswith("# "):
            k, _, v = ln[2:].partition("=")
            meta[k.strip()] = v.strip()
            continue
        if ln.startswith("t_ms,la,lb"):
            collector = True
            continue
        if collector:
            p = ln.split(",", 3)
            if len(p) < 4:
                continue
            t_ms, la, lb, line = int(p[0]), int(p[1]), int(p[2]), p[3].strip()
        else:
            t_ms, la, lb, line = None, -1, -1, ln.strip()
        if line.startswith("#W13"):
            cur = Session(f"{path.stem}#{len(sessions) + 1}", meta)
            sessions.append(cur)
        if cur is not None:
            cur.add(line, la, lb, t_ms)
    for s in sessions:
        s.finish()
        if not collector and labels is not None:
            s.apply_label_table(labels)
    if len(sessions) == 1:
        sessions[0].name = path.stem
    return sessions


# ---------------------------------------------------------------- window 만들기

def _run_start(lab):
    n = len(lab)
    change = np.r_[True, lab[1:] != lab[:-1]] if n else np.zeros(0, bool)
    return np.maximum.accumulate(np.where(change, np.arange(n), 0)) if n else np.zeros(0, int)


def _window_rows(st, end_seq, length, contiguous=True):
    """stream에서 마지막 sample이 end_seq인 window의 행 범위(lo, hi). 없으면 None."""
    hi = int(np.searchsorted(st["seq"], end_seq, side="right"))
    lo = hi - length
    if lo < 0 or st["seq"][hi - 1] != end_seq:
        return None
    span = st["seq"][hi - 1] - st["seq"][lo]
    if contiguous and span != length - 1:
        return None
    if not contiguous and span > length + 10:   # 충격: 측정 실패 몇 개까지 허용(원형 buffer와 같은 동작)
        return None
    return lo, hi


def _gas_aggregates(s):
    """보드 SampleTask 집계 재현: 10 sample → 채널 평균(float32)·DO 비율·유효 여부."""
    st = s.streams["R"]
    ends = []
    known = s.win.get("G", {})
    if known:
        last_id, last_end = 0, -1
        for k in sorted(known):
            for miss in range(last_id + 1, k):          # 표시 줄 누락 → 10 sample 간격으로 보충
                ends.append((miss, last_end + 10 * (miss - last_id)))
            ends.append((k, known[k][0]))
            last_id, last_end = k, known[k][0]
    else:
        n = int(st["seq"][-1] + 1) // 10 if len(st["seq"]) else 0
        ends = [(k + 1, 10 * k + 9) for k in range(n)]
    aggs = []
    for k, end in ends:
        lo = int(np.searchsorted(st["seq"], end - 9, side="left"))
        hi = int(np.searchsorted(st["seq"], end, side="right"))
        v = st["v"][lo:hi]
        complete = (hi - lo == 10)
        mean = np.zeros(3, F32)
        valid = True
        for c in range(3):
            ok = (v[:, c] > 0) & (v[:, c] < 4095)
            if ok.any():
                acc = F32(0)
                for x in v[ok, c]:
                    acc = F32(acc + F32(x))
                mean[c] = F32(acc / F32(ok.sum()))
            else:
                valid = False
        do = np.array([v[:, 3].sum(), v[:, 4].sum()], dtype=F32) / F32(10.0)
        la, lb = s.label_at("R", end) if hi > 0 else (-1, -1)
        aggs.append(dict(id=k, end=end, mean=mean, do=do, valid=valid, complete=complete,
                         la=la, lb=lb))
    return aggs


def gas_windows(s):
    """보드 InferenceTask 순서 재현 → 집계 id마다 feature(30개째부터)."""
    aggs = _gas_aggregates(s)
    base = None
    hist, out, bad = [], [], 0
    for a in aggs:
        hist = (hist + [a])[-GAS_WIN:]
        bad = (max(bad - 1, 0)) if a["valid"] else GAS_WIN
        if base is None or a["id"] == GAS_WARMUP:      # 첫 집계, 예열 끝 집계(보드 n = 120)
            base = a["mean"].astype(F32).copy()
        if len(hist) >= GAS_WIN:
            am = np.stack([h["mean"] for h in hist]).astype(F32)
            ad = np.stack([h["do"] for h in hist]).astype(F32)
            f = gas_window_features(am, ad, base)
            usable = (bad == 0 and all(h["complete"] for h in hist)
                      and (a["end"] + 1) / 10.0 >= GAS_WARMUP)
            out.append(dict(id=a["id"], end=a["end"], f=f, la=a["la"], usable=usable))
        base = (base + (a["mean"] - base) / F32(128.0)).astype(F32)
    return out


def model_windows(s, m, train=True):
    """학습 window 목록: dict(f, label, t0, t1, end)."""
    case, tag, length, hop, track = MODEL_RULE[m]
    if tag not in s.streams:
        return []
    st = s.streams[tag]
    out = []
    if m == "G":
        for w in gas_windows(s):
            if w["usable"]:
                t = (w["end"] + 1) / 10.0
                out.append(dict(f=w["f"], label=w["la"], t0=t - 30.0, t1=t, end=w["end"], id=w["id"]))
        return out
    if m == "S":
        ev_rows = sorted(s.events, key=lambda e: e[3])
        for k, (end, la, lb, row) in sorted(s.win.get("S", {}).items()):
            rr = _window_rows(st, end, length, contiguous=False)
            if rr is None:
                continue
            prev = [e for e in ev_rows if e[3] < row]
            lab = prev[-1][1] if prev else la              # 충격 통지 시점의 class
            seq_ev = prev[-1][0] if prev else end
            w = st["v"][rr[0]:rr[1]].astype(np.int16)
            t_ev = seq_ev / s.hz[tag]
            out.append(dict(f=shock_features(w), label=lab, t0=t_ev, t1=t_ev, end=end, id=k))
        return out
    lab = st[track]
    seq = st["seq"]
    n = len(seq)
    if n < length:
        return []
    ends = np.arange(length - 1, n)
    contig = (seq[ends] - seq[ends - length + 1]) == length - 1
    rs = _run_start(lab)
    uniform = (ends - rs[ends] + 1) >= length
    ok = contig & uniform & (lab[ends] >= 0)
    last = -10 ** 9
    fn = FEATURE_FN[m]
    for e in ends[ok]:
        if e - last < hop:
            continue
        last = e
        w = st["v"][e - length + 1:e + 1]
        f = fn(w.astype(np.uint16) if m == "A" else w.astype(np.int16))
        out.append(dict(f=f, label=int(lab[e]), t0=float(st["t"][e - length + 1]),
                        t1=float(st["t"][e]), end=int(seq[e])))
    return out


# ---------------------------------------------------------------- 보드 feature 대조

def parity(s, m):
    """보드가 보낸 feature(F 줄) ↔ 같은 window를 Python으로 다시 계산한 값."""
    case, tag, length, hop, track = MODEL_RULE[m]
    dev = s.feat.get(m, {})
    res = dict(model=m, board_lines=len(dev), compared=0, max_abs=0.0, worst_rel=0.0, mismatch=0)
    if not dev or tag not in s.streams:
        return res
    st = s.streams[tag]
    py = {}
    if m == "G":
        py = {w["id"]: w["f"] for w in gas_windows(s)}
    else:
        for k, (end, la, lb, row) in s.win.get(m, {}).items():
            if k not in dev:
                continue
            rr = _window_rows(st, end, length, contiguous=(m != "S"))
            if rr is None:
                continue
            w = st["v"][rr[0]:rr[1]]
            py[k] = FEATURE_FN[m](w.astype(np.uint16) if m == "A" else w.astype(np.int16))
    for k, fd in dev.items():
        if k not in py:
            continue
        fp = py[k].astype(np.float64)
        d = np.abs(fp - fd)
        tol = 2e-5 + 2e-5 * np.abs(fd)
        res["compared"] += 1
        res["max_abs"] = max(res["max_abs"], float(d.max()))
        res["worst_rel"] = max(res["worst_rel"], float((d / tol).max()))
        res["mismatch"] += int(np.any(d > tol))
    return res


# ---------------------------------------------------------------- 학습 data 조립·분할

def build_dataset(sessions, case):
    """session 목록 → x(feature), y(class), info(session 번호·구간·시각)."""
    m = CASE_MODELS[case]
    track = MODEL_RULE[m][4]
    xs, ys, info = [], [], []
    for si, s in enumerate(sessions):
        if s.case != BOARD_CASE[case]:
            continue
        tag = MODEL_RULE[m][1]
        if tag not in s.streams:
            continue
        st = s.streams[tag]
        lab = st[track]
        rs = _run_start(lab)
        for w in model_windows(s, m):
            if w["label"] < 0:
                continue
            i = max(0, int(np.searchsorted(st["t"], w["t1"], side="right")) - 1)
            r0 = int(rs[i])
            r1 = r0
            while r1 + 1 < len(lab) and lab[r1 + 1] == lab[r0]:
                r1 += 1
            xs.append(w["f"])
            ys.append(w["label"])
            info.append(dict(session=si, span=(si, r0), span_t0=float(st["t"][r0]),
                             span_t1=float(st["t"][r1]), t0=w["t0"], t1=w["t1"]))
    if not xs:
        return np.zeros((0, CASES[case]["n_in"]), F32), np.zeros(0, int), []
    return np.stack(xs).astype(F32), np.array(ys, dtype=np.int64), info


def _time_parts(info, point, bounds):
    """라벨 구간 안의 시간 비율로 window 나누기. bounds (0.70, 0.85) → 0·1·2, (0.85,) → 0·1.
    point(충격·가스·F 줄): window 끝 시각으로 배정. 연속 window: 경계에 걸친 window는 -1(제외)."""
    edges = [0.0, *bounds]
    last = len(bounds)
    part = np.full(len(info), -1)
    for k, d in enumerate(info):
        L = max(d["span_t1"] - d["span_t0"], 1e-9)
        f0 = (d["t0"] - d["span_t0"]) / L
        f1 = (d["t1"] - d["span_t0"]) / L
        for j in range(last + 1):
            lo_ok = j == 0 or (f1 > edges[j] if point else f0 >= edges[j])
            hi_ok = j == last or f1 <= bounds[j]
            if lo_ok and hi_ok:
                part[k] = j
                break
            if point and hi_ok:
                break
    return part


def split_dataset(y, info, case, n_sessions, n_cls=None, point=None):
    """session 3개 이상 + 모든 분할에 모든 class → 마지막 session = 시험,
    나머지 session은 라벨 구간마다 시간 순서 앞 85% 학습 · 끝 15% 검증.
    그 밖에는 라벨 구간마다 시간 순서 70% 학습 · 15% 검증 · 15% 시험.
    연속 window(vibration·posture)는 분할 경계에 걸친 window를 제외한다.
    n_cls·point: 등록 사례 밖(F 줄 학습)에서 class 수와 「시점 단위 분할」 여부를 직접 지정."""
    if n_cls is None:
        n_cls = len(CASES[case]["classes"])
    if point is None:
        point = MODEL_RULE[CASE_MODELS[case]][0] in ("shock", "gas")
    sess = np.array([d["session"] for d in info])
    used = sorted(set(sess.tolist()))
    if len(used) >= 3:
        is_te = sess == used[-1]
        part = _time_parts(info, point, (0.85,))
        is_tr, is_va = ~is_te & (part == 0), ~is_te & (part == 1)
        if all(np.any(y[mk] == c) for mk in (is_tr, is_va, is_te) for c in range(n_cls)):
            return is_tr, is_va, is_te, "session"
    part = _time_parts(info, point, (0.70, 0.85))
    return part == 0, part == 1, part == 2, "time"


def feature_line_dataset(sessions, m, track="la"):
    """F 줄 학습(텀과제 등 등록 사례 밖): 보드가 보낸 feature 줄 = 학습 입력,
    그 줄을 받은 시점의 라벨(la 또는 lb) = class. 시각은 수집기 t_ms 기준."""
    xs, ys, info = [], [], []
    n_in = None
    col = 0 if track == "la" else 1
    for si, s in enumerate(sessions):
        meta = s.feat_meta.get(m, {})
        ids = sorted(meta, key=lambda k: meta[k][3])           # 받은 순서
        if not ids:
            continue
        lab = np.array([meta[k][col] for k in ids])
        t = np.array([(meta[k][2] if meta[k][2] is not None else meta[k][3]) / 1000.0 for k in ids])
        rs = _run_start(lab)
        for j, k in enumerate(ids):
            f = s.feat[m][k]
            n_in = n_in or len(f)
            if lab[j] < 0 or len(f) != n_in:
                continue
            r0 = int(rs[j])
            r1 = r0
            while r1 + 1 < len(lab) and lab[r1 + 1] == lab[r0]:
                r1 += 1
            xs.append(f.astype(F32))
            ys.append(int(lab[j]))
            info.append(dict(session=si, span=(si, r0), span_t0=float(t[r0]), span_t1=float(t[r1]),
                             t0=float(t[j]), t1=float(t[j])))
    if not xs:
        return np.zeros((0, n_in or 0), F32), np.zeros(0, int), []
    return np.stack(xs).astype(F32), np.array(ys, dtype=np.int64), info


def class_weights(y, is_tr, n_cls):
    """학습 분할의 class 수 차이 보정: 수가 적은 class의 오차를 크게 반영."""
    cnt = np.array([max(1, int(np.sum(y[is_tr] == c))) for c in range(n_cls)])
    w = cnt.sum() / (n_cls * cnt)
    return {c: float(w[c]) for c in range(n_cls)}
