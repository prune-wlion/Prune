#pragma once

namespace prune {
// The --verify process uses a dedicated LocalAppData folder for both calls.
bool startupEnabled(bool verify);
bool setStartup(bool enabled,bool verify);
}
