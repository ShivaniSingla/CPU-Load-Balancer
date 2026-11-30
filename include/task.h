#pragma once
#include <QString>

enum class SchedulingPolicy { FCFS, RoundRobin, Priority };

struct Task {
    int id = 0;
    int priority = 1;              // 1 is highest priority
    int burstMs = 1000;
    int remainingMs = 1000;
    int arrivalMs = 0;             // relative to simulation start
    qint64 submittedAtMs = 0;      // steady-clock milliseconds
    qint64 firstStartedAtMs = -1;
    qint64 completedAtMs = -1;
    int assignedWorker = -1;
    bool completed = false;
};

inline QString policyName(SchedulingPolicy policy) {
    switch (policy) {
    case SchedulingPolicy::FCFS: return "FCFS";
    case SchedulingPolicy::RoundRobin: return "Round Robin";
    case SchedulingPolicy::Priority: return "Priority";
    }
    return "Unknown";
}
