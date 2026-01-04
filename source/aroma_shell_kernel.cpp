#include "aroma_shell_kernel.h"

#include "aroma_shell_userland.h"
#include "logger.h"

#include <coreinit/atomic.h>
#include <coreinit/debug.h>
#include <coreinit/thread.h>
#include <cstring>

namespace {
    volatile uint32_t sScheduledIOPShellResponse = 0;

    uint32_t sCommandInProgress = 0;

#define __OSSetAndLoadContextDebugger ((void (*)(OSContext *))(0x101C400 + 0x8188))
#define __OSUpdateHeartBeat           ((void (*)(void))(0x101C400 + 0x153ac))

    /**
     * This callback will be called on PPC Userland but in the exception callback context. This means e.g. "thread" is NULL
     */
    void userland_callback(void *, OSContext *interruptedContext, OSContext *cbCurrentContext) {
        __OSSetCurrentUserContext(cbCurrentContext);

        if ((cbCurrentContext->state & OS_CONTEXT_STATE_OSCALLBACK) == 0) {
            OSFatal("IOPAromaShellCallback: Failed assertion: Context has not state OS_CONTEXT_STATE_OSCALLBACK");
        }
        if (cbCurrentContext == reinterpret_cast<OSContext *>(OSGetCurrentThread())) {
            OSFatal("IOPAromaShellCallback: Context mismatch");
        }
        if (cbCurrentContext == interruptedContext) {
            OSFatal("IOPAromaShellCallback: cbCurrentContext context == interruptedContext");
        }

        // Try to acquire the lock.
        // OSTestAndSetAtomic(ptr, 0) sets Bit 0 to 1 and returns the old value of Bit 0.
        // If it returns 0, the lock was free and we acquired it.
        if (!OSTestAndSetAtomic(&sCommandInProgress, 0)) {
            // Move the command buffer where it can be used by a proper thread.
            AddAromaShellCommandFromExceptionCallback(gIOPShellContextData.user_buffer);
            OSSwapAtomic(&sCommandInProgress, 0); // Unlock
        } else {
            DEBUG_FUNCTION_LINE_INFO("Command still in progress");
        }

        if ((cbCurrentContext->state & OS_CONTEXT_STATE_OSCALLBACK) == 0) {
            OSFatal("IOPAromaShellCallback: Unexpected context state: Expected OS_CONTEXT_STATE_OSCALLBACK");
            return;
        }

        cbCurrentContext->state &= ~OS_CONTEXT_STATE_OSCALLBACK;

        __OSSetAndLoadContextDebugger(interruptedContext);
    }

} // namespace

void IopShell_CustomUserPExCallback([[maybe_unused]] uint32_t param_1, uint32_t dsisr, uint32_t sprg0, uint32_t param_4,
                                    uint32_t param_5, uint32_t param_6)

{
    PExSetExitParams((uint32_t) userland_callback, ((uint32_t) gIOPShellContextData.stack_buffer) + sizeof(gIOPShellContextData.stack_buffer), &gIOPShellContextData.context, sprg0, dsisr, reinterpret_cast<uint32_t>(&gIOPShellContextData.context), param_4, param_5, param_6);
}


void sCallMessageReceivedCallback(uint32_t rampid) {
    KiSetExExit(rampid, 0);
    CoreControl *coreControl           = KiGetCurrentCoreControl();
    ExceptionContext *exceptionContext = KiGetExceptionContext();

    KiSetPExCallback(reinterpret_cast<uint32_t>(IopShell_CustomUserPExCallback), exceptionContext, coreControl->InterruptedContext,
                     0, 0,
                     0, 0);
}

/**
 * This callback will be call in PPC kernel context whenever a "aroma " command has been received.
**/
void AromaShellKernelReadCallback(int res, IOPShellContextData *context) {
    if (context == nullptr) {
        KiReport("IOPShellAroma ReadCallback: context was nullptr");
        return;
    }

    auto *context_data = static_cast<IOPShellContextData *>(context);
    if (res > 0 && res < static_cast<int>(sizeof(context_data->kernel_buffer))) {
        if (sScheduledIOPShellResponse == 0) {
            context_data->kernel_buffer[res] = 0x0;
            memcpy(context_data->user_buffer, context_data->kernel_buffer, res + 1);

            if (!CanHandleCallbackNow(0)) {
                // If we can't handle it now, mark it for futures processing
                sScheduledIOPShellResponse = 1;
            } else {
                sCallMessageReceivedCallback(0);
            }
        } else {
            KiReport("IOPShellAroma ReadCallback: Command still in progress\n");
        }
    }
}

#define SPR_UPIR 1007 // 0x3AF decoded from your hex
uint32_t IopShell_CustomNeedsInterruptService() {
    uint32_t upir;
    __asm__ volatile("mfspr %0, %1"
                     : "=r"(upir)
                     : "i"(SPR_UPIR));

    if (upir != 1) {
        return 0;
    }
    if (sScheduledIOPShellResponse) {
        KiReport("IopShell_CustomNeedsInterruptService return %d\n", sScheduledIOPShellResponse);
    }
    return sScheduledIOPShellResponse;
}

uint32_t custom_IopShell_ScheduleCompletions() {
    uint32_t upir;
    __asm__ volatile("mfspr %0, %1"
                     : "=r"(upir)
                     : "i"(SPR_UPIR));

    if (upir == 1 && sScheduledIOPShellResponse) {
        sCallMessageReceivedCallback(0);
        sScheduledIOPShellResponse = 0;
        return 1;
    }

    return 0;
}

DECL_FUNCTION(uint32_t, IopShell_NeedsInterruptService, uint32_t rampid) {
    //KiReport("real_IopShell_NeedsInterruptService: %p\n", real_IopShell_NeedsInterruptService);
    auto res       = real_IopShell_NeedsInterruptService(rampid);
    uint32_t other = 0;
    if (!res) {
        other = IopShell_CustomNeedsInterruptService();
    }

    return res || other;
}

DECL_FUNCTION(uint32_t, IopShell_ScheduleCompletions) {
    const auto res = real_IopShell_ScheduleCompletions();

    uint32_t other = 0;
    if (!res) {
        other = custom_IopShell_ScheduleCompletions();
    }

    return res || other;
}

// clang-format off
function_replacement_data_t function_replacements[] __attribute__((section(".data"))) = {
    REPLACE_FUNCTION_VIA_ADDRESS(IopShell_NeedsInterruptService,                    0xfff1c0e4, 0xfff1c0e4),
    REPLACE_FUNCTION_VIA_ADDRESS(IopShell_ScheduleCompletions,                    0xfff1c0fc, 0xfff1c0fc),
};
// clang-format on

uint32_t function_replacements_size __attribute__((section(".data"))) = sizeof(function_replacements) / sizeof(function_replacement_data_t);
