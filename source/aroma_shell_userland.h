#pragma once
#include <function_patcher/fpatching_defines.h>
#include <string>

#define AROMA_SHELL_QUEUE_CMD_STOP    0x40
#define AROMA_SHELL_QUEUE_CMD_COMMAND 0x42

void AddAromaShellCommandFromExceptionCallback(std::string_view command);

void StopAromaShellUserlandCommandReceiveThread();
void StartAromaShellUserlandCommandReceiveThread();

extern function_replacement_data_t OSCancelThreadReplacement;