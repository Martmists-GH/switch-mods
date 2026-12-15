#pragma once

#include <nn/time.h>

#include "ImguiShaderCompiler.h"
#include "imgui.h"
#include "nvn/nvn_Cpp.h"
#include "nvn/nvn_CppMethods.h"
#include "nn/types.h"
#include "MemoryBuffer.h"

#ifdef __cplusplus

namespace ImguiNvnBackend {
    static constexpr size_t CommandBufferStorageSize = 0xC0;
    static_assert(sizeof(nvn::CommandBuffer) <= CommandBufferStorageSize);

    struct NvnBackendInitInfo {
        nvn::Device *device;
        nvn::Queue *queue;
    };

    struct NvnBackendData {

        // general data

        nvn::Device *device;
        nvn::Queue *queue;
        nvn::CommandBuffer *cmdBuf;
        nvn::MemoryPool cmdCmdPool;
        void* cmdCtrlPool;

        // builders

        nvn::BufferBuilder bufferBuilder;
        nvn::MemoryPoolBuilder memPoolBuilder;
        nvn::TextureBuilder texBuilder;
        nvn::SamplerBuilder samplerBuilder;

        // shader data

        nvn::Program shaderProgram;

        MemoryBuffer *shaderMemory;

        nvn::ShaderData shaderDatas[2]; // 0 - Vert 1 - Frag

        nvn::VertexStreamState streamState;
        nvn::VertexAttribState attribStates[3];

        // font data

        nvn::TexturePool texPool;
        nvn::SamplerPool samplerPool;

        nvn::MemoryPool sampTexMemPool;

        nvn::MemoryPool fontMemPool;

        int samplerId;
        nvn::Sampler fontSampler;
        int textureId;
        nvn::Texture fontTexture;

        nvn::TextureHandle fontTexHandle;

        // render data

        MemoryBuffer *vtxBuffer;
        MemoryBuffer *idxBuffer;

        // misc data

        nn::TimeSpan lastTick;
        bool isInitialized;

        bool isDisableInput = true;
    };

    bool setupShaders();

    bool setupFont();

    void InitBackend(const NvnBackendInitInfo &initInfo);

    void ShutdownBackend();

    void setViewportSize(const ImVec2 &size);

    void setGameTexturePool(const nvn::TexturePool *pool);

    void setGameSamplerPool(const nvn::SamplerPool *pool);

    void updateInput();

    void newFrame();

    void setRenderStates();

    void renderDrawData(ImDrawData *drawData);

    NvnBackendData *getBackendData();
}; // namespace ImguiNvnBackend

#endif
