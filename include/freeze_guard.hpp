#pragma once

namespace FreezeGuard {
// A native thread observes whether Unity has stopped updating during the
// gameplay-to-menu transition. It never calls Unity APIs.
void SetEnabled(bool enabled);
void Arm(int gameplaySessionId);
void Cancel(char const* source);
void Pulse();
} // namespace FreezeGuard
