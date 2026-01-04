#pragma once
#include <cstdint>
#include <wut.h>


struct IOPShellCommandBufferNoSure {
    uint32_t rampid;
    OSContext *pex_osContext;
    uint32_t arg2;
    uint32_t arg3;
    uint32_t arg4;
};
WUT_CHECK_SIZE(IOPShellCommandBufferNoSure, 0x14);


#define KiGetCoreControl     ((CoreControl * (*) (uint32_t)) 0xfff09658)
#define KiEntryFromException ((int (*)()) 0xfff02fcc)


/*
#define SPR_UPIR                1007 // 0x3AF decoded from your hex

uint32_t Sched_DeliverIopShellImmediately(const int rampid) {
    uint32_t upir = 0;
    __asm__ volatile("mfspr %0, %1"
                     : "=r"(upir)
                     : "i"(SPR_UPIR));

    uint32_t uVar1           = 0;
    auto res                 = 1;
    CoreControl *coreControl = KiGetCoreControl(upir);
    if (ExceptionContext *exceptionContext = KiGetExceptionContext(); ((exceptionContext->unk1 & 0x8000) == 0) ||
                                                                      (uVar1 = KiEntryFromException(), uVar1 == 0)) {
        KiReport("Do magic?");
        *reinterpret_cast<uint32_t *>(0xFFFFFFE8) = 1;
        res                                       = 0;
        coreControl->cc_process_work[rampid]      = '\x01';
    }
    return res;
}*/