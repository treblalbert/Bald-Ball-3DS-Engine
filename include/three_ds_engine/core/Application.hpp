#pragma once

#include <chrono>

namespace tdse {

class Application {
public:
    virtual ~Application() = default;

    // Called once after the platform is ready. Return false to abort startup.
    virtual bool onCreate() { return true; }
    virtual void onUpdate(std::chrono::duration<float> deltaTime) = 0;
    virtual void onRender() = 0;
    virtual void onDestroy() {}

    void requestExit() noexcept;
    [[nodiscard]] bool isRunning() const noexcept;

private:
    bool running_{true};
};

} // namespace tdse
