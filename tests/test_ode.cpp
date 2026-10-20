// Our ODE build is configured as acs.exe's: the same dGetConfiguration
// string the original prints at startup (ksPhysicsCoreODE.md; log.txt:
// "ODE BUILD FLAGS: ..."), single precision.

#include "check.h"

#include <ode/ode.h>

#include <cstring>
#include <type_traits>

int main() {
    dInitODE2(0);
    dAllocateODEDataForThread(0xffffffffu);
    const char* expected =
        "ODE ODE_EXT_no_debug ODE_EXT_trimesh ODE_EXT_opcode ODE_OPC_16bit_indices ODE_OPC_new_collider "
        "ODE_EXT_mt_collisions ODE_EXT_threading ODE_single_precision";
    CHECK(std::strcmp(dGetConfiguration(), expected) == 0);
    CHECK((std::is_same_v<dReal, float>));
    // dSurfaceParameters as acs.pdb lays it out (0x3c bytes, bounce at 0x18).
    CHECK(sizeof(dSurfaceParameters) == 0x3c);
    CHECK(offsetof(dSurfaceParameters, bounce) == 0x18 && offsetof(dSurfaceParameters, slip2) == 0x38);
    dCloseODE();
    return CHECK_RESULT();
}
