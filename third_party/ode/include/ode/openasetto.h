/* OpenAsetto's additions to ODE 0.13.1 — instruments, not behaviour
 * (third_party/ode/OPENASETTO_CHANGES.md). */

#ifndef _ODE_OPENASETTO_H_
#define _ODE_OPENASETTO_H_

#include <ode/common.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Called at the entry of dSolveLCP, before A and b are touched (both are
 * changed in place by the solve): the LCP of a step as the stepper built it.
 * NULL (the default) calls nothing. For tools/ode_oracle: the same A and b
 * fed to acs.exe's own solver. */
typedef void dOpenAsettoLcpHook(int n, int nskip, int nub, const dReal *A, const dReal *b,
                                const dReal *lo, const dReal *hi, const int *findex);
ODE_API void dOpenAsettoSetLcpHook(dOpenAsettoLcpHook *hook);

#ifdef __cplusplus
}
#endif

#endif
