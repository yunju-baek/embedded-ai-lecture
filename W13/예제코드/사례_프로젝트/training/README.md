# training: W13 사례 model 학습

사례 model 5개(진동·충격·가스·착석 A·자세 B)를 학습하고 INT8 TFLite로 변환한 뒤 보드 project에 넣을 C 파일을 만든다. model 구조는 W11과 같은 Dense 2층(hidden 8)이다.

## 파일

| 파일 | 내용 |
|---|---|
| `W13_Colab_수집데이터_학습.ipynb` | 수집기 CSV로 학습하는 Colab notebook(아래 helper 3개를 내장) |
| `case_features.py` | 사례별 feature 계산식(보드 `feature_*.c`와 같은 식)과 class 이름 |
| `session_data.py` | 수집기 CSV 해석, 보드와 같은 window 조립, 보드 feature 대조, 학습·검증·시험 분할 |
| `case_export.py` | 정규화·학습·INT8 변환·시험, 보드 파일 4개와 manifest 생성 |
| `case_data.py` | 사례별 합성 data 생성기(제공 model 학습용) |
| `train_case.py` | model 1개 학습(합성 data 또는 `--sessions` 수집 CSV) → 보드 파일 생성 |
| `train_all.py` | 합성 data로 model 5개 일괄 학습 → project 4개에 보드 파일 복사 |
| `sample_sessions/` | 예시 수집 CSV 9개(host simulation 기록, `../수집_학습_절차.md` 8절) |
| `requirements.txt` | W11 모델_학습과 같은 환경(TensorFlow 2.21.0 · NumPy 2.5.3 · Keras 3.15.1, Python 3.12) |

## 환경

W11 `예제코드/모델_학습`에서 만든 Python 환경을 그대로 사용한다. 새로 만들 때는 W11의 `setup_macos.sh` 또는 `setup_windows.cmd`를 실행하거나 `pip install -r requirements.txt`를 입력한다.

## 일괄 학습과 project 반영

```
cd W13_cases/training
python train_all.py --projects ..
```

1. model 5개를 차례로 학습한다. 사례마다 결과 줄에 parameter 수, model 크기, 시험 data INT8 정확도, 혼동 행렬이 나온다.
2. `artifacts/<model>/board/`의 `.cc`는 각 project의 `Core/Src`, `.h`는 `Core/Inc`로 복사한다.
3. STM32CubeIDE에서 Project → Clean → Build Project 순서로 다시 빌드한다.

seed를 439로 고정해 같은 환경에서는 같은 model 파일이 다시 나온다(2026-12-05 확인: 보드 파일 20개 byte 일치).

## 결과 폴더

| 파일 | 내용 |
|---|---|
| `artifacts/<model>/board/model_data*.cc·.h` | INT8 model byte 배열(SHA256 주석 포함) |
| `artifacts/<model>/board/model_params*.h` | 입력·출력 수, 입력 scale·zero_point, feature 정규화 평균·표준편차 |
| `artifacts/<model>/board/test_data*.h` | 보드 self-test용 시험 vector 8개와 PC 판정 class |
| `artifacts/<model>/<model>_int8.tflite` | 변환된 INT8 model |
| `artifacts/<model>/<model>_float.keras` | 변환 전 float model |
| `artifacts/<model>/<model>_norm.npz` | 정규화 평균·표준편차 |
| `artifacts/<model>/manifest.json` | data 출처, 분할, parameter 수, 정확도, SHA256, 환경 버전 |

합성 data 기준 INT8 시험 정확도: 진동 1.000, 충격 1.000, 가스 0.932, 착석 1.000, 자세 1.000.

## 수집 기록으로 재학습

보드 collect 모드(`APP_COLLECT` 1)와 PC 수집기로 저장한 CSV로 학습한다. 수집 절차는 `../수집_학습_절차.md`, 줄 형식과 window·분할 규칙은 `../수집_자료_형식.md`에 있다.

Colab에서는 `W13_Colab_수집데이터_학습.ipynb`를 열어 cell 1부터 실행한다. 명령행에서는 model 이름과 CSV 파일을 인자로 지정한다.

```
python train_case.py vibration --sessions 기록1.csv 기록2.csv 기록3.csv
python train_case.py posture_a --sessions sample_sessions/W13_posture_*.csv
```

| model | CSV 사례 | 라벨 열 | feature 수 | class 번호 |
|---|---|---|---|---|
| vibration | vibration | la | 12 | 0 정지 · 1 정상 회전 · 2 불균형 · 3 마찰 부하 |
| shock | shock | la | 13 | 0 노크 · 1 들어 올림 · 2 강한 타격 · 3 단순 진동 |
| gas | gas | la | 12 | 0 정상 · 1 일시 교란 · 2 지속 이상 |
| posture_a | posture | la | 7 | 0 부재 · 1 정지 · 2 움직임 |
| posture_b | posture | lb | 6 | 0 바른 자세 · 1 앞으로 숙임 · 2 옆으로 기울임 |

1. session마다 결과 줄에 기록 시간, drop, feature 대조(`parity … 불일치 0`)가 나온다.
2. 분할 줄에 학습·검증·시험의 class별 window 수가 나온다. session이 3개 이상이면 마지막 session이 시험이다.
3. `artifacts/<model>/board/`의 파일을 project에 복사하고 `APP_COLLECT`를 0으로 되돌려 다시 Build한다. 보드의 `app_selftest`가 8이면 model 파일과 보드 전처리가 일치한다.

`--out 폴더`를 지정하면 결과를 다른 폴더에 만든다. 제공 model(`artifacts/`)과 나란히 비교할 때 쓴다.
