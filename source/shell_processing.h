#ifndef SHELL_H
#define SHELL_H
#include <iopshell/defines.h>

#ifdef __cplusplus
extern "C" {
#endif

IOPShellModule_Error Shell_Process(char *commandLine);

#ifdef __cplusplus
}
#endif

#endif // SHELL_H