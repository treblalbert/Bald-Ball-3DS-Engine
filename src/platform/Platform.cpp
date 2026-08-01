#include <three_ds_engine/core/Application.hpp>
#include <three_ds_engine/platform/Platform.hpp>

#include <chrono>

#if defined(__3DS__)
#include <3ds.h>

#include <cstdio>
#endif

namespace tdse {

int run(Application& application) {
#if defined(__3DS__)
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, nullptr);
    std::puts("ThreeDSEngine");
    std::puts("Press START to exit.");
#endif

    if (!application.onCreate()) {
#if defined(__3DS__)
        gfxExit();
#endif
        return 1;
    }

    auto previous = std::chrono::steady_clock::now();

#if defined(__3DS__)
    while (aptMainLoop() && application.isRunning()) {
        hidScanInput();
        if ((hidKeysDown() & KEY_START) != 0) {
            application.requestExit();
        }

        const auto now = std::chrono::steady_clock::now();
        const auto delta = std::chrono::duration<float>(now - previous);
        previous = now;
        application.onUpdate(delta);
        application.onRender();
    }
#else
    // A single host frame enables fast iteration and deterministic tests.
    const auto now = std::chrono::steady_clock::now();
    application.onUpdate(std::chrono::duration<float>(now - previous));
    application.onRender();
#endif

    application.onDestroy();
#if defined(__3DS__)
    gfxExit();
#endif
    return 0;
}

} // namespace tdse
