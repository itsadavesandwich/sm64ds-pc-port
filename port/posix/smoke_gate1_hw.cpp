// GATE 1 ON THE POSIX HOST.
#include <stddef.h>

// THE ROM'S SLOT NUMBERS, CHECKED ON THIS HOST'S REAL VTABLE. The ROM's
// dispatchers call fader virtuals by index (func_02018efc calls slot 2 for
// AdvanceFade). On the Itanium ABI the destructor takes slots 0 and 1, as it
// does in the ROM, so the next three must be these. tests/smoke.cpp compares the
// object's vtable against the addresses returned here. They are taken in this
// TU because it does not see the class declarations: the flat names below ARE
// the members' symbols on this ABI, which a TU that also declares the members
// could not spell without a clash.
extern "C" void _ZN15dFdBrightness_c11AdvanceFadeEv();
extern "C" void _ZN15dFdBrightness_c15SetBackwardTimeEjj();
extern "C" void _ZN15dFdBrightness_c14SetForwardTimeEjj();
extern "C" const void *sm64ds_gate1_fader_slot(int slot) {
    switch (slot) {
    case 2: return reinterpret_cast<const void *>(&_ZN15dFdBrightness_c11AdvanceFadeEv);
    case 3: return reinterpret_cast<const void *>(&_ZN15dFdBrightness_c15SetBackwardTimeEjj);
    case 4: return reinterpret_cast<const void *>(&_ZN15dFdBrightness_c14SetForwardTimeEjj);
    default: return nullptr;
    }
}
