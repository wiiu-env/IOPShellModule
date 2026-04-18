#include "aroma_shell_userland.h"
#include "iopshell/api.h"
#include "kernel.h"
#include "logger.h"
#include "version.h"

#include <coreinit/thread.h>
#include <kernel/kernel.h>
#include <mocha/mocha.h>
#include <wums.h>

#include <function_patcher/function_patching.h>

WUMS_MODULE_EXPORT_NAME("homebrew_iopshell");
WUMS_DEPENDS_ON(homebrew_kernel);
WUMS_DEPENDS_ON(homebrew_functionpatcher);

#define MODULE_VERSION "v0.1"

extern "C" void SC_0x51();

WUMS_INITIALIZE() {
    // For logging we always just use OSReport.
    MochaUtilsStatus res;
    if ((res = Mocha_InitLibrary()) != MOCHA_RESULT_SUCCESS) {
        DEBUG_FUNCTION_LINE_ERR("Mocha_InitLibrary() failed %d", res);
        return;
    }

    if (res = Mocha_StartIOPShellServer(); res != MOCHA_RESULT_SUCCESS) {
        DEBUG_FUNCTION_LINE_ERR("Mocha_StartIOPShellServer() failed %d (%s)", res, Mocha_GetStatusStr(res));
    }

    if (FunctionPatcher_InitLibrary() != FUNCTION_PATCHER_RESULT_SUCCESS) {
        OSFatal("homebrew_iopshell: FunctionPatcher_InitLibrary failed");
    }

    bool wasPatched;
    // We don't need to save the handles because we never restore them anyway.
    for (uint32_t i = 0; i < function_replacements_size; i++) {
        if (FunctionPatcher_AddFunctionPatch(&function_replacements[i], nullptr, &wasPatched) != FUNCTION_PATCHER_RESULT_SUCCESS || !wasPatched) {
            OSFatal("homebrew_iopshell: Failed to patch function");
        }
    }

    wasPatched = false;
    if (FunctionPatcher_AddFunctionPatch(&OSCancelThreadReplacement, nullptr, &wasPatched) != FUNCTION_PATCHER_RESULT_SUCCESS || !wasPatched) {
        OSFatal("homebrew_content_redirection: Failed to patch OSCancelThreadReplacement");
    }

    // Start iopshell on kernel
    KernelPatchSyscall(0x51, (uint32_t) &IopShellInitInternal);
    SC_0x51();

    // Start aroma shell
    KernelPatchSyscall(0x51, (uint32_t) &InitAromaShell);
    SC_0x51();
}

#define IopShell_UserCallback     (0x101C400 + 0x1926c)
#define IopShell_RegisterCallback ((void (*)(uint32_t, uint32_t, uint32_t, uint32_t))(0x101C400 + 0x19638))
#define IopShell_CreateThread     ((void (*)(void))(0x101C400 + 0x19504))

#define IopShellThread            ((OSThread *) 0x10096208)

WUMS_APPLICATION_STARTS() {
    OSReport("Running IOPShellModule " MODULE_VERSION MODULE_VERSION_EXTRA "\n");
    // An old version of the USBSerialLogging might already have started the thread.
    // Luckily for us the USBSerialLoggingModule will always be loaded before this module.
    // This module has an additional dependency of homebrew_functionpatcher, which means it gets loaded after USBSerialLoggingModule which only depends on the kernel.
    if (IopShellThread->tag == OS_THREAD_TAG && (IopShellThread->state & (OS_THREAD_STATE_RUNNING | OS_THREAD_STATE_WAITING | OS_THREAD_STATE_READY)) != 0) {
        DEBUG_FUNCTION_LINE_WARN("IOPShell already running");
    } else {
        DEBUG_FUNCTION_LINE("Register IopShell_UserCallback");
        IopShell_RegisterCallback(IopShell_UserCallback, 0x100978f8, 0x10097900, 0x10097c40);
        DEBUG_FUNCTION_LINE("IopShell create thread");
        IopShell_CreateThread();
    }
    StartAromaShellUserlandCommandReceiveThread();
}

WUMS_APPLICATION_ENDS() {
    StopAromaShellUserlandCommandReceiveThread();
}