#include <algorithm>
#include <cmath>
#include "game_constants.h"

#ifdef IMGUI_ENABLED
#include "imgui_impl_nvn.hpp"

#include "imgui_hid_mappings.h"
#include "shaders/imgui_shader_nvn.h"
#include "shaders/imgui_shader_nvn2.h"

#include "nn/os.h"
#include "nn/hid.h"

#include "util/InputUtil.h"
#include "MemoryPoolMaker.h"
#include "logger/logger.h"
#include "checks.hpp"
#include <nn/primitives.h>
#include "util/common_utils.h"

#ifdef WITH_MIGU_FONT
#include "fonts/migu_1p.h"
#endif

#define CMD_POOL_SIZE 0x20000
#define CTRL_POOL_SIZE 0x4000

namespace ImguiNvnBackend {
    static ImVec2 sViewportSize(1280, 720);
    static const nvn::TexturePool *sGameTexturePool = nullptr;
    static const nvn::SamplerPool *sGameSamplerPool = nullptr;

    void setViewportSize(const ImVec2 &size) { sViewportSize = size; }

    void setGameTexturePool(const nvn::TexturePool *pool) { sGameTexturePool = pool; }

    void setGameSamplerPool(const nvn::SamplerPool *pool) { sGameSamplerPool = pool; }

    NvnBackendData *getBackendData() {
        NvnBackendData *result = ImGui::GetCurrentContext() ? (NvnBackendData *) ImGui::GetIO().BackendRendererUserData
                                                            : nullptr;
        HK_ASSERT_MSG(result, "Backend has not been initialized!");
        return result;
    }

    static u8 sLinearToSrgb[256];

    static void buildColorTable() {
        for (int i = 0; i < 256; i++) {
            float c = i / 255.0f;
            float encoded = c <= 0.0031308f ? c * 12.92f : 1.055f * powf(c, 1.0f / 2.4f) - 0.055f;
            sLinearToSrgb[i] = static_cast<u8>(encoded * 255.0f + 0.5f);
        }
    }

    static ImU32 mapToSrgb(ImU32 col) {
        return IM_COL32(sLinearToSrgb[(col >> IM_COL32_R_SHIFT) & 0xFF],
                        sLinearToSrgb[(col >> IM_COL32_G_SHIFT) & 0xFF],
                        sLinearToSrgb[(col >> IM_COL32_B_SHIFT) & 0xFF],
                        (col >> IM_COL32_A_SHIFT) & 0xFF);
    }

    static int getShaderGpuVersion(const u8 *shaderBinary) {
        auto *header = reinterpret_cast<const BinaryHeader *>(shaderBinary);
        return reinterpret_cast<const u32 *>(shaderBinary + header->mFragmentControlOffset)[1];
    }

