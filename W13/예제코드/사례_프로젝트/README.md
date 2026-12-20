# W13 프로젝트 사례 코드

W13 덱 「3. 프로젝트 사례: 진동·충격」과 「4. 프로젝트 사례: 위험·자세」의 사례 4개를 NUCLEO-F439ZI에서 동작하는 완성 project로 구현한 자료다. task 이름·우선순위·stack·queue·주기·실패 경로·핀·Expressions 변수는 덱의 사례 장과 같은 값으로 맞췄다.

## 구성

| 폴더 | 덱 | 내용 |
|---|---|---|
| `W13_vibration/` | S23–S26 | 진동 → 모터 상태 분류(정지·정상 회전·불균형·마찰 부하), task 4개 |
| `W13_shock/` | S27–S30 | 충격 → 사건 분류(노크·들어 올림·강한 타격·단순 진동)·잠금 경보, task 5개 |
| `W13_gas/` | S33–S36 | 가스·불꽃·온도 → 위험 단계(정상·주의·경보), 규칙 + model 병렬, task 5개 |
| `W13_posture/` | S37–S40 | 거리·PIR·가속도 → 착석·자세 판정, model 2개·추론 task 2개, task 5개 |
| `training/` | — | model 5개 학습·INT8 변환·보드 파일 생성 코드 |

project마다 `README.md`가 배선·task 구성·LED 의미·Expressions 변수·실패 시험·재학습 순서를 설명한다.

## 공통 기반

- W13_starter와 같은 기반: STM32CubeIDE 2.2.0, STM32Cube FW_F4 V1.28.3, HSI 16 MHz, FreeRTOS V11.1.0 Native API(heap_4), TFLM(FullyConnected·Softmax), HAL timebase TIM6.
- model: W11과 같은 Dense 2층(hidden 8), 입력·출력 INT8. parameter는 진동 140개, 충격 148개, 가스 131개, 착석 91개, 자세 83개다.
- 센서 helper: 공통 자료 `센서와_입출력_모듈/예제코드/공통코드`의 `sensor_support.c/h`를 사용한다. 사례별 `sensor_config.h`가 사용할 주변장치를 선택한다.
- 센서 기록은 `Core/Inc/app_<사례>.h`에서 `APP_COLLECT`를 1로 설정하고 다시 빌드한 뒤 수집합니다. USART3(ST-LINK 가상 COM, 115200 bps)를 사용합니다. [수집과 학습 절차](수집_학습_절차.md) · [기록 형식](수집_자료_형식.md) · [학습 코드](training)

## project 열기

1. 내려받은 `사례_프로젝트`의 내용을 `C:\stm32\W13_cases`처럼 공백이 없는 영문·숫자 경로에 복사합니다.
2. STM32CubeIDE: File → Import → Existing Projects into Workspace → `W13_cases` 폴더 선택 → project 4개 중 사용할 project 선택 → Finish.
3. Project → Build Project. Console에 `0 errors, 0 warnings`가 나오면 준비가 끝난다. `.ioc`는 설정 확인용이며 Generate Code 단계 없이 Build만 한다.
4. Run → Debug As → STM32 C/C++ Application → Resume. 동작은 LED와 Expressions 변수로 확인한다.

## model 다시 만들기

`training/README.md`의 순서를 따른다. 합성 data 학습 명령 1개로 model 5개를 만들고 project 4개에 보드 파일을 복사한다. 보드에서 기록한 feature로 재학습하는 방법도 같은 문서에서 설명한다.

## 검증 기록(2026-12-05)

| 항목 | 결과 |
|---|---|
| CubeIDE 2.2.0 headless Build | project 4개 모두 0 errors, 0 warnings |
| 사례 파일 엄격 compile(`-Wall -Wextra -Werror`) | 25개 파일 통과 |
| 학습 재현성 | 새 폴더에서 다시 학습한 보드 파일 20개가 byte 단위로 같음 |
| C 전처리 ↔ Python 학습 코드 | golden window 64개 × model 5개, INT8 입력 차이 0 |
| TFLM ↔ TFLite 판정 class | golden window 320개 모두 같음 |
| FreeRTOS host 시뮬레이션(실제 app 코드 + 실제 model) | 시나리오 18개 통과(진동 5 · 충격 5 · 가스 3 · 착석·자세 5) |

시뮬레이션은 FreeRTOS V11.1.0 커널과 POSIX port 위에서 app 파일을 수정 없이 compile하고 센서 입력만 대역 함수로 바꿔 실행했다. 보드에서는 배선과 센서 값에 따라 시각이 달라지므로 각 README의 기대값은 확인 순서의 기준으로 사용한다.
