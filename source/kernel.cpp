#include "kernel.h"

#include "logger.h"

#include <coreinit/ios.h>
#include <coreinit/thread.h>
#include <cstring>

#include <kernel/kernel.h>

#include "IPCKDriver.h"
#include "aroma_shell_kernel.h"

IOPShellContextData gIOPShellContextData = {};

#pragma GCC push_options
#pragma GCC optimize("O0")

namespace {
    /**
     * This is a wrapper callback that will be executed on ppc kernel context
    **/
    void AromaShellReadCallback(int res, void *context) {
        if (context == nullptr) {
            KiReport("IOPShellAroma ReadCallback: context was nullptr");
            return;
        }

        auto *context_data = static_cast<IOPShellContextData *>(context);
        AromaShellKernelReadCallback(res, context_data);
        IPCKDriver_IoctlAsync(0, 0xFFFFFFFF, context_data->shellHandle, IOPSHELL_COMMAND_READ_MESSAGE_BLOCKING, nullptr, 0, context_data->kernel_buffer, sizeof(context_data->kernel_buffer), (uint32_t) AromaShellReadCallback, context_data);
    }
} // namespace

void initContextData(IOPShellContextData &context_data) {
    context_data              = {};
    context_data.buffer_count = 5;
    context_data.buffer_size  = sizeof(context_data.kernel_buffer);
}

void InitAromaShell() {
    initContextData(gIOPShellContextData);

    gIOPShellContextData.shellHandle = IPCKDriver_IOS_Open_Sync(0, "/dev/iopsh", 5);
    if (gIOPShellContextData.shellHandle < 0) {
        KiReport("InitAromaShell: IPCKDriver_IOS_Open_Sync failed\n");
        return;
    }
    gIOPShellContextData.request                              = {};
    gIOPShellContextData.request.initRingBuffer.bufferCount   = 5;
    gIOPShellContextData.request.initRingBuffer.sizePerBuffer = 0x1040;

    auto result = IPCKDriver_IOS_Ioctl_Sync(0, gIOPShellContextData.shellHandle, IOPSHELL_COMMAND_INIT_RING_BUFFER, &gIOPShellContextData.request, 0x14, &gIOPShellContextData.request.result, sizeof(gIOPShellContextData.request.result));
    if (static_cast<int>(result) < 0) {
        KiReport("InitAromaShell: IPCKDriver_IOS_Ioctl_Sync IOPSHELL_COMMAND_INIT_RING_BUFFER \n");
        IPCKDriver_IOS_Close_Sync(0, gIOPShellContextData.shellHandle, 0);
        return;
    }
    gIOPShellContextData.request               = {};
    gIOPShellContextData.request.registerShell = {.name = "aroma"};

    result = IPCKDriver_IOS_Ioctl_Sync(0, gIOPShellContextData.shellHandle, IOPSHELL_COMMAND_REGISTER_SHELL, &gIOPShellContextData.request, sizeof(gIOPShellContextData.request), &gIOPShellContextData.request.result, sizeof(gIOPShellContextData.request.result));
    if (static_cast<int>(result) < 0) {
        KiReport("InitAromaShell: IPCKDriver_IOS_Ioctl_Sync IOPSHELL_COMMAND_REGISTER_SHELL failed\n");
        IPCKDriver_IOS_Close_Sync(0, gIOPShellContextData.shellHandle, 0);
        return;
    }

    memset(gIOPShellContextData.kernel_buffer, 0, sizeof(gIOPShellContextData.kernel_buffer));
    result = IPCKDriver_IoctlAsync(0, 0xFFFFFFFF, gIOPShellContextData.shellHandle, IOPSHELL_COMMAND_READ_MESSAGE_BLOCKING, nullptr, 0, gIOPShellContextData.kernel_buffer, sizeof(gIOPShellContextData.kernel_buffer), (uint32_t) AromaShellReadCallback, &gIOPShellContextData);
    if (static_cast<int>(result) < 0) {
        KiReport("InitAromaShell: IPCKDriver_IoctlAsync IOPSHELL_COMMAND_READ_MESSAGE_BLOCKING failed\n");
        IPCKDriver_IOS_Close_Sync(0, gIOPShellContextData.shellHandle, 0);
        return;
    }
    KiReport("InitAromaShell done\n");
}

AsyncContext sReadCallbackAsyncContext = {};

void IopShellInitInternal() {
    register int r13 asm("r13");

    auto handle = IPCKDriver_IOS_Open_Sync(0, "/dev/iopsh", 5);
    if (static_cast<int>(handle) < 0) {
        KiReport("IopShellInitInternal: IPCKDriver_IOS_Open_Sync failed\n");
        return;
    }

    IOPShellRequest request              = {};
    request                              = {};
    request.initRingBuffer.bufferCount   = 5;
    request.initRingBuffer.sizePerBuffer = 0x1040;
    auto result                          = IPCKDriver_IOS_Ioctl_Sync(0, handle, IOPSHELL_COMMAND_INIT_RING_BUFFER, &request, 0x14, &request.result, sizeof(request.result));
    if (static_cast<int>(result) < 0) {
        KiReport("IopShellInitInternal: IPCKDriver_IOS_Open_Sync failed\n");
        IPCKDriver_IOS_Close_Sync(0, handle, 0);
        return;
    }

    request               = {};
    request.registerShell = {.name = "cos"};
    result                = IPCKDriver_IOS_Ioctl_Sync(0, handle, IOPSHELL_COMMAND_REGISTER_SHELL, &request, sizeof(request), &request.result, sizeof(request.result));

    if (static_cast<int>(result) < 0) {
        if (result == IOS_ERROR_EXISTS) {
            KiReport("IopShellInitInternal: IOPShell is already registered\n");
        } else {
            KiReport("IopShellInitInternal: IPCKDriver_IOS_Ioctl_Sync IOPSHELL_COMMAND_INIT_RING_BUFFER \n");
        }
        IPCKDriver_IOS_Close_Sync(0, handle, 0);
        return;
    }

    // Set handle
    *reinterpret_cast<uint32_t *>(r13 + -0x6d84) = handle;

    *reinterpret_cast<uint32_t *>(r13 + 0x450) = 0;
    *reinterpret_cast<uint32_t *>(r13 + 0x454) = 0;
    *reinterpret_cast<uint32_t *>(r13 + 0x458) = 0xffffffe3;
    k_memset((r13 - 0x1180), 0, 0x1040);
    result = IPCKDriver_IoctlAsync(0, 0xFFFFFFFF, handle, 5, nullptr, 0, (void *) (r13 - 0x1180), 0x1040, IopShell_ReadCallback, (void *) (r13 + 0x450));
    if (static_cast<int>(result) < 0) {
        KiReport("IopShellInitInternal: IPCKDriver_IoctlAsync IOPSHELL_COMMAND_READ_MESSAGE_BLOCKING failed\n");
        IPCKDriver_IOS_Close_Sync(0, handle, 0);
        return;
    }

    KiReport("new IopShellInit was successful\n");
}

#pragma GCC pop_options