#include "engine.h"
#include <algorithm>
#include <numeric>

using Clock = std::chrono::steady_clock;

Engine::Engine(QObject *parent) : QObject(parent) {}

Engine::~Engine() {
    stop();
}

qint64 Engine::nowMs() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now().time_since_epoch()).count();
}

void Engine::start(int taskCount, int workerCount, int quantumMs,
                   SchedulingPolicy policy, bool autoScale, bool dynamicArrivals) {
    stop();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.clear();
        workers_.clear();
        policy_ = policy;
        quantumMs_ = std::max(50, quantumMs);
        autoScale_ = autoScale;
        dynamicArrivals_ = dynamicArrivals;
        configuredWorkers_ = std::max(1, workerCount);
        nextTaskId_ = 1;
        startTimeMs_ = nowMs();
        finishTimeMs_ = 0;
        running_ = true;
        paused_ = false;
        stopping_ = false;
        event_ = "Simulation started";

        for (int i = 0; i < std::max(1, taskCount); ++i) {
            Task task;
            task.id = nextTaskId_++;
            task.priority = 1 + (i % 5);
            task.burstMs = 500 + ((i * 317) % 2500);
            task.remainingMs = task.burstMs;
            task.arrivalMs = dynamicArrivals_ ? (i * 180) : 0;
            task.submittedAtMs = startTimeMs_ + task.arrivalMs;
            tasks_.push_back(task);
        }

        workers_.resize(configuredWorkers_);
        for (int i = 0; i < configuredWorkers_; ++i) {
            workers_[i].id = i;
            workers_[i].active = true;
        }
    }

    for (int i = 0; i < configuredWorkers_; ++i)
        workers_[i].thread = std::thread(&Engine::workerLoop, this, i);

    dispatcher_ = std::thread(&Engine::dispatcherLoop, this);
    emit updated();
}

void Engine::pause() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (running_) {
            paused_ = true;
            event_ = "Paused";
        }
    }
    emit updated();
}

void Engine::resume() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (running_) {
            paused_ = false;
            event_ = "Running";
        }
    }
    cv_.notify_all();
    emit updated();
}

void Engine::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        paused_ = false;
        running_ = false;
    }
    cv_.notify_all();

    if (dispatcher_.joinable())
        dispatcher_.join();

    for (auto &worker : workers_) {
        if (worker.thread.joinable())
            worker.thread.join();
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = false;
        paused_ = false;
        event_ = "Stopped";
    }
    emit updated();
}

void Engine::addTask(int priority, int burstMs) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_ || stopping_) return;
        Task task;
        task.id = nextTaskId_++;
        task.priority = std::clamp(priority, 1, 5);
        task.burstMs = std::clamp(burstMs, 100, 30000);
        task.remainingMs = task.burstMs;
        task.arrivalMs = static_cast<int>(nowMs() - startTimeMs_);
        task.submittedAtMs = nowMs();
        tasks_.push_back(task);
        event_ = QString("Added task T%1").arg(task.id);
    }
    cv_.notify_all();
    emit updated();
}

void Engine::enqueueTaskLocked(int taskIndex) {
    if (workers_.empty()) return;

    // Place new work on the shortest local queue.
    auto target = std::min_element(workers_.begin(), workers_.end(),
        [](const WorkerState &a, const WorkerState &b) {
            return a.localQueue.size() < b.localQueue.size();
        });

    if (policy_ == SchedulingPolicy::Priority) {
        // Keep the local queue ordered by effective priority (1 is highest).
        // Waiting-time aging is applied when a task is selected as well.
        const int newPriority = tasks_[taskIndex].priority;
        auto position = target->localQueue.begin();
        for (; position != target->localQueue.end(); ++position) {
            if (tasks_[*position].priority > newPriority) break;
        }
        target->localQueue.insert(position, taskIndex);
    } else {
        target->localQueue.push_back(taskIndex);
    }
}

int Engine::takeTaskLocked(int workerId) {
    auto &own = workers_[workerId];

    // First consume this worker's own queue.
    if (!own.localQueue.empty()) {
        int index = own.localQueue.front();
        own.localQueue.pop_front();
        return index;
    }

    // Work stealing: steal from the back of the busiest peer's queue.
    auto victim = workers_.end();
    for (auto it = workers_.begin(); it != workers_.end(); ++it) {
        if (it->id == workerId || it->localQueue.empty()) continue;
        if (victim == workers_.end() ||
            it->localQueue.size() > victim->localQueue.size())
            victim = it;
    }
    if (victim != workers_.end()) {
        int index = victim->localQueue.back();
        victim->localQueue.pop_back();
        event_ = QString("Worker %1 stole T%2 from Worker %3")
            .arg(workerId + 1).arg(tasks_[index].id).arg(victim->id + 1);
        return index;
    }
    return -1;
}

bool Engine::allDoneLocked() const {
    for (const auto &task : tasks_)
        if (!task.completed) return false;
    return true;
}

void Engine::finishTaskLocked(int index, int workerId) {
    Task &task = tasks_[index];
    task.completed = true;
    task.remainingMs = 0;
    task.completedAtMs = nowMs();
    task.assignedWorker = workerId;
    workers_[workerId].currentTask = -1;
    workers_[workerId].active = true;
    event_ = QString("T%1 completed on Worker %2").arg(task.id).arg(workerId + 1);
    if (allDoneLocked()) {
        running_ = false;
        finishTimeMs_ = nowMs();
        event_ = "All tasks completed";
        cv_.notify_all();
    }
}

