#pragma once

#include <wut.h>

#include <coreinit/ios.h>
#include <cstdint>

#define IopShell_AsyncCallback (0xfff1b7d8)
#define IopShell_ReadCallback  (0xfff1b9a0)
#define IPCKDriver_OpenAsync   ((IOSError(*)(uint32_t client_ram_pid, const char *device, uint32_t mode, uint32_t asyncCallback, void *context)) 0xfff0b9c8)
#define IPCKDriver_CloseAsync  ((IOSError(*)(uint32_t client_ram_pid, const uint32_t handle, uint32_t asyncCallback, void *context, uint32_t u1)) 0xfff0ba44)
#define WaitAsyncReply         ((IOSError(*)(void *, uint32_t, uint32_t)) 0xfff180dc)
#define IPCKDriver_IoctlAsync  ((IOSError(*)( \
        uint32_t clientProcessId,             \
        uint32_t loaderProcessId,             \
        uint32_t handle,                      \
        uint32_t request,                     \
        void *inBuf,                          \
        uint32_t inLen,                       \
        void *outBuf,                         \
        uint32_t outLen,                      \
        uint32_t asyncCallback,               \
        void *context)) 0xfff0bc5c)

struct AsyncContext {
    uint32_t u1;
    uint32_t u2;
    uint32_t u3;
};
WUT_CHECK_SIZE(AsyncContext, 0xc);

IOSError IPCKDriver_IOS_Open_Sync(uint32_t clientProcessId, const char *device_name, uint32_t mode);

IOSError IPCKDriver_IOS_Close_Sync(uint32_t clientProcessId, uint32_t handle, uint32_t u1);

IOSError IPCKDriver_IOS_Ioctl_Sync(uint32_t clientProcessId, uint32_t handle, uint32_t request, void *inBuf, uint32_t inLen, void *outBuf, uint32_t ouLen);
