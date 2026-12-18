#pragma once
// Motion smoothing (motion_smoothing.cpp): pictures drawn between the last two world steps.
#include <cstdint>

namespace superman_returns::motion {
// The diagnostic trace (SR_MOTION_TRACE=<file>): the camera the render step consumed (consumer object of 82777150)
// and the cape's cloth position after its render-side update (82301510). No effect without the trace.
void NoteCamera(uint8_t* base, uint32_t consumer);
void NoteCloth(uint8_t* base, uint32_t object, double render_time);
// A vehicle renderable (823103C8, r3) before its draw preparation: its matrix at +128.
void NoteVehicle(uint8_t* base, uint32_t object);
}  // namespace superman_returns::motion
