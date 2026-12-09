// Frame-rate caps for the foreground and the background, ported from ClassicAPI's gx/MaxFps.cpp, which
// follows the 3.80.2 Classic client. For players who do not run ClassicAPI; with both loaded, both wait
// at the same point and the lower cap wins.
//
// Where to wait: at the head of ContextUpdateFrameTime 0x420f70, the tick's frame-time step, which runs
// before the frame pass (OnUpdate, the draw, Present). Its clock read then includes the wait, so the
// world and the interface advance by the real frame time, and the frame is drawn and shown right after
// the wait. Waiting before Present instead shows a frame up to one interval old. A synchronous load
// repaints the loading screen without a tick, so the cap does not slow loads down.
//
// The wait works in QPC ticks. A new cap sets the interval to freq / cap and the deadline to now +
// interval. Each frame, before the deadline it sleeps until the deadline and moves the deadline on by one
// interval, so the rate does not drift; otherwise the deadline becomes now + interval. A sleep of n ms is
// Sleep(n - 1) and a spin on QPC for the rest; timeBeginPeriod(1) makes the Sleep accurate.
//
// The foreground flag follows the client's activation event (category 2), which 1.12 sends for each
// WM_ACTIVATE. With no background cap there is no cap in the background, even when the foreground one
// is on, as in 3.80.2.

#pragma comment(lib, "winmm.lib")

#include <Windows.h>
#include <timeapi.h>

#include <cfloat>
#include <cstdint>

#include "FPScap.h"
#include "hooks.h"

int fpsCapForeground = 0;
int fpsCapBackground = 0;

static bool foreground = true;
static bool activateRegistered = false;

// The cap the interval was computed for, the interval and the deadline, in QPC ticks
static int currentCap = 0;
static int64_t interval = 0;
static int64_t deadline = 0;

static MMRESULT timerPrecisionSet = TIMERR_NOCANDO;

static int64_t qpc() {
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return v.QuadPart;
}

static int64_t frequency() {
    static const int64_t f = [] {
        LARGE_INTEGER v;
        QueryPerformanceFrequency(&v);
        return v.QuadPart;
    }();
    return f;
}

// Sleeps until the QPC reads until, waking a millisecond early and spinning the rest
static void sleepUntil(int64_t until) {
    const int64_t ms = (until - qpc()) * 1000 / frequency();
    if (ms > 1) {
        Sleep(static_cast<DWORD>(ms - 1));
    }
    while (qpc() < until) {
        YieldProcessor();
    }
}

static void wait() {
    const int cap = foreground ? fpsCapForeground : fpsCapBackground;
    if (cap != currentCap) {
        currentCap = cap;
        interval = cap > 0 ? frequency() / cap : 0;
        deadline = qpc() + interval;
    }
    if (interval == 0) {
        return;
    }

    const int64_t now = qpc();
    if (now < deadline) {
        sleepUntil(deadline);
        deadline += interval;
    }
    else {
        deadline = now + interval;
    }
}

// EventRegisterEx 0x41fca0: void __fastcall (uint32_t category, void* handler, void* argument, float priority),
// which registers on the calling thread's current context
typedef int(__fastcall* EVENTHANDLER)(const void* data, void* argument);
typedef void(__fastcall* EVENTREGISTEREX)(uint32_t category, EVENTHANDLER handler, void* argument, float priority);
static const auto p_eventRegisterEx = reinterpret_cast<EVENTREGISTEREX>(0x41fca0);

// OsGuiGetWindow 0x435c30: the game window for 0, the foreground window for 2
typedef HWND(__fastcall* OSGUIGETWINDOW)(int which);
static const auto p_osGuiGetWindow = reinterpret_cast<OSGUIGETWINDOW>(0x435c30);

// The payload is { uint32_t active; }, the low word of WM_ACTIVATE's wParam. Returns 1 so the dispatch
// goes on to the other handlers, ClassicAPI's among them.
static int __fastcall onActivate(const void* data, void* argument) {
    foreground = *static_cast<const uint32_t*>(data) != 0;
    return 1;
}

// ContextUpdateFrameTime 0x420f70: void __thiscall (EvtContext* this)
typedef void(__fastcall* CONTEXTUPDATEFRAMETIME)(void* context, void* edx);
static CONTEXTUPDATEFRAMETIME p_original_contextUpdateFrameTime = NULL;

static void __fastcall detoured_contextUpdateFrameTime(void* context, void* edx) {
    // A tick runs with its context as the thread's current one, so the handler joins the game's context.
    // The highest priority means no handler can stop the dispatch before this one runs.
    if (activateRegistered == false) {
        activateRegistered = true;
        p_eventRegisterEx(2, &onActivate, NULL, FLT_MAX);
        foreground = p_osGuiGetWindow(0) == p_osGuiGetWindow(2);
    }

    wait();
    p_original_contextUpdateFrameTime(context, edx);
}

static const HookRegistration hooks[] = {
    { "ContextUpdateFrameTime", 0x420f70, &detoured_contextUpdateFrameTime, &p_original_contextUpdateFrameTime },
};

void initFPScap() {
    timerPrecisionSet = timeBeginPeriod(1);
}

void endFPScap() {
    if (timerPrecisionSet == TIMERR_NOERROR) {
        timeEndPeriod(1);
    }
}