    bool setupFont() {

        Logger::log("Setting up ImGui Font.");

        auto bd = getBackendData();

        ImGuiIO &io = ImGui::GetIO();

        // init sampler and texture pools

        int sampDescSize = 0;
        bd->device->GetInteger(nvn::DeviceInfo::SAMPLER_DESCRIPTOR_SIZE, &sampDescSize);
        int texDescSize = 0;
        bd->device->GetInteger(nvn::DeviceInfo::TEXTURE_DESCRIPTOR_SIZE, &texDescSize);
        int reservedSamplers = 0;
        bd->device->GetInteger(nvn::DeviceInfo::RESERVED_SAMPLER_DESCRIPTORS, &reservedSamplers);
        int reservedTextures = 0;
        bd->device->GetInteger(nvn::DeviceInfo::RESERVED_TEXTURE_DESCRIPTORS, &reservedTextures);

        bd->samplerId = reservedSamplers;
        bd->textureId = reservedTextures;

        int sampMemPoolSize = ALIGN_UP(sampDescSize * (reservedSamplers + 1), texDescSize);
        int texMemPoolSize = texDescSize * (reservedTextures + 1);
        int totalPoolSize = ALIGN_UP(sampMemPoolSize + texMemPoolSize, 0x1000);
        if (!MemoryPoolMaker::createPool(&bd->sampTexMemPool, totalPoolSize)) {
            Logger::log("Failed to Create Texture/Sampler Memory Pool!");
            return false;
        }

        if (!bd->samplerPool.Initialize(&bd->sampTexMemPool, 0, reservedSamplers + 1)) {
            Logger::log("Failed to Create Sampler Pool!");
            return false;
        }

        if (!bd->texPool.Initialize(&bd->sampTexMemPool, sampMemPoolSize, reservedTextures + 1)) {
            Logger::log("Failed to Create Texture Pool!");
            return false;
        }

        // convert imgui font texels

        unsigned char *pixels;
        int width, height;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

        bd->texBuilder.SetDefaults()
                .SetDevice(bd->device)
                .SetTarget(nvn::TextureTarget::TARGET_2D)
                .SetFormat(nvn::Format::RGBA8)
                .SetSize2D(width, height);

        size_t texStorageSize = bd->texBuilder.GetStorageSize();

        if (!MemoryPoolMaker::createPool(&bd->fontMemPool, ALIGN_UP(texStorageSize, 0x1000),
                                         nvn::MemoryPoolFlags::CPU_UNCACHED | nvn::MemoryPoolFlags::GPU_CACHED)) {
            Logger::log("Failed to Create Font Memory Pool!");
            return false;
        }

        bd->texBuilder.SetStorage(&bd->fontMemPool, 0);

        if (!bd->fontTexture.Initialize(&bd->texBuilder)) {
            Logger::log("Failed to Create Font Texture!");
            return false;
        }

        // setup font texture

        nvn::CopyRegion region = {
                .xoffset = 0,
                .yoffset = 0,
                .zoffset = 0,
                .width = bd->fontTexture.GetWidth(),
                .height = bd->fontTexture.GetHeight(),
                .depth = 1
        };

        bd->fontTexture.WriteTexels(nullptr, &region, pixels);
        bd->fontTexture.FlushTexels(nullptr, &region);

        bd->samplerBuilder.SetDefaults()
                .SetDevice(bd->device)
                .SetMinMagFilter(nvn::MinFilter::LINEAR, nvn::MagFilter::LINEAR)
                .SetWrapMode(nvn::WrapMode::CLAMP, nvn::WrapMode::CLAMP, nvn::WrapMode::CLAMP);

        if (!bd->fontSampler.Initialize(&bd->samplerBuilder)) {
            Logger::log("Failed to Init Font Sampler!");
            return false;
        }

        bd->texPool.RegisterTexture(bd->textureId, &bd->fontTexture, nullptr);
        bd->samplerPool.RegisterSampler(bd->samplerId, &bd->fontSampler);

        bd->fontTexHandle = bd->device->GetTextureHandle(bd->textureId, bd->samplerId);
        io.Fonts->SetTexID(reinterpret_cast<ImTextureID>(&bd->fontTexHandle));

        Logger::log("Finished.");

        return true;
    }

    bool setupShaders() {

        Logger::log("Setting up ImGui Shaders.");

        auto bd = getBackendData();

        int maxGpuVersion = 0;
        bd->device->GetInteger(nvn::DeviceInfo::GLSLC_MAX_SUPPORTED_GPU_CODE_MAJOR_VERSION, &maxGpuVersion);
        bool isNvn2 = maxGpuVersion > getShaderGpuVersion(ImGui_Nvn_bin);

        if (isNvn2) {
            Logger::log("Detected NVN2");
        } else {
            Logger::log("Detected NVN1");
        }

        const u8 *shaderBinary = isNvn2 ? ImGui_Nvn2_bin : ImGui_Nvn_bin;
        size_t binarySize = isNvn2 ? ImGui_Nvn2_bin_size : ImGui_Nvn_bin_size;

        if (!bd->shaderProgram.Initialize(bd->device)) {
            Logger::log("Failed to Initialize Shader Program!");
            return false;
        }

        int codePadding = 0;
        bd->device->GetInteger(nvn::DeviceInfo::SHADER_CODE_MEMORY_POOL_PADDING_SIZE, &codePadding);

        bd->shaderMemory = new MemoryBuffer(binarySize + codePadding, nvn::MemoryPoolFlags::CPU_UNCACHED |
                                                                          nvn::MemoryPoolFlags::GPU_CACHED |
                                                                          nvn::MemoryPoolFlags::SHADER_CODE);

        if (!bd->shaderMemory->IsBufferReady()) {
            Logger::log("Shader Memory Pool not Ready! Unable to continue.");
            return false;
        }

        memcpy(bd->shaderMemory->GetMemPtr(), shaderBinary, binarySize);
        auto *offsetData = reinterpret_cast<const BinaryHeader *>(shaderBinary);

        nvn::BufferAddress addr = bd->shaderMemory->GetBufferAddress();

        nvn::ShaderData &vertShaderData = bd->shaderDatas[0];
        vertShaderData.data = addr + offsetData->mVertexDataOffset;
        vertShaderData.control = shaderBinary + offsetData->mVertexControlOffset;

        nvn::ShaderData &fragShaderData = bd->shaderDatas[1];
        fragShaderData.data = addr + offsetData->mFragmentDataOffset;
        fragShaderData.control = shaderBinary + offsetData->mFragmentControlOffset;

        if (!bd->shaderProgram.SetShaders(2, bd->shaderDatas)) {
            Logger::log("Failed to Set shader data for program.");
            return false;
        }

        bd->shaderProgram.SetDebugLabel("ImGuiShader");

        // setup vertex attrib & stream

        bd->attribStates[0].SetDefaults().SetFormat(nvn::Format::RG32F, offsetof(ImDrawVert, pos)); // pos
        bd->attribStates[1].SetDefaults().SetFormat(nvn::Format::RG32F, offsetof(ImDrawVert, uv)); // uv
        bd->attribStates[2].SetDefaults().SetFormat(nvn::Format::RGBA8, offsetof(ImDrawVert, col)); // color

        bd->streamState.SetDefaults().SetStride(sizeof(ImDrawVert));

        Logger::log("Finished.");

        return true;
    }

