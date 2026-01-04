#pragma once

#include <cstdint>

#include <coreinit/context.h>
#include <function_patcher/function_patching.h>

#include <wut.h>

struct ExceptionContext {
    WUT_UNKNOWN_BYTES(0x9C);
    uint32_t unk1;
    WUT_UNKNOWN_BYTES(0x128 - 0x9c - 0x04);
};
WUT_CHECK_OFFSET(ExceptionContext, 0x9C, unk1);
WUT_CHECK_SIZE(ExceptionContext, 0x128);

struct SysCallCallbackGpr {
    WUT_UNKNOWN_BYTES(0x20);
};
WUT_CHECK_SIZE(SysCallCallbackGpr, 0x20);

struct WUT_PACKED ExceptionInfo {
    WUT_UNKNOWN_BYTES(8);
    uint32_t UserStackPtr;
    uint32_t ExHandler;
    uint32_t msr;
    uint32_t Sprg0;
    uint32_t Dsisr;
    uint32_t Dar;
    WUT_UNKNOWN_BYTES(12);
    OSContext *CallbackContext;
};
WUT_CHECK_OFFSET(ExceptionInfo, 0x08, UserStackPtr);
WUT_CHECK_OFFSET(ExceptionInfo, 0x0C, ExHandler);
WUT_CHECK_OFFSET(ExceptionInfo, 0x10, msr);
WUT_CHECK_OFFSET(ExceptionInfo, 0x2c, CallbackContext);
WUT_CHECK_SIZE(ExceptionInfo, 0x30);

struct PostException {
    int ramOldUpidpid;
    int TargetUpid;
    void *pex_exit;
    uint32_t pex_callback;
    void *CurrentExceptionContext;
    OSContext *InterruptedContext; /* Created by retype action */
    uint32_t field6_0x18;          /* Created by retype action */
    uint32_t field7_0x1c;
    uint32_t field8_0x20;
    uint32_t field9_0x24;
};

struct CoreControl {
    char field0_0x0[64];
    uint32_t boot_stage;
    uint32_t CoreInitFunc;
    uint32_t CoreState;
    uint32_t field4_0x4c;
    uint32_t field5_0x50;
    uint32_t IsKernelPanic;
    OSContext *InterruptedContext;
    uint32_t CurrentFpuContext;
    uint32_t CurrentCoreControl;
    uint32_t SysCallTableAddress;
    uint32_t FastCallBaseAddress;
    uint32_t NonRecoverableExceptionHandlerTableAddress;
    uint32_t RecoverableExceptionHandlerTableAddress;
    uint16_t field14_0x74;
    uint16_t field15_0x76;
    uint32_t LoadPerfMonContext;
    uint32_t CurrentSysCallAddress;
    uint32_t CurrentSysCallCallback;
    uint32_t NonRecoverableExceptionContextAddress;
    uint32_t RecoverableExceptionContextAddress;
    uint32_t NormalSysCalls;
    uint32_t FpuExceptions;
    uint32_t DsiExceptions;
    uint32_t IciExceptions;
    uint32_t field25_0x9c;
    uint32_t Ps0;
    uint32_t Ps1;
    char cc_process_work[8]; /* Created by retype action */
    uint32_t field29_0xb0;
    uint32_t RamPid;
    uint32_t Upid;
    uint32_t Mem1Address;
    uint32_t InterceptedLoadContext;
    uint32_t cc_sint_enable_after_kernel_exit; /* Created by retype action */
    uint32_t cc_addr_config;
    struct SysCallCallbackGpr SysCallCallbackGpr;
    uint32_t cc_ea_data_begin;
    uint32_t cc_ea_data_end;
    WUT_UNKNOWN_BYTES(24);
    uint32_t WriteGatherDataOffset;
    ExceptionInfo kernelExit;
    uint32_t OverwriteGprOnExceptionExit;
    char ExceptionExitGpr[40];
    struct PostException post_exception;
    uint32_t field68_0x194;
    struct ExceptionContext RecoverableExceptionContext;
    char field70_0x2c0[24];
    struct ExceptionContext NonRecoverableExceptionContext;
};
WUT_CHECK_SIZE(CoreControl, 0x400);

