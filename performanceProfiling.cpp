#include <sstream>
#include <cstdint>

#include <Windows.h>

#include "performanceProfiling.h"
#include "coffTimeDateStamp.h"
#include "gameSocket.h"
#include "sceneBegin_sceneEnd.h"

static const char* const perfSlotNames[PERF_SLOT_COUNT] = { "CWorld_Intersect", "original RenderWorld" };

struct PerfTotals {
    int64_t samples;
    int64_t total;
    int64_t worst;
};
static PerfTotals perfTotals[PERF_SLOT_COUNT] = {};

PerfScope::PerfScope(PerfSlot slot) : m_slot(slot) {
    QueryPerformanceCounter(&m_start);
}

PerfScope::~PerfScope() {
    LARGE_INTEGER end = {};
    QueryPerformanceCounter(&end);
    const int64_t delta = end.QuadPart - m_start.QuadPart;

    PerfTotals& totals = perfTotals[m_slot];
    totals.samples++;
    totals.total += delta;
    if (delta > totals.worst) {
        totals.worst = delta;
    }
}

void perfReset() {
    for (PerfTotals& totals : perfTotals) {
        totals = {};
    }
}

LARGE_INTEGER getPerformanceCounterFrequency() {
    static const LARGE_INTEGER frequency = [] {
        LARGE_INTEGER f = {};
        QueryPerformanceFrequency(&f);
        return f;
    }();
    return frequency;
}

static std::string timeString(int64_t ticks) {
    const int64_t frequency = getPerformanceCounterFrequency().QuadPart;
    std::stringstream ss;
    if (ticks >= frequency) {
        ss << ticks / frequency << "s";
    }
    else if (ticks * 1000 / frequency >= 10) {
        ss << ticks * 1000 / frequency << "ms";
    }
    else {
        ss << ticks * 1000000 / frequency << "us";
    }
    return ss.str();
}

std::string perfSummary() {
    std::stringstream ss;
    ss << "UnitXP_SP3 built at " << static_cast<uint32_t>(coffTimeDateStamp()) << std::endl;
    ss << "TCP quick ACK: " << gameSocket_isQuickACK() << std::endl;
    ss << "IP smaller MTU: " << gameSocket_hasSmallerMTU() << std::endl;
    ss << scene_debugText() << std::endl;
    for (int i = 0; i < PERF_SLOT_COUNT; ++i) {
        const PerfTotals& totals = perfTotals[i];
        if (totals.samples == 0) {
            continue;
        }

        ss << "=== Profiling: " << perfSlotNames[i] << " ===" << std::endl;
        ss << "samples: " << totals.samples << std::endl;
        ss << "worst: " << timeString(totals.worst) << std::endl;
        ss << "average: " << timeString(totals.total / totals.samples) << std::endl;
        ss << "total: " << timeString(totals.total) << std::endl;
    }

    return ss.str();
}