    void InitBackend(const NvnBackendInitInfo &initInfo) {
        ImGuiIO &io = ImGui::GetIO();
        HK_ASSERT_MSG(!io.BackendRendererUserData, "Already Initialized Imgui Backend!");

        Logger::log("Setting Default Data/Config Data.");

        io.BackendPlatformName = "Switch";
        io.BackendRendererName = "imgui_impl_nvn";
        io.IniFilename = nullptr;
        io.MouseDrawCursor = !is_emulator();
        io.ConfigFlags |= ImGuiConfigFlags_IsTouchScreen;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
        io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
        io.DisplaySize = ImVec2(1280, 720); // default size

        Logger::log("Creating Backend Data.");

        auto *bd = new NvnBackendData();
        HK_ASSERT_MSG(bd, "Backend was not Created!");

        io.BackendRendererUserData = (void *) bd;

        Logger::log("Setting Init Data into Backend Data.");

        bd->device = initInfo.device;
        bd->queue = initInfo.queue;
        bd->isInitialized = false;

        void *cmdBufMemory = aligned_alloc(0x10, CommandBufferStorageSize);
        memset(cmdBufMemory, 0, CommandBufferStorageSize);
        bd->cmdBuf = static_cast<nvn::CommandBuffer *>(cmdBufMemory);

        bool isCmdBufReady = MemoryPoolMaker::createPool(&bd->cmdCmdPool, CMD_POOL_SIZE);
        bd->cmdCtrlPool = aligned_alloc(0x1000, CTRL_POOL_SIZE);
        isCmdBufReady = isCmdBufReady && bd->cmdBuf->Initialize(bd->device);

        Logger::log("Adding Default Font.");

        io.Fonts->AddFontDefault();

        ImFontConfig config;
        config.MergeMode = true;
#ifdef WITH_MIGU_FONT
        Logger::log("Adding Migu 1P Font.");
        io.Fonts->AddFontFromMemoryCompressedTTF(&migu_1p_compressed_data, migu_1p_compressed_size, 18.0f, &config, io.Fonts->GetGlyphRangesJapanese());
        io.Fonts->AddFontFromMemoryCompressedTTF(&migu_1p_compressed_data, migu_1p_compressed_size, 18.0f, &config, io.Fonts->GetGlyphRangesChineseFull());
#endif
        buildColorTable();
        io.Fonts->Build();

        Logger::log("Creating Shaders.");
        if (isCmdBufReady && setupShaders() && setupFont()) {
            Logger::log("Rendering Setup!");

            bd->isInitialized = true;

        } else {
            Logger::log("Failed to Setup Render Data!");
        }
    }

    void ShutdownBackend() {

    }

