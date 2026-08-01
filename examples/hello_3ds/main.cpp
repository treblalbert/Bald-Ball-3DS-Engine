#include <three_ds_engine/core/Application.hpp>
#include <three_ds_engine/core/Logger.hpp>
#include <three_ds_engine/platform/Platform.hpp>

#if defined(__3DS__)
#include <3ds.h>
#include <citro3d.h>

#include "terrain_vshader_shbin.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>
#endif

class BaldBaller3D final : public tdse::Application {
public:
    bool onCreate() override {
        tdse::log(tdse::LogLevel::info, "BaldBaller3D prototype v0.1");
#if defined(__3DS__)
        return initialize3ds();
#else
        return true;
#endif
    }

    void onUpdate(std::chrono::duration<float> delta) override {
#if defined(__3DS__)
        update3ds(delta.count());
#else
        (void)delta;
#endif
    }

    void onRender() override {
#if defined(__3DS__)
        render3ds();
#endif
    }

    void onDestroy() override {
#if defined(__3DS__)
        shutdown3ds();
#endif
    }

#if defined(__3DS__)
private:
    struct Platform {
        float x;
        float y;
        float width;
        float height;
    };

    struct Vertex {
        float x;
        float y;
        float z;
        float r;
        float g;
        float b;
        float a;
    };

    struct Color {
        float r;
        float g;
        float b;
    };

    struct Bitmap {
        int width = 0;
        int height = 0;
        std::vector<Color> pixels;
    };

    static constexpr int platformCount = 12;
    static constexpr int platformVertexCount = 36;
    static constexpr int sphereLatSegments = 8;
    static constexpr int sphereLonSegments = 12;
    static constexpr int sphereVertexCount = sphereLatSegments * sphereLonSegments * 6;
    static constexpr int maxVertices = 20000;
    static constexpr float screenWidth = 400.0f;
    static constexpr float screenHeight = 240.0f;
    static constexpr float ballRadius = 13.0f;
    static constexpr float laneDepth = 32.0f;
    static constexpr float gravity = 720.0f;
    static constexpr float rollAcceleration = 420.0f;
    static constexpr float maxRollSpeed = 185.0f;
    static constexpr float groundFriction = 1.45f;
    static constexpr float inputBrake = 3.6f;
    static constexpr float jumpImpulse = -345.0f;
    static constexpr float minJumpImpulse = -155.0f;
    static constexpr float maxJumpChargeSeconds = 0.65f;
    static constexpr u32 clearColor = 0x5BB1ECFF;
    static constexpr float pi = 3.14159265f;

