# W12 · F439ZI에서 첫 추론 실행

[실습 PDF](W12_F439ZI_모델_실행_단계별_실습.pdf) · [자습서](W12_TFLM_설치와_첫_추론_자습서.pdf) · [예제 전체](예제코드)

[W12_starter](예제코드/W12_starter)를 복사한 뒤 [W11](../W11)의 `W11_model_export.zip`에서 다음 파일을 함께 교체합니다.

| ZIP 안의 파일 | W12_starter의 위치 |
|---|---|
| `w12/model_data.cc` | `Core/Src/model_data.cc` |
| `w12/model_data.h` | `Core/Inc/model_data.h` |
| `w12/test_data.h` | `Core/Inc/test_data.h` |

[준비와 실습 1·2](예제코드/기본_동작/사용안내.pdf)에 따라 빌드한 뒤 `app_status = 1`과 추론 횟수 증가를 확인합니다. LED 표시 순서를 자신의 PC 판정 결과와 대조합니다. [실습 3](예제코드/실습3_판정기준/사용안내.pdf)에서는 판정 기준을 변경합니다.

W11 결과가 없으면 노트북 셀 1~11을 다시 실행해 ZIP을 받습니다. 재실행이 어려우면 starter에 포함된 모델로 진행합니다. 이때 SHA-256 비교를 생략하고 기록표에 ‘대체 경로 1 · 제공 모델’, 빌드 오류 0개, `app_status = 1`을 기록합니다.
