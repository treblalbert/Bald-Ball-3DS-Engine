#pragma once

namespace tdse {

class Application;

// Owns platform startup, input polling, timing and shutdown.
int run(Application& application);

} // namespace tdse
