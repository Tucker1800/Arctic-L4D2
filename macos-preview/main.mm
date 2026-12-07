#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_metal.h"
#include "menu.h"

#include <cstdio>
#include <cstring>

namespace {
int Run(GLFWwindow* window, bool smokeTest, bool startInSettings)
{
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    id<MTLCommandQueue> queue = [device newCommandQueue];
    if (!queue)
    {
        std::fputs("Metal device or command queue unavailable.\n", stderr);
        return 1;
    }

    NSWindow* nativeWindow = glfwGetCocoaWindow(window);
    NSView* view = nativeWindow.contentView;
    CAMetalLayer* layer = [CAMetalLayer layer];
    layer.device = device;
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    view.layer = layer;
    view.wantsLayer = YES;
    MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    pass.colorAttachments[0].clearColor = MTLClearColorMake(0.031, 0.043, 0.067, 1.0);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().LogFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    preview::ApplyTheme();

    const bool platformReady = ImGui_ImplGlfw_InitForOther(window, true);
    const bool rendererReady = platformReady && ImGui_ImplMetal_Init(device);
    int result = rendererReady ? 0 : 1;
    if (!rendererReady)
        std::fputs("Dear ImGui backend initialization failed.\n", stderr);

    const double deadline = glfwGetTime() + 5.0;
    bool validatedFrame = false;
    while (rendererReady && !glfwWindowShouldClose(window))
    {
        @autoreleasepool
        {
            if (smokeTest && glfwGetTime() >= deadline)
                break;
            glfwPollEvents();

            int width, height;
            glfwGetFramebufferSize(window, &width, &height);
            if (width <= 0 || height <= 0)
            {
                glfwWaitEventsTimeout(0.05);
                continue;
            }

            layer.drawableSize = CGSizeMake(width, height);
            id<CAMetalDrawable> drawable = [layer nextDrawable];
            if (!drawable)
            {
                glfwWaitEventsTimeout(0.05);
                continue;
            }

            pass.colorAttachments[0].texture = drawable.texture;
            ImGui_ImplMetal_NewFrame(pass);
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
            preview::DrawMenu(startInSettings);
            ImGui::Render();

            id<MTLCommandBuffer> command = [queue commandBuffer];
            id<MTLRenderCommandEncoder> encoder = [command renderCommandEncoderWithDescriptor:pass];
            if (!encoder)
            {
                std::fputs("Could not create a Metal render encoder.\n", stderr);
                result = 1;
                break;
            }
            ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(), command, encoder);
            [encoder endEncoding];
            [command presentDrawable:drawable];
            [command commit];

            if (smokeTest)
            {
                [command waitUntilCompleted];
                validatedFrame = command.status == MTLCommandBufferStatusCompleted &&
                                 ImGui::GetDrawData()->TotalVtxCount > 0;
                break;
            }
        }
    }

    if (smokeTest && rendererReady)
    {
        std::fputs(validatedFrame ? "Metal preview frame rendered.\n"
                                  : "Metal preview frame did not render.\n",
                   validatedFrame ? stdout : stderr);
        if (!validatedFrame)
            result = 1;
    }
    if (rendererReady)
        ImGui_ImplMetal_Shutdown();
    if (platformReady)
        ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    return result;
}
}

int main(int argc, char** argv)
{
    @autoreleasepool
    {
        bool smokeTest = false;
        bool startInSettings = false;
        for (int i = 1; i < argc; ++i)
        {
            if (std::strcmp(argv[i], "--smoke-test") == 0)
                smokeTest = true;
            else if (std::strcmp(argv[i], "--settings") == 0)
                startInSettings = true;
            else
            {
                std::fputs("Usage: arctic-l4d-preview [--smoke-test] [--settings]\n", stderr);
                return 2;
            }
        }

        glfwSetErrorCallback([](int code, const char* message) {
            std::fprintf(stderr, "GLFW error %d: %s\n", code, message);
        });
        if (!glfwInit())
            return 1;

        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        GLFWwindow* window = glfwCreateWindow(1170, 730, "Arctic Internal", nullptr, nullptr);
        int result = 1;
        if (window)
        {
            glfwSetWindowSizeLimits(window, 760, 500, GLFW_DONT_CARE, GLFW_DONT_CARE);
            result = Run(window, smokeTest, startInSettings);
            glfwDestroyWindow(window);
        }
        glfwTerminate();
        return result;
    }
}