    static constexpr u32 displayTransferFlags =
        GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |
        GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);

    C3D_RenderTarget* topTarget_ = nullptr;
    DVLB_s* shaderDvlb_ = nullptr;
    shaderProgram_s shaderProgram_{};
    Vertex* vertices_ = nullptr;
    Platform platforms_[platformCount]{};
    Bitmap skyTexture_{};
    Bitmap cloudTexture_{};
    Bitmap grassTexture_{};
    Bitmap groundTexture_{};
    int vertexCount_ = 0;
    int mvpLocation_ = -1;
    float ballX_ = 80.0f;
    float ballY_ = 195.0f;
    float velocityX_ = 0.0f;
    float velocityY_ = 0.0f;
    float rollAngle_ = 0.0f;
    float jumpChargeSeconds_ = 0.0f;
    float facing_ = 1.0f;
    float runCycle_ = 0.0f;
    float cameraY_ = 0.0f;
    float highestPlatformY_ = 208.0f;
    u32 platformSeed_ = 0xB411BA11;
    bool jumpCharging_ = false;
    bool grounded_ = false;
    bool romfsReady_ = false;

    bool initialize3ds() {
        romfsReady_ = R_SUCCEEDED(romfsInit());
        if (!romfsReady_) {
            std::puts("RomFS init failed.");
        }

        loadBitmap("romfs:/Sky.bmp", skyTexture_);
        loadBitmap("romfs:/Cloud.bmp", cloudTexture_);
        loadBitmap("romfs:/Grass.bmp", grassTexture_);
        loadBitmap("romfs:/Ground.bmp", groundTexture_);

        C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
        topTarget_ = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
        C3D_RenderTargetSetOutput(topTarget_, GFX_TOP, GFX_LEFT, displayTransferFlags);

        shaderDvlb_ = DVLB_ParseFile(reinterpret_cast<u32*>(const_cast<u8*>(terrain_vshader_shbin)), terrain_vshader_shbin_size);
        if (shaderDvlb_ == nullptr) {
            std::puts("Shader load failed.");
            return false;
        }

        shaderProgramInit(&shaderProgram_);
        shaderProgramSetVsh(&shaderProgram_, &shaderDvlb_->DVLE[0]);
        C3D_BindProgram(&shaderProgram_);
        mvpLocation_ = shaderInstanceGetUniformLocation(shaderProgram_.vertexShader, "mvp");

        C3D_AttrInfo* attrInfo = C3D_GetAttrInfo();
        AttrInfo_Init(attrInfo);
        AttrInfo_AddLoader(attrInfo, 0, GPU_FLOAT, 3);
        AttrInfo_AddLoader(attrInfo, 1, GPU_FLOAT, 4);

        vertices_ = static_cast<Vertex*>(linearAlloc(sizeof(Vertex) * maxVertices));
        if (vertices_ == nullptr) {
            std::puts("Mesh allocation failed.");
            return false;
        }

        C3D_BufInfo* bufInfo = C3D_GetBufInfo();
        BufInfo_Init(bufInfo);
        BufInfo_Add(bufInfo, vertices_, sizeof(Vertex), 2, 0x10);

        C3D_TexEnv* env = C3D_GetTexEnv(0);
        C3D_TexEnvInit(env);
        C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);

        resetLevel();
        drawControls();
        return true;
    }

    void update3ds(float deltaSeconds) {
        const float dt = std::clamp(deltaSeconds, 0.0f, 1.0f / 30.0f);
        circlePosition circle{};
        hidCircleRead(&circle);

        const u32 held = hidKeysHeld();
        const u32 down = hidKeysDown();
        const u32 up = hidKeysUp();

        float input = static_cast<float>(circle.dx) / 156.0f;
        if ((held & KEY_DLEFT) != 0) {
            input -= 1.0f;
        }
        if ((held & KEY_DRIGHT) != 0) {
            input += 1.0f;
        }
        input = std::clamp(input, -1.0f, 1.0f);

        if (std::abs(input) > 0.15f) {
            facing_ = input > 0.0f ? 1.0f : -1.0f;
        } else if (std::abs(velocityX_) > 20.0f) {
            facing_ = velocityX_ > 0.0f ? 1.0f : -1.0f;
        }

        if (grounded_) {
            velocityX_ += input * rollAcceleration * dt;
            velocityX_ = std::clamp(velocityX_, -maxRollSpeed, maxRollSpeed);

            float friction = groundFriction;
            if ((input > 0.1f && velocityX_ < -5.0f) || (input < -0.1f && velocityX_ > 5.0f)) {
                friction += inputBrake;
            }
            velocityX_ -= velocityX_ * std::min(friction * dt, 1.0f);
        }

        const bool running = grounded_ && std::abs(input) > 0.15f && !jumpCharging_;
        if (running) {
            runCycle_ += (4.0f + std::abs(velocityX_) * 0.045f) * dt;
        }

        const bool jumpHeld = (held & (KEY_A | KEY_B)) != 0;
        const bool jumpPressed = (down & (KEY_A | KEY_B)) != 0;
        const bool jumpReleased = (up & (KEY_A | KEY_B)) != 0;

        if (grounded_ && jumpPressed) {
            jumpCharging_ = true;
            jumpChargeSeconds_ = 0.0f;
        }

        if (grounded_ && jumpCharging_ && jumpHeld) {
            jumpChargeSeconds_ = std::min(jumpChargeSeconds_ + dt, maxJumpChargeSeconds);
            velocityX_ -= velocityX_ * std::min(2.6f * dt, 1.0f);
        }

        if (grounded_ && jumpCharging_ && jumpReleased) {
            const float charge = jumpChargeRatio();
            velocityY_ = minJumpImpulse + (jumpImpulse - minJumpImpulse) * charge;
            jumpCharging_ = false;
            jumpChargeSeconds_ = 0.0f;
            grounded_ = false;
        }

        velocityY_ += gravity * dt;

        const float previousY = ballY_;
        ballX_ += velocityX_ * dt;
        ballY_ += velocityY_ * dt;
        grounded_ = false;

        resolvePlatformCollisions(previousY);
        updateCameraAndPlatforms();

        if (ballY_ - cameraY_ > screenHeight + ballRadius) {
            respawn();
        }

        ballX_ = std::clamp(ballX_, ballRadius, screenWidth - ballRadius - 18.0f);
        rollAngle_ += (velocityX_ * dt) / ballRadius;
    }

    void render3ds() {
        rebuildSceneMesh();

        C3D_Mtx projection{};
        Mtx_OrthoTilt(&projection, 0.0f, 400.0f, 240.0f, 0.0f, -128.0f, 128.0f, true);

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C3D_RenderTargetClear(topTarget_, C3D_CLEAR_ALL, clearColor, 0);
        C3D_FrameDrawOn(topTarget_);
        C3D_BindProgram(&shaderProgram_);
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, mvpLocation_, &projection);
        C3D_DrawArrays(GPU_TRIANGLES, 0, vertexCount_);
        C3D_FrameEnd(0);
    }

    void shutdown3ds() {
        if (vertices_ != nullptr) {
            linearFree(vertices_);
            vertices_ = nullptr;
        }

        shaderProgramFree(&shaderProgram_);
        if (shaderDvlb_ != nullptr) {
            DVLB_Free(shaderDvlb_);
            shaderDvlb_ = nullptr;
        }
        C3D_Fini();
        if (romfsReady_) {
            romfsExit();
            romfsReady_ = false;
        }
    }

    bool loadBitmap(const char* path, Bitmap& bitmap) {
        FILE* file = std::fopen(path, "rb");
        if (file == nullptr) {
            std::printf("Missing texture: %s\n", path);
            return false;
        }

        uint8_t header[54]{};
        if (std::fread(header, 1, sizeof(header), file) != sizeof(header) || header[0] != 'B' || header[1] != 'M') {
            std::fclose(file);
            return false;
        }

        const int pixelOffset = readInt32(header + 10);
        const int width = readInt32(header + 18);
        const int height = readInt32(header + 22);
        const uint16_t bpp = readUInt16(header + 28);
        if (width <= 0 || height == 0 || bpp != 24) {
            std::fclose(file);
            return false;
        }

        const int absHeight = height < 0 ? -height : height;
        const int rowStride = ((width * 3 + 3) / 4) * 4;
        std::vector<uint8_t> row(static_cast<size_t>(rowStride));
        bitmap.width = width;
        bitmap.height = absHeight;
        bitmap.pixels.assign(static_cast<size_t>(width * absHeight), Color{1.0f, 1.0f, 1.0f});

        std::fseek(file, pixelOffset, SEEK_SET);
        for (int rowIndex = 0; rowIndex < absHeight; ++rowIndex) {
            if (std::fread(row.data(), 1, row.size(), file) != row.size()) {
                break;
            }

            const int dstY = height > 0 ? absHeight - 1 - rowIndex : rowIndex;
            for (int x = 0; x < width; ++x) {
                const uint8_t b = row[static_cast<size_t>(x * 3 + 0)];
                const uint8_t g = row[static_cast<size_t>(x * 3 + 1)];
                const uint8_t r = row[static_cast<size_t>(x * 3 + 2)];
                bitmap.pixels[static_cast<size_t>(dstY * width + x)] = Color{
                    static_cast<float>(r) / 255.0f,
                    static_cast<float>(g) / 255.0f,
                    static_cast<float>(b) / 255.0f,
                };
            }
        }

        std::fclose(file);
        return true;
    }

    static int readInt32(const uint8_t* p) {
        return static_cast<int>(p[0]) |
            (static_cast<int>(p[1]) << 8) |
            (static_cast<int>(p[2]) << 16) |
            (static_cast<int>(p[3]) << 24);
    }

    static uint16_t readUInt16(const uint8_t* p) {
        return static_cast<uint16_t>(p[0] | (p[1] << 8));
    }

    void resolvePlatformCollisions(float previousY) {
        const float previousBottom = previousY + ballRadius;
        const float currentBottom = ballY_ + ballRadius;

        for (const Platform& platform : platforms_) {
            const bool insideX =
                ballX_ + ballRadius > platform.x &&
                ballX_ - ballRadius < platform.x + platform.width;
            const bool crossedTop =
                previousBottom <= platform.y &&
                currentBottom >= platform.y;

            if (insideX && crossedTop && velocityY_ >= 0.0f) {
                ballY_ = platform.y - ballRadius;
                velocityY_ = 0.0f;
                grounded_ = true;
                return;
            }
        }
    }

    void respawn() {
        ballX_ = 80.0f;
        ballY_ = 195.0f;
        velocityX_ = 0.0f;
        velocityY_ = 0.0f;
        rollAngle_ = 0.0f;
        runCycle_ = 0.0f;
        jumpChargeSeconds_ = 0.0f;
        jumpCharging_ = false;
        grounded_ = false;
        resetLevel();
    }

    void resetLevel() {
        platformSeed_ = 0xB411BA11;
        cameraY_ = 0.0f;
        highestPlatformY_ = 208.0f;
        platforms_[0] = Platform{-40.0f, 208.0f, 480.0f, 24.0f};

        float nextY = 164.0f;
        for (int i = 1; i < platformCount; ++i) {
            platforms_[i] = makePlatform(nextY, i);
            highestPlatformY_ = std::min(highestPlatformY_, nextY);
            nextY -= 34.0f + randomUnit() * 22.0f;
        }
    }

    void updateCameraAndPlatforms() {
        cameraY_ = std::min(cameraY_, ballY_ - 118.0f);

        for (int i = 0; i < platformCount; ++i) {
            if (platforms_[i].y - cameraY_ > 286.0f) {
                const float newY = highestPlatformY_ - (34.0f + randomUnit() * 24.0f);
                platforms_[i] = makePlatform(newY, i);
                highestPlatformY_ = newY;
            }
        }
    }

    float randomUnit() {
        platformSeed_ = platformSeed_ * 1664525U + 1013904223U;
        return static_cast<float>((platformSeed_ >> 8U) & 0xFFFFU) / 65535.0f;
    }

    Platform makePlatform(float y, int index) {
        const float width = index == 0 ? 480.0f : 76.0f + randomUnit() * 64.0f;
        const float x = index == 0 ? -40.0f : 26.0f + randomUnit() * (screenWidth - width - 52.0f);
        const float height = index == 0 ? 24.0f : 16.0f;
        return Platform{x, y, width, height};
    }

    Vertex makeVertex(float worldX, float worldY, float worldZ, float r, float g, float b, float cameraX, float a = 1.0f) const {
        return Vertex{
            worldX - cameraX + worldZ * 0.35f,
            worldY - cameraY_ - worldZ * 0.18f,
            worldZ,
            r,
            g,
            b,
            a,
        };
    }

    Vertex makeScreenVertex(float x, float y, float z, Color color, float alpha = 1.0f) const {
        return Vertex{x, y, z, color.r, color.g, color.b, alpha};
    }

    Color sampleBitmap(const Bitmap& bitmap, float u, float v, bool repeat) const {
        if (bitmap.width <= 0 || bitmap.height <= 0 || bitmap.pixels.empty()) {
            return Color{1.0f, 1.0f, 1.0f};
        }

        if (repeat) {
            u -= std::floor(u);
            v -= std::floor(v);
        } else {
            u = std::clamp(u, 0.0f, 1.0f);
            v = std::clamp(v, 0.0f, 1.0f);
        }

        const int x = std::clamp(static_cast<int>(u * static_cast<float>(bitmap.width - 1)), 0, bitmap.width - 1);
        const int y = std::clamp(static_cast<int>(v * static_cast<float>(bitmap.height - 1)), 0, bitmap.height - 1);
        return bitmap.pixels[static_cast<size_t>(y * bitmap.width + x)];
    }

    void pushScreenTexturedQuad(float x, float y, float w, float h, float z, const Bitmap& bitmap, float u0, float v0, float u1, float v1, float alpha = 1.0f, bool repeat = false) {
        constexpr int columns = 4;
        constexpr int rows = 3;
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < columns; ++column) {
                const float sx0 = static_cast<float>(column) / columns;
                const float sx1 = static_cast<float>(column + 1) / columns;
                const float sy0 = static_cast<float>(row) / rows;
                const float sy1 = static_cast<float>(row + 1) / rows;
                pushQuad(
                    makeScreenVertex(x + w * sx0, y + h * sy0, z, sampleBitmap(bitmap, u0 + (u1 - u0) * sx0, v0 + (v1 - v0) * sy0, repeat), alpha),
                    makeScreenVertex(x + w * sx1, y + h * sy0, z, sampleBitmap(bitmap, u0 + (u1 - u0) * sx1, v0 + (v1 - v0) * sy0, repeat), alpha),
                    makeScreenVertex(x + w * sx0, y + h * sy1, z, sampleBitmap(bitmap, u0 + (u1 - u0) * sx0, v0 + (v1 - v0) * sy1, repeat), alpha),
                    makeScreenVertex(x + w * sx1, y + h * sy1, z, sampleBitmap(bitmap, u0 + (u1 - u0) * sx1, v0 + (v1 - v0) * sy1, repeat), alpha)
                );
            }
        }
    }

    void addBackground() {
        const int cols = 10;
        const int rows = 6;
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                const float x0 = static_cast<float>(x) * screenWidth / cols;
                const float y0 = static_cast<float>(y) * screenHeight / rows;
                pushScreenTexturedQuad(
                    x0,
                    y0,
                    screenWidth / cols + 1.0f,
                    screenHeight / rows + 1.0f,
                    -92.0f,
                    skyTexture_,
                    static_cast<float>(x) / cols,
                    static_cast<float>(y) / rows,
                    static_cast<float>(x + 1) / cols,
                    static_cast<float>(y + 1) / rows
                );
            }
        }

        addCloudLayer(0.18f, 22.0f, 0.45f);
        addCloudLayer(0.34f, 112.0f, 0.32f);
    }

    void addCloudLayer(float parallax, float baseY, float alpha) {
        const float scroll = -cameraY_ * parallax;
        for (int i = -1; i < 7; ++i) {
            const float x = static_cast<float>((i * 91 + 47) % 520) - 80.0f;
            const float y = wrapScreenY(baseY + scroll + static_cast<float>(i % 3) * 38.0f);
            pushScreenTexturedQuad(x, y, 100.0f, 60.0f, -72.0f, cloudTexture_, 0.0f, 0.0f, 1.0f, 1.0f, alpha);
        }
    }

    static float wrapScreenY(float y) {
        while (y < -70.0f) {
            y += 330.0f;
        }
        while (y > 260.0f) {
            y -= 330.0f;
        }
        return y;
    }

    void pushVertex(const Vertex& vertex) {
        if (vertexCount_ < maxVertices) {
            vertices_[vertexCount_++] = vertex;
        }
    }

    void pushQuad(const Vertex& a, const Vertex& b, const Vertex& c, const Vertex& d) {
        pushVertex(a);
        pushVertex(b);
        pushVertex(c);
        pushVertex(b);
        pushVertex(d);
        pushVertex(c);
    }

    void pushTexturedWorldQuad(const Vertex& a, const Vertex& b, const Vertex& c, const Vertex& d, const Bitmap& bitmap, float u0, float v0, float u1, float v1) {
        constexpr int columns = 4;
        constexpr int rows = 2;
        const auto blendVertex = [](const Vertex& topLeft, const Vertex& topRight, const Vertex& bottomLeft, const Vertex& bottomRight, float sx, float sy) {
            const float top = 1.0f - sx;
            const float bottom = 1.0f - sy;
            return Vertex{
                (topLeft.x * top + topRight.x * sx) * bottom + (bottomLeft.x * top + bottomRight.x * sx) * sy,
                (topLeft.y * top + topRight.y * sx) * bottom + (bottomLeft.y * top + bottomRight.y * sx) * sy,
                (topLeft.z * top + topRight.z * sx) * bottom + (bottomLeft.z * top + bottomRight.z * sx) * sy,
                1.0f, 1.0f, 1.0f, 1.0f
            };
        };
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < columns; ++column) {
                const float sx0 = static_cast<float>(column) / columns;
                const float sx1 = static_cast<float>(column + 1) / columns;
                const float sy0 = static_cast<float>(row) / rows;
                const float sy1 = static_cast<float>(row + 1) / rows;
                Vertex ta = blendVertex(a, b, c, d, sx0, sy0);
                Vertex tb = blendVertex(a, b, c, d, sx1, sy0);
                Vertex tc = blendVertex(a, b, c, d, sx0, sy1);
                Vertex td = blendVertex(a, b, c, d, sx1, sy1);
                applyColor(ta, sampleBitmap(bitmap, u0 + (u1 - u0) * sx0, v0 + (v1 - v0) * sy0, true));
                applyColor(tb, sampleBitmap(bitmap, u0 + (u1 - u0) * sx1, v0 + (v1 - v0) * sy0, true));
                applyColor(tc, sampleBitmap(bitmap, u0 + (u1 - u0) * sx0, v0 + (v1 - v0) * sy1, true));
                applyColor(td, sampleBitmap(bitmap, u0 + (u1 - u0) * sx1, v0 + (v1 - v0) * sy1, true));
                pushQuad(ta, tb, tc, td);
            }
        }
    }

    static void applyColor(Vertex& vertex, Color color) {
        vertex.r *= color.r;
        vertex.g *= color.g;
        vertex.b *= color.b;
    }

    void addPlatform(const Platform& platform, float cameraX) {
        const float x0 = platform.x;
        const float x1 = platform.x + platform.width;
        const float y0 = platform.y;
        const float y1 = platform.y + platform.height;
        const float z0 = -laneDepth * 0.5f;
        const float z1 = laneDepth * 0.5f;

        const Vertex f00 = makeVertex(x0, y0, z1, 0.22f, 0.82f, 0.28f, cameraX);
        const Vertex f10 = makeVertex(x1, y0, z1, 0.22f, 0.82f, 0.28f, cameraX);
        const Vertex f01 = makeVertex(x0, y1, z1, 0.36f, 0.24f, 0.13f, cameraX);
        const Vertex f11 = makeVertex(x1, y1, z1, 0.36f, 0.24f, 0.13f, cameraX);
        const Vertex b00 = makeVertex(x0, y0, z0, 0.15f, 0.62f, 0.20f, cameraX);
        const Vertex b10 = makeVertex(x1, y0, z0, 0.15f, 0.62f, 0.20f, cameraX);
        const Vertex b01 = makeVertex(x0, y1, z0, 0.26f, 0.17f, 0.10f, cameraX);
        const Vertex b11 = makeVertex(x1, y1, z0, 0.26f, 0.17f, 0.10f, cameraX);

        pushTexturedWorldQuad(f00, f10, f01, f11, grassTexture_, x0 / 16.0f, z1 / 16.0f, x1 / 16.0f, z0 / 16.0f);
        pushTexturedWorldQuad(b10, b00, b11, b01, groundTexture_, x1 / 16.0f, y0 / 16.0f, x0 / 16.0f, y1 / 16.0f);
        pushTexturedWorldQuad(b00, b10, f00, f10, grassTexture_, x0 / 16.0f, z0 / 16.0f, x1 / 16.0f, z1 / 16.0f);
        pushTexturedWorldQuad(f01, f11, b01, b11, groundTexture_, x0 / 16.0f, y1 / 16.0f, x1 / 16.0f, y1 / 16.0f + 1.0f);
        pushTexturedWorldQuad(b00, f00, b01, f01, groundTexture_, z0 / 16.0f, y0 / 16.0f, z1 / 16.0f, y1 / 16.0f);
        pushTexturedWorldQuad(f10, b10, f11, b11, groundTexture_, z1 / 16.0f, y0 / 16.0f, z0 / 16.0f, y1 / 16.0f);
    }

    void addBox(float centerX, float centerY, float centerZ, float width, float height, float depth, float r, float g, float b, float cameraX) {
        const float x0 = centerX - width * 0.5f;
        const float x1 = centerX + width * 0.5f;
        const float y0 = centerY - height * 0.5f;
        const float y1 = centerY + height * 0.5f;
        const float z0 = centerZ - depth * 0.5f;
        const float z1 = centerZ + depth * 0.5f;

        const Vertex f00 = makeVertex(x0, y0, z1, r, g, b, cameraX);
        const Vertex f10 = makeVertex(x1, y0, z1, r, g, b, cameraX);
        const Vertex f01 = makeVertex(x0, y1, z1, r * 0.82f, g * 0.82f, b * 0.82f, cameraX);
        const Vertex f11 = makeVertex(x1, y1, z1, r * 0.82f, g * 0.82f, b * 0.82f, cameraX);
        const Vertex b00 = makeVertex(x0, y0, z0, r * 0.68f, g * 0.68f, b * 0.68f, cameraX);
        const Vertex b10 = makeVertex(x1, y0, z0, r * 0.68f, g * 0.68f, b * 0.68f, cameraX);
        const Vertex b01 = makeVertex(x0, y1, z0, r * 0.58f, g * 0.58f, b * 0.58f, cameraX);
        const Vertex b11 = makeVertex(x1, y1, z0, r * 0.58f, g * 0.58f, b * 0.58f, cameraX);

        pushQuad(f00, f10, f01, f11);
        pushQuad(b10, b00, b11, b01);
        pushQuad(b00, b10, f00, f10);
        pushQuad(f01, f11, b01, b11);
        pushQuad(b00, f00, b01, f01);
        pushQuad(f10, b10, f11, b11);
    }

    void addHuman(float cameraX) {
        const float cx = ballX_;
        const float cy = ballY_ + 1.0f;
        const float charge = jumpChargeRatio();
        const float squash = 1.0f - charge * 0.68f;
        const float widen = 1.0f + charge * 0.62f;
        const float baseY = cy + charge * 5.4f;
        const float side = facing_;
        const float run = grounded_ && !jumpCharging_ ? std::sin(runCycle_) : 0.0f;
        const float legA = run * 3.5f;
        const float legB = -run * 3.5f;
        const float armA = -run * 3.0f;
        const float armB = run * 3.0f;
        const float skinR = 0.96f;
        const float skinG = 0.72f;
        const float skinB = 0.52f;

        addBox(cx + side * 1.8f, baseY - 8.6f, 0.0f, 6.5f * widen, 5.0f * squash, 5.0f, skinR, skinG, skinB, cameraX);
        addBox(cx + side * 5.4f, baseY - 8.8f, 0.0f, 3.0f * widen, 1.9f * squash, 3.2f, skinR, skinG, skinB, cameraX);
        addBox(cx + side * 4.9f, baseY - 9.6f, 2.1f, 1.1f * widen, 1.0f * squash, 1.0f, 0.03f, 0.03f, 0.04f, cameraX);
        addBox(cx - side * 0.4f, baseY - 11.4f, 0.0f, 6.0f * widen, 1.8f * squash, 5.4f, 0.08f, 0.045f, 0.02f, cameraX);

        addBox(cx - side * 0.8f, baseY - 2.2f, 0.0f, 5.2f * widen, 8.6f * squash, 4.2f, skinR * 0.92f, skinG * 0.92f, skinB * 0.92f, cameraX);
        addBox(cx - side * 1.4f, baseY + 2.5f, 0.0f, 6.2f * widen, 3.4f * squash, 4.4f, 0.10f, 0.16f, 0.52f, cameraX);
        addBox(cx + side * (3.6f + armA), baseY - 2.0f, 0.0f, 2.4f * widen, 7.0f * squash, 2.6f, skinR, skinG, skinB, cameraX);
        addBox(cx - side * (5.2f + armB), baseY - 0.8f, 0.0f, 2.4f * widen, 7.0f * squash, 2.6f, skinR, skinG, skinB, cameraX);
        addBox(cx + side * (1.9f + legA), baseY + 7.2f, 0.0f, 2.7f * widen, 7.2f * squash, 2.8f, 0.10f, 0.10f, 0.16f, cameraX);
        addBox(cx - side * (2.0f + legB), baseY + 7.2f, 0.0f, 2.7f * widen, 7.2f * squash, 2.8f, 0.10f, 0.10f, 0.16f, cameraX);
    }

    float jumpChargeRatio() const {
        if (!jumpCharging_) {
            return 0.0f;
        }
        return std::clamp(jumpChargeSeconds_ / maxJumpChargeSeconds, 0.0f, 1.0f);
    }

    void addBall(float cameraX) {
        for (int lat = 0; lat < sphereLatSegments; ++lat) {
            const float theta0 = pi * static_cast<float>(lat) / sphereLatSegments;
            const float theta1 = pi * static_cast<float>(lat + 1) / sphereLatSegments;

            for (int lon = 0; lon < sphereLonSegments; ++lon) {
                const float phi0 = 2.0f * pi * static_cast<float>(lon) / sphereLonSegments;
                const float phi1 = 2.0f * pi * static_cast<float>(lon + 1) / sphereLonSegments;

                const Vertex a = sphereVertex(theta0, phi0, cameraX);
                const Vertex b = sphereVertex(theta0, phi1, cameraX);
                const Vertex c = sphereVertex(theta1, phi0, cameraX);
                const Vertex d = sphereVertex(theta1, phi1, cameraX);
                pushQuad(a, b, c, d);
            }
        }
    }

    Vertex sphereVertex(float theta, float phi, float cameraX) const {
        const float sx = std::sin(theta) * std::cos(phi);
        const float sy = std::cos(theta);
        const float sz = std::sin(theta) * std::sin(phi);

        const float rolledX = sx * std::cos(rollAngle_) - sy * std::sin(rollAngle_);
        const float rolledY = sx * std::sin(rollAngle_) + sy * std::cos(rollAngle_);
        const float light = std::clamp(0.58f + rolledY * -0.22f + sz * 0.18f, 0.34f, 1.0f);
        const bool stripe = std::abs(rolledX) < 0.12f || std::abs(rolledY) < 0.12f;
        const float base = stripe ? 0.22f : 0.88f;

        return makeVertex(
            ballX_ + rolledX * ballRadius,
            ballY_ + rolledY * ballRadius,
            sz * ballRadius,
            base * light,
            (stripe ? 0.28f : 0.88f) * light,
            (stripe ? 0.95f : 0.96f) * light,
            cameraX,
            stripe ? 0.46f : 0.34f
        );
    }

    void rebuildSceneMesh() {
        vertexCount_ = 0;
        const float cameraX = 0.0f;

        addBackground();

        for (const Platform& platform : platforms_) {
            const float projectedX = platform.x - cameraX;
            const float projectedY = platform.y - cameraY_;
            if (projectedX > screenWidth + 80.0f || projectedX + platform.width < -80.0f ||
                projectedY > screenHeight + 60.0f || projectedY + platform.height < -90.0f) {
                continue;
            }
            addPlatform(platform, cameraX);
        }

        addHuman(cameraX);
        addBall(cameraX);
        GSPGPU_FlushDataCache(vertices_, sizeof(Vertex) * vertexCount_);
    }

    void drawControls() const {
        std::printf("\x1b[2J");
        std::printf("\x1b[0;0HBaldBaller3D prototype v0.1");
        std::printf("\x1b[2;0HProcedural climb prototype");
        std::printf("\x1b[3;0HShirtless side-facing rider");
        std::printf("\x1b[4;0HCircle Pad / D-Pad: roll on ground");
        std::printf("\x1b[5;0HHold A/B to charge, release to jump");
        std::printf("\x1b[7;0HCamera only follows upward.");
        std::printf("\x1b[8;0HFall below screen to restart.");
    }
#endif
};

int main() {
    BaldBaller3D game;
    return tdse::run(game);
}
