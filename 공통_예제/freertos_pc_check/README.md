# PC에서 실행하는 FreeRTOS 예제

C 컴파일러와 Bash가 있는 Linux, macOS 또는 WSL 2에서 FreeRTOS Kernel V11.1.0의 POSIX 포트를 사용합니다. 보드용 프로젝트에는 이 포트가 없으므로 커널을 별도로 받습니다.

## 공유 카운터 실험

이 폴더에서 터미널을 열고 다음 명령을 실행합니다. 이미 커널을 받았다면 `FREERTOS_KERNEL`에 해당 경로를 지정합니다.

```bash
git clone --depth 1 --branch V11.1.0 https://github.com/FreeRTOS/FreeRTOS-Kernel.git "$HOME/FreeRTOS-Kernel-V11.1.0"
export FREERTOS_KERNEL="$HOME/FreeRTOS-Kernel-V11.1.0"
bash build.sh w08_race.c
bash run.sh w08_race
```

두 태스크가 같은 카운터를 100번씩 증가시킵니다. [w08_race.c](w08_race.c)는 읽기와 쓰기 사이에 `taskYIELD()`를 호출합니다. PC 실행 예에서 보호 구간이 없을 때는 100, Mutex를 쓸 때는 200이 나왔습니다.

## 주차별 실행 파일

`build.sh`에는 파일명과 확장자를, `run.sh`에는 확장자를 뺀 이름을 입력합니다.

| 주차 | 확인할 동작 | 소스 |
|---|---|---|
| W05 | 태스크 상태 | [task_states](w05_task_states.c) |
| W06 | 주기 오차, 시간 분할, 타이머 | [delay_drift](w06_delay_drift.c) · [slicing](w06_slicing.c) · [timers](w06_timers.c) |
| W07 | 큐 복사와 버퍼 | [queue_behaviors](w07_queue_behaviors.c) · [buffers](w07_buffers.c) · [run_native_queue](w07_run_native_queue.c) |
| W08 | 경쟁 조건, 동기화, 우선순위 역전 | [race](w08_race.c) · [sync_objects](w08_sync_objects.c) · [inversion](w08_inversion.c) |
| W09 | 태스크 통지 | [notify](w09_notify.c) |
| W10 | 표본 취득과 처리 | [pipeline](w10_pipeline.c) |

`w07_run_native_queue.c`는 [native_queue_tutorial.c](native_queue_tutorial.c)를 포함해 빌드합니다. PC의 실행 시각은 운영체제와 부하에 따라 달라질 수 있습니다.