#define KiGetCurrentCoreControl ((CoreControl * (*) ()) 0xfff09668)
#define KiGetExceptionContext   ((ExceptionContext * (*) ()) 0xfff0ee34)
#define CanHandleCallbackNow    ((uint32_t(*)(uint32_t rampod)) 0xfff0dfe0)
#define KiSetExExit             ((int (*)(uint32_t, uint32_t)) 0xfff02ff4)
#define KiSetPExCallback        ((void (*)(uint32_t, ExceptionContext *, OSContext *, uint32_t, uint32_t, uint32_t, uint32_t)) 0xfff0307c)
#define PExSetExitParams        ((void (*)(uint32_t callbackFunction, uint32_t stack_ptr, OSContext * callback_context, uint32_t sprg0, uint32_t dsisr, uint32_t dar, uint32_t param_7, uint32_t param_8, uint32_t param_9)) 0xfff03238)
#define KiReport                ((void (*)(const char *, ...)) 0xfff0ad0c)

#define k_memset                ((void (*)(uint32_t, uint32_t, uint32_t)) 0xfff09d60)
#define k_memcpy                ((void (*)(void *, void *, uint32_t)) 0xfff09e44)

enum IOPShellCommandEnum {
    IOPSHELL_COMMAND_REGISTER_SHELL          = 0x1,
    IOPSHELL_COMMAND_DEREGISTER_SHELL        = 0x2,
    IOPSHELL_COMMAND_INIT_RING_BUFFER        = 0x3,
    IOPSHELL_COMMAND_BROADCAST_MESSAGE       = 0x4, // input_buf is a string, input_len is the string length
    IOPSHELL_COMMAND_READ_MESSAGE_BLOCKING   = 0x5,
    IOPSHELL_COMMAND_DISABLE_FILTER_BY_SHELL = 0x6,
    IOPSHELL_COMMAND_ENABLE_FILTER_BY_SHELL  = 0x7,
    IOPSHELL_COMMAND_WAIT_FOR_STATE_CHANGE   = 0x8,
    IOPSHELL_COMMAND_INJECT_COMMAND          = 0x9, // input_buf is a string, input_len is the string length
};

struct IOPShellRequestRegisterShell {
    char name[0x10];
};
WUT_CHECK_OFFSET(IOPShellRequestRegisterShell, 0x0, name);
WUT_CHECK_SIZE(IOPShellRequestRegisterShell, 0x10);

struct IOPShellRequestDeregisterShell {
    char name[0x10];
};
WUT_CHECK_OFFSET(IOPShellRequestDeregisterShell, 0x0, name);
WUT_CHECK_SIZE(IOPShellRequestDeregisterShell, 0x10);

struct IOPShellRequestInitRingBuffer {
    uint32_t sizePerBuffer;
    uint32_t bufferCount;
};
WUT_CHECK_OFFSET(IOPShellRequestInitRingBuffer, 0x0, sizePerBuffer);
WUT_CHECK_OFFSET(IOPShellRequestInitRingBuffer, 0x4, bufferCount);
WUT_CHECK_SIZE(IOPShellRequestInitRingBuffer, 0x8);

struct IOPShellRequest {
    uint32_t result;

    union {
        IOPShellRequestRegisterShell registerShell;
        IOPShellRequestDeregisterShell deregisterShell;
        IOPShellRequestInitRingBuffer initRingBuffer;
    };
};
WUT_CHECK_OFFSET(IOPShellRequest, 0x00, result);
WUT_CHECK_OFFSET(IOPShellRequest, 0x04, registerShell);
WUT_CHECK_OFFSET(IOPShellRequest, 0x04, deregisterShell);
WUT_CHECK_OFFSET(IOPShellRequest, 0x04, initRingBuffer);
WUT_CHECK_SIZE(IOPShellRequest, 0x14);


struct IOPShellContextData {
    IOPShellRequest request;
    int shellHandle;
    uint32_t buffer_count;
    uint32_t buffer_size;
    WUT_ALIGNAS(0x40)
    char kernel_buffer[0x200];
    WUT_ALIGNAS(0x40)
    char user_buffer[0x201];
    WUT_ALIGNAS(8)
    OSContext context;
    WUT_ALIGNAS(0x40)
    char stack_buffer[0x1000];
};

extern IOPShellContextData gIOPShellContextData;

void IopShellInitInternal();
void InitAromaShell();

extern function_replacement_data_t function_replacements[] __attribute__((section(".data")));
extern uint32_t function_replacements_size __attribute__((section(".data")));