#include "IPCKDriver.h"

#include <coreinit/ios.h>

#include <cstdint>
#include <cstring>

IOSError IPCKDriver_IOS_Open_Sync(const uint32_t clientProcessId, const char *device_name, const uint32_t mode) {
    AsyncContext context = {};
    char name[0x11]      = {};
    memcpy(name, device_name, 0x10);
    const auto error = IPCKDriver_OpenAsync(clientProcessId, name, mode, IopShell_AsyncCallback, &context);
    if (error < 0) {
        return error;
    }
    return WaitAsyncReply(&context, 20000000, 6);
}

IOSError IPCKDriver_IOS_Close_Sync(const uint32_t clientProcessId, const uint32_t handle, const uint32_t u1) {
    AsyncContext context = {};
    const auto error     = IPCKDriver_CloseAsync(clientProcessId, handle, IopShell_AsyncCallback, &context, u1);
    if (error < 0) {
        return error;
    }
    return WaitAsyncReply(&context, 35000000, 6);
}

IOSError IPCKDriver_IOS_Ioctl_Sync(const uint32_t clientProcessId, const uint32_t handle, const uint32_t request, void *inBuf, const uint32_t inLen, void *outBuf, const uint32_t ouLen) {
    AsyncContext context = {};
    const auto error     = IPCKDriver_IoctlAsync(clientProcessId, 0xFFFFFFFF, handle, request, inBuf, inLen, outBuf, ouLen, IopShell_AsyncCallback, &context);
    if (error < 0) {
        return error;
    }
    return WaitAsyncReply(&context, 20000000, 6);
}