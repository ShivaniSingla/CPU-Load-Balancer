# CPU Load Balancer V3 (C++17 + Qt 6)

A desktop Operating Systems project demonstrating application-level scheduling,
a fixed worker pool, synchronization, work stealing, priority aging, dynamic task
submission, worker utilization, and scheduling metrics.

> This is a scheduling simulation. It does not replace or control the Windows/Linux
> kernel scheduler. The worker threads are real `std::thread` threads, while task
> execution is represented by timed simulated CPU bursts.

## Features

- FCFS, Round Robin (configurable time quantum), and Priority policy selection
- Multiple real C++ worker threads
- Shared synchronized task state (`std::mutex` + `std::condition_variable`)
- Work stealing between per-worker queues
- Priority aging (waiting tasks gradually gain priority)
- Dynamic task arrival (staggered initial arrivals) and manual task injection
- Worker utilization, waiting time, turnaround time, throughput and elapsed time
- Qt 6 Widgets dashboard with live worker/task tables and event log

## Important implementation note

This educational version supports policy selection and a real worker pool. The
Round Robin policy executes a task in bounded time slices and requeues unfinished
work. FCFS and Priority use non-preemptive task execution. With multiple workers,
execution overlaps; therefore this is an application-level parallel scheduling
simulation, not a reproduction of a single-core kernel scheduler.

The Auto-scale checkbox currently controls worker activity/idle display; it does
not create and destroy OS threads at runtime. Worker count is fixed when a run
starts. This avoids unsafe thread lifecycle changes during a beginner project.
The work-stealing mechanism is implemented across worker-local queues.

## Requirements

- CMake 3.16+
- C++17 compiler
- Qt 6 Widgets development package
- Windows: Visual Studio 2019/2022 C++ workload or MinGW matching your Qt kit
- Linux: GCC/Clang and Qt 6 Widgets development package

## Build on Windows (Qt Online Installer + MinGW example)

1. Install Qt 6 using the Qt Online Installer.
2. Select a Qt 6.x MinGW kit and the matching MinGW compiler, plus CMake.
3. Install CMake if it was not included.
4. Open **Qt 6.x MinGW x64 Command Prompt** (or configure the matching kit in Qt Creator).
5. Go to this project folder.
6. Run:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:\Qt\6.x.x\mingw_64"
cmake --build build --config Release
```

Replace the example Qt path with the actual installed path. Run the generated
`CPULoadBalancer.exe` from the build output directory. If using MinGW, make sure
the Qt kit and compiler are the same architecture and compiler family.

## Build on Linux (Ubuntu example)

Install dependencies:

```bash
sudo apt update
sudo apt install build-essential cmake qt6-base-dev
```

Build and run:

```bash
cmake -S . -B build
cmake --build build -j"$(nproc)"
./build/CPULoadBalancer
```

## Build in Qt Creator

1. Open Qt Creator.
2. Choose **File → Open File or Project**.
3. Select this folder's `CMakeLists.txt`.
4. Select a Qt 6 Desktop kit.
5. Configure the project.
6. Press the green Run button.

## How to use

1. Choose FCFS, Round Robin, or Priority.
2. Set task count and worker count.
3. Set the Round Robin quantum in milliseconds.
4. Enable/disable staggered task arrivals.
5. Click **Start simulation**.
6. Use **Pause**, **Resume**, and **Stop**.
7. While running, enter a burst duration and priority, then click **Add task**.
8. Observe worker utilization, task state, metrics and live events.

Priority values: `1` is highest, `5` is lowest.

## Project structure

```text
CPU_Load_Balancer_V3/
├── CMakeLists.txt
├── README.md
├── include/
│   ├── task.h
│   ├── engine.h
│   └── mainwindow.h
└── src/
    ├── main.cpp
    ├── engine.cpp
    └── mainwindow.cpp
```

## Metric definitions

- Waiting time = first start time − arrival/submission time
- Turnaround time = completion time − arrival/submission time
- Throughput = completed tasks / elapsed seconds
- Worker utilization = worker busy milliseconds / elapsed milliseconds × 100

The displayed averages are calculated over completed tasks.

## Suggested demonstration

Run the same workload three times:
- FCFS
- Round Robin (try 250 ms, then 1000 ms)
- Priority

Record average waiting time, turnaround time and throughput. Results vary by
machine and scheduling policy. Do not claim one algorithm is always fastest.

## Troubleshooting

- **Qt6 not found:** provide the Qt installation prefix with `CMAKE_PREFIX_PATH`.
- **Compiler/Qt mismatch:** use the compiler that matches the selected Qt kit.
- **Windows missing Qt DLLs:** launch from the Qt kit command prompt or run
  `windeployqt` on the built executable.
- **Linux missing platform plugin:** install the Qt platform plugin packages
  supplied by your distribution.
