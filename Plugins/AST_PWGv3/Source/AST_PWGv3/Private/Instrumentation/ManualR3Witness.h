#pragma once

// Manual R3 only: the native process observes its own real writer lifecycle.
// The external private D2 command/attestation paths remain unchanged.
namespace PWGv3ManualR3 {
bool Requested();
void Install();
void Shutdown();
bool LegacySuppressionObserved();
}
