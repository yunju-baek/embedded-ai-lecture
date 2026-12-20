"""W13 사례 model 5개 일괄 학습 → 보드 파일을 사례 project 4개에 복사.

사용: python train_all.py [--projects 사례_프로젝트_폴더] [--epochs 60]
  --projects를 주면 artifacts/<model>/board/ 의 .cc는 Core/Src, .h는 Core/Inc로 복사한다.
  복사 뒤 STM32CubeIDE에서 Project > Clean → Build 순서로 다시 빌드한다(.ioc 재생성 단계 없음).
수집기 CSV로 재학습할 때는 train_case.py를 사례마다 --sessions와 함께 실행한다
(또는 Colab notebook W13_Colab_수집데이터_학습.ipynb).
"""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
MODELS = {   # model 이름 → 사용하는 project 이름
    "vibration": "W13_vibration", "shock": "W13_shock", "gas": "W13_gas",
    "posture_a": "W13_posture", "posture_b": "W13_posture",
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--projects", default=None, help="W13_vibration 등 project 4개가 든 폴더")
    ap.add_argument("--epochs", type=int, default=60)
    ap.add_argument("--out", default=str(HERE / "artifacts"))
    a = ap.parse_args()
    for name in MODELS:
        print(f"== {name}", flush=True)
        r = subprocess.run([sys.executable, str(HERE / "train_case.py"), name,
                            "--out", a.out, "--epochs", str(a.epochs)])
        if r.returncode != 0:
            sys.exit(f"{name} 학습 실패")
    if a.projects is None:
        return
    for name, proj in MODELS.items():
        core = Path(a.projects) / proj / "Core"
        if not core.is_dir():
            sys.exit(f"project 폴더 없음: {core}")
        for f in sorted((Path(a.out) / name / "board").iterdir()):
            dst = core / ("Src" if f.suffix == ".cc" else "Inc") / f.name
            shutil.copyfile(f, dst)
            print(f"copy {name}/board/{f.name} → {proj}/Core/{dst.parent.name}/")


if __name__ == "__main__":
    main()
