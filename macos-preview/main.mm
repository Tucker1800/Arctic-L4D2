#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>

#include "imgui.h"
#include "imgui_impl_metal.h"
#include "imgui_impl_osx.h"
#include "menu.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

@interface ArcticPreview : NSObject <NSApplicationDelegate, MTKViewDelegate>
- (instancetype)initWithSmokeTest:(BOOL)smokeTest settings:(BOOL)settings config:(BOOL)config library:(BOOL)library;
@end

@implementation ArcticPreview {
    NSWindow* _window;
    MTKView* _view;
    id<MTLCommandQueue> _queue;
    BOOL _smokeTest;
    BOOL _startInSettings;
    BOOL _startInConfig;
    BOOL _startInLibrary;
    BOOL _platformReady;
    BOOL _rendererReady;
    int _frames;
}

- (instancetype)initWithSmokeTest:(BOOL)smokeTest settings:(BOOL)settings config:(BOOL)config library:(BOOL)library
{
    self = [super init];
    if (self)
    {
        _smokeTest = smokeTest;
        _startInSettings = settings;
        _startInConfig = config;
        _startInLibrary = library;
    }
    return self;
}

- (void)shutDownRenderer
{
    _view.paused = YES;
    _view.delegate = nil;
    id<MTLCommandBuffer> last = [_queue commandBuffer];
    [last commit];
    [last waitUntilCompleted];

    if (_rendererReady)
        ImGui_ImplMetal_Shutdown();
    if (_platformReady)
        ImGui_ImplOSX_Shutdown();
    if (ImGui::GetCurrentContext())
        ImGui::DestroyContext();
}

- (void)finishSmokeTest:(BOOL)passed
{
    [self shutDownRenderer];
    if (passed)
        std::printf("Native Cocoa/MetalKit preview rendered %d frames.\n", _frames);
    else
        std::fputs("Native Cocoa/MetalKit preview did not complete its render check.\n", stderr);
    std::exit(passed ? EXIT_SUCCESS : EXIT_FAILURE);
}

- (void)applicationDidFinishLaunching:(NSNotification*)notification
{
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    _queue = [device newCommandQueue];
    if (!_queue)
    {
        std::fputs("Metal device or command queue unavailable.\n", stderr);
        std::exit(EXIT_FAILURE);
    }

    const NSRect frame = NSMakeRect(0, 0, 1280, 820);
    _view = [[MTKView alloc] initWithFrame:frame device:device];
    _view.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    _view.clearColor = MTLClearColorMake(.055, .055, .065, 1);
    _view.preferredFramesPerSecond = 60;
    _view.paused = YES;

    _window = [[NSWindow alloc] initWithContentRect:frame
        styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                  NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered defer:NO];
    _window.title = @"Arctic Internal";
    _window.contentMinSize = NSMakeSize(760, 500);
    _window.contentView = _view;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    NSBundle* bundle = NSBundle.mainBundle;
    NSString* regular = [bundle pathForResource:@"Ubuntu-Regular" ofType:@"ttf" inDirectory:@"fonts"];
    NSString* bold = [bundle pathForResource:@"Ubuntu-Bold" ofType:@"ttf" inDirectory:@"fonts"];
    preview::ApplyTheme(regular.fileSystemRepresentation, bold.fileSystemRepresentation);

    _platformReady = ImGui_ImplOSX_Init(_view);
    _rendererReady = _platformReady && ImGui_ImplMetal_Init(device);
    if (!_rendererReady)
    {
        std::fputs("Dear ImGui backend initialization failed.\n", stderr);
        [self shutDownRenderer];
        std::exit(EXIT_FAILURE);
    }

    _view.delegate = self;
    [_window center];
    [_window makeKeyAndOrderFront:nil];
    [_window makeFirstResponder:_view];
    [NSApp activateIgnoringOtherApps:YES];
    _view.paused = NO;

    if (_smokeTest)
    {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC),
                       dispatch_get_main_queue(), ^{
            [self finishSmokeTest:NO];
        });
    }
}

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size
{
}

- (void)drawInMTKView:(MTKView*)view
{
    @autoreleasepool
    {
        MTLRenderPassDescriptor* pass = view.currentRenderPassDescriptor;
        id<CAMetalDrawable> drawable = view.currentDrawable;
        if (!pass || !drawable)
            return;

        id<MTLCommandBuffer> buffer = [_queue commandBuffer];
        id<MTLRenderCommandEncoder> encoder = [buffer renderCommandEncoderWithDescriptor:pass];
        if (!encoder)
            return;

        ImGui_ImplMetal_NewFrame(pass);
        ImGui_ImplOSX_NewFrame(view);
        ImGui::NewFrame();
        preview::DrawMenu(_startInSettings, _startInConfig, _startInLibrary);
        ImGui::Render();

        ImDrawData* draw = ImGui::GetDrawData();
        ImGui_ImplMetal_RenderDrawData(draw, buffer, encoder);
        [encoder endEncoding];
        [buffer presentDrawable:drawable];
        [buffer commit];

        if (_smokeTest && ++_frames == 8)
        {
            [buffer waitUntilCompleted];
            [self finishSmokeTest:(buffer.status == MTLCommandBufferStatusCompleted && draw->TotalVtxCount > 0)];
        }
    }
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)application
{
    return YES;
}

- (void)applicationWillTerminate:(NSNotification*)notification
{
    [self shutDownRenderer];
}

@end

int main(int argc, char** argv)
{
    @autoreleasepool
    {
        BOOL smokeTest = NO;
        BOOL startInSettings = NO;
        BOOL startInConfig = NO;
        BOOL startInLibrary = NO;
        for (int i = 1; i < argc; ++i)
        {
            if (std::strcmp(argv[i], "--smoke-test") == 0)
                smokeTest = YES;
            else if (std::strcmp(argv[i], "--settings") == 0)
                startInSettings = YES;
            else if (std::strcmp(argv[i], "--config") == 0)
                startInConfig = YES;
            else if (std::strcmp(argv[i], "--library") == 0)
                startInLibrary = YES;
            else
            {
                std::fputs("Usage: arctic-l4d-preview [--smoke-test] [--settings|--config|--library]\n", stderr);
                return EXIT_FAILURE;
            }
        }

        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSMenu* menuBar = [[NSMenu alloc] init];
        NSMenuItem* appItem = [[NSMenuItem alloc] init];
        [menuBar addItem:appItem];
        NSMenu* appMenu = [[NSMenu alloc] initWithTitle:@"Arctic Internal"];
        [appMenu addItemWithTitle:@"Quit Arctic Internal" action:@selector(terminate:) keyEquivalent:@"q"];
        appItem.submenu = appMenu;
        NSApp.mainMenu = menuBar;

        ArcticPreview* delegate = [[ArcticPreview alloc] initWithSmokeTest:smokeTest settings:startInSettings config:startInConfig library:startInLibrary];
        NSApp.delegate = delegate;
        [NSApp run];
        return EXIT_SUCCESS;
    }
}
