// Stand-ins for symbols that only the native-renderer files define, so a build with SR_NATIVE=OFF (the Xenos
// GPU-emulator path) can link on every system.
// Behaviour: no native APT menu bridge, no costume texture tracking; --sr_costume still exists as an option.
#include <cstdint>
#include <string>
#include <rex/cvar.h>
#include <rex/hook.h>

REXCVAR_DEFINE_STRING(sr_costume, "default", "Superman Returns",
                      "Costume override (native renderer builds only; ignored in this build)");

namespace superman_returns::graphics::texture_mods {
uint32_t FilmSuitDecodes() { return 0; }
uint32_t GoldenAgeDecodes() { return 0; }
}  // namespace superman_returns::graphics::texture_mods

// Manifest midasm hook at PauseGame entry: false = the original PauseGame runs.
bool SrNativeGraphicsAptCall(PPCRegister&, PPCRegister&, PPCRegister&) { return false; }
