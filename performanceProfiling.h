#pragma once

#include <string>
#include <Windows.h>

// The code paths UnitXP times
enum PerfSlot {
    PERF_INTERSECT,
    PERF_RENDER_WORLD,
    PERF_SLOT_COUNT
};

// Times its scope into a slot: the sample count, the worst, the average and the total
class PerfScope {
public:
    explicit PerfScope(PerfSlot slot);
    ~PerfScope();
    PerfScope(const PerfScope&) = delete;
    PerfScope& operator=(const PerfScope&) = delete;

private:
    PerfSlot m_slot;
    LARGE_INTEGER m_start;
};

void perfReset();
LARGE_INTEGER getPerformanceCounterFrequency();
std::string perfSummary();
