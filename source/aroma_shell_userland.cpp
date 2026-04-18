#include "aroma_shell_userland.h"

#include "kernel.h"
#include "logger.h"
#include "shell_processing.h"

#include <coreinit/atomic.h>
#include <coreinit/cache.h>
#include <coreinit/interrupts.h>
#include <coreinit/thread.h>

#include <cstring>
#include <malloc.h>
#include <mutex>
#include <queue>

// allows for 3 items to be queued
#define QUEUE_CAPACITY 4
#define CMD_MAX_SIZE   0x200

#define THREAD_NAME    "IOShell Aroma Command Receiving Thread"

namespace {
    OSThread *sThread   = nullptr;
    void *sStack        = nullptr;
    bool sThreadRunning = false;

    // The Ring Buffer (Lock-Free Storage)
    char sAtomicQueueBuffer[QUEUE_CAPACITY][CMD_MAX_SIZE];
    volatile uint32_t sHead = 0;
    volatile uint32_t sTail = 0;

    OSAlarm sWatchdogAlarm;
} // namespace

void ProcessAromaShellCommand(std::string fullCommand) {
    if (fullCommand.empty()) return;

    std::vector mutableBuffer(fullCommand.begin(), fullCommand.end());
    mutableBuffer.push_back('\0');

    // finally call the function that actually process the shell command
    Shell_Process(mutableBuffer.data());
}

#define __OSTryLockScheduler   ((int (*)(void *))(0x101C400 + 0x023c68))
#define __OSUnlockScheduler    ((int (*)(void *))(0x101C400 + 0x206e0))
#define __OSResumeThreadNolock ((int (*)(void *, int))(0x101C400 + 0x226e4))

void AromaShellWakeUpReceiverThread();

void WatchdogAlarmCallback(OSAlarm *alarm, OSContext *context) {
    (void) alarm;
    (void) context;
    AromaShellWakeUpReceiverThread();
}

static int32_t iopshellAromaThreadEntry([[maybe_unused]] int argc, [[maybe_unused]] const char **argv) {
    // Normally this thread will sleed until a new command has been added.
    // However, this alarm will wake up the thread every second as a fallback
    OSCreateAlarm(&sWatchdogAlarm);
    OSSetPeriodicAlarm(&sWatchdogAlarm, OSGetTime(), OSSecondsToTicks(1), WatchdogAlarmCallback);

    while (sThreadRunning) {
        // Suspend until AromaShellWakeUpReceiverThread is called.
        OSSuspendThread(sThread);

        BOOL enabled = OSDisableInterrupts();
        // Process all items in the queue
        while (sHead != sTail) {
            OSRestoreInterrupts(enabled);

            const char *msg = sAtomicQueueBuffer[sTail];
            // We can finally properly process the command here!
            ProcessAromaShellCommand(msg);

            const uint32_t nextTail = (sTail + 1) % QUEUE_CAPACITY;
            OSSwapAtomic(&sTail, nextTail);

            enabled = OSDisableInterrupts();
        }

        OSRestoreInterrupts(enabled);
    }

    OSCancelAlarm(&sWatchdogAlarm);
    return 0;
}

void StopAromaShellUserlandCommandReceiveThread() {
    if (!sThreadRunning) return;
    sThreadRunning = false;
    OSMemoryBarrier();

    OSCancelAlarm(&sWatchdogAlarm);

    AromaShellWakeUpReceiverThread();

    OSResumeThread(sThread);
    OSJoinThread(sThread, nullptr);

    free(sStack);
    free(sThread);
    sThread = nullptr;
    sStack  = nullptr;
}

void StartAromaShellUserlandCommandReceiveThread() {
    if (sThreadRunning) {
        DEBUG_FUNCTION_LINE_ERR("Thread already running");
        return;
    }

    constexpr auto stackSize = 32 * 1024;
    sThread                  = static_cast<OSThread *>(memalign(8, sizeof(OSThread)));
    if (!sThread) {
        DEBUG_FUNCTION_LINE_ERR("Failed to allocate threadData");
        return;
    }
    sStack = static_cast<uint8_t *>(memalign(0x20, stackSize));
    if (!sStack) {
        free(sThread);
        DEBUG_FUNCTION_LINE_ERR("Failed to allocate threadData stack");
        return;
    }

    if (!OSCreateThread(sThread, &iopshellAromaThreadEntry, 0, nullptr, reinterpret_cast<void *>((uint32_t) sStack + stackSize), stackSize, 10, OS_THREAD_ATTRIB_AFFINITY_CPU1)) {
        free(sThread);
        free(sStack);
        sThreadRunning = false;
        DEBUG_FUNCTION_LINE_ERR("failed to create threadData");
        return;
    }

    sThreadRunning = true;
    OSMemoryBarrier();

    OSSetThreadName(sThread, THREAD_NAME);
    OSResumeThread(sThread);
}


/**
 * Transfer a command from a exception context (e.g. current thread is NULL) to a "normal" context
 * We can NOT use OSMutex or a OSMessageQueue here.
 */
void AddAromaShellCommandFromExceptionCallback(std::string_view command) {
    if (!command.starts_with("aroma ")) return;
    if (command.length() >= CMD_MAX_SIZE) return;

    const uint32_t currentHead = sHead;
    const uint32_t nextHead    = (currentHead + 1) % QUEUE_CAPACITY;

    // If full, we must drop it
    if (nextHead == sTail) {
        DEBUG_FUNCTION_LINE_WARN("Queue is full, we need to drop it");
        return;
    }

    char *target = sAtomicQueueBuffer[currentHead];
    std::memcpy(target, command.data(), command.length());
    target[command.length()] = '\0';

    // Commit write
    OSSwapAtomic(&sHead, nextHead);

    // Wake of the receiver thread.
    AromaShellWakeUpReceiverThread();
}

void AromaShellWakeUpReceiverThread() {
    if (!sThread) {
        return;
    }
    const bool enabled = OSDisableInterrupts();

    if (__OSTryLockScheduler(sThread)) {
        __OSResumeThreadNolock(sThread, sThread->suspendCounter);
        __OSUnlockScheduler(sThread);
    }
    OSRestoreInterrupts(enabled);
}

DECL_FUNCTION(void, OSCancelThread, OSThread *thread) {

    if (sThreadRunning && thread == sThread) {
        DEBUG_FUNCTION_LINE_INFO("Prevent calling OSCancelThread for \"%s\", instead stop it", THREAD_NAME);
        StopAromaShellUserlandCommandReceiveThread();
        return;
    }
    real_OSCancelThread(thread);
}

// clang-format off
function_replacement_data_t OSCancelThreadReplacement = REPLACE_FUNCTION(OSCancelThread, LIBRARY_COREINIT, OSCancelThread);
// clang-format on