void Engine::workerLoop(int workerId) {
    while (true) {
        int taskIndex = -1;
        int slice = 0;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [&] {
                if (stopping_) return true;
                if (paused_) return false;
                if (!running_) return true;
                if (!workers_[workerId].localQueue.empty()) return true;
                for (const auto &w : workers_)
                    if (w.id != workerId && !w.localQueue.empty()) return true;
                return false;
            });

            if (stopping_ || (!running_ && allDoneLocked())) return;
            if (paused_) continue;

            taskIndex = takeTaskLocked(workerId);
            if (taskIndex < 0) {
                if (!running_) return;
                continue;
            }

            Task &task = tasks_[taskIndex];
            if (task.firstStartedAtMs < 0)
                task.firstStartedAtMs = nowMs();
            task.assignedWorker = workerId;
            workers_[workerId].currentTask = task.id;
            workers_[workerId].active = true;

            slice = policy_ == SchedulingPolicy::RoundRobin
                ? std::min(quantumMs_, task.remainingMs)
                : task.remainingMs;
            // Priority aging: waiting tasks gain priority over time.
            if (policy_ == SchedulingPolicy::Priority) {
                const qint64 waited = nowMs() - task.submittedAtMs;
                task.priority = std::max(1, task.priority - static_cast<int>(waited / 5000));
            }
        }

        // Simulated CPU burst. A short sleep keeps the GUI responsive and
        // makes scheduling activity observable; this is not a kernel timeslice.
        const auto before = Clock::now();
        std::this_thread::sleep_for(std::chrono::milliseconds(slice));
        const auto actual = std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now() - before).count();

        {
            std::lock_guard<std::mutex> lock(mutex_);
            workers_[workerId].busyMs += actual;
            Task &task = tasks_[taskIndex];
            task.remainingMs = std::max(0, task.remainingMs - slice);
            workers_[workerId].currentTask = -1;

            if (task.remainingMs == 0) {
                finishTaskLocked(taskIndex, workerId);
            } else {
                // RR yields after a quantum; non-RR tasks normally finish in one run.
                enqueueTaskLocked(taskIndex);
                event_ = QString("T%1 yielded after %2 ms").arg(task.id).arg(slice);
            }
        }
        cv_.notify_all();
        emit updated();
    }
}

void Engine::dispatcherLoop() {
    int lastInjected = 0;
    while (true) {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            if (stopping_) return;

            // Release tasks when their configured arrival time has elapsed.
            const int elapsed = static_cast<int>(nowMs() - startTimeMs_);
            for (int i = 0; i < static_cast<int>(tasks_.size()); ++i) {
                Task &task = tasks_[i];
                if (!task.completed && task.firstStartedAtMs < 0 &&
                    task.assignedWorker < 0 && task.submittedAtMs <= nowMs()) {
                    bool alreadyQueued = false;
                    for (const auto &w : workers_)
                        if (std::find(w.localQueue.begin(), w.localQueue.end(), i) != w.localQueue.end())
                            alreadyQueued = true;
                    if (!alreadyQueued && task.remainingMs == task.burstMs)
                        enqueueTaskLocked(i);
                }
            }

            // Optional automatic scaling is intentionally bounded by the
            // configured maximum; inactive workers can be reactivated.
            if (autoScale_) {
                int backlog = 0;
                for (const auto &w : workers_) backlog += static_cast<int>(w.localQueue.size());
                for (auto &w : workers_) w.active = (backlog > 0 || w.currentTask >= 0);
            }

            if (allDoneLocked()) {
                running_ = false;
                finishTimeMs_ = nowMs();
                cv_.notify_all();
                // Leave the lock before emitting: the GUI's snapshot slot
                // takes the same mutex.
                lock.unlock();
                emit updated();
                return;
            }
            (void)elapsed;
        }
        cv_.notify_all();
        emit updated();
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
    }
}

EngineSnapshot Engine::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    EngineSnapshot s;
    s.running = running_;
    s.paused = paused_;
    s.totalTasks = static_cast<int>(tasks_.size());
    s.configuredWorkers = configuredWorkers_;
    s.completedTasks = 0;
    s.pendingTasks = 0;
    s.activeWorkers = 0;
    const qint64 now = (finishTimeMs_ > 0) ? finishTimeMs_ : nowMs();
    s.elapsedSeconds = startTimeMs_ > 0 ? (now - startTimeMs_) / 1000.0 : 0.0;
    s.event = event_;

    qint64 waitingSum = 0;
    qint64 turnaroundSum = 0;
    for (const auto &task : tasks_) {
        s.tasks.push_back(task);
        if (task.completed) {
            ++s.completedTasks;
            waitingSum += std::max<qint64>(0, task.firstStartedAtMs - task.submittedAtMs);
            turnaroundSum += std::max<qint64>(0, task.completedAtMs - task.submittedAtMs);
        } else {
            ++s.pendingTasks;
        }
    }
    if (s.completedTasks > 0) {
        s.averageWaitingMs = static_cast<double>(waitingSum) / s.completedTasks;
        s.averageTurnaroundMs = static_cast<double>(turnaroundSum) / s.completedTasks;
    }
    if (s.elapsedSeconds > 0)
        s.throughput = s.completedTasks / s.elapsedSeconds;

    for (const auto &w : workers_) {
        WorkerSnapshot ws;
        ws.id = w.id;
        ws.active = w.active;
        ws.currentTask = w.currentTask;
        ws.busyMs = w.busyMs;
        ws.utilization = s.elapsedSeconds > 0
            ? std::min(100.0, (w.busyMs / (s.elapsedSeconds * 1000.0)) * 100.0)
            : 0.0;
        s.workers.push_back(ws);
        if (w.currentTask >= 0) ++s.activeWorkers;
    }
    return s;
}
