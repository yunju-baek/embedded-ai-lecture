# 공통 예제

[FreeRTOS PC 예제](freertos_pc_check)는 W05~W10의 태스크, 큐, 동기화와 입력 처리를 PC에서 재현합니다.

## W11~W13의 합성 진동 데이터

200 Hz로 생성한 합성 신호를 128개씩 묶고 평균, 표준편차, RMS, 절댓값 최댓값을 계산합니다. [기준 입력 8개](artifacts/golden.json)의 특징과 [모델 정보](artifacts/manifest.json)를 비교해 보세요.

이 폴더에서 Python 3으로 다음 명령을 실행합니다. 표준 라이브러리만 사용합니다.

```sh
python3 host/check_package.py
```

`PASS`는 모델 파일의 해시, 기준 입력과 양자화 계산이 일치한다는 뜻입니다. 보드 추론은 [W12](../W12)에서 확인합니다.

합성 데이터를 다시 생성하고 모델을 학습하려면 Python 3.12 가상환경에서 아래 명령을 실행합니다. 기존 [기준 파일](artifacts)은 그대로 두고 결과를 별도 폴더에 저장합니다.

```sh
python3 -m pip install -r requirements-training.txt
python3 host/train_export.py --out my_artifacts
```
