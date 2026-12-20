# W13 · FreeRTOS와 TinyML 통합 시스템 설계

[강의 PDF 52쪽](W13_FreeRTOS_TinyML_통합_시스템_설계.pdf) · [기본 프로젝트](예제코드/W13_starter) · [사례 4개](예제코드/사례_프로젝트) · [Colab에서 학습](https://colab.research.google.com/github/yunju-baek/embedded-ai-lecture/blob/main/W13/%EC%98%88%EC%A0%9C%EC%BD%94%EB%93%9C/%EC%82%AC%EB%A1%80_%ED%94%84%EB%A1%9C%EC%A0%9D%ED%8A%B8/training/W13_Colab_%EC%88%98%EC%A7%91%EB%8D%B0%EC%9D%B4%ED%84%B0_%ED%95%99%EC%8A%B5.ipynb)

## 강의 5단원의 기본 예제

1. `예제코드/W13_starter` 폴더를 `C:\stm32`처럼 영문과 숫자로 된 경로에 복사합니다.
2. STM32CubeIDE에서 **File → Import → Existing Projects into Workspace**로 사본을 엽니다. `.ioc`는 설정 확인용입니다. 제공된 소스로 바로 빌드합니다.
3. [기본 동작](예제코드/기본_동작)에서 응용 코드와 특징 계산 코드를 읽습니다. [충격 감지 코드](예제코드/설명용/shock_capture.c)는 사건 전후의 입력 저장 과정을 설명하는 발췌본입니다.

## 실행 확인

기대값은 host 시뮬레이션과 W12 Debug build 측정 기준이다. 보드 값이 다르면 `app_status`부터 확인한다.

1. Debug: Run → Debug As → STM32 C/C++ Application → Resume. Serial 출력 없이 LED와 Expressions로 확인한다.
2. LED: 시작 약 0.65 s 뒤 LD1(녹색) 점등, 약 3.2 s에 LD3(적색)로 전환, 이후 2.56 s마다 LD1 ↔ LD3 교대(기준 window 8개 재생, window 0–3 해제 · 4–7 경보).
3. Expressions(Suspend 뒤): `app_status` 1, `app_infer_count`와 `app_correct`가 같은 값, `app_infer_ticks` 약 5(범위 4–7), `app_period_miss`·`app_queue_full` 0.
4. B1 1회: LD2(청색) 점등·`app_source` 1(PA3 sensor 원천, W10 배선 PA3·3V3·GND), B1 1회 더: LD2 소등·재생 원천 복귀.

## 강의 3·4단원의 센서 프로젝트

[진동](예제코드/사례_프로젝트/W13_vibration) · [충격](예제코드/사례_프로젝트/W13_shock) · [가스](예제코드/사례_프로젝트/W13_gas) · [자세](예제코드/사례_프로젝트/W13_posture)

[수집·학습 절차](예제코드/사례_프로젝트/수집_학습_절차.md)에 따라 [예시 CSV](예제코드/사례_프로젝트/training/sample_sessions)로 먼저 연습할 수 있습니다. 실제 보드와 연결할 때는 내려받은 [수집기 HTML](예제코드/사례_프로젝트/collector/W13_collector.html)을 Chrome 또는 Edge에서 엽니다.