    void updateInput() {
        ImGuiIO &io = ImGui::GetIO();

        InputUtil::getMouseCoords(&io.MousePos.x, &io.MousePos.y);

        ImVec2 scrollDelta(0, 0);

        InputUtil::getScrollDelta(&scrollDelta.x, &scrollDelta.y);

        io.AddMouseWheelEvent(scrollDelta.x, scrollDelta.y);

        for (auto [im_k, nx_k]: mouse_mapping) {
            if (InputUtil::isMousePress(static_cast<nn::hid::MouseButton>(nx_k))) {
                io.AddMouseButtonEvent(im_k, true);
            } else if (InputUtil::isMouseRelease(static_cast<nn::hid::MouseButton>(nx_k))) {
                io.AddMouseButtonEvent(im_k, false);
            }
        }

        for (auto [im_k, nx_k]: key_mapping) {
            if (InputUtil::isKeyPress(static_cast<nn::hid::KeyboardKey>(nx_k))) {
                io.AddKeyEvent(static_cast<ImGuiKey>(im_k), true);
                for (const auto& [key, ch] : key_char_mapping) {
                    if (key == static_cast<nn::hid::KeyboardKey>(nx_k)) {
                        io.AddInputCharacter(ch);
                        break;
                    }
                }
            } else if (InputUtil::isKeyRelease(static_cast<nn::hid::KeyboardKey>(nx_k))) {
                io.AddKeyEvent(static_cast<ImGuiKey>(im_k), false);
            }
        }

        if(!InputUtil::isInputToggled()) {
            return;
        }

        for (auto [im_k, nx_k]: npad_mapping) {
            if (InputUtil::isButtonPress(static_cast<nn::hid::NpadButton>(nx_k)))
                io.AddKeyEvent(static_cast<ImGuiKey>(im_k), true);
            else if (InputUtil::isButtonRelease(static_cast<nn::hid::NpadButton>(nx_k)))
                io.AddKeyEvent(static_cast<ImGuiKey>(im_k), false);
        }
    }

    void newFrame() {
        ImGuiIO &io = ImGui::GetIO();
        auto *bd = getBackendData();

        nn::TimeSpan curTick = nn::os::ConvertToTimeSpan(nn::os::GetSystemTick());
        nn::TimeSpan prevTick(bd->lastTick);
        io.DeltaTime = fabsf((curTick.nanoseconds - prevTick.nanoseconds) / 1e9f);

        bd->lastTick = curTick;

        updateInput(); // update backend inputs
    }

    void setRenderStates() {

        auto bd = getBackendData();

        nvn::PolygonState polyState;
        polyState.SetDefaults();
        polyState.SetPolygonMode(nvn::PolygonMode::FILL);
        polyState.SetCullFace(nvn::Face::NONE);
        polyState.SetFrontFace(nvn::FrontFace::CCW);
        bd->cmdBuf->BindPolygonState(&polyState);

        nvn::ColorState colorState;
        colorState.SetDefaults();
        colorState.SetLogicOp(nvn::LogicOp::COPY);
        colorState.SetAlphaTest(nvn::AlphaFunc::ALWAYS);
        for (int i = 0; i < 8; ++i) {
            colorState.SetBlendEnable(i, true);
        }
        bd->cmdBuf->BindColorState(&colorState);

        nvn::BlendState blendState;
        blendState.SetDefaults();
        blendState.SetBlendFunc(nvn::BlendFunc::SRC_ALPHA, nvn::BlendFunc::ONE_MINUS_SRC_ALPHA, nvn::BlendFunc::ONE,
                                nvn::BlendFunc::ZERO);
        blendState.SetBlendEquation(nvn::BlendEquation::ADD, nvn::BlendEquation::ADD);
        bd->cmdBuf->BindBlendState(&blendState);

        nvn::DepthStencilState depthState;
        depthState.SetDefaults();
        depthState.SetDepthTestEnable(false);
        depthState.SetDepthWriteEnable(false);
        depthState.SetStencilTestEnable(false);
        bd->cmdBuf->BindDepthStencilState(&depthState);

        bd->cmdBuf->BindProgram(&bd->shaderProgram, nvn::ShaderStageBits::ALL_GRAPHICS_BITS);
        bd->cmdBuf->BindVertexAttribState(3, bd->attribStates);
        bd->cmdBuf->BindVertexStreamState(1, &bd->streamState);

        bd->cmdBuf->SetTexturePool(&bd->texPool);
        bd->cmdBuf->SetSamplerPool(&bd->samplerPool);
    }

    static bool reserveBuffer(MemoryBuffer *&buffer, size_t size, const char *name) {
        if (buffer && buffer->IsBufferReady() && buffer->GetPoolSize() >= size) {
            return true;
        }

        if (buffer) {
            if (buffer->IsBufferReady()) {
                buffer->Finalize();
            }
            delete buffer;
        }

        Logger::log("Allocating %s Buffer of Size: %zu", name, size * 2);
        buffer = new MemoryBuffer(size * 2);

        return buffer->IsBufferReady();
    }

