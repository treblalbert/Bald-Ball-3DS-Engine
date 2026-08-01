#include <three_ds_engine/core/Application.hpp>

namespace tdse {

void Application::requestExit() noexcept {
    running_ = false;
}

bool Application::isRunning() const noexcept {
    return running_;
}

} // namespace tdse
