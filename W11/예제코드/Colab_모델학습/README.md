# W11 필수 실습: Colab model 구성·학습과 INT8 변환 검사

시작 파일은 W11_Colab_모델구성_학습.ipynb 1개다. Colab File → Upload notebook으로 열면 자기 Google Drive의 Colab 저장 폴더에 저장되고, 다음 시간에는 그 폴더나 File → Open notebook으로 다시 연다. 위에서부터 cell 1개씩 실행한다.

- 실습 1(cell 1–3): 환경 확인, data와 helper 준비, data 관찰
- 실습 2(cell 4–6): build_model·compile_and_fit 작성, 학습 기록
- 실습 3(cell 7–11): INT8 변환, 기준 입력 6의 수계산, quantize·dequantize 작성과 확인, 결과 ZIP 다운로드
- 도전 과제(선택): cell 4의 hidden neuron 8 → 16
- 참고(cell 12): 이론 7단원 기준 예제 w11_tinyml.py와 같은 code

계정 준비·notebook 업로드·runtime 2026.10(CPU) 연결과 실습 1·2는 사용안내.pdf, 실습 3과 도전 과제는 사용안내_실습3.pdf에 있다. data와 helper는 notebook에 포함되어 data 업로드와 Drive mount 단계는 0개다.

결과 ZIP W11_model_export.zip을 C:\stm32\W11_model_export에 풀고, 원본 ZIP 1부는 Google Drive 내 드라이브에도 둔다. ZIP의 w12/에 있는 학생 model 파일 3개(model_data.cc·model_data.h·test_data.h)를 W12 starter project에 함께 복사한다.

개인 PC 학습 환경(CPU·NVIDIA GPU)은 ../모델_학습/로컬GPU_환경설정_참고.pdf를 참고한다. 필수 실습 환경은 Colab이다.