    void renderDrawData(ImDrawData *drawData) {
        // we dont need to process any data if it isnt valid
        if (!drawData->Valid) {
//            Logger::log("Draw Data was Invalid! Skipping Render.");
            return;
        }
        // if we dont have any command lists to draw, we can stop here
        if (drawData->CmdListsCount == 0 || drawData->TotalVtxCount == 0) {
//            Logger::log("Command List was Empty! Skipping Render.");
            return;
        }

        // get both the main backend data and IO from ImGui
        auto bd = getBackendData();
        ImGuiIO &io = ImGui::GetIO();

        // if something went wrong during backend setup, don't try to render anything
        if (!bd->isInitialized) {
            return;
        }

        if (!reserveBuffer(bd->vtxBuffer, drawData->TotalVtxCount * sizeof(ImDrawVert), "Vertex") ||
            !reserveBuffer(bd->idxBuffer, drawData->TotalIdxCount * sizeof(ImDrawIdx), "Index")) {
            Logger::log("Cannot Draw Data! Buffers are not ready.");
            return;
        }

        bd->cmdBuf->AddCommandMemory(&bd->cmdCmdPool, 0, CMD_POOL_SIZE);
        bd->cmdBuf->AddControlMemory(bd->cmdCtrlPool, CTRL_POOL_SIZE);
        bd->cmdBuf->BeginRecording(); // start recording our commands to the cmd buffer

        setRenderStates(); // sets up the rest of the render state, required so that our shader properly gets drawn to the screen

        size_t vtxOffset = 0, idxOffset = 0;
        nvn::TextureHandle boundTextureHandle = 0;

        const ImVec2 displaySize = io.DisplaySize;
        const ImVec2 viewport = sViewportSize;
        const ImVec2 scale(viewport.x / displaySize.x, viewport.y / displaySize.y);

        bd->cmdBuf->SetViewport(0, 0, viewport.x, viewport.y);

        // load data into buffers, and process draw commands
        for (int i = 0; i < drawData->CmdListsCount; i++) {

            auto cmdList = drawData->CmdLists[i];

            // calc vertex and index buffer sizes
            size_t vtxSize = cmdList->VtxBuffer.Size * sizeof(ImDrawVert);
            size_t idxSize = cmdList->IdxBuffer.Size * sizeof(ImDrawIdx);

            // bind vtx buffer at the current offset
            bd->cmdBuf->BindVertexBuffer(0, (*bd->vtxBuffer) + vtxOffset, vtxSize);

            auto *vtxDst = reinterpret_cast<ImDrawVert *>(bd->vtxBuffer->GetMemPtr() + vtxOffset);
            for (int j = 0; j < cmdList->VtxBuffer.Size; j++) {
                ImDrawVert vtx = cmdList->VtxBuffer[j];
                vtx.pos.x /= displaySize.x;
                vtx.pos.y /= displaySize.y;
#ifndef IMGUI_NVN_SRGB
                vtx.col = mapToSrgb(vtx.col);
#endif
                vtxDst[j] = vtx;
            }
            memcpy(bd->idxBuffer->GetMemPtr() + idxOffset, cmdList->IdxBuffer.Data, idxSize);

            for (auto& cmd: cmdList->CmdBuffer) {

                if (cmd.UserCallback) {
                    if (cmd.UserCallback == ImDrawCallback_ResetRenderState) {
                        setRenderStates();
                        boundTextureHandle = 0;
                    } else {
                        cmd.UserCallback(cmdList, &cmd);
                    }
                    continue;
                }

                int minX = std::max(cmd.ClipRect.x * scale.x, 0.0f);
                int minY = std::max(cmd.ClipRect.y * scale.y, 0.0f);
                int maxX = std::min(cmd.ClipRect.z * scale.x, viewport.x);
                int maxY = std::min(cmd.ClipRect.w * scale.y, viewport.y);
                if (maxX <= minX || maxY <= minY) {
                    continue;
                }
                bd->cmdBuf->SetScissor(minX, minY, maxX - minX, maxY - minY);

                // get texture ID from the command
                nvn::TextureHandle TexID = *(nvn::TextureHandle *) cmd.GetTexID();
                // if our previous handle is different from the current, bind the texture
                if (boundTextureHandle != TexID) {
                    boundTextureHandle = TexID;
                    bd->cmdBuf->BindTexture(nvn::ShaderStage::FRAGMENT, 0, TexID);
                }
                // draw our vertices using the indices stored in the buffer, offset by the current command index offset,
                // as well as the current offset into our buffer.
                bd->cmdBuf->DrawElementsBaseVertex(nvn::DrawPrimitive::TRIANGLES,
                                                   nvn::IndexType::UNSIGNED_SHORT, cmd.ElemCount,
                                                   (*bd->idxBuffer) + (cmd.IdxOffset * sizeof(ImDrawIdx)) + idxOffset,
                                                   cmd.VtxOffset);
            }

            vtxOffset += vtxSize;
            idxOffset += idxSize;
        }

        // end the command recording and submit to queue.
        auto handle = bd->cmdBuf->EndRecording();
        bd->queue->SubmitCommands(1, &handle);
    }
}
#endif
