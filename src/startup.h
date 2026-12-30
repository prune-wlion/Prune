#pragma once

namespace prune {
// Verification uses a dedicated LocalAppData folder.
void enableFirstRunStartup(bool verify);
bool startupEnabled(bool verify);
bool setStartup(bool enabled,bool verify);
}
