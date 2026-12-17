/*
 * The two functions of the custom firmware's SystemCtrlForKernel library that the plugin uses:
 * one finds a firmware function by its library and number, the other sends the system calls
 * of a function to another one. ARK-4 (and PRO and ME before it) export them; they are
 * imported by the stubs in sysctrl.S.
 */
#ifndef CAL_SYSCTRL_H
#define CAL_SYSCTRL_H

#include <psptypes.h>

/* The address of the function `nid` that the module `mod_name` exports in its library
   `library`, or 0 when there is none. */
u32 sctrlHENFindFunction(const char *mod_name, const char *library, u32 nid);

/* From now on, every system call of the function at `addr` goes to `newaddr`. Calls from
   kernel code, which jump to the function directly, are not changed. */
void sctrlHENPatchSyscall(void *addr, void *newaddr);

#endif
