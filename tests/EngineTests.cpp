#include <three_ds_engine/core/Application.hpp>

#include <cassert>

int main() {
    tdse::Application* unused = nullptr;
    (void)unused;

    class TestApplication final : public tdse::Application {
        void onUpdate(std::chrono::duration<float>) override {}
        void onRender() override {}
    } application;

    assert(application.isRunning());
    application.requestExit();
    assert(!application.isRunning());
}
