#pragma once

// Isolated manual R3 or standalone step course: native process observes its
// own real writer lifecycle. External D2 command/attestation paths unchanged.
namespace PWGv3ManualR3 {
bool Requested();
bool StepCourseRequested();
bool IntegratedTerrainRequested();
void Install();
void Shutdown();
bool LegacySuppressionObserved();
}
