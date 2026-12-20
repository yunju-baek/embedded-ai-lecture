# 개인 PC 학습 환경 참고(CPU·NVIDIA GPU)

필수 실습은 ../Colab_모델학습의 notebook으로 진행한다. 이 폴더는 개인 PC에서 같은 model을 학습하는 참고 경로이고, 설치와 실행 절차는 로컬GPU_환경설정_참고.pdf 1개에 있다.

- CPU: setup_windows.cmd 또는 bash setup_macos.sh로 Python 3.12 가상환경을 만들고 check_env.py로 version을 확인한다(로컬GPU_환경설정_참고.pdf 1절).
- NVIDIA GPU: Linux 또는 Windows WSL2에서 requirements-gpu.txt로 설치하고 W11_USE_GPU=1로 실행한다.

model 구성과 compile·fit은 train_model.py의 함수 2개에 작성한다. TODO 주석의 # 뒤 code가 notebook cell 4·5와 같은 code다. 결과 artifacts/w12의 학생 model 파일 3개(model_data.cc·model_data.h·test_data.h)는 Colab 결과 ZIP과 같은 형식이다.
