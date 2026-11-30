#pragma once

#include "task.h"
#include <QObject>
#include <QVector>
#include <QString>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>
#include <chrono>

struct WorkerSnapshot {
    int id = 0;
    bool active = false;
    int currentTask = -1;
    qint64 busyMs = 0;
    double utilization = 0.0;
};

struct EngineSnapshot {
    bool running = false;
    bool paused = false;
    int totalTasks = 0;
    int completedTasks = 0;
    int pendingTasks = 0;
    int activeWorkers = 0;
    int configuredWorkers = 0;
    double averageWaitingMs = 0;
    double averageTurnaroundMs = 0;
    double throughput = 0;
    double elapsedSeconds = 0;
    QVector<WorkerSnapshot> workers;
    QVector<Task> tasks;
    QString event;
};

class Engine : public QObject {
    Q_OBJECT
public:
    explicit Engine(QObject *parent = nullptr);
    ~Engine();

    void start(int taskCount, int workerCount, int quantumMs,
               SchedulingPolicy policy, bool autoScale, bool dynamicArrivals);
    void pause();
    void resume();
    void stop();
    void addTask(int priority, int burstMs);
    EngineSnapshot snapshot() const;

signals:
    void updated();

private:
    struct WorkerState {
        int id = 0;
        bool active = false;
        int currentTask = -1;
        qint64 busyMs = 0;
        std::deque<int> localQueue;
        std::thread thread;
    };

    void workerLoop(int workerId);
    void dispatcherLoop();
    void enqueueTaskLocked(int taskIndex);
    int takeTaskLocked(int workerId);
    bool allDoneLocked() const;
    void finishTaskLocked(int index, int workerId);
    qint64 nowMs() const;

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<Task> tasks_;
    std::vector<WorkerState> workers_;
    std::thread dispatcher_;
    SchedulingPolicy policy_ = SchedulingPolicy::FCFS;
    int quantumMs_ = 250;
    bool autoScale_ = true;
    bool dynamicArrivals_ = true;
    bool running_ = false;
    bool paused_ = false;
    bool stopping_ = false;
    int nextTaskId_ = 1;
    int configuredWorkers_ = 0;
    qint64 startTimeMs_ = 0;
    qint64 finishTimeMs_ = 0;
    QString event_ = "Ready";
};
