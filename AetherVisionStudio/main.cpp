#pragma warning(disable: 4819)
#include "GuiPanels.h"

static bool g_ResetWorkstationLayout = true;

int main() {
    // Per-Monitor V2 DPI Awareness 활성화 (글로벌 스포이드 및 고배율 모니터 물리 픽셀 정합 보장)
    if (HMODULE hUser32 = GetModuleHandleA("user32.dll")) {
        typedef BOOL(WINAPI* SetDpiCtxFn)(DPI_AWARENESS_CONTEXT);
        auto setDpiCtx = (SetDpiCtxFn)GetProcAddress(hUser32, "SetProcessDpiAwarenessContext");
        if (setDpiCtx) setDpiCtx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        else SetProcessDPIAware();
    }
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4); glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    g_Window = glfwCreateWindow(window_width, window_height, "AetherVision Studio - Motion Graphics & Compositing Workstation", NULL, NULL);
    if (!g_Window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(g_Window);
    g_MainWglContext = wglGetCurrentContext();
    g_MainWglDC = wglGetCurrentDC();
    glfwSwapInterval(1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    glEnable(GL_MULTISAMPLE);

    ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO();
    ImFont* font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\malgun.ttf", 16.5f, NULL, io.Fonts->GetGlyphRangesKorean());
    if (!font) io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16.5f);

    LoadAppSettings();
    ApplyCpuResourceSettings();
    ApplyVsyncSetting();
    g_LastUserInputTime = glfwGetTime();
    SetupMaterialDesignStyle();
    ImGui_ImplGlfw_InitForOpenGL(g_Window, true); ImGui_ImplOpenGL3_Init("#version 430");

    HWND hwnd = glfwGetWin32Window(g_Window);
    g_OrigWndProc = (WNDPROC)SetWindowLongPtrA(hwnd, GWLP_WNDPROC, (LONG_PTR)CustomWndProc);

    std::thread audioThread(RealtimeAudioThread);
    EnsureDummyWhiteTexture();
    EnsureAudioFft1DTexture();
    RebuildParticleBuffer();

    GLuint cs = compileShader(GL_COMPUTE_SHADER, computeShaderSrc);
    computeProgram = glCreateProgram(); glAttachShader(computeProgram, cs); glLinkProgram(computeProgram);
    particleProgram = createProgram(vertexShaderSrc, fragmentShaderSrc);
    particleQuadProgram = createProgram(quadVertexShaderSrc, quadFragmentShaderSrc);
    particleMotionBlurProgram = createProgram(motionBlurVertexShaderSrc, motionBlurFragmentShaderSrc);
    shadowMapProgram = createProgram(shadowVertexShaderSrc, shadowFragmentShaderSrc);
    solidPlaneProgram = createProgram(solidVertexShaderSrc, solidFragmentShaderSrc);
    adjustmentProgram = createProgram(blurVertSrc, adjustmentFragSrc);
    maskMatteCompositeProgram = createProgram(blurVertSrc, maskMatteCompositeFragSrc);
    blurProgram = createProgram(blurVertSrc, blurFragSrc);
    compositeProgram = createProgram(blurVertSrc, compositeFragSrc);
    CacheAllShaderUniformLocations(computeProgram, particleProgram, particleQuadProgram, particleMotionBlurProgram, shadowMapProgram, solidPlaneProgram, adjustmentProgram, maskMatteCompositeProgram, blurProgram, compositeProgram);

    // 11단계: 레이어별 모듈형 이펙트 파이프라인 8종 셰이더 컴파일 및 유니폼 캐싱
    fxColorCorrectionProgram = createProgram(blurVertSrc, fxColorCorrectionFragSrc);
    fxGaussianBlurProgram = createProgram(blurVertSrc, fxGaussianBlurFragSrc);
    fxDirRadialBlurProgram = createProgram(blurVertSrc, fxDirRadialBlurFragSrc);
    fxGlowExtractProgram = createProgram(blurVertSrc, fxGlowExtractFragSrc);
    fxGlowCompositeProgram = createProgram(blurVertSrc, fxGlowCompositeFragSrc);
    fxChromaticAberrationProgram = createProgram(blurVertSrc, fxChromaticAberrationFragSrc);
    fxTurbulentDisplaceProgram = createProgram(blurVertSrc, fxTurbulentDisplaceFragSrc);
    fxDisplacementMapProgram = createProgram(blurVertSrc, fxDisplacementMapFragSrc);
    CacheStage11FxUniformLocations(
        fxColorCorrectionProgram, fxGaussianBlurProgram, fxDirRadialBlurProgram,
        fxGlowExtractProgram, fxGlowCompositeProgram,
        fxChromaticAberrationProgram, fxTurbulentDisplaceProgram, fxDisplacementMapProgram);

    // Part B-2: .OBJ 고체(Solid) -> 가루 분해 하이브리드 메쉬 셰이더 컴파일 및 유니폼 캐싱
    objSolidMeshProgram = createProgram(objSolidVertexShaderSrc, objSolidFragmentShaderSrc);
    CacheObjSolidMeshUniformLocations(objSolidMeshProgram);

    float quadVertices[] = { -1.0f,  1.0f, 0.0f, 1.0f,  -1.0f, -1.0f, 0.0f, 0.0f,   1.0f, -1.0f, 1.0f, 0.0f,
                             -1.0f,  1.0f, 0.0f, 1.0f,   1.0f, -1.0f, 1.0f, 0.0f,   1.0f,  1.0f, 1.0f, 1.0f };
    glGenVertexArrays(1, &quadVAO); glGenBuffers(1, &quadVBO);
    glBindVertexArray(quadVAO); glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), &quadVertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

    // 7단계-A: 3D 회전 Textured Polygon 인스턴싱용 Unit Quad VAO/VBO (GL_TRIANGLE_STRIP 4정점)
    float unitQuadVerts[] = {
        -0.5f, -0.5f,
         0.5f, -0.5f,
        -0.5f,  0.5f,
         0.5f,  0.5f
    };
    glGenVertexArrays(1, &unitQuadVAO); glGenBuffers(1, &unitQuadVBO);
    glBindVertexArray(unitQuadVAO); glBindBuffer(GL_ARRAY_BUFFER, unitQuadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(unitQuadVerts), unitQuadVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glGenVertexArrays(1, &particleVAO); glEnable(GL_PROGRAM_POINT_SIZE);

    SyncRGBToHSVA();
    EnsureCompositionsInitialized();
    RegisterAllCoreAutomatableParams();
    EnsureDefaultLayerClipOnTimeline();
    g_LastSavedStateSnapshot = SerializeCurrentStateToString() + SerializeTimelineStateToString();
    RecordUndoHistoryIfChanged();

    glfwSetWindowRefreshCallback(g_Window, [](GLFWwindow* win) { RenderSingleFrame(win); });

    glfwSetDropCallback(g_Window, [](GLFWwindow* win, int count, const char** paths) {
        std::lock_guard<std::mutex> lk(g_DropMutex);
        for (int i = 0; i < count; ++i) {
            if (paths[i]) g_PendingDroppedFiles.push_back(paths[i]);
        }
        });

    glfwSetWindowCloseCallback(g_Window, [](GLFWwindow* win) {
        if (!g_ForceCloseConfirmed && HasUnsavedProjectChanges()) {
            glfwSetWindowShouldClose(win, GLFW_FALSE);
            g_ShowExitConfirmModal = true;
        }
        });

    auto prevLoopEnd = std::chrono::steady_clock::now();
    while (!glfwWindowShouldClose(g_Window)) {
        if (g_GlobalEyedropper.active) {
            // 글로벌 스포이드 활성 중에는 F11 OpenGL 스왑을 중단해 DWM Direct Flip 가려짐을 원천 방지하고 Win32 이벤트만 펌핑
            glfwPollEvents();
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
            prevLoopEnd = std::chrono::steady_clock::now();
            continue;
        }
        auto frameStart = std::chrono::steady_clock::now();
        glfwPollEvents();
        RenderSingleFrame(g_Window);

        auto afterRender = std::chrono::steady_clock::now();
        float workMs = std::chrono::duration<float, std::milli>(afterRender - frameStart).count();
        if (!isRendering) {
            g_PerfEmaFrameMs = g_PerfEmaFrameMs * 0.85f + std::clamp(workMs, 0.5f, 250.0f) * 0.15f;

            int effectiveFpsCap = GetTargetFpsFromLimitIdx(u_preview_fps_limit);
            if (g_IdleThrottledNow) {
                effectiveFpsCap = (effectiveFpsCap > 0) ? std::min(effectiveFpsCap, 20) : 20;
            }
            if (effectiveFpsCap > 0) {
                auto targetDur = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                    std::chrono::duration<double>(1.0 / (double)effectiveFpsCap));
                auto targetEnd = frameStart + targetDur;
                while (true) {
                    auto now = std::chrono::steady_clock::now();
                    if (now >= targetEnd) break;
                    auto rem = targetEnd - now;
                    if (rem > std::chrono::milliseconds(2)) {
                        std::this_thread::sleep_for(rem - std::chrono::microseconds(1500));
                    }
                    else {
                        std::this_thread::yield();
                    }
                }
            }
        }

        auto loopEnd = std::chrono::steady_clock::now();
        float totalMs = std::chrono::duration<float, std::milli>(loopEnd - prevLoopEnd).count();
        prevLoopEnd = loopEnd;
        totalMs = std::clamp(totalMs, 0.25f, 500.0f);
        g_PerfDisplayFrameMs = g_PerfDisplayFrameMs * 0.88f + totalMs * 0.12f;
        g_PerfDisplayFps = 1000.0f / std::max(0.25f, g_PerfDisplayFrameMs);
    }

    isAppRunning = false;
    g_GlobalEyedropper.Close(false);
    if (audioThread.joinable()) audioThread.join();
    for (int s = 0; s < MAX_VST_SLOTS; ++s) UnloadVstSlot(s);
    StopRenderVideo();
    CleanupAllFormLayerGpuCaches();
    CleanupShadowMapFBO();
    CleanupAdjustmentScratchFBO();
    UnloadLayerMapImage();
    UnloadCustomSpriteImage();
    UnloadBuiltInTextTexture();
    if (dummyWhiteTex != 0) { glDeleteTextures(1, &dummyWhiteTex); dummyWhiteTex = 0; }
    if (audioFftTex1D != 0) { glDeleteTextures(1, &audioFftTex1D); audioFftTex1D = 0; }
    if (unitQuadVBO != 0) { glDeleteBuffers(1, &unitQuadVBO); unitQuadVBO = 0; }
    if (unitQuadVAO != 0) { glDeleteVertexArrays(1, &unitQuadVAO); unitQuadVAO = 0; }
    if (particleQuadProgram != 0) { glDeleteProgram(particleQuadProgram); particleQuadProgram = 0; }
    if (particleMotionBlurProgram != 0) { glDeleteProgram(particleMotionBlurProgram); particleMotionBlurProgram = 0; }
    if (shadowMapProgram != 0) { glDeleteProgram(shadowMapProgram); shadowMapProgram = 0; }
    if (solidPlaneProgram != 0) { glDeleteProgram(solidPlaneProgram); solidPlaneProgram = 0; }
    if (adjustmentProgram != 0) { glDeleteProgram(adjustmentProgram); adjustmentProgram = 0; }
    if (maskMatteCompositeProgram != 0) { glDeleteProgram(maskMatteCompositeProgram); maskMatteCompositeProgram = 0; }
    if (fxColorCorrectionProgram != 0) { glDeleteProgram(fxColorCorrectionProgram); fxColorCorrectionProgram = 0; }
    if (fxGaussianBlurProgram != 0) { glDeleteProgram(fxGaussianBlurProgram); fxGaussianBlurProgram = 0; }
    if (fxDirRadialBlurProgram != 0) { glDeleteProgram(fxDirRadialBlurProgram); fxDirRadialBlurProgram = 0; }
    if (fxGlowExtractProgram != 0) { glDeleteProgram(fxGlowExtractProgram); fxGlowExtractProgram = 0; }
    if (fxGlowCompositeProgram != 0) { glDeleteProgram(fxGlowCompositeProgram); fxGlowCompositeProgram = 0; }
    if (fxChromaticAberrationProgram != 0) { glDeleteProgram(fxChromaticAberrationProgram); fxChromaticAberrationProgram = 0; }
    if (fxTurbulentDisplaceProgram != 0) { glDeleteProgram(fxTurbulentDisplaceProgram); fxTurbulentDisplaceProgram = 0; }
    if (fxDisplacementMapProgram != 0) { glDeleteProgram(fxDisplacementMapProgram); fxDisplacementMapProgram = 0; }
    if (objSolidMeshProgram != 0) { glDeleteProgram(objSolidMeshProgram); objSolidMeshProgram = 0; }
    CleanupFboPool();
    UnloadBackgroundImage();
    UnloadMediaFile();

    ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplGlfw_Shutdown(); ImGui::DestroyContext();
    glfwTerminate();
    CoUninitialize();
    return 0;
}

// Part 2-3: Render Settings 모달 & Inspector Export 탭 공용 단일 렌더링 설정 UI (중복 제거)
inline void DrawRenderExportSettingsContents(bool inModal) {
    const StudioThemePalette& T = GetTheme();
    static int res_width_idx = 1;
    const int w_opts[] = { 1280, 1920, 2560, 3840 };
    const char* w_names[] = { "HD", "FHD", "QHD", "4K UHD" };
    for (int k = 0; k < 4; ++k) { if (target_render_w == w_opts[k]) res_width_idx = k; }

    float ctrlW = inModal ? 390.0f : -1.0f;
    ImGui::PushID(inModal ? 77101 : 77102);

    ImGui::Text("%s", Tr("인코더 백엔드 (Encoder Backend)", "Encoder Backend"));
    const char* backend_names[] = {
        "Windows Native (Built-in, MP4)",
        "FFmpeg (MP4, Alpha MOV, Alpha WebM)"
    };
    ImGui::SetNextItemWidth(ctrlW);
    if (ImGui::Combo("##RenderBackend", &u_render_backend_idx, backend_names, IM_ARRAYSIZE(backend_names))) {
        if (u_render_backend_idx == 0) u_render_format_idx = 0;
        SaveAppSettings();
    }
    SetHoverHint(Tr("Windows Native는 외부 ffmpeg.exe 없이 표준 MP4(H.264 + AAC)를 출력합니다. FFmpeg는 yuv444p 및 투명 알파 포맷을 지원합니다.",
        "Windows Native exports standard MP4 (H.264 + AAC) without external ffmpeg.exe. FFmpeg supports yuv444p and transparent alpha formats."));

    if (u_render_backend_idx == 0) u_render_format_idx = 0;

    ImGui::Spacing();
    ImGui::Text("%s", Tr("출력 포맷 및 코덱 (Video Export Format)", "Video Export Format & Codec"));
    ImGui::SetNextItemWidth(ctrlW);
    if (u_render_backend_idx == 0) {
        const char* native_fmt_names[] = { "Standard MP4 (H.264 + AAC, BT.709)" };
        int nativeFmtIdx = 0;
        ImGui::Combo("##RenderFmtNative", &nativeFmtIdx, native_fmt_names, IM_ARRAYSIZE(native_fmt_names));
        u_render_format_idx = 0;
        if (inModal) {
            ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
                Tr("* 색공간: BT.709 TV Range (NV12, Composition 1:1 색상 일치)",
                   "* Color Space: BT.709 TV Range (NV12, 1:1 Composition Color Match)"));
        }
    }
    else {
        const char* ffmpeg_fmt_names[] = {
            "Standard MP4 (H.264 / Opaque)",
            "Transparent MOV (Animation RLE / RGBA Alpha)",
            "Transparent WebM (VP9 / YUVA Alpha)"
        };
        ImGui::Combo("##RenderFmtFFmpeg", &u_render_format_idx, ffmpeg_fmt_names, IM_ARRAYSIZE(ffmpeg_fmt_names));
        if (u_render_format_idx > 0) {
            ImGui::TextColored(ColU32ToVec4(T.semPlay), "%s",
                Tr("* 팁: 배경을 투명하게 내보내려면 Post 탭의 Canvas Bg Color Alpha(A)를 0으로 설정하세요.",
                   "* Tip: Set Canvas Bg Color Alpha (A) to 0 in Post tab for transparent alpha export."));
        }
        else {
            ImGui::Spacing();
            ImGui::Text("%s", Tr("MP4 색공간 / 크로마 (FFmpeg)", "MP4 Chroma / Color Profile (FFmpeg)"));
            const char* chroma_names[] = {
                "BT.709 TV · YUV 4:2:0 (yuv420p, Standard)",
                "BT.709 TV · YUV 4:4:4 (yuv444p, High Fidelity)"
            };
            ImGui::SetNextItemWidth(ctrlW);
            if (ImGui::Combo("##RenderChroma", &u_render_chroma_idx, chroma_names, IM_ARRAYSIZE(chroma_names))) {
                SaveAppSettings();
            }
            SetHoverHint(Tr("yuv420p는 호환성이 높고, yuv444p는 얇은 파티클과 고채도 색 경계를 선명하게 보존합니다.",
                "yuv420p is universally playable; yuv444p preserves razor-sharp color edges and thin glowing particles."));
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text("%s", Tr("렌더링 화면 비율 (Render Aspect Ratio)", "Render Aspect Ratio"));
    const char* render_aspect_names[] = { "Match Composition", "16:9", "4:3", "1:1", "Custom (Pixels)" };
    ImGui::SetNextItemWidth(ctrlW);
    ImGui::Combo("##RenderAspect", &u_render_aspect_idx, render_aspect_names, IM_ARRAYSIZE(render_aspect_names));
    SetHoverHint(Tr("Composition 프리뷰 비율과 별개로 최종 렌더링 출력 비율을 지정할 수 있습니다.",
        "Choose the export aspect ratio independently from the Composition preview aspect ratio."));

    ImGui::Spacing();
    if (u_render_aspect_idx == 4) {
        ImGui::Text("%s", Tr("사용자 지정 출력 해상도 (Custom Pixels)", "Custom Output Resolution (Pixels)"));
        ImGui::SetNextItemWidth(inModal ? 130.0f : 110.0f);
        if (ImGui::InputInt("W##RendCustW", &u_render_custom_w, 16, 128)) {
            u_render_custom_w = std::clamp(u_render_custom_w, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
        }
        ImGui::SameLine(0, 12.0f);
        ImGui::SetNextItemWidth(inModal ? 130.0f : 110.0f);
        if (ImGui::InputInt("H##RendCustH", &u_render_custom_h, 16, 128)) {
            u_render_custom_h = std::clamp(u_render_custom_h, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
        }
    }
    else if (u_render_aspect_idx == 0 && u_aspect_ratio_idx == 4) {
        int cw = 0, ch = 0;
        ComputeRenderResolution(target_render_w, cw, ch);
        ImGui::TextColored(ColU32ToVec4(T.accent), "%s: %d x %d px",
            Tr("Composition 사용자 지정 해상도 사용", "Using Composition Custom Pixels"), cw, ch);
    }
    else {
        ImGui::Text("%s", Tr("해상도 프리셋 (Resolution Preset)", "Resolution Preset"));
        int curW = 0, curH = 0;
        ComputeRenderResolution(w_opts[res_width_idx], curW, curH);
        char combo_preview[128];
        snprintf(combo_preview, sizeof(combo_preview), "%s (%d x %d)", w_names[res_width_idx], curW, curH);
        ImGui::SetNextItemWidth(ctrlW);
        if (ImGui::BeginCombo("##ResWidth", combo_preview)) {
            for (int n = 0; n < 4; n++) {
                int optW = 0, optH = 0;
                ComputeRenderResolution(w_opts[n], optW, optH);
                char label[128];
                snprintf(label, sizeof(label), "%s (%d x %d)", w_names[n], optW, optH);
                bool is_selected = (res_width_idx == n);
                if (ImGui::Selectable(label, is_selected)) {
                    res_width_idx = n;
                    target_render_w = w_opts[n];
                }
                if (is_selected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        target_render_w = w_opts[res_width_idx];
    }

    int finalPrevW = 0, finalPrevH = 0;
    ComputeRenderResolution(target_render_w, finalPrevW, finalPrevH);
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s: %d x %d px",
        Tr("최종 출력 해상도 (짝수 보정)", "Final Output Resolution (Even-aligned)"), finalPrevW, finalPrevH);

    ImGui::Spacing();
    if (inModal) ImGui::SetNextItemWidth(260.0f);
    if (ImGui::SliderInt("Frame Rate (FPS)##RendFps", &target_render_fps, 24, 120, "%d", GetParamSliderFlags())) {
        target_render_fps = u_advanced_mode ? std::clamp(target_render_fps, 1, 240) : std::clamp(target_render_fps, 24, 120);
    }
    DrawGlossySliderGrabInt("Frame Rate (FPS)##RendFps", target_render_fps, 24, 120, "%d");
    HandleAltClickResetInt(&target_render_fps, 60, false);

    if (!inModal) {
        ImGui::Spacing();
        if (DrawStudioButton(Tr("비디오 렌더링 시작...##TabStartRenderBtn", "Start Video Render...##TabStartRenderBtn"), false, ImVec2(190.0f, 28.0f), BTN_TRANSPORT,
            Tr("타임라인 전체 길이(오디오·비디오·이미지·오토메이션·레이어 포함) 기준으로 최종 영상 렌더링을 시작합니다.",
               "Start final video export across the full master timeline duration (Audio, Video, Image, Automation, Scene Layers)."), HasRenderableTimelineContent())) {
            show_render_confirm = true;
        }
    }

    ImGui::PopID();
}

inline void RenderSingleFrame(GLFWwindow* window) {
    static bool isRenderingFrame = false;
    if (isRenderingFrame) return;
    isRenderingFrame = true;

    // Part A-1: 메인 스레드 프레임 경계에서 지연된 VST3 에디터 창 닫기 안전 처리 (audioMutex 미점유) 및 WGL 컨텍스트 보호
    ServicePendingVstGuiCloses();
    EnsureMainGlContextCurrent(window);

    // 드래그 앤 드롭된 파일 처리
    {
        std::vector<std::string> dropped;
        {
            std::lock_guard<std::mutex> lk(g_DropMutex);
            if (!g_PendingDroppedFiles.empty()) {
                dropped.swap(g_PendingDroppedFiles);
            }
        }
        for (const auto& fpath : dropped) {
            HandleDroppedFilePath(fpath, g_TargetTrackForNewMedia);
            g_TargetTrackForNewMedia = -1;
        }
    }

    if (dialogAction != 0) {
        std::string path;
        int act = dialogAction;
        int slotArg = dialogSlotArg;
        {
            std::lock_guard<std::mutex> lock(dialogMutex);
            path = dialogResultPath;
            dialogAction = 0;
        }
        if (act == 1) {
            LoadMediaFile(path, g_TargetTrackForNewMedia);
            g_TargetTrackForNewMedia = -1;
            RecordUndoHistoryIfChanged();
        }
        else if (act == 2) {
            LoadBackgroundImage(path, g_TargetTrackForNewMedia);
            g_TargetTrackForNewMedia = -1;
            RecordUndoHistoryIfChanged();
        }
        else if (act == 3) {
            LoadBackgroundVideo(path, g_TargetTrackForNewMedia);
            g_TargetTrackForNewMedia = -1;
            RecordUndoHistoryIfChanged();
        }
        else if (act == 4) SavePresetToPath(path);
        else if (act == 5) { LoadPresetFromPath(path); }
        else if (act == 6) StartRenderVideoWithPath(path, target_render_w, target_render_fps);
        else if (act == 7) {
            SaveProjectToPath(path);
            if (g_ForceCloseConfirmed) glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        else if (act == 8) { LoadProjectSectionFromPath(path, false); }
        else if (act == 9) LoadVst3PluginToSlot(slotArg, path, (float)audioSampleRate);
        else if (act == 10) {
            if (LoadObjModelFromPath(path, true)) {
                RecordUndoHistoryIfChanged();
            }
        }
        else if (act == 11) {
            if (LoadLayerMapImage(path, true, slotArg)) {
                RecordUndoHistoryIfChanged();
            }
        }
        else if (act == 12) {
            if (LoadCustomSpriteImage(path, true)) {
                RecordUndoHistoryIfChanged();
            }
        }
        else if (act == 13) {
            HandleDroppedFilePath(path, g_TargetTrackForNewMedia);
            g_TargetTrackForNewMedia = -1;
        }
        else if (act == 14) {
            bool isVid = IsVideoFileExtension(path);
            CreateMediaSceneLayerFromPath(path, isVid, g_TargetTrackForNewMedia, false);
            g_TargetTrackForNewMedia = -1;
        }
        else if (act == 15) {
            ReplaceActiveMediaLayerFile(path);
        }
    }

    if (glfwGetKey(window, GLFW_KEY_F11) == GLFW_PRESS) {
        if (!f11_pressed_last_frame) {
            static LONG_PTR s_SavedWinStyle = 0;
            static LONG_PTR s_SavedWinExStyle = 0;
            HWND hwnd = glfwGetWin32Window(window);
            isMonitorFullscreen = !isMonitorFullscreen;
            if (isMonitorFullscreen) {
                glfwGetWindowPos(window, &win_x, &win_y);
                glfwGetWindowSize(window, &win_w, &win_h);
                if (hwnd) {
                    s_SavedWinStyle = GetWindowLongPtrA(hwnd, GWL_STYLE);
                    s_SavedWinExStyle = GetWindowLongPtrA(hwnd, GWL_EXSTYLE);
                    HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                    MONITORINFO mi = {};
                    mi.cbSize = sizeof(MONITORINFO);
                    int monX = 0, monY = 0, monW = 1920, monH = 1080;
                    if (GetMonitorInfoA(hMon, &mi)) {
                        monX = mi.rcMonitor.left;
                        monY = mi.rcMonitor.top;
                        monW = mi.rcMonitor.right - mi.rcMonitor.left;
                        monH = mi.rcMonitor.bottom - mi.rcMonitor.top;
                    }
                    else {
                        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
                        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
                        monW = mode->width; monH = mode->height;
                    }
                    glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
                    // Win32 WS_BORDER / WS_THICKFRAME / DWM 1~2px 가장자리 띠 완전 제거
                    LONG_PTR fsStyle = s_SavedWinStyle;
                    fsStyle &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_BORDER | WS_DLGFRAME);
                    fsStyle |= WS_POPUP;
                    SetWindowLongPtrA(hwnd, GWL_STYLE, fsStyle);
                    LONG_PTR fsExStyle = s_SavedWinExStyle;
                    fsExStyle &= ~(WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE | WS_EX_WINDOWEDGE);
                    SetWindowLongPtrA(hwnd, GWL_EXSTYLE, fsExStyle);
                    SetWindowPos(hwnd, NULL, monX, monY, monW, monH,
                        SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
                }
                else {
                    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
                    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
                    glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
                    glfwSetWindowPos(window, 0, 0);
                    glfwSetWindowSize(window, mode->width, mode->height);
                }
                g_ResetWorkstationLayout = true;
            }
            else {
                glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_TRUE);
                if (hwnd && s_SavedWinStyle != 0) {
                    SetWindowLongPtrA(hwnd, GWL_STYLE, s_SavedWinStyle);
                    SetWindowLongPtrA(hwnd, GWL_EXSTYLE, s_SavedWinExStyle);
                    SetWindowPos(hwnd, NULL, win_x, win_y, win_w, win_h,
                        SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
                }
                else {
                    glfwSetWindowPos(window, win_x, win_y);
                    glfwSetWindowSize(window, win_w, win_h);
                }
                g_ResetWorkstationLayout = true;
            }
            ApplyWindowDwmTheme(window);
        }
        f11_pressed_last_frame = true;
    }
    else f11_pressed_last_frame = false;

    glfwGetFramebufferSize(window, &window_width, &window_height);
    if (window_width <= 0 || window_height <= 0) { isRenderingFrame = false; return; }

    // 외부 OpenGL VST3 창 닫기·전환 후에도 ImGui/OpenGL 렌더링 시작 직전 메인 WGL 컨텍스트 보장
    EnsureMainGlContextCurrent(window);
    ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplGlfw_NewFrame(); ImGui::NewFrame();

    ImGuiIO& io = ImGui::GetIO();
    bool isTyping = io.WantTextInput;

    // 사용자 입력 감지 (유휴 20 FPS 절전 스로틀링 및 적응형 해상도 판정용)
    double nowSec = glfwGetTime();
    static ImVec2 prevInputMousePos = ImVec2(-9999.0f, -9999.0f);
    bool userInputNow = (io.MousePos.x != prevInputMousePos.x || io.MousePos.y != prevInputMousePos.y)
        || (io.MouseWheel != 0.0f) || (io.MouseWheelH != 0.0f)
        || ImGui::IsMouseDown(0) || ImGui::IsMouseDown(1) || ImGui::IsMouseDown(2)
        || ImGui::IsAnyItemActive() || !io.InputQueueCharacters.empty();
    if (userInputNow) {
        g_LastUserInputTime = nowSec;
        prevInputMousePos = io.MousePos;
    }
    bool windowFocused = (glfwGetWindowAttrib(window, GLFW_FOCUSED) != 0);
    bool pausedAndIdle = (currentMode == MODE_MEDIA && !isMediaPlaying.load(std::memory_order_relaxed) && (nowSec - g_LastUserInputTime) > 1.5);
    g_IdleThrottledNow = (!isRendering && u_idle_throttle && (!windowFocused || pausedAndIdle));

    // [요청 10] Ctrl + Z (되돌리기) / Ctrl + Y (재실행) / Ctrl + S (저장)
    if (!isTyping && io.KeyCtrl) {
        if (ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
            PerformUndo();
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
            PerformRedo();
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_S, false)) {
            if (io.KeyShift) {
                if (!isDialogOpen) RequestSaveFileAsync(7, "AetherVision Project (*.avproj)\0*.avproj\0All Files\0*.*\0", "avproj");
            }
            else {
                TriggerQuickSaveProject();
            }
        }
    }

    if (!isTyping && glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS) {
        if (!f_pressed_last_frame) isPreviewFullscreen = !isPreviewFullscreen;
        f_pressed_last_frame = true;
    }
    else f_pressed_last_frame = false;

    // 9단계: 3D 뷰포트 기즈모 단축키 (Q: 선택/끄기, W: 이동, E: 회전, R: 크기 — 텍스트 입력·수정자 키 없을 때만 동작)
    if (!isTyping && !io.KeyCtrl && !io.KeyAlt && !io.KeyShift && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        if (ImGui::IsKeyPressed(ImGuiKey_Q, false)) u_gizmo_mode = GIZMO_NONE;
        else if (ImGui::IsKeyPressed(ImGuiKey_W, false)) u_gizmo_mode = GIZMO_MOVE;
        else if (ImGui::IsKeyPressed(ImGuiKey_E, false)) u_gizmo_mode = GIZMO_ROTATE;
        else if (ImGui::IsKeyPressed(ImGuiKey_R, false)) u_gizmo_mode = GIZMO_SCALE;
    }

    // 열려 있는 팝업/컨텍스트 메뉴가 있을 때는 전역 ESC가 먼저 소비하지 않고 팝업 닫기만 수행하도록 보호
    if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        isPreviewFullscreen = false;
    }

    if (!isTyping && glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) {
        if (!space_pressed_last_frame) {
            bool playingNow = isMediaPlaying.load(std::memory_order_relaxed);
            if (!playingNow) {
                TransportPlay();
            }
            else if (u_spacebar_behavior == 1) {
                TransportStop(false);
            }
            else {
                TransportPause();
            }
        }
        space_pressed_last_frame = true;
    }
    else space_pressed_last_frame = false;

    // 3분할 워크스테이션 레이아웃 좌표 계산 (Inspector 최소 크기 >= 410x300 강제)
    const float kMinInspectorW = 410.0f;
    const float kMinInspectorH = 300.0f;
    float top_menu_h = ImGui::GetFrameHeight();
    float work_h = std::max(kMinInspectorH, (float)window_height - top_menu_h);
    float upper_h = std::max(kMinInspectorH, std::floor(work_h * 0.60f));
    if (work_h > kMinInspectorH + 140.0f) {
        upper_h = std::min(upper_h, work_h - 140.0f);
    }
    float lower_h = std::max(120.0f, work_h - upper_h);
    float left_w = std::max(kMinInspectorW, std::floor((float)window_width * 0.31f));
    if ((float)window_width > kMinInspectorW + 240.0f) {
        left_w = std::min(left_w, (float)window_width - 240.0f);
    }
    float right_w = std::max(200.0f, (float)window_width - left_w);

    if (useBgVideo && bgVideoFrameReady && bgVideoBuffer) {
        glBindTexture(GL_TEXTURE_2D, bgTexture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, bgVideoW, bgVideoH, GL_RGB, GL_UNSIGNED_BYTE, bgVideoBuffer);
        bgVideoFrameReady = false;
    }

    // 오디오 스레드와 분리된 FFT 스펙트럼 갱신, VST3 샘플레이트 지연 재설정 및 Dirty-Flag 기반 타임라인 스팬 동기화
    ServicePendingVstSampleRateChanges();
    SyncAudioPlaybackSpansIfDirty();
    if (currentMode != MODE_RENDER) {
        UpdateAudioSpectrumFromRingBuffer();
    }

    // 현재 재생 시간 기준 타임라인 오토메이션 및 배경 비주얼 클립 활성화 평가
    float cur_playhead_sec = (currentMode == MODE_RENDER)
        ? ((float)render_current_frame / std::max(1, target_render_fps))
        : (float)((double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));

    EvaluateTimelineAutomations(cur_playhead_sec);
    float modDtSec = (currentMode == MODE_RENDER)
        ? (1.0f / (float)std::max(1, target_render_fps))
        : std::clamp(io.DeltaTime, 0.0005f, 0.1f);
    UpdateModulationSources(modDtSec);
    EvaluateModulationRoutes(modDtSec);
    bool showBgAtCurrentTime = IsBackgroundClipActiveAtTime(cur_playhead_sec);

    // 글로벌 화면 스포이드는 Win32 최상위 오버레이 윈도우(g_GlobalEyedropper)가 물리 픽셀 기준으로 독립 처리함
    const StudioThemePalette& T = GetTheme();
    // F11 전체화면 시 최외곽 1~2px 테두리 띠 방지 (DisplaySafeAreaPadding 및 외곽 WindowBorderSize/Rounding 밀착)
    ImGui::GetStyle().DisplaySafeAreaPadding = ImVec2(0.0f, 0.0f);
    ImGui::GetStyle().DisplayWindowPadding = ImVec2(0.0f, 0.0f);
    ImGui::GetStyle().WindowBorderSize = isMonitorFullscreen ? 0.0f : 1.0f;
    ImGui::GetStyle().WindowRounding = isMonitorFullscreen ? 0.0f : 8.0f;

    auto getTargetAspectRatio = [&](float fallbackW, float fallbackH) -> float {
        if (u_aspect_ratio_idx == 0) return 16.0f / 9.0f;
        if (u_aspect_ratio_idx == 1) return 4.0f / 3.0f;
        if (u_aspect_ratio_idx == 2) return 1.0f;
        if (u_aspect_ratio_idx == 4) {
            u_custom_aspect_w = std::clamp(u_custom_aspect_w, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
            u_custom_aspect_h = std::clamp(u_custom_aspect_h, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
            return (float)u_custom_aspect_w / (float)u_custom_aspect_h;
        }
        return fallbackW / std::max(1.0f, fallbackH);
        };

    // 프리뷰 창 렌더링 (Composition)
    if (isPreviewFullscreen && currentMode != MODE_RENDER) {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->Pos);
        ImGui::SetNextWindowSize(viewport->Size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::Begin("Fullscreen View", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus);

        float target_aspect = getTargetAspectRatio(viewport->Size.x, viewport->Size.y);
        float out_w = viewport->Size.x, out_h = out_w / target_aspect;
        if (out_h > viewport->Size.y) { out_h = viewport->Size.y; out_w = out_h * target_aspect; }
        comp_target_w = std::max(10.0f, out_w); comp_target_h = std::max(10.0f, out_h);

        ImGui::SetCursorPos(ImVec2((viewport->Size.x - out_w) * 0.5f, (viewport->Size.y - out_h) * 0.5f));
        ImVec2 fsImgMin = ImGui::GetCursorScreenPos();
        ImVec2 fsImgMax = ImVec2(fsImgMin.x + out_w, fsImgMin.y + out_h);
        if (u_bg_color[3] < 0.99f) {
            DrawCheckerboardBackground(ImGui::GetWindowDrawList(), fsImgMin, fsImgMax);
        }
        ImGui::Image((void*)(intptr_t)exportTex, ImVec2(out_w, out_h), ImVec2(0, 1), ImVec2(1, 0));
        ImGui::SetCursorScreenPos(fsImgMin);
        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("##FsViewport3DCam", ImVec2(out_w, out_h),
            ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
        bool fsViewportHov = ImGui::IsItemHovered();
        HandleCompositionCameraInteraction(fsImgMin, fsImgMax, fsViewportHov);
        DrawAndHandleViewport3DGizmo(ImGui::GetWindowDrawList(), fsImgMin, fsImgMax, fsViewportHov);
        DrawAndHandleViewportMaskOverlay(ImGui::GetWindowDrawList(), fsImgMin, fsImgMax, fsViewportHov);
        DrawPerformanceHudOverlay(ImGui::GetWindowDrawList(), fsImgMin, fsImgMax);

        static ImVec2 last_mouse_pos = ImGui::GetMousePos();
        static float mouse_timer = 0.0f;
        ImVec2 current_mouse_pos = ImGui::GetMousePos();
        if (current_mouse_pos.x != last_mouse_pos.x || current_mouse_pos.y != last_mouse_pos.y) {
            mouse_timer = 2.0f;
            last_mouse_pos = current_mouse_pos;
        }
        if (mouse_timer > 0.0f) {
            ImGui::SetCursorPos(ImVec2(viewport->WorkSize.x - 130, viewport->WorkSize.y - 60));
            if (DrawStudioButton("Shrink [ESC]", false, ImVec2(110, 36), BTN_DANGER)) isPreviewFullscreen = false;
            mouse_timer -= io.DeltaTime;
        }
        ImGui::End(); ImGui::PopStyleVar(2);
    }
    else if (currentMode != MODE_RENDER) {
        if (g_ResetWorkstationLayout) {
            ImGui::SetNextWindowPos(ImVec2(left_w, top_menu_h), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(right_w, upper_h), ImGuiCond_Always);
        }
        ImGui::Begin("Composition (Render Preview)", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ApplyMagneticSnap(window_width, window_height);

        // Part A-3 + 10단계: 비디오 캔버스 바깥 전용 상단 헤더 바 (Pre-Comp 탭 + 멀티뷰/3D 기즈모, 정확 22px 높이 & 완벽 수직 중앙 정렬)
        EnsureCompositionsInitialized();
        float hdrAvailW = std::max(120.0f, ImGui::GetContentRegionAvail().x);
        float leftTabsReqW = 8.0f;
        for (int ci = 0; ci < (int)g_Compositions.size(); ++ci) {
            leftTabsReqW += ((ci == 0) ? 84.0f : 86.0f) + ((ci > 0) ? 4.0f : 0.0f);
        }
        if ((int)g_Compositions.size() < MAX_COMPOSITIONS) {
            leftTabsReqW += 5.0f + 86.0f;
        }
        const float layoutComboW = 88.0f;
        const float camComboW = 136.0f;
        const float viewLayoutW = (u_viewport_layout == VIEW_LAYOUT_1) ? (layoutComboW + 5.0f + camComboW) : layoutComboW;
        const float gzBlockW = 306.0f;
        const float rightTotalW = viewLayoutW + 10.0f + gzBlockW;
        bool topBarTwoRows = (leftTabsReqW + 14.0f + rightTotalW > hdrAvailW);
        const float topRowH = 30.0f;
        float top_bar_height = topBarTwoRows ? (topRowH * 2.0f + 4.0f) : (topRowH + 4.0f);

        // 하단 바 1줄 vs 2줄 자동 계산 (Custom W/H 활성 또는 좁은 폭에서 겹침 원천 차단)
        float bottomRow1ReqW = 82.0f + 128.0f + ((u_aspect_ratio_idx == 4) ? 190.0f : 0.0f);
        float bottomRow2ReqW = 62.0f + 114.0f + 10.0f + 50.0f + 12.0f + 150.0f;
        bool bottomBarTwoRows = (bottomRow1ReqW + 14.0f + bottomRow2ReqW > hdrAvailW);
        float bottom_bar_height = bottomBarTwoRows ? 72.0f : 40.0f;
        {
            const float ctrlH = 22.0f;
            const float fontH = ImGui::GetFontSize();
            const float comboPadY = std::max(1.0f, std::floor((ctrlH - fontH) * 0.5f));
            ImVec2 hdrMin = ImGui::GetCursorScreenPos();
            float hdrW = hdrAvailW;
            float hdrBoxH = topBarTwoRows ? (topRowH * 2.0f) : topRowH;
            ImVec2 hdrMax(hdrMin.x + hdrW, hdrMin.y + hdrBoxH);
            DrawGlassPanelSurface(ImGui::GetWindowDrawList(), hdrMin, hdrMax, T.depth1, T.border, 4.0f, T.sheenAlpha);

            float row1Y = std::floor(hdrMin.y + (topRowH - ctrlH) * 0.5f);
            float row2Y = std::floor(hdrMin.y + topRowH + (topRowH - ctrlH) * 0.5f);

            ImGui::SetCursorScreenPos(ImVec2(hdrMin.x + 6.0f, row1Y));
            // 좌측: Composition / Pre-Comp 전환 탭 (정확 22px 높이)
            for (int ci = 0; ci < (int)g_Compositions.size(); ++ci) {
                if (ci > 0) ImGui::SameLine(0, 4.0f);
                bool isCurComp = (ci == g_ActiveCompIdx);
                char tabLbl[96];
                snprintf(tabLbl, sizeof(tabLbl), "%s##CompTab%d", g_Compositions[ci].name.c_str(), ci);
                float tabW = (ci == 0) ? 84.0f : 86.0f;
                if (DrawStudioButton(tabLbl, isCurComp, ImVec2(tabW, ctrlH),
                    isCurComp ? BTN_ACTION : BTN_TOOL,
                    (ci == 0) ? Tr("메인 컴포지션으로 전환합니다.", "Switch to Main Composition.")
                              : Tr("클릭: 이 Pre-Comp 편집 · 우클릭: Pre-Comp 삭제 메뉴.", "Left-click: edit Pre-Comp. Right-click: delete Pre-Comp."))) {
                    if (!isCurComp) SwitchActiveComposition(ci);
                }
                if (ci > 0 && ImGui::BeginPopupContextItem()) {
                    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
                    if (ImGui::MenuItem(Tr("이 Pre-Comp 삭제", "Delete This Pre-Comp"))) {
                        DeletePreComp(ci);
                        ImGui::CloseCurrentPopup();
                        ImGui::EndPopup();
                        break;
                    }
                    ImGui::EndPopup();
                }
            }
            if ((int)g_Compositions.size() < MAX_COMPOSITIONS) {
                ImGui::SameLine(0, 5.0f);
                if (DrawStudioButton("+ Pre-Comp##NewPreCompTop", false, ImVec2(86.0f, ctrlH), BTN_TRANSPORT,
                    Tr("새 중첩 Pre-Composition을 생성하고 편집 탭을 엽니다.", "Create a new nested Pre-Composition and open its tab."))) {
                    AddNewPreComp(true);
                }
            }

            // 우측(또는 좁은 폭일 때 2행): 12단계 멀티 카메라 레이아웃 전환 + 3D 기즈모 툴바 (모든 콤보/버튼 정확 22px & 수직 정중앙)
            float leftEndX = ImGui::GetItemRectMax().x;
            float rightStartX = topBarTwoRows
                ? (hdrMin.x + 6.0f)
                : std::max(leftEndX + 12.0f, hdrMax.x - rightTotalW - 6.0f);
            float rightStartY = topBarTwoRows ? row2Y : row1Y;

            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, comboPadY));
            ImGui::SetCursorScreenPos(ImVec2(rightStartX, rightStartY));
            ImGui::SetNextItemWidth(layoutComboW);
            const char* layoutItems[] = { "1 View", "2 Views", "4 Views" };
            ImGui::Combo("##ViewLayoutCombo", &u_viewport_layout, layoutItems, IM_ARRAYSIZE(layoutItems));
            SetHoverHint(Tr("3D 분할 뷰포트 레이아웃 전환 (1 View 기본값은 추가 렌더 비용 0 · Export는 항상 Active Camera 1개만 출력).",
                            "Switch 3D Viewport layout (1 View default has zero extra render cost; Export always renders Active Camera only)."));

            if (u_viewport_layout == VIEW_LAYOUT_1) {
                ImGui::SameLine(0, 5.0f);
                ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, rightStartY));
                ImGui::SetNextItemWidth(camComboW);
                const char* camItems[] = { "Active Camera", "Front", "Top", "Left", "Right", "Custom 3D View" };
                ImGui::Combo("##SingleViewCam", &g_ViewportPanes[0].camType, camItems, IM_ARRAYSIZE(camItems));
                SetHoverHint(Tr("단일 뷰 카메라 시점 선택 (Active Camera / 직교 뷰 / Custom 3D 자유 뷰).",
                                "Select camera view for the viewport (Active Camera, Ortho views, or free Custom 3D View)."));
            }
            ImGui::PopStyleVar();

            if (hdrMax.x - ImGui::GetItemRectMax().x >= gzBlockW + 8.0f) {
                ImGui::SameLine(0, 10.0f);
                ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, rightStartY));
                if (DrawStudioButton("[Q] Off##GzNone", u_gizmo_mode == GIZMO_NONE, ImVec2(52.0f, ctrlH),
                    u_gizmo_mode == GIZMO_NONE ? BTN_ACTION : BTN_TOOL, Tr("기즈모 끄기 / 일반 선택 [Q]", "Hide 3D Gizmo / Select [Q]"))) {
                    u_gizmo_mode = GIZMO_NONE;
                }
                ImGui::SameLine(0, 4.0f);
                if (DrawStudioButton("[W] Move##GzMove", u_gizmo_mode == GIZMO_MOVE, ImVec2(62.0f, ctrlH),
                    u_gizmo_mode == GIZMO_MOVE ? BTN_TRANSPORT : BTN_TOOL, Tr("3D 이동 기즈모 [W]", "3D Move Gizmo [W]"))) {
                    u_gizmo_mode = GIZMO_MOVE;
                    u_show_gizmo = true;
                }
                ImGui::SameLine(0, 4.0f);
                if (DrawStudioButton("[E] Rot##GzRot", u_gizmo_mode == GIZMO_ROTATE, ImVec2(56.0f, ctrlH),
                    u_gizmo_mode == GIZMO_ROTATE ? BTN_STATE : BTN_TOOL, Tr("3D 회전 기즈모 [E]", "3D Rotate Gizmo [E]"))) {
                    u_gizmo_mode = GIZMO_ROTATE;
                    u_show_gizmo = true;
                }
                ImGui::SameLine(0, 4.0f);
                if (DrawStudioButton("[R] Scale##GzScale", u_gizmo_mode == GIZMO_SCALE, ImVec2(60.0f, ctrlH),
                    u_gizmo_mode == GIZMO_SCALE ? BTN_ACTION : BTN_TOOL, Tr("3D 크기 기즈모 [R]", "3D Scale Gizmo [R]"))) {
                    u_gizmo_mode = GIZMO_SCALE;
                    u_show_gizmo = true;
                }
                ImGui::SameLine(0, 5.0f);
                if (DrawStudioButton(u_show_gizmo ? "Eye ON##GzEye" : "Eye OFF##GzEye", u_show_gizmo, ImVec2(56.0f, ctrlH),
                    u_show_gizmo ? BTN_TRANSPORT : BTN_TOOL, Tr("뷰포트 3D 기즈모 표시/숨김 토글", "Show or hide 3D Gizmo handles in viewport."))) {
                    u_show_gizmo = !u_show_gizmo;
                }
            }
            ImGui::SetCursorScreenPos(ImVec2(hdrMin.x, hdrMin.y + top_bar_height));
        }

        ImVec2 avail = ImGui::GetContentRegionAvail(); avail.y = std::max(10.0f, avail.y - bottom_bar_height);
        float target_aspect = getTargetAspectRatio(avail.x, avail.y);
        if (u_aspect_ratio_idx == 3) {
            comp_target_w = std::max(10.0f, avail.x);
            comp_target_h = std::max(10.0f, avail.y);
        }
        else {
            float out_w = avail.x, out_h = out_w / target_aspect;
            if (out_h > avail.y) { out_h = avail.y; out_w = out_h * target_aspect; }
            comp_target_w = std::max(10.0f, out_w); comp_target_h = std::max(10.0f, out_h);
        }

        ImVec2 viewportAreaOrigin = ImGui::GetCursorScreenPos();
        if (u_viewport_layout == VIEW_LAYOUT_1) {
            ViewportPaneState& p0 = g_ViewportPanes[0];
            ImVec2 compImgMin(viewportAreaOrigin.x + (avail.x - comp_target_w) * 0.5f,
                              viewportAreaOrigin.y + (avail.y - comp_target_h) * 0.5f);
            ImVec2 compImgMax(compImgMin.x + comp_target_w, compImgMin.y + comp_target_h);
            ImGui::SetCursorScreenPos(compImgMin);
            if (u_bg_color[3] < 0.99f) {
                DrawCheckerboardBackground(ImGui::GetWindowDrawList(), compImgMin, compImgMax);
            }
            GLuint dispTex = (p0.camType == VCAM_ACTIVE || p0.outTex == 0) ? exportTex : p0.outTex;
            ImGui::Image((void*)(intptr_t)dispTex, ImVec2(comp_target_w, comp_target_h), ImVec2(0, 1), ImVec2(1, 0));
            ImGui::SetCursorScreenPos(compImgMin);
            ImGui::SetNextItemAllowOverlap();
            ImGui::InvisibleButton("##CompViewport3DCam", ImVec2(comp_target_w, comp_target_h),
                ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
            bool compViewportHov = ImGui::IsItemHovered();
            if (p0.camType == VCAM_ACTIVE) {
                HandleCompositionCameraInteraction(compImgMin, compImgMax, compViewportHov);
                DrawAndHandleViewport3DGizmo(ImGui::GetWindowDrawList(), compImgMin, compImgMax, compViewportHov);
                DrawAndHandleViewportMaskOverlay(ImGui::GetWindowDrawList(), compImgMin, compImgMax, compViewportHov);
            }
            else {
                HandleAuxiliaryViewportCameraInteraction(p0, 0, compImgMin, compImgMax, compViewportHov);
                DrawAuxiliaryViewport3DGuides(ImGui::GetWindowDrawList(), p0, compImgMin, compImgMax, g_LastFrameSceneBaseMat, target_aspect);
            }
            DrawPerformanceHudOverlay(ImGui::GetWindowDrawList(), compImgMin, compImgMax);
        }
        else {
            // 12단계-B2: 2 Views (2x1) / 4 Views (2x2) 3D 분할 뷰포트
            int cols = 2;
            int rows = (u_viewport_layout == VIEW_LAYOUT_4) ? 2 : 1;
            int paneCount = cols * rows;
            const float gap = 4.0f;
            const float paneBarH = 24.0f;
            const float paneCtrlH = 19.0f;
            const float paneComboPadY = std::max(1.0f, std::floor((paneCtrlH - ImGui::GetFontSize()) * 0.5f));
            float cellW = std::max(60.0f, (avail.x - gap * (cols - 1)) / (float)cols);
            float cellH = std::max(60.0f, (avail.y - gap * (rows - 1)) / (float)rows);
            const char* camItems[] = { "Active Camera", "Front", "Top", "Left", "Right", "Custom 3D View" };
            ImDrawList* vpDl = ImGui::GetWindowDrawList();

            for (int pi = 0; pi < paneCount; ++pi) {
                int c = pi % cols;
                int r = pi / cols;
                ImVec2 cellMin(viewportAreaOrigin.x + c * (cellW + gap), viewportAreaOrigin.y + r * (cellH + gap));
                ImVec2 cellMax(cellMin.x + cellW, cellMin.y + cellH);
                ViewportPaneState& pane = g_ViewportPanes[pi];
                bool isActivePane = (u_active_viewport_pane == pi);

                // 셀 전용 미니 헤더 바 (영상 바깥쪽 상단 24px, 정확 19px 수직 중앙 정렬)
                ImVec2 barMax(cellMax.x, cellMin.y + paneBarH);
                DrawGlassPanelSurface(vpDl, cellMin, barMax, isActivePane ? T.controlHover : T.depth1, isActivePane ? T.accent : T.border, 3.0f, T.sheenAlpha);

                float paneItemY = std::floor(cellMin.y + (paneBarH - paneCtrlH) * 0.5f);
                ImGui::PushID(6100 + pi);
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, paneComboPadY));
                ImGui::SetCursorScreenPos(ImVec2(cellMin.x + 4.0f, paneItemY));
                ImGui::SetNextItemWidth(std::min(136.0f, std::max(84.0f, cellW - 88.0f)));
                if (ImGui::Combo("##PaneCam", &pane.camType, camItems, IM_ARRAYSIZE(camItems))) {
                    u_active_viewport_pane = pi;
                }
                ImGui::PopStyleVar();
                if (pane.camType != VCAM_ACTIVE) {
                    ImGui::SameLine(0, 4.0f);
                    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, paneItemY));
                    if (DrawStudioButton("Rst##PaneRst", false, ImVec2(32.0f, paneCtrlH), BTN_TOOL,
                        Tr("이 보조 뷰의 카메라 시점을 초기화합니다.", "Reset this auxiliary viewport camera."))) {
                        ResetViewportPaneCamera(pane);
                    }
                    ImGui::SameLine(0, 3.0f);
                    if (DrawStudioButton(g_ShowViewportGuides ? "Grid##PaneG" : "NoGd##PaneG", g_ShowViewportGuides, ImVec2(38.0f, paneCtrlH), BTN_TOOL,
                        Tr("보조 뷰의 3D 가이드(카메라 절두체·Null·바운딩 박스) 표시 전환.", "Toggle 3D spatial guides (camera frustum, Nulls, bounding boxes)."))) {
                        g_ShowViewportGuides = !g_ShowViewportGuides;
                    }
                }
                ImGui::PopID();

                // 셀 내부 비디오 캔버스 영역
                ImVec2 subAvail(cellW, std::max(10.0f, cellH - paneBarH - 1.0f));
                float pW = subAvail.x, pH = pW / std::max(0.1f, target_aspect);
                if (pH > subAvail.y) { pH = subAvail.y; pW = pH * std::max(0.1f, target_aspect); }
                ImVec2 imgMin(cellMin.x + (subAvail.x - pW) * 0.5f, cellMin.y + paneBarH + 1.0f + (subAvail.y - pH) * 0.5f);
                ImVec2 imgMax(imgMin.x + pW, imgMin.y + pH);

                vpDl->AddRectFilled(ImVec2(cellMin.x, cellMin.y + paneBarH), cellMax, T.canvasBg);
                if (u_bg_color[3] < 0.99f) {
                    DrawCheckerboardBackground(vpDl, imgMin, imgMax);
                }
                GLuint pTex = (pane.camType == VCAM_ACTIVE || pane.outTex == 0) ? exportTex : pane.outTex;
                ImGui::SetCursorScreenPos(imgMin);
                ImGui::Image((void*)(intptr_t)pTex, ImVec2(pW, pH), ImVec2(0, 1), ImVec2(1, 0));

                char btnId[32];
                snprintf(btnId, sizeof(btnId), "##PaneInteract%d", pi);
                ImGui::SetCursorScreenPos(imgMin);
                ImGui::SetNextItemAllowOverlap();
                ImGui::InvisibleButton(btnId, ImVec2(pW, pH),
                    ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
                bool pHov = ImGui::IsItemHovered();
                if (pHov && (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1) || ImGui::IsMouseClicked(2))) {
                    u_active_viewport_pane = pi;
                }

                if (pane.camType == VCAM_ACTIVE) {
                    HandleCompositionCameraInteraction(imgMin, imgMax, pHov);
                    DrawAndHandleViewport3DGizmo(vpDl, imgMin, imgMax, pHov);
                    DrawAndHandleViewportMaskOverlay(vpDl, imgMin, imgMax, pHov);
                    if (pi == 0) DrawPerformanceHudOverlay(vpDl, imgMin, imgMax);
                }
                else {
                    HandleAuxiliaryViewportCameraInteraction(pane, pi, imgMin, imgMax, pHov);
                    DrawAuxiliaryViewport3DGuides(vpDl, pane, imgMin, imgMax, g_LastFrameSceneBaseMat, target_aspect);
                }

                vpDl->AddRect(cellMin, cellMax, isActivePane ? T.accent : T.border, 3.0f, 0, isActivePane ? 1.25f : 1.0f);
            }
        }

        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - bottom_bar_height);
        ImGui::Separator();
        const float botCtrlH = 24.0f;
        const float botPadY = std::max(1.0f, std::floor((botCtrlH - ImGui::GetFontSize()) * 0.5f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, botPadY));
        ImGui::AlignTextToFramePadding();
        ImGui::Text("Aspect Ratio:"); ImGui::SameLine(0, 6.0f); ImGui::SetNextItemWidth(128.0f);
        const char* comp_aspect_ratios[] = { "16:9", "4:3", "1:1", "User (Free)", "Custom (Pixels)" };
        ImGui::Combo("##CompAspect", &u_aspect_ratio_idx, comp_aspect_ratios, IM_ARRAYSIZE(comp_aspect_ratios));
        SetHoverHint(Tr("화면 비율: 표준 영상 비율, 자유 크기 또는 사용자 지정 픽셀(64px ~ 7680px)을 선택합니다.",
            "Aspect Ratio: Select standard video aspect ratio, Free resize, or Custom Pixel dimensions (64px ~ 7680px)."));

        if (u_aspect_ratio_idx == 4) {
            ImGui::SameLine(0, 10.0f);
            ImGui::AlignTextToFramePadding();
            ImGui::Text("W:"); ImGui::SameLine(0, 4.0f);
            ImGui::SetNextItemWidth(68.0f);
            if (ImGui::InputInt("##CustW", &u_custom_aspect_w, 0, 0)) {
                u_custom_aspect_w = std::clamp(u_custom_aspect_w, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
            }
            SetHoverHint("Custom Width in Pixels (Clamped between 64 and 7680).");

            ImGui::SameLine(0, 8.0f);
            ImGui::AlignTextToFramePadding();
            ImGui::Text("H:"); ImGui::SameLine(0, 4.0f);
            ImGui::SetNextItemWidth(68.0f);
            if (ImGui::InputInt("##CustH", &u_custom_aspect_h, 0, 0)) {
                u_custom_aspect_h = std::clamp(u_custom_aspect_h, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
            }
            SetHoverHint("Custom Height in Pixels (Clamped between 64 and 7680).");
        }

        // 프리뷰 해상도 스케일 콤보박스 (고정 크기, 최종 렌더링에는 영향 없음; 좁은 폭에서는 2행으로 자연 줄바꿈)
        if (!bottomBarTwoRows) ImGui::SameLine(0, 12.0f);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s", Tr("프리뷰:", "Preview:"));
        ImGui::SameLine(0, 6.0f);
        ImGui::SetNextItemWidth(114.0f);
        const char* preview_res_opts[] = { "Full (100%)", "Half (50%)", "Third (33%)", "Quarter (25%)" };
        if (ImGui::Combo("##CompPreviewRes", &u_preview_res_scale, preview_res_opts, IM_ARRAYSIZE(preview_res_opts))) {
            g_ActivePreviewScaleIdx = u_preview_res_scale;
            g_AdaptiveRecoverTimer = 0.0f;
            u_gpu_perf_profile = 3;
            SaveAppSettings();
        }
        SetHoverHint(Tr("Composition 프리뷰 FBO 해상도 스케일입니다. 최종 영상 렌더링은 항상 100% 원본 해상도로 출력됩니다.",
            "Composition preview FBO resolution scale. Final video export always renders at 100% full resolution."));

        ImGui::SameLine(0, 10.0f);
        if (DrawStudioButton("HUD##CompHudToggle", u_show_perf_hud, ImVec2(50.0f, botCtrlH), BTN_STATE,
            Tr("Composition 우측 상단 실시간 성능 HUD를 켜거나 끕니다.", "Toggle the real-time Performance HUD overlay in the top-right of Composition View."))) {
            u_show_perf_hud = !u_show_perf_hud;
            SaveAppSettings();
        }

        float afterHudLocalX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + 12.0f;
        float contentRightLocalX = ImGui::GetWindowContentRegionMax().x;
        float fsBtnLocalX = std::max(afterHudLocalX, contentRightLocalX - 150.0f);
        ImGui::SameLine(fsBtnLocalX);
        if (DrawStudioButton("[F] Fullscreen", false, ImVec2(150.0f, botCtrlH), BTN_ACTION, "Fullscreen [F]: Expand render preview across the viewport.")) {
            isPreviewFullscreen = true;
        }
        ImGui::PopStyleVar();
        ImGui::End();
    }

    // 적응형 프리뷰 해상도 평가 (최종 렌더링 중에는 무조건 100% Full 고정)
    // Part A-1(b): 4슬롯 FBO 캐시 풀 + 강화된 히스테리시스(연속 초과 프레임 & 2.0초 쿨다운)로 스케일 전환 스톨/진동 원천 차단
    static int s_AdaptiveOverBudgetStreak = 0;
    if (isRendering) {
        g_ActivePreviewScaleIdx = 0;
        g_AdaptiveRecoverTimer = 0.0f;
        g_AdaptiveDownshiftCooldown = 0.0f;
        s_AdaptiveOverBudgetStreak = 0;
    }
    else if (!u_adaptive_res) {
        g_ActivePreviewScaleIdx = u_preview_res_scale;
        g_AdaptiveRecoverTimer = 0.0f;
        g_AdaptiveDownshiftCooldown = 0.0f;
        s_AdaptiveOverBudgetStreak = 0;
    }
    else {
        if (g_ActivePreviewScaleIdx < u_preview_res_scale) {
            g_ActivePreviewScaleIdx = u_preview_res_scale;
        }
        bool playingNow = (currentMode == MODE_REALTIME) || isMediaPlaying.load(std::memory_order_relaxed);
        bool draggingControl = ImGui::IsAnyItemActive() || ImGui::IsMouseDragging(0) || (io.MouseWheel != 0.0f);
        bool activeMotion = playingNow || draggingControl;
        float dtSafe = std::clamp(io.DeltaTime, 0.0f, 0.1f);
        int fpsCap = GetTargetFpsFromLimitIdx(u_preview_fps_limit);
        float budgetMs = (fpsCap == 30) ? 35.0f : ((fpsCap == 120) ? 10.0f : 18.0f);

        if (activeMotion) {
            g_AdaptiveRecoverTimer = 0.0f;
            g_AdaptiveDownshiftCooldown = std::max(0.0f, g_AdaptiveDownshiftCooldown - dtSafe);
            if (!g_IdleThrottledNow && g_PerfEmaFrameMs > budgetMs * 1.12f) {
                s_AdaptiveOverBudgetStreak++;
                if (s_AdaptiveOverBudgetStreak >= 8 && g_AdaptiveDownshiftCooldown <= 0.0f) {
                    if (g_ActivePreviewScaleIdx == 0) g_ActivePreviewScaleIdx = 1;      // Full -> Half
                    else if (g_ActivePreviewScaleIdx < 3) g_ActivePreviewScaleIdx = 3;  // Half/Third -> Quarter
                    g_AdaptiveDownshiftCooldown = 2.0f;
                    s_AdaptiveOverBudgetStreak = 0;
                }
            }
            else {
                s_AdaptiveOverBudgetStreak = 0;
            }
        }
        else {
            s_AdaptiveOverBudgetStreak = 0;
            if (g_ActivePreviewScaleIdx > u_preview_res_scale) {
                g_AdaptiveRecoverTimer += dtSafe;
                if (g_AdaptiveRecoverTimer >= 1.8f) {
                    g_ActivePreviewScaleIdx = u_preview_res_scale;
                    g_AdaptiveRecoverTimer = 0.0f;
                }
            }
            else {
                g_AdaptiveRecoverTimer = 0.0f;
            }
        }
    }

    int base_w = std::max(1, (int)comp_target_w);
    int base_h = std::max(1, (int)comp_target_h);
    if (isRendering) {
        base_w = render_w_fixed;
        base_h = render_h_fixed;
    }
    else if (u_aspect_ratio_idx == 4) {
        int cw = std::clamp(u_custom_aspect_w, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
        int ch = std::clamp(u_custom_aspect_h, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
        const int MAX_PREVIEW_FBO_DIM = 2560;
        if (cw > MAX_PREVIEW_FBO_DIM || ch > MAX_PREVIEW_FBO_DIM) {
            float scale = (float)MAX_PREVIEW_FBO_DIM / (float)std::max(cw, ch);
            base_w = std::max(MIN_CUSTOM_RES, (int)std::round(cw * scale));
            base_h = std::max(MIN_CUSTOM_RES, (int)std::round(ch * scale));
        }
        else {
            base_w = cw;
            base_h = ch;
        }
    }

    float activePreviewScale = isRendering ? 1.0f : GetPreviewScaleFactor(g_ActivePreviewScaleIdx);
    float activeGlowScale = isRendering ? 1.0f : GetGlowScaleFactor(u_preview_glow_scale);
    int target_w = isRendering ? base_w : std::max(32, (int)std::round((float)base_w * activePreviewScale));
    int target_h = isRendering ? base_h : std::max(32, (int)std::round((float)base_h * activePreviewScale));
    int blur_w = isRendering ? target_w : std::max(16, (int)std::round((float)target_w * activeGlowScale));
    int blur_h = isRendering ? target_h : std::max(16, (int)std::round((float)target_h * activeGlowScale));

    float current_aspect = (float)base_w / (float)std::max(1, base_h);
    ResizeFBO(target_w, target_h, blur_w, blur_h);

    DrawPerformanceSettingsModal();

    if (g_ShowError) { ImGui::OpenPopup("Application Error"); g_ShowError = false; }
    if (ImGui::BeginPopupModal("Application Error", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(ColU32ToVec4(T.semStopMute), "%s", Tr("오류가 발생했습니다:", "An error occurred:"));
        static char errBuf[2048];
        strncpy(errBuf, g_ErrorMessage.c_str(), sizeof(errBuf) - 1);
        errBuf[sizeof(errBuf) - 1] = '\0';
        ImGui::InputTextMultiline("##ErrorText", errBuf, sizeof(errBuf), ImVec2(500, 150), ImGuiInputTextFlags_ReadOnly);
        if (DrawStudioButton(Tr("닫기##ErrClose", "Close##ErrClose"), false, ImVec2(120, 30), BTN_ACTION) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    if (g_ShowExitConfirmModal) {
        ImGui::OpenPopup("Unsaved Changes");
        g_ShowExitConfirmModal = false;
    }
    if (ImGui::BeginPopupModal("Unsaved Changes", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(ColU32ToVec4(T.semState), "%s", Tr("프로젝트에 저장되지 않은 변경 사항이 있습니다.", "You have unsaved changes in this project."));
        ImGui::Text("%s", Tr("종료하기 전에 변경 사항을 저장하시겠습니까?", "Would you like to save your changes before exiting?"));
        ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

        if (DrawStudioButton(Tr("저장 후 종료##SaveExit", "Save & Exit##SaveExit"), false, ImVec2(180, 36), BTN_TRANSPORT)) {
            g_ForceCloseConfirmed = true;
            if (!currentProjectPath.empty()) {
                SaveProjectToPath(currentProjectPath);
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
            else {
                RequestSaveFileAsync(7, "AetherVision Project (*.avproj)\0*.avproj\0All Files\0*.*\0", "avproj");
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (DrawStudioButton(Tr("저장 안 함##ExitNoSave", "Exit Without Saving##ExitNoSave"), false, ImVec2(195, 36), BTN_DANGER)) {
            g_ForceCloseConfirmed = true;
            glfwSetWindowShouldClose(window, GLFW_TRUE);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (DrawStudioButton(Tr("취소##ExitCancel", "Cancel##ExitCancel"), false, ImVec2(110, 36), BTN_ACTION) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            g_ForceCloseConfirmed = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (g_ShowAdvancedModeConfirmModal) {
        ImGui::OpenPopup("Advanced Mode Warning");
        g_ShowAdvancedModeConfirmModal = false;
    }
    if (ImGui::BeginPopupModal("Advanced Mode Warning", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(ColU32ToVec4(T.semStopMute), "%s",
            Tr("고급 모드 (파라미터 입력 제한 해제) 경고", "Advanced Mode (Unlock Parameter Limits) Warning"));
        ImGui::Separator();
        ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + 460.0f);
        ImGui::TextUnformatted(Tr(
            "고급 모드를 활성화하면 슬라이더 및 수치 입력의 최솟값·최댓값 제한이 해제됩니다. 극단적인 수치를 입력할 경우 과도한 GPU/메모리 부하, 렌더링 왜곡, 또는 프로그램 불안정이 발생할 수 있습니다. 계속하시겠습니까?",
            "Enabling Advanced Mode unlocks minimum and maximum limits on sliders and numeric inputs. Entering extreme values may cause excessive GPU/memory load, visual distortion, or application instability. Do you want to continue?"));
        ImGui::PopTextWrapPos();
        ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
        if (DrawStudioButton(Tr("확인 (Enable)##AdvEnableBtn", "Enable##AdvEnableBtn"), false, ImVec2(150, 32), BTN_DANGER)) {
            u_advanced_mode = true;
            SaveAppSettings();
            g_SaveStatusText = Tr("고급 모드 활성화됨 [ADV]", "Advanced Mode Enabled [ADV]");
            g_SaveStatusTimer = 3.0f;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine(0, 10.0f);
        if (DrawStudioButton(Tr("취소 (Cancel)##AdvCancelBtn", "Cancel##AdvCancelBtn"), false, ImVec2(120, 32), BTN_ACTION) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    lim_accum_time += io.DeltaTime;
    if (lim_accum_time >= lim_graph_speed) {
        lim_hist_in[lim_hist_idx] = meter_in;
        lim_hist_out[lim_hist_idx] = meter_out;
        lim_hist_gr[lim_hist_idx] = meter_gr;
        lim_hist_idx = (lim_hist_idx + 1) % LIM_HIST_SIZE;
        lim_accum_time = 0.0f;
    }

    float dt_scale = (currentMode == MODE_RENDER) ? 1.0f : (io.DeltaTime * 60.0f);

    if (currentMode == MODE_RENDER) {
        ImGui::SetNextWindowPos(ImVec2(window_width * 0.5f, window_height * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::Begin("Render Status", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::SetWindowFontScale(1.8f); ImGui::TextColored(ColU32ToVec4(T.accent), "RENDERING IN PROGRESS..."); ImGui::SetWindowFontScale(1.0f);

        float progress = (float)render_current_frame / (float)std::max(1, render_total_frames);
        ImGui::ProgressBar(progress, ImVec2(500, 28), "");

        static double render_start_time = 0.0;
        if (render_current_frame == 0) render_start_time = glfwGetTime();
        double elapsed = glfwGetTime() - render_start_time;
        double fps = render_current_frame / std::max(0.001, elapsed);
        int remaining_frames = render_total_frames - render_current_frame;
        double eta_sec = remaining_frames / std::max(0.001, fps);
        int eta_mins = (int)eta_sec / 60;
        int eta_secs = (int)eta_sec % 60;

        ImGui::Text("Backend: %s", g_NativeMp4Render.active ? "Windows Native MP4 (Media Foundation, BT.709)" : "FFmpeg (BT.709)");
        ImGui::Text("Progress: %.1f%%", progress * 100.0f);
        ImGui::Text("Frame: %d / %d", render_current_frame, render_total_frames);
        ImGui::Text("Speed: %.1f fps", fps);
        if (render_current_frame > 10) ImGui::Text("Estimated Time Remaining: %02d:%02d", eta_mins, eta_secs);
        else ImGui::Text("Estimated Time Remaining: Calculating...");

        ImGui::Spacing();
        if (DrawStudioButton("Cancel Render", false, ImVec2(150, 40), BTN_DANGER)) {
            StopRenderVideo(false);
        }
        else if (render_current_frame >= render_total_frames) {
            StopRenderVideo(true);
        }
        ImGui::End();

        if (isRendering) {
            double frame_time = (double)render_current_frame / (double)std::max(1, target_render_fps);
            double next_frame_time = (double)(render_current_frame + 1) / (double)std::max(1, target_render_fps);
            int render_sr_int = std::max(1, audioSampleRate.load(std::memory_order_relaxed));
            double render_sr = (double)render_sr_int;
            ma_uint64 startFrame = (ma_uint64)std::max<long long>(0LL, std::llround(frame_time * render_sr));
            ma_uint64 nextFrame = (ma_uint64)std::max<long long>((long long)startFrame + 1LL, std::llround(next_frame_time * render_sr));
            int frames_to_process = std::clamp((int)(nextFrame - startFrame), 1, 8192);
            static std::vector<float> renderMixBuf;
            renderMixBuf.assign((size_t)frames_to_process * 2, 0.0f);
            {
                std::lock_guard<std::mutex> lock(audioMutex);
                timeline_pos.store(startFrame, std::memory_order_relaxed);
                bool anyAud = MixTimelineAudioChunk(startFrame, frames_to_process, render_sr_int, g_AudioPlaybackSpans, renderMixBuf.data(), nullptr, nullptr, 64);
                ProcessAudioChunk(renderMixBuf.data(), nullptr, frames_to_process, 2, (float)render_sr, true);
                (void)anyAud;
            }
            global_time_val += u_flow_speed * 0.007f * dt_scale;
            render_current_frame++;
        }
    }
    else if (!isPreviewFullscreen) {

        if (show_render_settings) {
            ImGui::OpenPopup("Render Settings");
            show_render_settings = false;
        }
        if (ImGui::BeginPopupModal("Render Settings", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
            DrawRenderExportSettingsContents(true);
            ImGui::Spacing();
            if (DrawStudioButton(Tr("닫기##RenderSetClose", "Close##RenderSetClose"), false, ImVec2(120, 30), BTN_ACTION) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (show_render_confirm) {
            ImGui::OpenPopup("Start Render");
            show_render_confirm = false;
        }
        if (ImGui::BeginPopupModal("Start Render", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
            if (u_render_backend_idx == 0) u_render_format_idx = 0;
            int rw = 0, rh = 0;
            ComputeRenderResolution(target_render_w, rw, rh);

            double exportDurSec = std::max(0.1, ComputeMasterTimelineDurationSec());
            int est_total_frames = std::max(1, (int)std::llround(exportDurSec * (double)target_render_fps));
            bool effectiveNative = (u_render_backend_idx == 0);
            bool hasAudioTracks = HasAnyAudioClipOnTimeline();

            ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("렌더링 출력 요약 (Render Summary)", "Render Information Summary"));
            ImGui::Separator();
            ImGui::Text("Backend: %s", effectiveNative ? "Windows Native (Built-in Media Foundation)" : "FFmpeg");
            ImGui::Text("Resolution: %d x %d px", rw, rh);
            ImGui::Text("Frame Rate: %d FPS", target_render_fps);
            ImGui::Text("Duration: %.2f sec (%d frames) | Audio: %s", (float)exportDurSec, est_total_frames,
                hasAudioTracks ? Tr("다중 트랙 믹스", "Multi-Track Mix") : Tr("없음 (비디오 전용)", "None (Video Only)"));
            if (u_render_format_idx == 1) ImGui::TextColored(ColU32ToVec4(T.semPlay), "Format: Transparent MOV (Animation RLE RGBA, BT.709 Full)");
            else if (u_render_format_idx == 2) ImGui::TextColored(ColU32ToVec4(T.semPlay), "Format: Transparent WebM (VP9 YUVA420p, BT.709 TV)");
            else if (effectiveNative) ImGui::TextColored(ColU32ToVec4(T.accent), "Format: Native MP4 (H.264 NV12 + AAC, BT.709 TV)");
            else ImGui::TextColored(ColU32ToVec4(T.accent), "Format: FFmpeg MP4 (H.264 %s + Audio, BT.709 TV)", (u_render_chroma_idx == 1) ? "yuv444p" : "yuv420p");

            float est_bitrate_kbps = (rw * rh * target_render_fps * (u_render_format_idx == 1 ? 0.6f : 0.1f)) / 1000.0f;
            float total_mb = ((float)exportDurSec * (est_bitrate_kbps + (hasAudioTracks ? 256.0f : 0.0f))) / 8192.0f;
            float est_render_sec = est_total_frames / 60.0f;

            ImGui::Separator();
            ImGui::Text("Estimated Render Time (at 60fps speed): ~%02d:%02d", (int)est_render_sec / 60, (int)est_render_sec % 60);
            if (total_mb > 1024.0f) ImGui::TextColored(ColU32ToVec4(T.semState), "Estimated Storage Size: %.2f GB", total_mb / 1024.0f);
            else ImGui::TextColored(ColU32ToVec4(T.accent), "Estimated Storage Size: %.1f MB", total_mb);

            ImGui::Spacing(); ImGui::Spacing();
            if (DrawStudioButton(Tr("파일 선택 및 시작##StartRendBtn", "Select File & Start##StartRendBtn"), false, ImVec2(175, 40), BTN_TRANSPORT)) {
                if (u_render_format_idx == 1) RequestSaveFileAsync(6, "Alpha MOV Video (*.mov)\0*.mov\0All Files\0*.*\0", "mov");
                else if (u_render_format_idx == 2) RequestSaveFileAsync(6, "WebM Alpha Video (*.webm)\0*.webm\0All Files\0*.*\0", "webm");
                else RequestSaveFileAsync(6, "MP4 Video (*.mp4)\0*.mp4\0All Files\0*.*\0", "mp4");
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (DrawStudioButton(Tr("취소##CancelRendBtn", "Cancel##CancelRendBtn"), false, ImVec2(110, 40), BTN_DANGER) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        // Crop Media 창 (선택된 LAYER_MEDIA의 개별 mediaUvMin/Max 및 Fit Mode 편집; 레거시 bgTexture 폴백 지원)
        if (show_crop_window) {
            EnsureActiveFormLayerValid();
            FormLayer* cropMediaLayer = nullptr;
            if (!g_FormLayers.empty() && g_FormLayers[active_form_layer_idx].layerType == LAYER_MEDIA && !g_FormLayers[active_form_layer_idx].mediaPath.empty()) {
                cropMediaLayer = &g_FormLayers[active_form_layer_idx];
            }
            else {
                for (auto& ly : g_FormLayers) {
                    if (ly.layerType == LAYER_MEDIA && !ly.mediaPath.empty()) { cropMediaLayer = &ly; break; }
                }
            }

            GLuint cropTex = 0;
            int cropTexW = 1, cropTexH = 1;
            float* cropUvMinPtr = u_bg_uv_min;
            float* cropUvMaxPtr = u_bg_uv_max;
            int*   cropFitPtr   = &u_bg_fit_mode;
            std::string cropTargetTitle = "Legacy Media";
            if (cropMediaLayer) {
                float curPhSec = (float)((double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));
                float mSec = 0.0f;
                int curCompIdCrop = g_Compositions[g_ActiveCompIdx].compId;
                ResolveMediaLayerClipTime(curCompIdCrop, *cropMediaLayer, curPhSec, mSec);
                cropTex = UpdateAndGetMediaLayerTexture(*cropMediaLayer, mSec, false, cropTexW, cropTexH);
                cropUvMinPtr = cropMediaLayer->mediaUvMin;
                cropUvMaxPtr = cropMediaLayer->mediaUvMax;
                cropFitPtr   = &cropMediaLayer->mediaFitMode;
                cropTargetTitle = cropMediaLayer->name;
            }
            else if (useBgImage && bgTexture != 0) {
                cropTex = bgTexture;
                cropTexW = std::max(1, loaded_bg_w);
                cropTexH = std::max(1, loaded_bg_h);
            }

            if (cropTex == 0) {
                show_crop_window = false;
            }
            else {
            ImGui::SetNextWindowSizeConstraints(ImVec2(620, 560), ImVec2(2000, 2000));
            ImGui::Begin("Crop Media", &show_crop_window, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse);
            ApplyMagneticSnap(window_width, window_height);

            if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) show_crop_window = false;

            ImGui::TextColored(ColU32ToVec4(T.accent), "%s: %s (%dx%d)", Tr("편집 중인 미디어 레이어", "Editing Media Layer"), cropTargetTitle.c_str(), cropTexW, cropTexH);
            ImGui::SameLine(ImGui::GetWindowWidth() - 145);
            if (DrawStudioButton("Reset Full Image", false, ImVec2(130, 24), BTN_ACTION)) {
                crop_aspect_idx = 3;
                cropUvMinPtr[0] = 0.0f; cropUvMinPtr[1] = 0.0f;
                cropUvMaxPtr[0] = 1.0f; cropUvMaxPtr[1] = 1.0f;
                if (cropMediaLayer && cropMediaLayer == &g_FormLayers[active_form_layer_idx]) SyncFormLayerToGlobals(*cropMediaLayer);
                SyncActiveCompFromGlobals();
                RecordUndoHistoryIfChanged();
            }

            float comp_aspect = std::max(0.1f, comp_target_w / comp_target_h);
            if (ImGui::Combo("Crop Ratio", &crop_aspect_idx, "16:9\0" "4:3\0" "1:1\0" "Free\0" "Match Composition Ratio\0\0")) {
                float target_r = 0.0f;
                if (crop_aspect_idx == 0) target_r = 16.0f / 9.0f;
                else if (crop_aspect_idx == 1) target_r = 4.0f / 3.0f;
                else if (crop_aspect_idx == 2) target_r = 1.0f;
                else if (crop_aspect_idx == 4) target_r = comp_aspect;
                if (target_r > 0.0f && cropTexW > 0 && cropTexH > 0) {
                    float img_r = (float)cropTexW / (float)cropTexH;
                    float cx = (cropUvMinPtr[0] + cropUvMaxPtr[0]) * 0.5f;
                    float cy = (cropUvMinPtr[1] + cropUvMaxPtr[1]) * 0.5f;
                    float w = cropUvMaxPtr[0] - cropUvMinPtr[0];
                    float h = cropUvMaxPtr[1] - cropUvMinPtr[1];
                    float uv_ratio = target_r / img_r;
                    if (w / std::max(0.001f, h) > uv_ratio) w = h * uv_ratio;
                    else h = w / uv_ratio;
                    if (w > 1.0f) { w = 1.0f; h = w / uv_ratio; }
                    if (h > 1.0f) { h = 1.0f; w = h * uv_ratio; }
                    cropUvMinPtr[0] = std::clamp(cx - w * 0.5f, 0.0f, 1.0f - w);
                    cropUvMaxPtr[0] = cropUvMinPtr[0] + w;
                    cropUvMinPtr[1] = std::clamp(cy - h * 0.5f, 0.0f, 1.0f - h);
                    cropUvMaxPtr[1] = cropUvMinPtr[1] + h;
                }
                if (cropMediaLayer && cropMediaLayer == &g_FormLayers[active_form_layer_idx]) SyncFormLayerToGlobals(*cropMediaLayer);
                SyncActiveCompFromGlobals();
                RecordUndoHistoryIfChanged();
            }

            if (ImGui::Combo("Media Fit Mode", cropFitPtr,
                "Fill / Cover (Crop to fill viewport)\0"
                "Keep Ratio / Contain (Fit inside viewport)\0"
                "Stretch (Fill viewport)\0"
                "Native Size (1:1 Pixel Dimensions)\0\0")) {
                if (cropMediaLayer && cropMediaLayer == &g_FormLayers[active_form_layer_idx]) SyncFormLayerToGlobals(*cropMediaLayer);
                SyncActiveCompFromGlobals();
                RecordUndoHistoryIfChanged();
            }

            float locked_ratio = 0.0f;
            if (crop_aspect_idx == 0) locked_ratio = 16.0f / 9.0f;
            else if (crop_aspect_idx == 1) locked_ratio = 4.0f / 3.0f;
            else if (crop_aspect_idx == 2) locked_ratio = 1.0f;
            else if (crop_aspect_idx == 4) locked_ratio = comp_aspect;

            int px = (int)(cropUvMinPtr[0] * cropTexW);
            int py = (int)(cropUvMinPtr[1] * cropTexH);
            int pw = (int)((cropUvMaxPtr[0] - cropUvMinPtr[0]) * cropTexW);
            int ph = (int)((cropUvMaxPtr[1] - cropUvMinPtr[1]) * cropTexH);

            bool manual_edit = false;
            if (crop_aspect_idx == 3) {
                ImGui::PushItemWidth(115.0f);
                if (ImGui::InputInt("X", &px)) manual_edit = true; ImGui::SameLine(0, 12.0f);
                if (ImGui::InputInt("Y", &py)) manual_edit = true; ImGui::SameLine(0, 12.0f);
                if (ImGui::InputInt("W", &pw)) manual_edit = true; ImGui::SameLine(0, 12.0f);
                if (ImGui::InputInt("H", &ph)) manual_edit = true;
                ImGui::PopItemWidth();
            }
            else {
                ImGui::Text("Cropped Region: %d x %d px  (Pos: %d, %d)", pw, ph, px, py);
            }

            if (manual_edit) {
                cropUvMinPtr[0] = std::clamp((float)px / cropTexW, 0.0f, 0.98f);
                cropUvMinPtr[1] = std::clamp((float)py / cropTexH, 0.0f, 0.98f);
                cropUvMaxPtr[0] = std::clamp((float)(px + pw) / cropTexW, cropUvMinPtr[0] + 0.02f, 1.0f);
                cropUvMaxPtr[1] = std::clamp((float)(py + ph) / cropTexH, cropUvMinPtr[1] + 0.02f, 1.0f);
                if (cropMediaLayer && cropMediaLayer == &g_FormLayers[active_form_layer_idx]) SyncFormLayerToGlobals(*cropMediaLayer);
                SyncActiveCompFromGlobals();
            }
            ImGui::Spacing();

            float img_aspect = (float)cropTexW / std::max(1.0f, (float)cropTexH);
            float ui_w = 560.0f, ui_h = ui_w / img_aspect;
            if (ui_h > 420.0f) { ui_h = 420.0f; ui_w = ui_h * img_aspect; }

            ImVec2 p_min = ImGui::GetCursorScreenPos();
            ImVec2 p_max = ImVec2(p_min.x + ui_w, p_min.y + ui_h);
            ImGui::Image((void*)(intptr_t)cropTex, ImVec2(ui_w, ui_h), ImVec2(0, 1), ImVec2(1, 0));

            ImVec2 rect_min = ImVec2(p_min.x + cropUvMinPtr[0] * ui_w, p_min.y + (1.0f - cropUvMaxPtr[1]) * ui_h);
            ImVec2 rect_max = ImVec2(p_min.x + cropUvMaxPtr[0] * ui_w, p_min.y + (1.0f - cropUvMinPtr[1]) * ui_h);

            ImGui::SetCursorScreenPos(ImVec2(p_min.x - 20.0f, p_min.y - 20.0f));
            ImGui::InvisibleButton("##CropArea", ImVec2(ui_w + 40.0f, ui_h + 40.0f));

            static int dragging_handle = -1;
            static ImVec2 drag_start_uv_min, drag_start_uv_max, click_mpos;
            float hr = 12.0f;
            ImVec2 mpos = ImGui::GetMousePos();

            int hovered_handle = -1;
            if (ImGui::IsItemHovered() || dragging_handle != -1) {
                hovered_handle = GetHoveredHandle(mpos, ImVec2(rect_min.x, rect_min.y), ImVec2(rect_max.x, rect_min.y), ImVec2(rect_min.x, rect_max.y), ImVec2(rect_max.x, rect_max.y), hr);
                int cursor_handle = dragging_handle != -1 ? dragging_handle : hovered_handle;
                if (cursor_handle == 0 || cursor_handle == 2) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
                else if (cursor_handle == 1 || cursor_handle == 3) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNESW);
                else if (cursor_handle == 4 || cursor_handle == 6) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
                else if (cursor_handle == 5 || cursor_handle == 7) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                else if (cursor_handle == 8) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
            }

            if (ImGui::IsItemClicked(0) && hovered_handle != -1) {
                dragging_handle = hovered_handle;
                drag_start_uv_min = ImVec2(cropUvMinPtr[0], cropUvMinPtr[1]);
                drag_start_uv_max = ImVec2(cropUvMaxPtr[0], cropUvMaxPtr[1]);
                click_mpos = mpos;
            }

            if (ImGui::IsMouseDown(0) && dragging_handle != -1) {
                float dx_uv = (mpos.x - click_mpos.x) / ui_w;
                float dy_uv = -(mpos.y - click_mpos.y) / ui_h;
                float n_min_x = drag_start_uv_min.x, n_max_x = drag_start_uv_max.x;
                float n_min_y = drag_start_uv_min.y, n_max_y = drag_start_uv_max.y;

                if (dragging_handle == 8) {
                    n_min_x += dx_uv; n_max_x += dx_uv; n_min_y += dy_uv; n_max_y += dy_uv;
                    if (n_min_x < 0.0f) { float d = -n_min_x; n_min_x += d; n_max_x += d; }
                    if (n_max_x > 1.0f) { float d = n_max_x - 1.0f; n_min_x -= d; n_max_x -= d; }
                    if (n_min_y < 0.0f) { float d = -n_min_y; n_min_y += d; n_max_y += d; }
                    if (n_max_y > 1.0f) { float d = n_max_y - 1.0f; n_min_y -= d; n_max_y -= d; }
                }
                else if (locked_ratio > 0.0f) {
                    float aspect_uv = locked_ratio * ((float)cropTexH / std::max(1.0f, (float)cropTexW));
                    if (dragging_handle == 0 || dragging_handle == 3 || dragging_handle == 7) n_min_x += dx_uv;
                    if (dragging_handle == 1 || dragging_handle == 2 || dragging_handle == 5) n_max_x += dx_uv;
                    if (dragging_handle == 0 || dragging_handle == 1 || dragging_handle == 4) n_max_y += dy_uv;
                    if (dragging_handle == 2 || dragging_handle == 3 || dragging_handle == 6) n_min_y += dy_uv;

                    float req_w = n_max_x - n_min_x, req_h = n_max_y - n_min_y;
                    if (dragging_handle == 4 || dragging_handle == 6) req_w = req_h * aspect_uv;
                    else req_h = req_w / aspect_uv;

                    float min_sz = 20.0f / std::max(cropTexW, cropTexH);
                    if (req_w < min_sz) { req_w = min_sz; req_h = req_w / aspect_uv; }
                    if (req_h < min_sz) { req_h = min_sz; req_w = req_h * aspect_uv; }

                    if (dragging_handle == 0) { n_min_x = n_max_x - req_w; n_max_y = n_min_y + req_h; }
                    else if (dragging_handle == 1) { n_max_x = n_min_x + req_w; n_max_y = n_min_y + req_h; }
                    else if (dragging_handle == 2) { n_max_x = n_min_x + req_w; n_min_y = n_max_y - req_h; }
                    else if (dragging_handle == 3) { n_min_x = n_max_x - req_w; n_min_y = n_max_y - req_h; }
                }
                else {
                    if (dragging_handle == 0 || dragging_handle == 3 || dragging_handle == 7) n_min_x += dx_uv;
                    if (dragging_handle == 1 || dragging_handle == 2 || dragging_handle == 5) n_max_x += dx_uv;
                    if (dragging_handle == 0 || dragging_handle == 1 || dragging_handle == 4) n_max_y += dy_uv;
                    if (dragging_handle == 2 || dragging_handle == 3 || dragging_handle == 6) n_min_y += dy_uv;
                }
                cropUvMinPtr[0] = std::clamp(n_min_x, 0.0f, 0.98f); cropUvMaxPtr[0] = std::clamp(n_max_x, cropUvMinPtr[0] + 0.02f, 1.0f);
                cropUvMinPtr[1] = std::clamp(n_min_y, 0.0f, 0.98f); cropUvMaxPtr[1] = std::clamp(n_max_y, cropUvMinPtr[1] + 0.02f, 1.0f);
                if (cropMediaLayer && cropMediaLayer == &g_FormLayers[active_form_layer_idx]) SyncFormLayerToGlobals(*cropMediaLayer);
                SyncActiveCompFromGlobals();
            }
            else if (dragging_handle != -1) {
                dragging_handle = -1;
                RecordUndoHistoryIfChanged();
            }

            rect_min = ImVec2(p_min.x + cropUvMinPtr[0] * ui_w, p_min.y + (1.0f - cropUvMaxPtr[1]) * ui_h);
            rect_max = ImVec2(p_min.x + cropUvMaxPtr[0] * ui_w, p_min.y + (1.0f - cropUvMinPtr[1]) * ui_h);

            ImDrawList* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(p_min, ImVec2(p_max.x, rect_min.y), IM_COL32(0, 0, 0, 180));
            draw->AddRectFilled(ImVec2(p_min.x, rect_max.y), p_max, IM_COL32(0, 0, 0, 180));
            draw->AddRectFilled(ImVec2(p_min.x, rect_min.y), ImVec2(rect_min.x, rect_max.y), IM_COL32(0, 0, 0, 180));
            draw->AddRectFilled(ImVec2(rect_max.x, rect_min.y), ImVec2(p_max.x, rect_max.y), IM_COL32(0, 0, 0, 180));
            draw->AddRect(rect_min, rect_max, IM_COL32(255, 255, 255, 200), 0.0f, 0, 1.5f);

            float w3 = (rect_max.x - rect_min.x) / 3.0f, h3 = (rect_max.y - rect_min.y) / 3.0f;
            draw->AddLine(ImVec2(rect_min.x + w3, rect_min.y), ImVec2(rect_min.x + w3, rect_max.y), IM_COL32(255, 255, 255, 100), 1.0f);
            draw->AddLine(ImVec2(rect_min.x + w3 * 2, rect_min.y), ImVec2(rect_min.x + w3 * 2, rect_max.y), IM_COL32(255, 255, 255, 100), 1.0f);
            draw->AddLine(ImVec2(rect_min.x, rect_min.y + h3), ImVec2(rect_max.x, rect_min.y + h3), IM_COL32(255, 255, 255, 100), 1.0f);
            draw->AddLine(ImVec2(rect_min.x, rect_min.y + h3 * 2), ImVec2(rect_max.x, rect_min.y + h3 * 2), IM_COL32(255, 255, 255, 100), 1.0f);

            auto draw_handle = [=](ImVec2 p) {
                draw->AddCircleFilled(p, 6.0f, IM_COL32(255, 255, 255, 255));
                draw->AddCircle(p, 6.0f, IM_COL32(0, 0, 0, 255), 0, 2.0f);
                };
            draw_handle(rect_min); draw_handle(ImVec2(rect_max.x, rect_min.y));
            draw_handle(rect_max); draw_handle(ImVec2(rect_min.x, rect_max.y));
            draw_handle(ImVec2((rect_min.x + rect_max.x) * 0.5f, rect_min.y)); draw_handle(ImVec2((rect_min.x + rect_max.x) * 0.5f, rect_max.y));
            draw_handle(ImVec2(rect_min.x, (rect_min.y + rect_max.y) * 0.5f)); draw_handle(ImVec2(rect_max.x, (rect_min.y + rect_max.y) * 0.5f));

            ImGui::End();
            }
        }

        // ========================================================================================
        // --- Inspector 창 (최소 크기 410x300 강제 + 오디오 모듈레이터 랙 + 6개 카테고리 탭) ---
        // ========================================================================================
        if (g_ResetWorkstationLayout) {
            ImGui::SetNextWindowPos(ImVec2(0.0f, top_menu_h), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(left_w, upper_h), ImGuiCond_Always);
        }
        ImGui::SetNextWindowSizeConstraints(ImVec2(kMinInspectorW, kMinInspectorH), ImVec2(4000.0f, 4000.0f));
        ImGui::Begin("Inspector");
        ApplyMagneticSnap(window_width, window_height, kMinInspectorW, kMinInspectorH);

        // 상단 오디오 모듈레이터 소스 랙 (Drag & Drop으로 모든 파라미터 연결)
        DrawModulatorSourceRack();

        // 6개 카테고리 탭 바 (Form & Particle | Fields & Physics | Post FX & Glow | Camera & Lights | Audio & Mod | Export & Perf)
        {
            u_inspector_tab = std::clamp(u_inspector_tab, 0, 5);
            const char* tabLabelsKo[6] = { "Form & 입자", "필드 & 물리", "후처리 & Glow", "카메라 & 조명", "오디오 & Mod", "출력 & 성능" };
            const char* tabLabelsEn[6] = { "Form & Particle", "Fields & Physics", "Post FX & Glow", "Camera & Lights", "Audio & Mod", "Export & Perf" };
            const char** tabLabels = (u_app_language == 0) ? tabLabelsKo : tabLabelsEn;
            float availTabW = std::max(340.0f, ImGui::GetContentRegionAvail().x);
            const float tabGap = 4.0f;
            const float tabPad = 20.0f;

            float reqW[6];
            float totalSingleW = tabGap * 5.0f;
            for (int ti = 0; ti < 6; ++ti) {
                reqW[ti] = ImGui::CalcTextSize(tabLabels[ti]).x + tabPad;
                totalSingleW += reqW[ti];
            }

            auto drawTabRow = [&](int startIdx, int count) {
                float sumReq = 0.0f;
                for (int k = 0; k < count; ++k) sumReq += reqW[startIdx + k];
                float usableW = std::max(100.0f, availTabW - tabGap * (float)(count - 1));
                float extraPerBtn = std::max(0.0f, (usableW - sumReq) / (float)count);
                float usedW = 0.0f;
                for (int k = 0; k < count; ++k) {
                    int ti = startIdx + k;
                    if (k > 0) ImGui::SameLine(0, tabGap);
                    float w = (k == count - 1)
                        ? std::max(reqW[ti], usableW - usedW)
                        : std::floor(reqW[ti] + extraPerBtn);
                    usedW += w;
                    char tid[64];
                    snprintf(tid, sizeof(tid), "%s##InspTab%d", tabLabels[ti], ti);
                    if (DrawStudioButton(tid, u_inspector_tab == ti, ImVec2(w, 25.0f),
                        (u_inspector_tab == ti) ? BTN_ACTION : BTN_TOOL)) {
                        u_inspector_tab = ti;
                    }
                }
            };

            if (availTabW >= totalSingleW) {
                drawTabRow(0, 6);
            }
            else {
                // 좁은 폭에서는 대칭 3 + 3 균등 2줄 배치로 텍스트 넘침 원천 차단
                drawTabRow(0, 3);
                drawTabRow(3, 3);
            }
            ImGui::Separator();
        }

        ImGui::BeginChild("##InspectorTabScroll", ImVec2(0.0f, 0.0f), false);

        if (u_inspector_tab == 0) {
            // [Tab 0] Scene Layers & Form/Particle (Universal Scene Layer Stack + Mask/Track Matte + Form 전용 섹션 + Scene Transform)
            DrawInspectorFormLayersBar();
            EnsureActiveFormLayerValid();
            DrawInspectorMaskAndTrackMatteSections();
            DrawInspectorEffectControlsSection();
            if (g_FormLayers[active_form_layer_idx].layerType == LAYER_FORM) {
                DrawInspectorBaseFormSection();
                DrawInspectorParticleSection();
                DrawInspectorLayerMapsSection();
                DrawInspectorQuickMapsSection();
            }
            else {
                ImGui::Spacing();
                DrawWrappedHintText(T.textSecondary,
                    Tr("* Base Form · Particle · Layer Maps 섹션은 Form 레이어 선택 시 표시됩니다.",
                       "* Base Form, Particle, and Layer Maps sections appear when a Form Layer is selected."));
                ImGui::Spacing();
            }
        }
        else if (u_inspector_tab == 1) {
            // [Tab 1] Fields & Physics (Fractal Field, Disperse & Twist, Kaleidospace, Spherical Fields, Fluid & Wind)
            auto secFrac = BeginInspectorDepthSection(Tr("프랙탈 필드 & 지터 (Fractal Field & Noise)###FractalFieldHeader",
                                                         "Fractal Field (Dynamics & Noise)###FractalFieldHeader"));
            if (secFrac.open) {
                const char* fractal_types[] = {
                    "0: Dual-Octave 4D Evolution (Smooth Ribbon Wave)",
                    "1: Classic Single-Octave Simplex (Original Motion)"
                };
                ImGui::Combo("Fractal Motion Version", &u_fractal_type, fractal_types, IM_ARRAYSIZE(fractal_types));
                SetHoverHint("Fractal Motion Version: Switch between the 2-Octave FBM wave and the Classic 1-Octave Simplex motion.");

                SliderFloatAuto("Gravity Speed", &u_gravity_speed, -10.0f, 10.0f, 10.0f, "%.2f");
                SliderFloatAuto("Fractal Flow", &u_flow_speed, 0.0f, 20.0f, 3.0f, "%.2f");
                SliderFloatAuto("Flow Dir X", &u_flow_x, -10.0f, 10.0f, 0.0f, "%.2f");
                SliderFloatAuto("Flow Dir Y", &u_flow_y, -10.0f, 10.0f, -1.0f, "%.2f");
                SliderFloatAuto("Flow Dir Z", &u_flow_z, -10.0f, 10.0f, 0.0f, "%.2f");

                if (ImGui::Checkbox(Tr("심리스 플로우 루프 (Flow Loop)##FracFlowLoop", "Seamless Flow Loop##FracFlowLoop"), &u_fractal_flow_loop)) {
                    RecordUndoHistoryIfChanged();
                }
                SetHoverHint(Tr("위상 블렌딩 방식으로 지정 주기마다 끊김 없이 완벽하게 반복되는 노이즈 루프를 생성합니다.",
                    "Uses dual-phase blending so fractal flow repeats seamlessly every loop period."));
                if (u_fractal_flow_loop) {
                    SliderFloatAuto("Fractal Loop Seconds", &u_fractal_loop_seconds, 2.0f, 30.0f, 8.0f, "%.1f s",
                        Tr("심리스 루프 반복 주기 (2 ~ 30초).", "Seamless fractal loop period (2 to 30 seconds)."));
                }

                const char* dispModesKo[] = { "XYZ 직교 변위 (Standard XYZ)", "구면 방사형 변위 (Spherical Radial)" };
                const char* dispModesEn[] = { "XYZ Cartesian (Default)", "Spherical Radial (In/Out from Center)" };
                if (ImGui::Combo(Tr("변위 모드##FracDispMode", "Displacement Mode##FracDispMode"), &u_fractal_disp_mode,
                    (u_app_language == 0) ? dispModesKo : dispModesEn, 2)) {
                    RecordUndoHistoryIfChanged();
                }
                SetHoverHint(Tr("XYZ 3축 직교 변위 또는 중심에서 안팎으로 확장/수축하는 방사형(Spherical Radial) 변위를 선택합니다.",
                    "Choose Cartesian XYZ displacement or Spherical Radial displacement from the origin."));

                SliderFloatAuto("Noise Scale", &u_noise_scale, 0.0001f, 0.01f, 0.006f, "%.4f");
                SliderFloatAuto("Base Displace", &u_frac_displace, 0.0f, 300.0f, 0.0f, "%.1f",
                    Tr("정적 프랙탈 변위 강도 (무음 시에도 기본 적용).", "Base static fractal displacement intensity."));
                SliderFloatAuto("React: Fractal", &u_react_frac, 0.0f, 200.0f, 0.0f, "%.1f",
                    Tr("오디오 신호 강도에 비례해 추가되는 프랙탈 변위 감도 (감지 모드: Audio & Mod 탭에서 Peak/RMS 전환).",
                       "Audio-reactive fractal displacement sensitivity (Peak/RMS Detection Mode is configured in Audio & Mod)."));
                SliderFloatAuto("Fractal Affect Size", &u_fractal_affect_size, 0.0f, 2.0f, 0.0f, "%.2f",
                    Tr("프랙탈 노이즈 값으로 파티클 크기를 공간적으로 변조합니다 (0.0 ~ 2.0).",
                       "Modulates particle size spatially by the fractal noise field (0.0 to 2.0)."));
                SliderFloatAuto("Fractal Affect Opacity", &u_fractal_affect_opacity, 0.0f, 1.0f, 0.0f, "%.2f",
                    Tr("프랙탈 노이즈 값으로 파티클 투명도를 공간적으로 변조합니다 (0.0 ~ 1.0).",
                       "Modulates particle opacity spatially by the fractal noise field (0.0 to 1.0)."));

                ImGui::Separator();
                ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("격자 지터 (Grid Generation & Audio Jitter)", "Grid Generation & Audio-Reactive Jitter"));
                const char* form_modes[] = { "Organic Grid (Audio-Reactive Jitter)", "Uniform Grid (Perfect Alignment)" };
                ImGui::Combo("Grid Generation Mode", &u_form_generation_mode, form_modes, IM_ARRAYSIZE(form_modes));
                SetHoverHint("Choose Organic Grid to enable static Base Jitter and real-time Audio-Reactive Jitter.");
                if (u_form_generation_mode == 0) {
                    SliderFloatAuto("Base Jitter (Static)", &u_base_jitter, 0.0f, 20.0f, 0.0f, "%.2f", "Static jitter when silent (0.0 = Perfectly aligned when no sound plays).");
                    SliderFloatAuto("React: Jitter (Audio)", &u_react_jitter, 0.0f, 60.0f, 0.0f, "%.2f", "Audio-reactive jitter intensity: 0 when silent, scatters dynamically with audio!");
                }
                EndInspectorDepthSection(secFrac);
            }
            DrawInspectorDisperseTwistSection();
            DrawInspectorKaleidoSection();
            DrawInspectorSphericalFieldsSection();
            DrawInspectorFluidWindSection();
        }
        else if (u_inspector_tab == 2) {
            // [Tab 2] Post FX & Glow — Part B-1: 레이어별 독립 Optical Glow (Modes 1~5, 기본 40px) + Adjustment Layer 전역 적용
            auto secGlow = BeginInspectorDepthSection(Tr("광학 글로우 (Per-Layer Optical Glow · Modes 1~5)###OpticalGlowHeader",
                                                         "Optical Glow (Per-Layer · Modes 1~5)###OpticalGlowHeader"));
            if (secGlow.open) {
                EnsureActiveFormLayerValid();
                FormLayer& activeL = g_FormLayers[active_form_layer_idx];
                DrawWrappedHintText(T.textSecondary,
                    Tr("Optical Glow는 이제 각 레이어의 [Effect Controls]에서 독립적으로 제어됩니다(기본 반경 40px). 여러 레이어 전체에 동일한 글로우를 걸려면 상단에 Adjustment Layer를 추가해 Optical Glow를 적용하세요.",
                       "Optical Glow is now independent per layer in [Effect Controls] (default radius 40px). To apply glow globally across multiple layers, add an Adjustment Layer above them with Optical Glow."));
                ImGui::Spacing();

                int foundGlowIdx = -1;
                for (int fi = 0; fi < (int)activeL.effects.size(); ++fi) {
                    if (activeL.effects[fi].type == FX_GLOW) { foundGlowIdx = fi; break; }
                }

                bool canAddLayerFx = (activeL.layerType != LAYER_NULL) && ((int)activeL.effects.size() < MAX_LAYER_EFFECTS);
                float btnW2 = std::max(110.0f, (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f);
                if (foundGlowIdx < 0) {
                    if (DrawStudioButton(Tr("+ 활성 레이어에 Optical Glow 추가##QuickAddGlow", "+ Add Optical Glow to Layer##QuickAddGlow"),
                        false, ImVec2(btnW2, 26.0f), BTN_TRANSPORT,
                        Tr("현재 선택된 레이어의 Effect Controls에 Optical Glow(Modes 1~5, 기본 반경 40px)를 추가합니다.",
                           "Add Optical Glow (Modes 1~5, default 40px radius) to the active layer's Effect Controls."), canAddLayerFx)) {
                        LayerEffect nf;
                        nf.effectId = g_NextEffectId++;
                        nf.type = FX_GLOW;
                        nf.enabled = true;
                        nf.expanded = true;
                        ResetLayerEffectParams(nf);
                        activeL.effects.push_back(nf);
                        activeL.selectedEffectIdx = (int)activeL.effects.size() - 1;
                        SyncActiveEffectMirrorsFromLayer(activeL);
                        SyncActiveCompFromGlobals();
                        RecordUndoHistoryIfChanged();
                    }
                }
                else {
                    if (DrawStudioButton(Tr("활성 레이어 Effect Controls 열기##JumpFxGlow", "Open Layer Effect Controls##JumpFxGlow"),
                        true, ImVec2(btnW2, 26.0f), BTN_ACTION,
                        Tr("활성 레이어의 Optical Glow 이펙트 카드를 선택하고 Tab 0으로 이동합니다.",
                           "Select this layer's Optical Glow card and jump to Tab 0."))) {
                        activeL.selectedEffectIdx = foundGlowIdx;
                        activeL.effects[foundGlowIdx].expanded = true;
                        SyncActiveEffectMirrorsFromLayer(activeL);
                        u_inspector_tab = 0;
                    }
                }
                ImGui::SameLine(0, 6.0f);
                bool canAddAdj = ((int)g_FormLayers.size() < MAX_FORM_LAYERS);
                if (DrawStudioButton(Tr("+ 전역 Adjustment Glow 생성##QuickAdjGlow", "+ Global Adjustment Glow##QuickAdjGlow"),
                    false, ImVec2(btnW2, 26.0f), BTN_ACTION,
                    Tr("스택 최상단에 Adjustment Layer를 만들고 Optical Glow(40px)를 연결해 아래 모든 레이어에 일괄 적용합니다.",
                       "Create a top Adjustment Layer with Optical Glow (40px) to glow all layers beneath it."), canAddAdj)) {
                    AddNewSceneLayer(LAYER_ADJUSTMENT);
                    EnsureActiveFormLayerValid();
                    FormLayer& adjL = g_FormLayers[active_form_layer_idx];
                    adjL.name = "Global Optical Glow";
                    LayerEffect nf;
                    nf.effectId = g_NextEffectId++;
                    nf.type = FX_GLOW;
                    nf.enabled = true;
                    nf.expanded = true;
                    ResetLayerEffectParams(nf);
                    adjL.effects.push_back(nf);
                    adjL.selectedEffectIdx = 0;
                    SyncActiveEffectMirrorsFromLayer(adjL);
                    SyncActiveCompFromGlobals();
                    RecordUndoHistoryIfChanged();
                }

                // 활성 레이어에 Optical Glow가 있으면 Tab 2에서도 즉시 편집 가능하도록 인라인 빠른 컨트롤 제공
                EnsureActiveFormLayerValid();
                FormLayer& curL = g_FormLayers[active_form_layer_idx];
                int inlineGlowIdx = -1;
                for (int fi = 0; fi < (int)curL.effects.size(); ++fi) {
                    if (curL.effects[fi].type == FX_GLOW) { inlineGlowIdx = fi; break; }
                }
                if (inlineGlowIdx >= 0) {
                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::TextColored(ColU32ToVec4(T.accent), Tr("빠른 편집: [%s] Optical Glow", "Quick Edit: [%s] Optical Glow"), curL.name.c_str());
                    if (curL.selectedEffectIdx != inlineGlowIdx) {
                        curL.selectedEffectIdx = inlineGlowIdx;
                        SyncActiveEffectMirrorsFromLayer(curL);
                    }
                    LayerEffect& fx = curL.effects[inlineGlowIdx];
                    bool fxEn = fx.enabled;
                    if (ImGui::Checkbox(Tr("글로우 활성화 (Enable Optical Glow)##Tab2GlowEn", "Enable Optical Glow##Tab2GlowEn"), &fxEn)) {
                        fx.enabled = fxEn;
                        SyncActiveCompFromGlobals();
                        RecordUndoHistoryIfChanged();
                    }
                    const char* glowModes[] = {
                        "1: Additive (Linear)",
                        "2: Screen (Soft Neon)",
                        "3: Dark Shadow Aura",
                        "4: White-Hot Rim",
                        "5: 3D Translucent Silk"
                    };
                    int gmIdx = std::clamp(fx.glowOpticalMode - 1, 0, 4);
                    ImGui::SetNextItemWidth(-1.0f);
                    if (ImGui::Combo(Tr("글로우 모드##Tab2GlowMode", "Glow Mode##Tab2GlowMode"), &gmIdx, glowModes, 5)) {
                        fx.glowOpticalMode = gmIdx + 1;
                        fx.glowBlendMode = (fx.glowOpticalMode == 2) ? 1 : 0;
                        SyncActiveCompFromGlobals();
                        RecordUndoHistoryIfChanged();
                    }
                    SliderFloatAuto("FX Glow Radius", &u_fx_glow_radius, 0.0f, 120.0f, 40.0f, "%.1f px");
                    SliderFloatAuto("FX Glow Intensity", &u_fx_glow_intensity, 0.0f, 10.0f, 1.5f, "%.2f");
                    SliderFloatAuto("FX Glow Threshold", &u_fx_glow_threshold, 0.0f, 1.5f, 0.0f, "%.2f");
                    if (fx.glowOpticalMode == 3 || fx.glowOpticalMode == 5) {
                        SliderFloatAuto("FX Glow Shadow", &u_fx_glow_shadow_op, 0.0f, 2.0f, 0.0f, "%.2f");
                    }
                    if (fx.glowOpticalMode == 4) {
                        SliderFloatAuto("FX Glow White-Hot", &u_fx_glow_white_hot, 0.1f, 2.5f, 1.0f, "%.2f");
                    }
                    if (fx.glowOpticalMode == 4 || fx.glowOpticalMode == 5) {
                        SliderFloatAuto("FX Glow Chroma Shift", &u_fx_glow_chroma, 1.0f, 20.0f, 5.5f, "%.2f");
                    }
                    if (ImGui::ColorEdit3(Tr("글로우 틴트##Tab2GlowTint", "Glow Tint##Tab2GlowTint"), fx.glowTint)) {
                        SyncActiveCompFromGlobals();
                    }
                    if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
                    SyncActiveEffectMirrorsToLayer(curL);
                }
                EndInspectorDepthSection(secGlow);
            }

            DrawInspectorMotionBlurSection();

            auto secTone = BeginInspectorDepthSection(Tr("후처리 색상 & 대비 (Post Gamma & Canvas)###PostToneHeader",
                                                         "Post Color, Gamma & Canvas###PostToneHeader"));
            if (secTone.open) {
                SliderFloatAuto("Master Gamma", &u_gamma, 0.1f, 3.0f, 1.0f, "%.2f",
                    Tr("마스터 합성 출력 감마/대비 곡선 (오디오 모듈레이터 드래그 연결 가능).",
                       "Master composition gamma/contrast curve (drag Audio Modulator pill to link)."));
                ImGui::Separator();
                if (ImGui::ColorEdit4("Canvas Bg Color", u_bg_color, ImGuiColorEditFlags_DisplayHSV | ImGuiColorEditFlags_AlphaBar)) {}
                if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
                ImGui::SameLine();
                if (DrawStudioButton("Pick##Bg", false, ImVec2(48, 22), BTN_ACTION,
                    Tr("글로벌 화면 스포이드: 바탕화면·브라우저·외부 창 어디서나 배경 색상을 추출합니다.",
                       "Global Screen Eyedropper: Pick background color from anywhere on screen."))) {
                    StartGlobalEyedropper(u_bg_color);
                }
                SliderFloatAuto("Bg Gamma", &u_bg_gamma, 0.1f, 3.0f, 1.0f, "%.2f");
                ImGui::TextColored(ColU32ToVec4(T.textSecondary), "%s",
                    Tr("* 배경 Alpha=0 설정 시 투명 MOV/WebM 출력에 알파 채널이 보존됩니다.",
                       "* Set Canvas Bg Alpha = 0 for transparent Alpha MOV / WebM export."));
                EndInspectorDepthSection(secTone);
            }

            auto secMedia = BeginInspectorDepthSection(Tr("3D 미디어 레이어 합성 (3D Media Layers & Compositing)###MediaCompHeader",
                                                          "3D Media Layers & Compositing###MediaCompHeader"));
            if (secMedia.open) {
                EnsureActiveFormLayerValid();
                int activeMediaIdx = -1;
                if (g_FormLayers[active_form_layer_idx].layerType == LAYER_MEDIA) {
                    activeMediaIdx = active_form_layer_idx;
                }
                else {
                    for (int mi = (int)g_FormLayers.size() - 1; mi >= 0; --mi) {
                        if (g_FormLayers[mi].layerType == LAYER_MEDIA) { activeMediaIdx = mi; break; }
                    }
                }
                if (activeMediaIdx >= 0) {
                    FormLayer& mL = g_FormLayers[activeMediaIdx];
                    if (activeMediaIdx != active_form_layer_idx) {
                        if (DrawStudioButton(Tr("이 미디어 레이어 선택##SelMediaPost", "Select This Media Layer##SelMediaPost"), false, ImVec2(190, 24), BTN_ACTION)) {
                            SelectFormLayer(activeMediaIdx);
                        }
                    }
                    ImGui::TextColored(ColU32ToVec4(T.semPlay), "%s %s (%s)",
                        Tr("미디어 레이어:", "Media Layer:"), mL.name.c_str(), mL.mediaIsVideo ? "Video" : "Image");
                    if (activeMediaIdx == active_form_layer_idx) {
                        SliderFloatAuto("Layer Opacity", &u_layer_opacity, 0.0f, 100.0f, 100.0f, "%.1f%%");
                        if (ImGui::Combo("Media Fit Mode", &u_media_fit_mode, "Cover / Fill\0Contain (Keep Ratio)\0Stretch\0Native Size (1:1 px)\0\0")) {
                            RecordUndoHistoryIfChanged();
                        }
                    }
                    else {
                        if (ImGui::SliderFloat("Opacity##MedPostOp", &mL.layerOpacity, 0.0f, 100.0f, "%.1f%%", GetParamSliderFlags())) {
                            if (!u_advanced_mode) mL.layerOpacity = std::clamp(mL.layerOpacity, 0.0f, 100.0f);
                            SyncActiveCompFromGlobals();
                        }
                        if (ImGui::Combo("Media Fit Mode##MedPostFit", &mL.mediaFitMode, "Cover / Fill\0Contain (Keep Ratio)\0Stretch\0Native Size (1:1 px)\0\0")) {
                            SyncActiveCompFromGlobals(); RecordUndoHistoryIfChanged();
                        }
                    }
                    if (ImGui::Combo("Blend Mode##MedPostBlend", &mL.blendMode, "Additive\0Normal (Alpha)\0Screen\0Multiply\0\0")) {
                        SyncActiveCompFromGlobals(); RecordUndoHistoryIfChanged();
                    }
                    if (DrawStudioButton(Tr("미디어 크롭 편집##CropBtnTab", "Crop Media Layer##CropBtnTab"), show_crop_window, ImVec2(165, 26), BTN_TOOL)) {
                        if (activeMediaIdx != active_form_layer_idx) SelectFormLayer(activeMediaIdx);
                        show_crop_window = !show_crop_window;
                    }
                    ImGui::SameLine(0, 6.0f);
                    if (DrawStudioButton(Tr("+ 미디어 추가...##AddMediaPostMore", "+ Add Media...##AddMediaPostMore"), false, ImVec2(126, 26), BTN_ACTION, nullptr, !isDialogOpen)) {
                        g_TargetTrackForNewMedia = -1;
                        RequestOpenFileAsync(14, "Visual Media (*.png;*.jpg;*.webp;*.mp4;*.mov;*.mkv;*.webm)\0*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.mp4;*.avi;*.mov;*.mkv;*.webm\0All Files (*.*)\0*.*\0");
                    }
                }
                else {
                    DrawWrappedHintText(T.textSecondary,
                        Tr("이미지나 비디오를 가져오면 독립 3D 미디어 레이어(LAYER_MEDIA)로 배치되어 여러 개를 동시에 합성·변환·크롭할 수 있습니다.",
                           "Import images or videos as independent 3D Media Layers (LAYER_MEDIA) to composite, transform, mask, and crop multiple clips simultaneously."));
                    if (DrawStudioButton(Tr("+ 3D 미디어 레이어 추가...##AddMediaPostTab", "+ Import 3D Media Layer...##AddMediaPostTab"), false, ImVec2(226, 26), BTN_ACTION,
                        Tr("이미지 또는 비디오 파일을 독립 3D 미디어 레이어와 타임라인 클립으로 가져옵니다.", "Import an Image or Video file as an independent 3D Media Layer and Timeline clip."), !isDialogOpen)) {
                        g_TargetTrackForNewMedia = -1;
                        RequestOpenFileAsync(14, "Visual Media (*.png;*.jpg;*.webp;*.mp4;*.mov;*.mkv;*.webm)\0*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.mp4;*.avi;*.mov;*.mkv;*.webm\0All Files (*.*)\0*.*\0");
                    }
                }
                EndInspectorDepthSection(secMedia);
            }
        }
        else if (u_inspector_tab == 3) {
            // [Tab 3] Camera & Lights (3D Camera & Depth of Field, Visibility Near/Far Fade, 3D Lights & Shadowlets)
            DrawInspectorCameraSection();
            DrawInspectorVisibilitySection();
            DrawInspectorLightsAndShadowletsSection();
        }
        else if (u_inspector_tab == 4) {
            // [Tab 4] Audio & Mod (DSP Signal Chain & Detection Mode, Modulation Matrix, 1D FFT Spectrum)
            auto secDsp = BeginInspectorDepthSection(Tr("오디오 DSP 시그널 체인 & 감지 모드 (DSP Chain & Detection)###AudioDspChainHeader",
                                                        "Audio DSP Chain & Detection Mode###AudioDspChainHeader"));
            if (secDsp.open) {
                int activeVstCount = 0;
                for (int s = 0; s < MAX_VST_SLOTS; ++s) {
                    if (g_VstSlots[s].loaded && g_VstSlots[s].enabled && g_VstSlots[s].procOk) ++activeVstCount;
                }
                bool vstActive = (activeVstCount > 0);
                bool fltActive = (u_flt_type != FLT_BYPASS) || (std::abs(u_flt_drive_db) > 0.05f);
                bool limActive = (u_dyn_ratio > 1.001f) || (u_lim_ceiling_db < -0.05f) || (std::abs(u_dyn_gain_db) > 0.05f)
                    || (u_dyn_gate_thres_db > -59.5f) || (u_dyn_sat_db < -0.05f) || (meter_gr.load(std::memory_order_relaxed) < 0.995f);

                ImDrawList* draw = ImGui::GetWindowDrawList();
                ImVec2 stripPos = ImGui::GetCursorScreenPos();
                float stripW = std::max(280.0f, ImGui::GetContentRegionAvail().x);
                float stripH = 36.0f;
                DrawGlassPanelSurface(draw, stripPos, ImVec2(stripPos.x + stripW, stripPos.y + stripH),
                    T.depth3, T.depth3Border, 5.0f, T.sheenAlpha);

                auto drawChevron = [&](float cx, float cy) {
                    ImU32 chevCol = T.textSecondary;
                    draw->AddLine(ImVec2(cx - 2.2f, cy - 3.5f), ImVec2(cx + 1.8f, cy), chevCol, 1.3f);
                    draw->AddLine(ImVec2(cx + 1.8f, cy), ImVec2(cx - 2.2f, cy + 3.5f), chevCol, 1.3f);
                };

                float cy = stripPos.y + stripH * 0.5f;
                float btnY = stripPos.y + (stripH - 24.0f) * 0.5f;
                float curX = stripPos.x + 8.0f;
                float inTxtW = ImGui::CalcTextSize("IN").x + 4.0f;
                float modTxtW = ImGui::CalcTextSize("MOD").x + 6.0f;
                float fixedSpan = 16.0f + inTxtW + modTxtW + 12.0f * 4.0f;
                float remForBtns = std::max(180.0f, stripW - fixedSpan);
                float wVst = std::floor(remForBtns * 0.31f);
                float wFlt = std::floor(remForBtns * 0.32f);
                float wLim = std::max(60.0f, remForBtns - wVst - wFlt);

                ImVec2 inSz = ImGui::CalcTextSize("IN");
                draw->AddText(ImVec2(curX, std::floor(cy - inSz.y * 0.5f)), T.textSecondary, "IN");
                curX += inTxtW;
                drawChevron(curX + 5.0f, cy);
                curX += 12.0f;

                ImGui::SetCursorScreenPos(ImVec2(curX, btnY));
                if (DrawSignalChainModuleButton("##ChainVst3", "1. VST3", show_vst_rack_window, vstActive, ImVec2(wVst, 24.0f),
                    Tr("1단계: 외부 64-bit VST3 이펙트 랙 (클릭하여 창 열기/닫기)", "Stage 1: External 64-bit VST3 Effects Rack (Click to open/close window)."))) {
                    show_vst_rack_window = !show_vst_rack_window;
                }
                curX += wVst;
                drawChevron(curX + 5.0f, cy);
                curX += 12.0f;

                ImGui::SetCursorScreenPos(ImVec2(curX, btnY));
                if (DrawSignalChainModuleButton("##ChainFilter", "2. Filter", show_filter_window, fltActive, ImVec2(wFlt, 24.0f),
                    Tr("2단계: Core 12/24dB 필터 (클릭하여 창 열기/닫기)", "Stage 2: Core 12/24dB Filter (Click to open/close window)."))) {
                    show_filter_window = !show_filter_window;
                }
                curX += wFlt;
                drawChevron(curX + 5.0f, cy);
                curX += 12.0f;

                ImGui::SetCursorScreenPos(ImVec2(curX, btnY));
                if (DrawSignalChainModuleButton("##ChainLimiter", "3. Limiter", show_limiter_window, limActive, ImVec2(wLim, 24.0f),
                    Tr("3단계: 오디오 리액티브용 Dynamics Limiter & Compressor (클릭하여 창 열기/닫기)", "Stage 3: Dynamics Limiter & Compressor feeding Audio Modulator (Click to open/close window)."))) {
                    show_limiter_window = !show_limiter_window;
                }
                curX += wLim;
                drawChevron(curX + 5.0f, cy);
                curX += 12.0f;

                bool modLit = (current_bass.load(std::memory_order_relaxed) > 0.01f);
                ImVec2 modSz = ImGui::CalcTextSize("MOD");
                draw->AddText(ImVec2(curX, std::floor(cy - modSz.y * 0.5f)),
                    modLit ? T.accent : T.textSecondary, "MOD");

                ImGui::SetCursorScreenPos(ImVec2(stripPos.x, stripPos.y + stripH + 6.0f));

                ImGui::Checkbox("Monitor DSP Chain Audio", &u_monitor_dsp_audio);
                SetHoverHint(Tr("기본(해제): 스피커는 원본(Dry) 출력, Core Filter는 오디오 모듈레이터에만 적용. 체크 시: DSP 체인(VST3 + Core Filter) 오디오를 스피커로 청취.",
                    "Default (OFF): Original Dry audio on speakers (Core Filter feeds Audio Modulator only). Checked (ON): Audition DSP Chain (VST3 + Core Filter)."));
                const char* dspBadgeTxt = u_monitor_dsp_audio
                    ? Tr("DSP ON · 체인 청취", "DSP ON · Chain Audio")
                    : ((u_monitor_vst_audio && vstActive) ? Tr("VST3 · 스테레오 청취", "VST3 · Stereo Audio") : Tr("DRY · 원본 출력", "DRY · Original Audio"));
                float dspBadgeNeedW = ImGui::CalcTextSize(dspBadgeTxt).x + 24.0f;
                float dspRowRemainW = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x - ImGui::GetItemRectMax().x;
                if (dspRowRemainW >= dspBadgeNeedW + 8.0f) ImGui::SameLine(0, 8.0f);
                if (u_monitor_dsp_audio) {
                    DrawGlassStatusBadge(dspBadgeTxt, T.accent, T.tintAccentBg, ((T.accent & 0x00FFFFFF) | 0x90000000));
                }
                else if (u_monitor_vst_audio && vstActive) {
                    DrawGlassStatusBadge(dspBadgeTxt, T.semPlay, T.tintPlayBg, ((T.semPlay & 0x00FFFFFF) | 0x90000000));
                }
                else {
                    DrawGlassStatusBadge(dspBadgeTxt, T.textSecondary, T.controlBg, T.border);
                }

                if (ImGui::Checkbox("Monitor VST3 Rack Output (Stereo L/R)", &u_monitor_vst_audio)) {
                    SaveAppSettings();
                    RecordUndoHistoryIfChanged();
                }
                SetHoverHint(Tr("체크 시 Core Filter가 오디오 모듈레이터 전용일 때도 활성화된 VST3 슬롯 결과를 스테레오 L/R로 청취합니다.",
                    "When checked, enabled VST3 Rack slots are audible in stereo L/R on speaker output even while Core Filter feeds Audio Modulator only."));

                ImGui::Spacing();
                SliderFloatAuto("Audio Sense", &u_audio_sense, 0.1f, 5.0f, 2.0f, "%.2f",
                    Tr("전체 오디오 반응성 마스터 감도 배율 (Modulation & 1D FFT & Fractal/Sphere 공통 입력).",
                       "Master audio reactivity gain multiplier feeding Modulation, 1D FFT, and Audio React engines."));

                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(ColU32ToVec4(T.textSecondary), "%s", Tr("오디오 감지 모드:", "Detection Mode:"));
                ImGui::SameLine(0, 8.0f);
                if (DrawStudioButton("Peak##AudioDetPeak", u_audio_detect_mode == 0, ImVec2(60.0f, 23.0f), BTN_TOOL,
                    Tr("Peak 모드: 오디오 순간 최대 진폭(트랜지언트/어택) 기준으로 Displace·Radius 등이 강하고 빠르게 반응합니다.",
                       "Peak Mode: Audio React (Displace, Radius, Jitter) tracks instantaneous peak transients with punchy attack."))) {
                    u_audio_detect_mode = 0;
                    RecordUndoHistoryIfChanged();
                }
                ImGui::SameLine(0, 4.0f);
                if (DrawStudioButton("RMS##AudioDetRms", u_audio_detect_mode == 1, ImVec2(60.0f, 23.0f), BTN_TOOL,
                    Tr("RMS 모드: 오디오 실효 평균 에너지(Root-Mean-Square) 기준으로 부드럽고 안정적으로 반응합니다.",
                       "RMS Mode: Audio React (Displace, Radius, Jitter) tracks smooth root-mean-square average energy."))) {
                    u_audio_detect_mode = 1;
                    RecordUndoHistoryIfChanged();
                }
                const char* detBadgeTxt = (u_audio_detect_mode == 0) ? Tr("PEAK · 타격감", "PEAK · Transient") : Tr("RMS · 평균에너지", "RMS · Avg Energy");
                float detBadgeNeedW = ImGui::CalcTextSize(detBadgeTxt).x + 24.0f;
                float detRowRemainW = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x - ImGui::GetItemRectMax().x;
                if (detRowRemainW >= detBadgeNeedW + 8.0f) ImGui::SameLine(0, 8.0f);
                DrawGlassStatusBadge(detBadgeTxt,
                    (u_audio_detect_mode == 0) ? T.semState : T.semPlay,
                    (u_audio_detect_mode == 0) ? T.tintStateBg : T.tintPlayBg, T.border);
                EndInspectorDepthSection(secDsp);
            }

            auto secMod = BeginInspectorDepthSection(Tr("모듈레이션 매트릭스 (Audio Modulation Matrix)###ModMatTabSec",
                                                        "Modulation Matrix (Audio Routing)###ModMatTabSec"));
            if (secMod.open) {
                DrawModulationMatrixContents();
                EndInspectorDepthSection(secMod);
            }

            DrawInspectorAudioSpectrumSection();
            DrawInspectorExpressionsSection();
        }
        else {
            // [Tab 5] Export & Perf (해상도/FPS/코덱/렌더 내보내기 + 프리뷰 품질·성능 스로틀링/HUD)
            auto secExport = BeginInspectorDepthSection(Tr("비디오 렌더링 & 내보내기 (Video Export · Native / FFmpeg)###ExportTabSec",
                                                           "Video Render & Export (Native / FFmpeg)###ExportTabSec"));
            if (secExport.open) {
                DrawRenderExportSettingsContents(false);
                EndInspectorDepthSection(secExport);
            }

            auto secPerf = BeginInspectorDepthSection(Tr("프리뷰 품질 & CPU/GPU 성능 설정 (Preview & Performance)###PerfTabSec",
                                                         "Preview Quality, Throttling & HUD###PerfTabSec"));
            if (secPerf.open) {
                DrawPerformanceSettingsContents(false);
                EndInspectorDepthSection(secPerf);
            }
        }

        ImGui::EndChild();
        ImGui::End();

        // WINDOW 0: Modulation Matrix (Floating)
        DrawModulationMatrixWindow(window_width, window_height);
        DrawExpressionEditorWindow(window_width, window_height);

        // WINDOW 1: Core Filter
        if (show_filter_window) {
            ImGui::SetNextWindowSize(ImVec2(680, 380), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints(ImVec2(560, 340), ImVec2(4000, 4000));
            ImGui::PushStyleColor(ImGuiCol_WindowBg, ColU32ToVec4(T.panelBg));
            ImGui::Begin("Core Filter (20 Hz - 20 kHz)", &show_filter_window, ImGuiWindowFlags_NoCollapse);
            ApplyMagneticSnap(window_width, window_height, 560.0f, 340.0f);

            if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) show_filter_window = false;

            ImDrawList* draw = ImGui::GetWindowDrawList();
            ImVec2 avail = ImGui::GetContentRegionAvail();

            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(ColU32ToVec4(T.accent), "FILTER MODE:");
            ImGui::SameLine(0, 8.0f);
            const char* flt_names[] = { "BYPASS", "LOW PASS", "HIGH PASS", "BAND PASS", "NOTCH" };
            for (int t = 0; t < 5; ++t) {
                if (t > 0) ImGui::SameLine(0, 6.0f);
                if (DrawStudioButton(flt_names[t], u_flt_type == t, ImVec2(82, 24), BTN_TOOL, "Select Filter Response Type.")) {
                    u_flt_type = t;
                    RecordUndoHistoryIfChanged();
                }
            }
            float fltRemainW = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x - ImGui::GetItemRectMax().x;
            if (fltRemainW >= 180.0f) ImGui::SameLine(0, 16.0f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(ColU32ToVec4(T.accent), "SLOPE:");
            ImGui::SameLine(0, 8.0f);
            if (DrawStudioButton("12 dB", u_flt_slope == 0, ImVec2(54, 24), BTN_STATE, "12 dB/octave gentle slope.")) { u_flt_slope = 0; RecordUndoHistoryIfChanged(); }
            ImGui::SameLine(0, 5.0f);
            if (DrawStudioButton("24 dB", u_flt_slope == 1, ImVec2(54, 24), BTN_STATE, "24 dB/octave steep slope.")) { u_flt_slope = 1; RecordUndoHistoryIfChanged(); }

            ImGui::Spacing();
            ImVec2 g_avail = ImGui::GetContentRegionAvail();
            float graph_h = std::max(130.0f, g_avail.y - 84.0f);
            ImVec2 g_min = ImGui::GetCursorScreenPos();
            ImVec2 g_max = ImVec2(g_min.x + g_avail.x, g_min.y + graph_h);
            DrawGlassPanelSurface(draw, g_min, g_max, T.canvasBg, T.border, 5.0f, T.sheenAlpha);
            draw->PushClipRect(g_min, g_max, true);

            float plot_bot = g_max.y - 18.0f, plot_top = g_min.y + 8.0f, plot_h = plot_bot - plot_top;
            auto freqToX = [&](float f) { return g_min.x + (std::log10(std::clamp(f, 20.0f, 20000.0f) / 20.0f) / 3.0f) * avail.x; };
            auto xToFreq = [&](float x) { return 20.0f * std::pow(1000.0f, std::clamp((x - g_min.x) / std::max(1.0f, avail.x), 0.0f, 1.0f)); };
            auto dbToY = [&](float db) { return plot_bot - ((std::clamp(db, -36.0f, 24.0f) + 36.0f) / 60.0f) * plot_h; };

            const float g_freqs[] = { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f };
            const char* g_lbls[] = { "20Hz", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20kHz" };
            for (int i = 0; i < 10; ++i) {
                float gx = freqToX(g_freqs[i]);
                draw->AddLine(ImVec2(gx, plot_top), ImVec2(gx, plot_bot), T.gridMinor);
                float text_x = (i == 9) ? (gx - 38.0f) : (gx + 3.0f);
                draw->AddText(ImVec2(text_x, plot_bot + 1.0f), T.textSecondary, g_lbls[i]);
            }
            const float db_marks[] = { 12.0f, 0.0f, -12.0f, -24.0f };
            for (int i = 0; i < 4; ++i) {
                float dy = dbToY(db_marks[i]);
                draw->AddLine(ImVec2(g_min.x, dy), ImVec2(g_max.x, dy), db_marks[i] == 0.0f ? T.gridMajor : T.gridMinor);
            }

            int num_bins = (int)eq_spectrum_db.size();
            ImDrawListFlags old_flags = draw->Flags;
            draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
            static std::vector<ImVec2> spec_pts; spec_pts.resize(num_bins);
            for (int p = 0; p < num_bins; ++p) {
                float px = g_min.x + (p / (float)(num_bins - 1)) * avail.x;
                float py = plot_bot - std::clamp((eq_spectrum_db[p] + 60.0f) / 62.0f, 0.0f, 1.0f) * plot_h;
                spec_pts[p] = ImVec2(px, py);
                if (p > 0) {
                    ImVec2 quad[4] = { ImVec2(spec_pts[p - 1].x, plot_bot), spec_pts[p - 1], spec_pts[p], ImVec2(spec_pts[p].x, plot_bot) };
                    draw->AddConvexPolyFilled(quad, 4, (T.wavePeak & 0x00FFFFFF) | 0x38000000);
                }
            }
            draw->Flags = old_flags;
            draw->AddPolyline(spec_pts.data(), num_bins, T.waveLine, 0, 1.6f);

            UpdateCoreFilterCoeffs((float)audioSampleRate);
            const int FLT_PTS = 200;
            static std::vector<ImVec2> flt_pts; flt_pts.resize(FLT_PTS + 1);
            draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
            for (int i = 0; i <= FLT_PTS; ++i) {
                float px = g_min.x + (i / (float)FLT_PTS) * avail.x;
                float py = dbToY(EvaluateCoreFilterDb(xToFreq(px), (float)audioSampleRate));
                flt_pts[i] = ImVec2(px, py);
                if (i > 0) {
                    ImVec2 quad[4] = { ImVec2(flt_pts[i - 1].x, plot_bot), flt_pts[i - 1], flt_pts[i], ImVec2(flt_pts[i].x, plot_bot) };
                    draw->AddConvexPolyFilled(quad, 4, (T.accent & 0x00FFFFFF) | 0x26000000);
                }
            }
            draw->Flags = old_flags;
            draw->AddPolyline(flt_pts.data(), FLT_PTS + 1, T.textPrimary, 0, 2.2f);

            float node_x = freqToX(u_eq_fc);
            float node_y = dbToY(EvaluateCoreFilterDb(u_eq_fc, (float)audioSampleRate));
            draw->AddCircleFilled(ImVec2(node_x, node_y), 7.0f, T.accent, 24);
            draw->AddCircle(ImVec2(node_x, node_y), 7.0f, T.textPrimary, 24, 1.8f);

            ImGui::SetCursorScreenPos(g_min);
            ImGui::InvisibleButton("##CoreFilterGraph", ImVec2(avail.x, graph_h));
            if (ImGui::IsItemHovered()) {
                g_HoverHintText = "Core Filter Graph - Left-drag to sweep Cutoff & Resonance(Q)! Mouse wheel adjusts Q, Alt+Click resets.";
                if (io.MouseWheel != 0.0f) { u_eq_q = std::clamp(u_eq_q + io.MouseWheel * 0.2f, 0.1f, 12.0f); RecordUndoHistoryIfChanged(); }
                if (ImGui::IsMouseClicked(0) && io.KeyAlt) { u_eq_fc = 180.0f; u_eq_q = 0.707f; u_flt_drive_db = 0.0f; RecordUndoHistoryIfChanged(); }
            }
            if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0) && !io.KeyAlt) {
                ImVec2 mp = io.MousePos;
                u_eq_fc = std::clamp(xToFreq(mp.x), 20.0f, 20000.0f);
                float norm_y = 1.0f - std::clamp((mp.y - plot_top) / std::max(1.0f, plot_h), 0.0f, 1.0f);
                u_eq_q = std::clamp(0.1f + std::pow(norm_y, 2.0f) * 11.9f, 0.1f, 12.0f);
            }
            if (ImGui::IsItemDeactivated()) RecordUndoHistoryIfChanged();
            draw->PopClipRect();
            draw->AddRect(g_min, g_max, T.border, 4.0f, 0, 1.5f);

            ImGui::Spacing();
            float third_w = avail.x / 3.0f, start_x = ImGui::GetCursorScreenPos().x, start_y = ImGui::GetCursorScreenPos().y;
            float cutInW = std::min(94.0f, std::max(64.0f, third_w - 86.0f));
            float qInW   = std::min(76.0f, std::max(56.0f, third_w - 98.0f));
            float drvInW = std::min(82.0f, std::max(60.0f, third_w - 86.0f));

            ImGui::SetCursorScreenPos(ImVec2(start_x + std::max(2.0f, (third_w - (64.0f + 8.0f + cutInW)) * 0.5f), start_y));
            DrawStudioKnob("CUTOFF", &u_eq_fc, 20.0f, 20000.0f, 180.0f, T.accent, "%.1f Hz", "Cutoff Frequency", 20.0f, 64.0f, true);
            ImGui::SameLine(0, 8.0f); ImGui::SetNextItemWidth(cutInW); ImGui::InputFloat("##CutIn", &u_eq_fc, 0.0f, 0.0f, "%.1f Hz");
            u_eq_fc = u_advanced_mode ? std::clamp(u_eq_fc, 5.0f, 22000.0f) : std::clamp(u_eq_fc, 20.0f, 20000.0f);

            ImGui::SetCursorScreenPos(ImVec2(start_x + third_w + std::max(2.0f, (third_w - (80.0f + 8.0f + qInW)) * 0.5f), start_y));
            DrawStudioKnob("RESONANCE (Q)", &u_eq_q, 0.1f, 12.0f, 0.707f, T.clipMediaBorder, "Q: %.2f", "Filter Q", 20.0f, 80.0f, true);
            ImGui::SameLine(0, 8.0f); ImGui::SetNextItemWidth(qInW); ImGui::InputFloat("##QIn", &u_eq_q, 0.0f, 0.0f, "%.2f");
            u_eq_q = u_advanced_mode ? std::max(0.05f, u_eq_q) : std::clamp(u_eq_q, 0.1f, 12.0f);

            ImGui::SetCursorScreenPos(ImVec2(start_x + third_w * 2.0f + std::max(2.0f, (third_w - (64.0f + 8.0f + drvInW)) * 0.5f), start_y));
            DrawStudioKnob("DRIVE", &u_flt_drive_db, -12.0f, 18.0f, 0.0f, T.playheadColor, "%+.1f dB", "Input Drive", 20.0f, 64.0f, false);
            ImGui::SameLine(0, 8.0f); ImGui::SetNextItemWidth(drvInW); ImGui::InputFloat("##DrvIn", &u_flt_drive_db, 0.0f, 0.0f, "%+.1f dB");
            if (!u_advanced_mode) u_flt_drive_db = std::clamp(u_flt_drive_db, -12.0f, 18.0f);

            ImGui::End(); ImGui::PopStyleColor();
        }

        // WINDOW 2: External VST3 Effects Rack
        if (show_vst_rack_window) {
            ImGui::SetNextWindowSize(ImVec2(720, 440), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints(ImVec2(660, 380), ImVec2(4000, 4000));
            ImGui::Begin("External VST3 Effects Rack", &show_vst_rack_window, ImGuiWindowFlags_NoCollapse);
            ApplyMagneticSnap(window_width, window_height, 660.0f, 380.0f);

            if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) show_vst_rack_window = false;

            ImGui::TextColored(ColU32ToVec4(T.accent), "Real-time Audio Stream: [Input] -> [VST3 Slots 1..4] -> [Core Filter] -> [Dynamics Limiter]");
            ImGui::Spacing();
            DrawGlassStatusBadge(
                u_monitor_vst_audio ? Tr("VST3 청취: ON (Inspector -> Audio & Mod)", "VST3 Monitor: ON (Inspector -> Audio & Mod)")
                                    : Tr("VST3 청취: OFF (Inspector -> Audio & Mod)", "VST3 Monitor: OFF (Inspector -> Audio & Mod)"),
                u_monitor_vst_audio ? T.semPlay : T.textSecondary,
                u_monitor_vst_audio ? T.tintPlayBg : T.controlBg, T.border);
            ImGui::SameLine(0, 12.0f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", Tr("| .vst3 드래그 앤 드롭 또는 Load 클릭", "| Drag & Drop .vst3 or click Load"));
            ImGui::Spacing();
            ImGui::Separator();

            auto formatBusLayout = [](int32_t busCount, const int32_t* busCh) -> std::string {
                if (busCount <= 0) return "0b";
                std::string s = std::to_string(busCount) + "b(";
                for (int32_t b = 0; b < busCount; ++b) {
                    if (b > 0) s += "+";
                    s += std::to_string(busCh[b]);
                }
                s += "ch)";
                return s;
            };

            auto formatPeakDb = [](float peak, char* buf, size_t bufSz) {
                if (peak <= 1e-6f) snprintf(buf, bufSz, "-inf dB");
                else snprintf(buf, bufSz, "%+.1f dB", 20.0f * std::log10(peak));
            };

            ImDrawList* vstDraw = ImGui::GetWindowDrawList();
            for (int s = 0; s < MAX_VST_SLOTS; ++s) {
                ImGui::PushID(5000 + s);
                VstRackSlot& slot = g_VstSlots[s];
                ImGui::Dummy(ImVec2(0.0f, 2.0f));

                float rowStartScreenX = ImGui::GetCursorScreenPos().x;
                float rowAvailW = std::max(560.0f, ImGui::GetContentRegionAvail().x);
                const float rightBlockW = 352.0f; // Load(96) + 6 + OpenGUI(78) + 6 + X(28) + 10 + Mix(96+32)
                float rightBlockScreenX = std::max(rowStartScreenX + 180.0f, rowStartScreenX + rowAvailW - rightBlockW);

                ImGui::AlignTextToFramePadding();
                ImGui::Text("Slot %d:", s + 1); ImGui::SameLine(0, 6.0f);
                ImGui::Checkbox("##SlotOn", &slot.enabled);
                SetHoverHint("Enable / Bypass this VST3 effect slot.");
                ImGui::SameLine(0, 8.0f);

                // 긴 플러그인 이름이 우측 Load/Open GUI 버튼과 절대 겹치지 않도록 동적 폭 클리핑 + 호버 전체 이름 툴팁
                ImVec2 namePos = ImGui::GetCursorScreenPos();
                float nameMaxW = std::max(60.0f, rightBlockScreenX - namePos.x - 10.0f);
                std::string slotLabel = slot.loaded ? ("[" + slot.pluginName + "]") : "[Empty Slot]";
                ImGui::Dummy(ImVec2(nameMaxW, ImGui::GetFrameHeight()));
                ImVec2 nameMin = ImGui::GetItemRectMin();
                ImVec2 nameMax = ImGui::GetItemRectMax();
                vstDraw->PushClipRect(nameMin, nameMax, true);
                float textY = std::floor(nameMin.y + (nameMax.y - nameMin.y - ImGui::GetFontSize()) * 0.5f);
                vstDraw->AddText(ImVec2(nameMin.x, textY), slot.loaded ? T.semPlay : T.textDisabled, slotLabel.c_str());
                vstDraw->PopClipRect();
                if (ImGui::IsItemHovered() && slot.loaded) {
                    ImGui::SetTooltip("%s", slot.pluginName.c_str());
                }

                float rightBlockLocalX = rightBlockScreenX - ImGui::GetWindowPos().x;
                ImGui::SameLine(rightBlockLocalX);
                if (DrawStudioButton("Load .vst3...", false, ImVec2(96, 24), BTN_ACTION) && !isDialogOpen) {
                    RequestOpenFileAsync(9, "VST3 Plugin (*.vst3)\0*.vst3\0All Files (*.*)\0*.*\0", s);
                }
                ImGui::SameLine(0, 6.0f);
                if (DrawStudioButton("Open GUI", false, ImVec2(78, 24), BTN_TRANSPORT, nullptr, slot.loaded)) OpenVstEditorWindow(s);
                ImGui::SameLine(0, 6.0f);
                if (DrawStudioButton("X", false, ImVec2(28, 24), BTN_DANGER, nullptr, slot.loaded)) UnloadVstSlot(s);
                ImGui::SameLine(0, 10.0f);

                ImGui::SetNextItemWidth(94.0f);
                float mix_pct = slot.mix * 100.0f;
                if (ImGui::SliderFloat("Mix", &mix_pct, 0.0f, 100.0f, "%.0f%%", GetParamSliderFlags())) {
                    slot.mix = std::clamp(mix_pct / 100.0f, 0.0f, 1.0f);
                }
                DrawGlossySliderGrabFloat("Mix", mix_pct, 0.0f, 100.0f, "%.0f%%");
                if (HandleAltClickResetFloat(&mix_pct, 100.0f, true)) {
                    slot.mix = 1.0f;
                }
                SetHoverHint("Dry/Wet Mix (0% = Bypass, 100% = Full VST3 Effect).");

                // 슬롯별 실시간 진단 정보 표시줄
                if (slot.loaded) {
                    std::string inBusStr = formatBusLayout(slot.numInBuses, slot.inBusChannels);
                    std::string outBusStr = formatBusLayout(slot.numOutBuses, slot.outBusChannels);
                    int32_t lastRet = slot.lastProcessRet.load(std::memory_order_relaxed);
                    uint64_t calls = slot.processCallCount.load(std::memory_order_relaxed);
                    float inPk = slot.diagInPeak.load(std::memory_order_relaxed);
                    float outPk = slot.diagOutPeak.load(std::memory_order_relaxed);
                    char inDbBuf[24], outDbBuf[24];
                    formatPeakDb(inPk, inDbBuf, sizeof(inDbBuf));
                    formatPeakDb(outPk, outDbBuf, sizeof(outDbBuf));

                    ImGui::Indent(14.0f);
                    ImVec4 procCol = slot.procOk ? ColU32ToVec4(T.semPlay) : ColU32ToVec4(T.semStopMute);
                    ImGui::TextColored(procCol, "Proc: %s", slot.procOk ? "OK" : "ERR");
                    ImGui::SameLine();
                    ImGui::TextDisabled("| Bus In:%s Out:%s | SR:%.0fHz |", inBusStr.c_str(), outBusStr.c_str(), slot.configuredSampleRate);
                    ImGui::SameLine();
                    ImVec4 retCol = (lastRet != 0) ? ColU32ToVec4(T.semStopMute)
                        : ((calls > 0) ? ColU32ToVec4(T.accent) : ColU32ToVec4(T.semState));
                    ImGui::TextColored(retCol, "ret:%d (#%llu)", lastRet, (unsigned long long)calls);
                    ImGui::SameLine();
                    ImGui::TextDisabled("| In:%s Out:%s", inDbBuf, outDbBuf);
                    if (!slot.diagStatus.empty() && slot.diagStatus != "Ready") {
                        ImGui::TextColored(slot.procOk ? ColU32ToVec4(T.semState) : ColU32ToVec4(T.semStopMute),
                            "Status: %s", slot.diagStatus.c_str());
                    }
                    ImGui::Unindent(14.0f);
                }
                else if (!slot.diagStatus.empty() && slot.diagStatus != "Idle") {
                    ImGui::Indent(14.0f);
                    ImGui::TextColored(ColU32ToVec4(T.semStopMute), "Last Error: %s", slot.diagStatus.c_str());
                    ImGui::Unindent(14.0f);
                }

                ImGui::Dummy(ImVec2(0.0f, 3.0f));
                ImGui::Separator();
                ImGui::PopID();
            }
            ImGui::End();
        }

        // WINDOW 3: Dynamics Limiter
        if (show_limiter_window) {
            ImGui::SetNextWindowSize(ImVec2(840, 496), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints(ImVec2(790, 468), ImVec2(4000, 4000));
            ImGui::PushStyleColor(ImGuiCol_WindowBg, ColU32ToVec4(T.panelBg));
            ImGui::Begin("Dynamics Limiter & Compressor", &show_limiter_window, ImGuiWindowFlags_NoCollapse);
            ApplyMagneticSnap(window_width, window_height, 790.0f, 468.0f);

            if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) show_limiter_window = false;

            ImDrawList* draw = ImGui::GetWindowDrawList();
            ImVec2 avail = ImGui::GetContentRegionAvail();

            float left_sidebar_w = 36.0f, top_info_bar_h = 26.0f, bottom_panel_h = 156.0f;
            float graph_w = std::max(300.0f, avail.x - left_sidebar_w - 8.0f);
            float graph_h = std::max(140.0f, avail.y - bottom_panel_h - top_info_bar_h - 8.0f);
            ImVec2 start_pos = ImGui::GetCursorScreenPos();

            char stat_buf[128];
            snprintf(stat_buf, sizeof(stat_buf), "0.0 dBFS Ref  |  CEIL: %+.1f dB  |  THRES: %+.1f dB", u_lim_ceiling_db, u_dyn_thres_db);
            ImVec2 st_sz = ImGui::CalcTextSize(stat_buf);
            float badge_x = start_pos.x + left_sidebar_w + 8.0f + graph_w - st_sz.x - 14.0f;
            DrawGlassPanelSurface(draw, ImVec2(badge_x, start_pos.y + 1.0f), ImVec2(badge_x + st_sz.x + 14.0f, start_pos.y + top_info_bar_h - 3.0f),
                T.controlBg, T.border, 4.0f, T.sheenAlpha);
            draw->AddText(ImVec2(badge_x + 7.0f, std::floor(start_pos.y + (top_info_bar_h - 2.0f - st_sz.y) * 0.5f)), T.textPrimary, stat_buf);

            ImGui::SetCursorScreenPos(ImVec2(start_pos.x, start_pos.y + top_info_bar_h));
            ImGui::BeginGroup();
            if (DrawStudioButton("I##DynIn", lim_show_in, ImVec2(28, 24), BTN_TOOL, "Show Input Peaks (Purple graph).")) lim_show_in = !lim_show_in;
            if (DrawStudioButton("O##DynOut", lim_show_out, ImVec2(28, 24), BTN_TRANSPORT, "Show Output / Compressed Peaks (Mint/Teal graph).")) lim_show_out = !lim_show_out;
            if (DrawStudioButton("G##DynGr", lim_show_gr, ImVec2(28, 24), BTN_ACTION, "Show Gain / Compression Envelope (White line).")) lim_show_gr = !lim_show_gr;
            if (DrawStudioButton("=##DynGd", lim_show_guides, ImVec2(28, 24), BTN_STATE, "Show Threshold & Ceiling reference lines.")) lim_show_guides = !lim_show_guides;

            ImGui::Spacing();
            ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 6.0f);
            float spd_inv = 0.055f - lim_graph_speed;
            if (ImGui::VSliderFloat("##SpdSld", ImVec2(28, std::max(40.0f, graph_h - 122.0f)), &spd_inv, 0.005f, 0.050f, "")) {
                lim_graph_speed = 0.055f - spd_inv;
            }
            if (HandleAltClickResetFloat(&lim_graph_speed, 0.012f, false)) {}
            SetHoverHint("Display Scroll Speed: Adjust how fast the envelope display scrolls.");
            ImGui::PopStyleVar();
            ImGui::EndGroup();

            ImVec2 g_min = ImVec2(start_pos.x + left_sidebar_w + 8.0f, start_pos.y + top_info_bar_h);
            ImVec2 g_max = ImVec2(g_min.x + graph_w, g_min.y + graph_h);
            draw->AddRectFilled(g_min, g_max, T.canvasBg, 4.0f);
            draw->PushClipRect(g_min, g_max, true);

            float zero_db_y = g_min.y + graph_h * 0.16f, active_h = g_max.y - zero_db_y;
            auto linToY = [&](float lin_val) { return (lin_val <= 1.0f) ? (g_max.y - std::clamp(lin_val, 0.0f, 1.0f) * active_h) : (zero_db_y - std::min(lin_val - 1.0f, 1.0f) * (graph_h * 0.14f)); };

            const float ref_dbs[] = { -6.0f, -12.0f, -18.0f };
            for (int d = 0; d < 3; ++d) {
                float ry = linToY(std::pow(10.0f, ref_dbs[d] / 20.0f));
                draw->AddLine(ImVec2(g_min.x, ry), ImVec2(g_max.x, ry), T.gridMinor, 1.0f);
            }
            draw->AddLine(ImVec2(g_min.x, zero_db_y), ImVec2(g_max.x, zero_db_y), (T.clipMediaBorder & 0x00FFFFFF) | 0xBE000000, 1.5f);

            float step_x = graph_w / (float)(LIM_HIST_SIZE - 1);
            ImDrawListFlags saved_flags = draw->Flags;
            draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
            static std::vector<ImVec2> top_pts; top_pts.resize(LIM_HIST_SIZE);

            if (lim_show_in) {
                for (int i = 0; i < LIM_HIST_SIZE; ++i) {
                    int idx = (lim_hist_idx + i) % LIM_HIST_SIZE;
                    top_pts[i] = ImVec2(g_min.x + i * step_x, linToY(lim_hist_in[idx]));
                    if (i > 0 && (lim_hist_in[(lim_hist_idx + i - 1) % LIM_HIST_SIZE] > 0.0005f || lim_hist_in[idx] > 0.0005f)) {
                        ImVec2 quad[4] = { ImVec2(top_pts[i - 1].x, g_max.y), top_pts[i - 1], top_pts[i], ImVec2(top_pts[i].x, g_max.y) };
                        draw->AddConvexPolyFilled(quad, 4, (T.clipMediaBorder & 0x00FFFFFF) | 0x88000000);
                    }
                }
                draw->Flags = saved_flags;
                draw->AddPolyline(top_pts.data(), LIM_HIST_SIZE, T.clipMediaBorder, 0, 1.2f);
                draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
            }
            if (lim_show_out) {
                for (int i = 0; i < LIM_HIST_SIZE; ++i) {
                    int idx = (lim_hist_idx + i) % LIM_HIST_SIZE;
                    top_pts[i] = ImVec2(g_min.x + i * step_x, linToY(lim_hist_out[idx]));
                    if (i > 0 && (lim_hist_out[(lim_hist_idx + i - 1) % LIM_HIST_SIZE] > 0.0005f || lim_hist_out[idx] > 0.0005f)) {
                        ImVec2 quad[4] = { ImVec2(top_pts[i - 1].x, g_max.y), top_pts[i - 1], top_pts[i], ImVec2(top_pts[i].x, g_max.y) };
                        draw->AddConvexPolyFilled(quad, 4, (T.clipAutoCurve & 0x00FFFFFF) | 0x82000000);
                    }
                }
                draw->Flags = saved_flags;
                draw->AddPolyline(top_pts.data(), LIM_HIST_SIZE, T.clipAutoCurve, 0, 1.2f);
            }
            draw->Flags = saved_flags;

            if (lim_show_guides) {
                float ceil_y = std::clamp(linToY(std::pow(10.0f, u_lim_ceiling_db / 20.0f)), g_min.y + 2.0f, g_max.y - 2.0f);
                draw->AddLine(ImVec2(g_min.x, ceil_y), ImVec2(g_max.x, ceil_y), T.modOverlay, 1.5f);
                if (u_dyn_mode == 1) {
                    float thres_y = std::clamp(linToY(std::pow(10.0f, u_dyn_thres_db / 20.0f)), g_min.y + 2.0f, g_max.y - 2.0f);
                    draw->AddLine(ImVec2(g_min.x, thres_y), ImVec2(g_max.x, thres_y), T.accent, 1.3f);
                }
            }

            if (lim_show_gr) {
                for (int i = 0; i < LIM_HIST_SIZE; ++i) {
                    int idx = (lim_hist_idx + i) % LIM_HIST_SIZE;
                    top_pts[i] = ImVec2(g_min.x + i * step_x, zero_db_y + (1.0f - std::clamp(lim_hist_gr[idx], 0.0f, 1.0f)) * active_h);
                }
                draw->AddPolyline(top_pts.data(), LIM_HIST_SIZE, T.textPrimary, 0, 1.8f);
            }
            draw->PopClipRect();
            draw->AddRect(ImVec2(g_min.x + 1.0f, g_min.y + 1.0f), ImVec2(g_max.x - 1.0f, g_max.y - 1.0f), T.border, 3.0f, 0, 1.0f);
            draw->AddRect(g_min, g_max, T.outerRim, 4.0f, 0, 1.0f);

            ImVec2 sec_min = ImVec2(start_pos.x, g_max.y + 6.0f);
            float bar_h = 22.0f, w_loud = avail.x * 0.44f, w_env = avail.x * 0.28f, w_gate = avail.x * 0.28f;
            DrawGlassPanelSurface(draw, sec_min, ImVec2(sec_min.x + avail.x, sec_min.y + bar_h), T.depth1, T.border, 4.0f, T.sheenAlpha);
            draw->AddLine(ImVec2(sec_min.x + w_loud, sec_min.y), ImVec2(sec_min.x + w_loud, sec_min.y + bar_h + 85.0f), T.border);
            draw->AddLine(ImVec2(sec_min.x + w_loud + w_env, sec_min.y), ImVec2(sec_min.x + w_loud + w_env, sec_min.y + bar_h + 85.0f), T.border);

            auto drawCenteredHeader = [&](float x_start, float width, const char* title) {
                ImVec2 tsz = ImGui::CalcTextSize(title);
                draw->AddText(ImVec2(x_start + (width - tsz.x) * 0.5f, sec_min.y + (bar_h - tsz.y) * 0.5f), T.textSecondary, title);
                };
            drawCenteredHeader(sec_min.x, w_loud, "LOUDNESS");
            drawCenteredHeader(sec_min.x + w_loud, w_env, "ENVELOPE");
            drawCenteredHeader(sec_min.x + w_loud + w_env, w_gate, "NOISE GATE");

            float knob_y = sec_min.y + bar_h + 6.0f, knob_box_w = 58.0f;
            int loud_count = (u_dyn_mode == 0) ? 3 : 5;
            float loud_step = w_loud / (float)loud_count;
            ImGui::SetCursorScreenPos(ImVec2(sec_min.x + loud_step * 0.5f - knob_box_w * 0.5f, knob_y));
            DrawStudioKnob("GAIN##Loud", &u_dyn_gain_db, -18.0f, 18.0f, 0.0f, T.clipMediaBorder, "%+.1f dB", "Limiter Pre-Gain", 20.0f, 58.0f, false, "Limiter Gain");
            ImGui::SetCursorScreenPos(ImVec2(sec_min.x + loud_step * 1.5f - knob_box_w * 0.5f, knob_y));
            DrawStudioKnob("SAT##Loud", &u_dyn_sat_db, -12.0f, 0.0f, 0.0f, T.semStopMute, "%.1f dB", "Soft Saturation Ceiling", 20.0f, 58.0f, false, "Limiter Saturation");

            if (u_dyn_mode == 0) {
                ImGui::SetCursorScreenPos(ImVec2(sec_min.x + loud_step * 2.5f - knob_box_w * 0.5f, knob_y));
                DrawStudioKnob("CEIL##Lim", &u_lim_ceiling_db, -24.0f, 0.0f, 0.0f, T.modOverlay, "%.1f dB", "Limiter Output Ceiling", 20.0f, 58.0f, false, "Limiter Ceiling");
            }
            else {
                ImGui::SetCursorScreenPos(ImVec2(sec_min.x + loud_step * 2.5f - knob_box_w * 0.5f, knob_y));
                DrawStudioKnob("THRES##Comp", &u_dyn_thres_db, -40.0f, 0.0f, 0.0f, T.accent, "%.1f dB", "Compressor Threshold", 20.0f, 58.0f, false, "Comp Threshold");
                ImGui::SetCursorScreenPos(ImVec2(sec_min.x + loud_step * 3.5f - knob_box_w * 0.5f, knob_y));
                DrawStudioKnob("KNEE##Comp", &u_dyn_knee, 0.0f, 1.0f, 0.0f, T.accent, "%.2f", "Compressor Knee Softness", 20.0f, 58.0f, false, "Comp Knee");
                ImGui::SetCursorScreenPos(ImVec2(sec_min.x + loud_step * 4.5f - knob_box_w * 0.5f, knob_y));
                DrawStudioKnob("RATIO##Comp", &u_dyn_ratio, 1.0f, 20.0f, 1.0f, T.accent, "%.1f : 1", "Compression Ratio", 20.0f, 58.0f, false, "Comp Ratio");
            }

            float env_start = sec_min.x + w_loud, env_step = w_env / 3.0f;
            ImGui::SetCursorScreenPos(ImVec2(env_start + env_step * 0.5f - knob_box_w * 0.5f, knob_y));
            DrawStudioKnob("ATT##Env", &u_lim_attack_ms, 0.1f, 500.0f, 2.0f, T.clipAutoCurve, "%.1f ms", "Envelope Attack Time", 20.0f, 58.0f, false, "Env Attack");
            ImGui::SetCursorScreenPos(ImVec2(env_start + env_step * 1.5f - knob_box_w * 0.5f, knob_y));
            DrawStudioKnob("REL##Env", &u_lim_release_ms, 1.0f, 2000.0f, 85.0f, T.clipAutoCurve, "%.1f ms", "Envelope Release Time", 20.0f, 58.0f, false, "Env Release");
            ImGui::SetCursorScreenPos(ImVec2(env_start + env_step * 2.5f - knob_box_w * 0.5f, knob_y));
            DrawStudioKnob(u_dyn_mode == 0 ? "AHEAD##Env" : "SUSTAIN##Env", &u_dyn_sustain_ms, 0.0f, 500.0f, 5.0f, T.clipAutoCurve, "%.1f ms", "Envelope Hold/Sustain Time", 20.0f, 58.0f, false, "Env Sustain");

            float gate_start = sec_min.x + w_loud + w_env, gate_step = w_gate / 3.0f;
            ImGui::SetCursorScreenPos(ImVec2(gate_start + gate_step * 0.5f - knob_box_w * 0.5f, knob_y));
            DrawStudioKnob("REL##Gate", &u_dyn_gate_rel_ms, 1.0f, 1000.0f, 100.0f, T.playheadColor, "%.1f ms", "Noise Gate Release", 20.0f, 58.0f, false, "Gate Release");
            ImGui::SetCursorScreenPos(ImVec2(gate_start + gate_step * 1.5f - knob_box_w * 0.5f, knob_y));
            DrawStudioKnob("GAIN##Gate", &u_dyn_gate_gain_db, -60.0f, 0.0f, 0.0f, T.playheadColor, "%.1f dB", "Noise Gate Attenuation", 20.0f, 58.0f, false, "Gate Gain");
            ImGui::SetCursorScreenPos(ImVec2(gate_start + gate_step * 2.5f - knob_box_w * 0.5f, knob_y));
            DrawStudioKnob("THRES##Gate", &u_dyn_gate_thres_db, -60.0f, 0.0f, -60.0f, T.playheadColor, "%.1f dB", "Noise Gate Threshold", 20.0f, 58.0f, false, "Gate Threshold");

            ImGui::SetCursorScreenPos(ImVec2(sec_min.x + 12.0f, knob_y + 82.0f));
            if (DrawStudioButton("LIMIT##Tab", u_dyn_mode == 0, ImVec2(68, 26), BTN_TRANSPORT)) { u_dyn_mode = 0; RecordUndoHistoryIfChanged(); }
            ImGui::SameLine(0, 6.0f);
            if (DrawStudioButton("COMP##Tab", u_dyn_mode == 1, ImVec2(68, 26), BTN_TOOL)) { u_dyn_mode = 1; RecordUndoHistoryIfChanged(); }

            ImGui::SameLine(0, 22.0f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(ColU32ToVec4(T.modOverlay), "CEIL:");
            ImGui::SameLine(0, 6.0f);
            ImGui::SetNextItemWidth(96.0f);
            SliderFloatAuto("##CeilQuick", &u_lim_ceiling_db, -24.0f, 0.0f, 0.0f, "%.1f dB");

            ImGui::SameLine(0, 22.0f);
            ImGui::AlignTextToFramePadding();
            ImGui::Text("CURVE:");
            ImGui::SameLine(0, 6.0f);
            ImGui::SetNextItemWidth(76.0f);
            ImGui::InputInt("##CurveIdx", &u_dyn_curve, 1, 1);
            u_dyn_curve = std::clamp(u_dyn_curve, 1, 8);

            float afterCurveLocalX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + 14.0f;
            float limContentRightLocalX = ImGui::GetWindowContentRegionMax().x;
            ImGui::SameLine(std::max(afterCurveLocalX, limContentRightLocalX - 140.0f));
            if (DrawStudioButton("Reset Transparent##LimReset", false, ImVec2(140, 26), BTN_ACTION, "Reset all limiter settings to 0dB transparent pass-through.")) {
                u_dyn_gain_db = 0.0f; u_dyn_sat_db = 0.0f; u_lim_ceiling_db = 0.0f;
                u_dyn_thres_db = 0.0f; u_dyn_knee = 0.0f; u_dyn_ratio = 1.0f;
                u_dyn_gate_thres_db = -60.0f;
                RecordUndoHistoryIfChanged();
            }

            ImGui::End(); ImGui::PopStyleColor();
        }

        // 하단 멀티트랙 Timeline & Automation 창
        if (g_ResetWorkstationLayout) {
            ImGui::SetNextWindowPos(ImVec2(0.0f, top_menu_h + upper_h), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2((float)window_width, lower_h), ImGuiCond_Always);
            g_ResetWorkstationLayout = false;
        }
        DrawTimelineWindow(window_width, window_height);
    }

    // 타임라인 오토메이션 편집 직후(재생 중 포함) 동일 프레임 내 GPU 유니폼·HSVA·DSP 즉시 반영
    EvaluateTimelineAutomationsLiveNow();

    if (currentMode != MODE_RENDER) {
        global_time_val += u_flow_speed * 0.007f * dt_scale;
        if (currentMode == MODE_MEDIA && !isMediaPlaying.load(std::memory_order_relaxed)) {
            float decay = std::pow(0.8f, dt_scale);
            current_bass.store(current_bass.load(std::memory_order_relaxed) * decay, std::memory_order_relaxed);
            meter_in.store(meter_in.load(std::memory_order_relaxed) * decay, std::memory_order_relaxed);
            meter_out.store(meter_out.load(std::memory_order_relaxed) * decay, std::memory_order_relaxed);
            meter_gr.store(meter_gr.load(std::memory_order_relaxed) * 0.9f + 0.1f, std::memory_order_relaxed);
        }
    }

    float local_bass_render = current_bass.load(std::memory_order_relaxed);
    float mod_gamma = std::clamp(u_gamma + local_bass_render * (u_react_gamma / 100.0f) * 1.5f, 0.1f, 4.0f);

    // 비파괴(Non-destructive) 실시간 모듈레이션 + 수식 표현식(Expressions) 적용 (렌더 종료 시 원본 baseValue 자동 복원)
    static double s_ExprFallbackSec = 0.0;
    if (currentMode != MODE_RENDER && !HasRenderableTimelineContent() && !isMediaPlaying.load(std::memory_order_relaxed)) {
        s_ExprFallbackSec += std::clamp((double)io.DeltaTime, 0.0, 0.1);
    }
    float exprEvalTimeSec = (currentMode == MODE_RENDER || HasRenderableTimelineContent() || isMediaPlaying.load(std::memory_order_relaxed))
        ? cur_playhead_sec : (float)s_ExprFallbackSec;
    BeginNonDestructiveModulationFrame(exprEvalTimeSec);
    mod_gamma = std::clamp(u_gamma + local_bass_render * (u_react_gamma / 100.0f) * 1.5f, 0.1f, 4.0f);

    // 활성 Form Layer & Composition 최신화 (UI/오토메이션/모듈레이션 편집 즉시 반영)
    EnsureCompositionsInitialized();
    EnsureActiveFormLayerValid();
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    SyncActiveCompFromGlobals();

    int activeParticleStride = isRendering ? 1 : GetParticleDensityStride(u_preview_particle_density);

    // 실시간 1D FFT 스펙트럼 텍스처(256-bin GL_R32F) 갱신 (공유 GL_TEXTURE2)
    UpdateAudioFft1DTexture(dt_scale);

    // 공유 3D 카메라 기본 파라미터 & 글로벌 씬 베이스 행렬
    float safeCamNear = std::max(0.1f, u_cam_near);
    float safeCamFar = std::max(safeCamNear + 10.0f, u_cam_far);
    float safeCamFov = std::clamp(u_cam_fov, 10.0f, 120.0f);
    float camTanHalfFov = std::tan(safeCamFov * 0.5f * (PI_F / 180.0f));
    Mat4f sceneBaseMat = ComputeSceneBaseMatrix();

    // 활성 컴프 기준 뷰포트 기즈모 투영 행렬 캐시 업데이트
    {
        Vec3f gEye, gTgt, gBaseUp, gR, gU, gF;
        ComputeEffectiveCameraVectorsForList(g_FormLayers, gEye, gTgt, gBaseUp);
        Mat4f gView = MakeCameraViewMatrixFromVectors(gEye, gTgt, gBaseUp, u_cam_roll, gR, gU, gF);
        float gDist = std::max(10.0f, Vec3Length(gEye - gTgt));
        Mat4f gProj = MakePerspectiveMatrix(safeCamFov, current_aspect, safeCamNear, safeCamFar);
        float gOrthoH = gDist * camTanHalfFov;
        Mat4f gOrtho = MakeOrthoMatrix(gOrthoH * current_aspect, gOrthoH, safeCamNear, safeCamFar);
        g_LastFrameCamViewMat = gView;
        g_LastFrameCamProjMat = (u_ortho_blend > 0.5f) ? gOrtho : gProj;
        g_LastFrameSceneBaseMat = sceneBaseMat;
        g_HasLastFrameCameraMats = true;
    }

    static double s_RealtimeQuadSpinSec = 0.0;
    const bool hasTimelinePlaybackContent = HasRenderableTimelineContent() || isMediaPlaying.load(std::memory_order_relaxed);
    if (currentMode != MODE_RENDER && (currentMode == MODE_REALTIME || !hasTimelinePlaybackContent)) {
        s_RealtimeQuadSpinSec += std::clamp((double)io.DeltaTime, 0.0, 0.1);
    }
    float quadAnimTimeSec = (currentMode == MODE_RENDER || hasTimelinePlaybackContent) ? cur_playhead_sec : (float)s_RealtimeQuadSpinSec;

    // 공유 3D 조명(최대 4슬롯) & Shadow Map 주 광원 인덱스 탐색
    bool anyLightActive = false;
    int primaryLightIdx = -1;
    int ltEn[4], ltType[4];
    float ltPos[12], ltTgt[12], ltCol[12], ltInt[4], ltFall[4], ltCone[4], ltFea[4];
    for (int l = 0; l < MAX_SCENE_LIGHTS; ++l) {
        const auto& sl = g_SceneLights[l];
        ltEn[l] = sl.enabled ? 1 : 0;
        if (sl.enabled) {
            anyLightActive = true;
            if (primaryLightIdx < 0) primaryLightIdx = l;
        }
        ltType[l] = sl.type;
        ltPos[l * 3 + 0] = sl.posX; ltPos[l * 3 + 1] = sl.posY; ltPos[l * 3 + 2] = sl.posZ;
        ltTgt[l * 3 + 0] = sl.targetX; ltTgt[l * 3 + 1] = sl.targetY; ltTgt[l * 3 + 2] = sl.targetZ;
        ltCol[l * 3 + 0] = sl.color[0]; ltCol[l * 3 + 1] = sl.color[1]; ltCol[l * 3 + 2] = sl.color[2];
        ltInt[l] = sl.intensity;
        ltFall[l] = sl.falloffDist;
        ltCone[l] = sl.spotConeAngle;
        ltFea[l] = sl.spotFeather;
    }

    static float s_PrevFrameAnimSec = -999.0f;
    float frameDtSec = (currentMode == MODE_RENDER)
        ? (1.0f / (float)std::max(1, target_render_fps))
        : std::clamp(io.DeltaTime, 0.001f, 0.05f);
    bool globalTimeJumped = (s_PrevFrameAnimSec < -100.0f) || (std::abs(quadAnimTimeSec - s_PrevFrameAnimSec) > 0.25f);
    s_PrevFrameAnimSec = quadAnimTimeSec;

    auto applyLayerBlendMode = [&](int bm) {
        if (bm == LAYER_BLEND_ALPHA) {
            glBlendFuncSeparatei(0, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            glBlendFuncSeparatei(1, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        }
        else if (bm == LAYER_BLEND_SCREEN) {
            glBlendFuncSeparatei(0, GL_ONE, GL_ONE_MINUS_SRC_COLOR, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            glBlendFuncSeparatei(1, GL_ONE, GL_ONE_MINUS_SRC_COLOR, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        }
        else if (bm == LAYER_BLEND_MULTIPLY) {
            // 배경 알파를 그대로 보존(GL_ZERO, GL_ONE)하며 곱셈 합성 (빈 배경에서는 투명 유지, 하위 레이어 위에서만 정상 Multiply)
            glBlendFuncSeparatei(0, GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
            glBlendFuncSeparatei(1, GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        }
        else {
            glBlendFuncSeparatei(0, GL_ONE, GL_ONE, GL_ONE, GL_ONE);
            if (u_glow_mode == 4) glBlendFuncSeparatei(1, GL_ONE, GL_ONE, GL_ONE, GL_ONE);
            else glBlendFuncSeparatei(1, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        }
    };

    // ------------------------------------------------------------------------------------
    // 10~12단계 + 2단계 Part B: 재귀적 Pre-Comp + 레이어 ID별 독립 비파괴 평가 + Parent-Child 3D + Mask/Matte + FX
    // ------------------------------------------------------------------------------------
    static std::vector<FormLayer> s_EvalLayersByDepth[6];
    std::function<bool(int, GLuint, int, int, int, bool*, const CameraRenderOverride*)> renderCompStack;
    renderCompStack = [&](int compIdx, GLuint destFbo, int destW, int destH, int depth, bool renderedFlags[MAX_COMPOSITIONS], const CameraRenderOverride* camOverride) -> bool {
        if (compIdx < 0 || compIdx >= (int)g_Compositions.size() || depth > 4) return false;
        renderedFlags[compIdx] = true;
        const bool isAuxCamPass = (camOverride != nullptr && camOverride->enabled);
        const bool skipComputeUpdate = isAuxCamPass;

        const std::vector<FormLayer>& srcCompLayers = (compIdx == g_ActiveCompIdx) ? g_FormLayers : g_Compositions[compIdx].layers;
        int numLayers = std::min((int)srcCompLayers.size(), MAX_FORM_LAYERS);
        const int curCompIdForTl = g_Compositions[compIdx].compId;

        // 각 레이어에 해당 layerId의 모듈레이션 + 수식 표현식(fx)을 비파괴 독립 평가 (원본 g_FormLayers 불변 유지)
        const bool needPerLayerEval = (!g_ModulationRoutes.empty() || !g_ParamExpressions.empty());
        const std::vector<FormLayer>* activeLayersPtr = &srcCompLayers;
        if (needPerLayerEval && numLayers > 0) {
            std::vector<FormLayer>& evalBuf = s_EvalLayersByDepth[std::clamp(depth, 0, 5)];
            evalBuf.assign(srcCompLayers.begin(), srcCompLayers.begin() + numLayers);
            for (int li = 0; li < numLayers; ++li) {
                EvaluateLayerNonDestructiveBindings(evalBuf[li], exprEvalTimeSec, (compIdx == 0 && li == 0));
            }
            activeLayersPtr = &evalBuf;
        }
        const std::vector<FormLayer>& compLayers = *activeLayersPtr;

        auto resolveMediaLayerTexture = [&](const FormLayer& mL, bool ignoreTimelineClip, int& outW, int& outH) -> GLuint {
            outW = 1; outH = 1;
            if (mL.layerType != LAYER_MEDIA || mL.mediaPath.empty()) return 0;
            float mediaSec = 0.0f;
            if (!ResolveMediaLayerClipTime(curCompIdForTl, mL, cur_playhead_sec, mediaSec)) {
                if (!ignoreTimelineClip) return 0;
                mediaSec = std::max(0.0f, cur_playhead_sec * std::max(0.05f, mL.mediaPlaybackSpeed) + mL.mediaTimeOffset);
            }
            return UpdateAndGetMediaLayerTexture(mL, mediaSec, isRendering, outW, outH);
        };

        // 0) Pre-Pass: 이 컴프가 참조하는 하위 Pre-Comp(LAYER_PRECOMP, LMAP_PRECOMP Slot A/B/C, FX_DISPLACEMENT_MAP)를 오프스크린 FBO로 먼저 렌더링
        if (depth < 4 && !isAuxCamPass) {
            int myCompId = curCompIdForTl;
            auto renderPrecompDep = [&](int refId) {
                if (refId <= 0 || WouldCreateCompCycle(myCompId, refId)) return;
                int childIdx = FindCompositionIndexById(refId);
                if (childIdx >= 0 && childIdx != compIdx && !renderedFlags[childIdx]) {
                    EnsureCompositionFBO(g_Compositions[childIdx], destW, destH);
                    renderCompStack(childIdx, g_Compositions[childIdx].fbo, destW, destH, depth + 1, renderedFlags, nullptr);
                }
            };
            for (int li = 0; li < numLayers; ++li) {
                const FormLayer& L = compLayers[li];
                if (L.layerType == LAYER_PRECOMP && L.precompSourceCompId > 0) {
                    renderPrecompDep(L.precompSourceCompId);
                }
                if (L.layerType == LAYER_FORM) {
                    for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
                        if (L.lmapSlots[s].sourceMode == LMAP_PRECOMP && L.lmapSlots[s].precompId > 0) {
                            renderPrecompDep(L.lmapSlots[s].precompId);
                        }
                    }
                }
                for (const auto& fx : L.effects) {
                    if (fx.enabled && fx.type == FX_DISPLACEMENT_MAP && fx.dmapSourceMode == 1 && fx.dmapPrecompId > 0) {
                        renderPrecompDep(fx.dmapPrecompId);
                    }
                }
            }
        }

        // 1) 이 컴프의 3D 카메라 행렬(또는 멀티뷰 보조 카메라 오버라이드) & 모든 레이어의 계층 3D World Matrix 계산
        Vec3f camEyeVec, camTgtVec, camBaseUpVec;
        Vec3f camRightVec, camUpVec, camFwdVec;
        Mat4f camViewMat, camProjMat, camOrthoMat;
        float camDistVal = 600.0f;
        float effOrthoBlend = u_ortho_blend;
        float effTanHalfFov = camTanHalfFov;
        float effCamNear = safeCamNear;
        bool  effDofEnabled = u_cam_dof_enabled;

        if (isAuxCamPass) {
            camEyeVec = camOverride->eyePos;
            camRightVec = camOverride->camRight;
            camUpVec = camOverride->camUp;
            camFwdVec = camOverride->camFwd;
            camViewMat = camOverride->viewMat;
            camProjMat = camOverride->projMat;
            camOrthoMat = camOverride->orthoMat;
            camDistVal = camOverride->camDist;
            effOrthoBlend = camOverride->isOrtho ? 1.0f : 0.0f;
            effTanHalfFov = camOverride->tanHalfFov;
            effCamNear = camOverride->camNear;
            effDofEnabled = false; // 보조 3D 탐색 뷰에서는 선명한 공간 배치를 위해 DOF 비활성화
        }
        else {
            ComputeEffectiveCameraVectorsForList(compLayers, camEyeVec, camTgtVec, camBaseUpVec);
            camViewMat = MakeCameraViewMatrixFromVectors(camEyeVec, camTgtVec, camBaseUpVec, u_cam_roll, camRightVec, camUpVec, camFwdVec);
            camDistVal = std::max(10.0f, Vec3Length(camEyeVec - camTgtVec));
            camProjMat = MakePerspectiveMatrix(safeCamFov, current_aspect, safeCamNear, safeCamFar);
            float orthoHalfH = camDistVal * camTanHalfFov;
            camOrthoMat = MakeOrthoMatrix(orthoHalfH * current_aspect, orthoHalfH, safeCamNear, safeCamFar);
        }

        // Part A-2: 2D 스위치(is3DLayer == false) 레이어 전용 정면 고정 화면 정합 직교 카메라
        Vec3f cam2DRightVec, cam2DUpVec, cam2DFwdVec;
        Vec3f cam2DEyeVec = { 0.0f, 0.0f, DEFAULT_CAM_POS_Z };
        Vec3f cam2DTgtVec = { 0.0f, 0.0f, 0.0f };
        Mat4f cam2DViewMat = MakeCameraViewMatrixFromVectors(cam2DEyeVec, cam2DTgtVec, { 0.0f, 1.0f, 0.0f }, 0.0f, cam2DRightVec, cam2DUpVec, cam2DFwdVec);
        float cam2DTanHalfFov = std::tan(45.0f * 0.5f * (PI_F / 180.0f));
        float cam2DHalfH = DEFAULT_CAM_POS_Z * cam2DTanHalfFov;
        Mat4f cam2DOrthoMat = MakeOrthoMatrix(cam2DHalfH * std::max(0.1f, current_aspect), cam2DHalfH, 1.0f, 10000.0f);

        auto computeLayerLocal2DMat = [](const FormLayer& ly) -> Mat4f {
            float sx = std::max(0.001f, (ly.layerScaleX / 100.0f) * std::max(0.05f, ly.layerScale));
            float sy = std::max(0.001f, (ly.layerScaleY / 100.0f) * std::max(0.05f, ly.layerScale));
            Mat4f Tpos = MakeTranslateMatrix(ly.layerPosX, ly.layerPosY, 0.0f);
            Mat4f Rz = MakeRotateZMatrix(ly.layerRotZ);
            Mat4f S = MakeScaleMatrix(sx, sy, 1.0f);
            Mat4f Tanc = MakeTranslateMatrix(-ly.anchorX, -ly.anchorY, 0.0f);
            return Mat4Mul(Tpos, Mat4Mul(Rz, Mat4Mul(S, Tanc)));
        };

        Mat4f layerModelMats[MAX_FORM_LAYERS];
        float layerEffScales[MAX_FORM_LAYERS];
        for (int li = 0; li < numLayers; ++li) {
            const FormLayer& L = compLayers[li];
            bool is2DMode = (!L.is3DLayer && L.layerType != LAYER_NULL && L.layerType != LAYER_ADJUSTMENT);
            Mat4f wMat;
            if (is2DMode) {
                int chain[MAX_SCENE_LAYERS];
                int chainLen = 0;
                uint32_t visitedMask = 0u;
                int curIdx = li;
                while (curIdx >= 0 && curIdx < numLayers && chainLen < MAX_SCENE_LAYERS) {
                    uint32_t bit = (1u << (uint32_t)curIdx);
                    if (visitedMask & bit) break;
                    visitedMask |= bit;
                    chain[chainLen++] = curIdx;
                    int pid = compLayers[curIdx].parentLayerId;
                    if (pid <= 0) break;
                    curIdx = FindSceneLayerIndexByIdForList(compLayers, pid);
                }
                for (int k = chainLen - 1; k >= 0; --k) {
                    wMat = Mat4Mul(wMat, computeLayerLocal2DMat(compLayers[chain[k]]));
                }
            }
            else {
                wMat = ComputeLayerWorldMatrixForList(compLayers, li);
            }
            layerModelMats[li] = Mat4Mul(sceneBaseMat, wMat);
            float sx = std::sqrt(wMat.m[0] * wMat.m[0] + wMat.m[1] * wMat.m[1] + wMat.m[2] * wMat.m[2]);
            float sy = std::sqrt(wMat.m[4] * wMat.m[4] + wMat.m[5] * wMat.m[5] + wMat.m[6] * wMat.m[6]);
            float sz = std::sqrt(wMat.m[8] * wMat.m[8] + wMat.m[9] * wMat.m[9] + wMat.m[10] * wMat.m[10]);
            layerEffScales[li] = std::max(0.05f, (sx + sy + sz) / 3.0f);
        }

        // 2) Track Matte 소스 해석 & 자동 숨김 플래그 계산
        int resolvedMatteSrcIdx[MAX_FORM_LAYERS];
        bool isMatteSourceLayer[MAX_FORM_LAYERS];
        bool isHiddenMatteSource[MAX_FORM_LAYERS];
        for (int li = 0; li < MAX_FORM_LAYERS; ++li) {
            resolvedMatteSrcIdx[li] = -1;
            isMatteSourceLayer[li] = false;
            isHiddenMatteSource[li] = false;
        }
        for (int li = 0; li < numLayers; ++li) {
            const FormLayer& L = compLayers[li];
            if (!L.visible || L.layerType == LAYER_NULL || L.trackMatteMode == MATTE_NONE) continue;
            int srcIdx = -1;
            if (L.trackMatteSourceLayerId > 0) {
                srcIdx = FindSceneLayerIndexByIdForList(compLayers, L.trackMatteSourceLayerId);
            }
            else if (li + 1 < numLayers) {
                srcIdx = li + 1;
            }
            if (srcIdx >= 0 && srcIdx != li && compLayers[srcIdx].layerType != LAYER_NULL && compLayers[srcIdx].layerType != LAYER_ADJUSTMENT) {
                resolvedMatteSrcIdx[li] = srcIdx;
                isMatteSourceLayer[srcIdx] = true;
                if (L.trackMatteHideSource) isHiddenMatteSource[srcIdx] = true;
            }
        }

        // 3) Phase 1: 표시 중이거나 Track Matte 소스로 사용되는 모든 Form Layer Compute Shader 실행
        struct PreparedLayerPass {
            int   layerIdx = 0;
            int   totalPts = 1;
            int   activeCount = 1;
            float rgb[3] = { 1.0f, 1.0f, 1.0f };
            float alpha = 1.0f;
            float effColorMix = 0.0f;
            bool  effSizeEn = false;
            bool  effAlphaEn = false;
            GLuint spriteTex = 0;
            bool  hasSprite = false;
            GLuint slotTex[MAX_LMAP_SLOTS] = { 0, 0, 0 };
            int    slotActive[MAX_LMAP_SLOTS] = { 0, 0, 0 };
            int    slotAxis[MAX_LMAP_SLOTS] = { 0, 0, 0 };
            int    slotInvert[MAX_LMAP_SLOTS] = { 0, 0, 0 };
            float  slotUvScale[MAX_LMAP_SLOTS] = { 1.0f, 1.0f, 1.0f };
            float  slotUvOff[MAX_LMAP_SLOTS * 2] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        };
        PreparedLayerPass preparedLayers[MAX_FORM_LAYERS];
        int preparedForLayer[MAX_FORM_LAYERS];
        for (int i = 0; i < MAX_FORM_LAYERS; ++i) preparedForLayer[i] = -1;
        int preparedCount = 0;

        for (int li = 0; li < numLayers; ++li) {
            const FormLayer& L = compLayers[li];
            if (L.layerType != LAYER_FORM) continue;
            if (!L.visible && !isMatteSourceLayer[li]) continue;

            float lModA = std::clamp((L.ptAlpha / 100.0f) + local_bass_render * (L.reactAlpha / 100.0f), 0.0f, 1.0f) * std::clamp(L.layerOpacity / 100.0f, 0.0f, 1.0f);
            if (lModA <= 0.0005f) continue;

            int layerGx = 1, layerGy = 1, layerGz = 1, layerTotalPts = 1;
            EnsureFormLayerGpuReadyForComp(compIdx, li, L, layerGx, layerGy, layerGz, layerTotalPts, quadAnimTimeSec);
            FormLayerGpuCache& lCache = g_CompLayerGpu[compIdx][li];

            if (compIdx == g_ActiveCompIdx && li == active_form_layer_idx) {
                g_SafeGridX = layerGx;
                g_SafeGridY = layerGy;
                g_SafeGridZ = layerGz;
                total_particles = layerTotalPts;
                g_ObjVertexCount = lCache.objVertexCount;
            }

            int layerActiveCount = std::max(1, (layerTotalPts + activeParticleStride - 1) / activeParticleStride);

            // Part B: 3개의 독립 Layer Map 슬롯(Slot A / B / C) 텍스처 및 변환 파라미터 해석
            GLuint slotTex[MAX_LMAP_SLOTS] = { dummyWhiteTex, dummyWhiteTex, dummyWhiteTex };
            int    slotActive[MAX_LMAP_SLOTS] = { 0, 0, 0 };
            int    slotAxis[MAX_LMAP_SLOTS] = { 0, 0, 0 };
            int    slotInvert[MAX_LMAP_SLOTS] = { 0, 0, 0 };
            float  slotUvScale[MAX_LMAP_SLOTS] = { 1.0f, 1.0f, 1.0f };
            float  slotUvOff[MAX_LMAP_SLOTS * 2] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

            for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
                const LayerMapSlot& sl = L.lmapSlots[s];
                slotAxis[s] = sl.axis;
                slotInvert[s] = sl.invertLuma ? 1 : 0;
                slotUvScale[s] = std::max(0.05f, sl.uvScale);
                slotUvOff[s * 2 + 0] = sl.uvOffsetX;
                slotUvOff[s * 2 + 1] = sl.uvOffsetY;

                if (sl.sourceMode == LMAP_TIMELINE_MEDIA) {
                    int mIdx = -1;
                    if (sl.mediaLayerId > 0) {
                        mIdx = FindSceneLayerIndexByIdForList(compLayers, sl.mediaLayerId);
                    }
                    else {
                        int firstAnyMedia = -1;
                        for (int mi = 0; mi < numLayers; ++mi) {
                            if (compLayers[mi].layerType == LAYER_MEDIA && !compLayers[mi].mediaPath.empty()) {
                                if (firstAnyMedia < 0) firstAnyMedia = mi;
                                if (IsSceneLayerActiveAtTime(curCompIdForTl, compLayers[mi], cur_playhead_sec)) {
                                    mIdx = mi;
                                    break;
                                }
                            }
                        }
                        if (mIdx < 0) mIdx = firstAnyMedia;
                    }

                    if (mIdx >= 0 && mIdx < numLayers && compLayers[mIdx].layerType == LAYER_MEDIA && !compLayers[mIdx].mediaPath.empty()) {
                        const FormLayer& mL = compLayers[mIdx];
                        if (sl.timeMode == LMAP_TIME_FREEZE && mL.mediaIsVideo && lCache.slotFreezeTex[s] != 0) {
                            slotTex[s] = lCache.slotFreezeTex[s];
                            slotActive[s] = 1;
                        }
                        else {
                            int mw = 1, mh = 1;
                            GLuint mt = resolveMediaLayerTexture(mL, sl.timeMode == LMAP_TIME_LOOP, mw, mh);
                            if (mt != 0) {
                                slotTex[s] = mt;
                                slotActive[s] = 1;
                            }
                        }
                    }
                    else if (useBgImage) {
                        // 레거시 프로젝트 배경 미디어 폴백
                        if (sl.timeMode == LMAP_TIME_FREEZE && useBgVideo && lCache.slotFreezeTex[s] != 0) {
                            slotTex[s] = lCache.slotFreezeTex[s];
                            slotActive[s] = 1;
                        }
                        else if (bgTexture != 0 && (showBgAtCurrentTime || sl.timeMode == LMAP_TIME_LOOP)) {
                            slotTex[s] = bgTexture;
                            slotActive[s] = 1;
                        }
                    }
                }
                else if (sl.sourceMode == LMAP_CUSTOM_IMAGE && lCache.slotLmapTex[s] != 0) {
                    slotTex[s] = lCache.slotLmapTex[s];
                    slotActive[s] = 1;
                }
                else if (sl.sourceMode == LMAP_BUILTIN_TEXT && lCache.textTex != 0) {
                    slotTex[s] = lCache.textTex;
                    slotActive[s] = 1;
                }
                else if (sl.sourceMode == LMAP_PRECOMP && sl.precompId > 0) {
                    int srcCompIdx = FindCompositionIndexById(sl.precompId);
                    if (srcCompIdx >= 0 && srcCompIdx != compIdx && g_Compositions[srcCompIdx].colorTex[0] != 0) {
                        slotTex[s] = g_Compositions[srcCompIdx].colorTex[0];
                        slotActive[s] = 1;
                    }
                }
            }

            int colSlotIdx      = std::clamp(L.lmapColorSlotIdx, 0, MAX_LMAP_SLOTS - 1);
            int opacSlotIdx     = std::clamp(L.lmapOpacitySlotIdx, 0, MAX_LMAP_SLOTS - 1);
            int sizeSlotIdx     = std::clamp(L.lmapSizeSlotIdx, 0, MAX_LMAP_SLOTS - 1);
            int dispSlotIdx     = std::clamp(L.lmapDispSlotIdx, 0, MAX_LMAP_SLOTS - 1);
            int fractalSlotIdx  = std::clamp(L.lmapFractalSlotIdx, 0, MAX_LMAP_SLOTS - 1);
            int disperseSlotIdx = std::clamp(L.lmapDisperseSlotIdx, 0, MAX_LMAP_SLOTS - 1);
            int rotSlotIdx      = std::clamp(L.lmapRotSlotIdx, 0, MAX_LMAP_SLOTS - 1);
            int twistSlotIdx    = std::clamp(L.lmapTwistSlotIdx, 0, MAX_LMAP_SLOTS - 1);
            int audioSlotIdx    = std::clamp(L.lmapAudioSlotIdx, 0, MAX_LMAP_SLOTS - 1);

            int sfEnabledArr[4];
            float sfPosArr[12], sfRadArr[4], sfStrArr[4], sfFeaArr[4];
            for (int s = 0; s < MAX_SPHERICAL_FIELDS; ++s) {
                sfEnabledArr[s] = L.sphericalFields[s].enabled ? 1 : 0;
                sfPosArr[s * 3 + 0] = L.sphericalFields[s].posX;
                sfPosArr[s * 3 + 1] = L.sphericalFields[s].posY;
                sfPosArr[s * 3 + 2] = L.sphericalFields[s].posZ;
                sfRadArr[s] = L.sphericalFields[s].radius;
                sfStrArr[s] = L.sphericalFields[s].strength;
                sfFeaArr[s] = L.sphericalFields[s].feather;
            }

            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, lCache.particleSSBO);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, lCache.objVertexSSBO);

            glUseProgram(computeProgram);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, slotTex[0]);
            glUniform1i(g_CompLoc.u_layer_map_tex, 1);
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_2D, slotTex[1]);
            glUniform1i(g_CompLoc.u_layer_map_tex_b, 6);
            glActiveTexture(GL_TEXTURE7);
            glBindTexture(GL_TEXTURE_2D, slotTex[2]);
            glUniform1i(g_CompLoc.u_layer_map_tex_c, 7);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_1D, audioFftTex1D);
            glUniform1i(g_CompLoc.u_audio_fft_tex, 2);

            glUniform1i(g_CompLoc.u_lmap_active, (slotActive[0] || slotActive[1] || slotActive[2]) ? 1 : 0);
            glUniform1i(g_CompLoc.u_lmap_axis, slotAxis[0]);
            glUniform1iv(g_CompLoc.u_lmap_slot_active, MAX_LMAP_SLOTS, slotActive);
            glUniform1iv(g_CompLoc.u_lmap_slot_axis, MAX_LMAP_SLOTS, slotAxis);
            glUniform1iv(g_CompLoc.u_lmap_slot_invert, MAX_LMAP_SLOTS, slotInvert);
            glUniform1fv(g_CompLoc.u_lmap_slot_uv_scale, MAX_LMAP_SLOTS, slotUvScale);
            glUniform2fv(g_CompLoc.u_lmap_slot_uv_offset, MAX_LMAP_SLOTS, slotUvOff);

            glUniform1i(g_CompLoc.u_lmap_color_en, L.lmapColorEn ? 1 : 0);
            glUniform1i(g_CompLoc.u_lmap_color_slot, colSlotIdx);
            glUniform1i(g_CompLoc.u_lmap_opacity_en, L.lmapOpacityEn ? 1 : 0);
            glUniform1f(g_CompLoc.u_lmap_opacity_strength, L.lmapOpacityStrength);
            glUniform1i(g_CompLoc.u_lmap_opacity_invert, L.lmapOpacityInvert ? 1 : 0);
            glUniform1i(g_CompLoc.u_lmap_opacity_slot, opacSlotIdx);
            glUniform1i(g_CompLoc.u_lmap_size_en, L.lmapSizeEn ? 1 : 0);
            glUniform1f(g_CompLoc.u_lmap_size_strength, L.lmapSizeStrength);
            glUniform1i(g_CompLoc.u_lmap_size_slot, sizeSlotIdx);
            glUniform1i(g_CompLoc.u_lmap_disp_en, L.lmapDispEn ? 1 : 0);
            glUniform1i(g_CompLoc.u_lmap_disp_bipolar, L.lmapDispBipolar ? 1 : 0);
            glUniform1f(g_CompLoc.u_lmap_disp_x, L.lmapDispX);
            glUniform1f(g_CompLoc.u_lmap_disp_y, L.lmapDispY);
            glUniform1f(g_CompLoc.u_lmap_disp_z, L.lmapDispZ);
            glUniform1i(g_CompLoc.u_lmap_disp_slot, dispSlotIdx);
            glUniform1i(g_CompLoc.u_lmap_fractal_en, L.lmapFractalEn ? 1 : 0);
            glUniform1f(g_CompLoc.u_lmap_fractal_strength, L.lmapFractalStrength);
            glUniform1i(g_CompLoc.u_lmap_fractal_slot, fractalSlotIdx);
            glUniform1i(g_CompLoc.u_lmap_disperse_slot, disperseSlotIdx);
            glUniform1i(g_CompLoc.u_lmap_rot_en, L.lmapRotEn ? 1 : 0);
            glUniform1f(g_CompLoc.u_lmap_rot_strength, L.lmapRotStrength);
            glUniform1i(g_CompLoc.u_lmap_rot_slot, rotSlotIdx);
            glUniform1i(g_CompLoc.u_lmap_twist_en, L.lmapTwistEn ? 1 : 0);
            glUniform1f(g_CompLoc.u_lmap_twist_strength, L.lmapTwistStrength);
            glUniform1i(g_CompLoc.u_lmap_twist_slot, twistSlotIdx);
            glUniform1i(g_CompLoc.u_lmap_audio_en, L.lmapAudioEn ? 1 : 0);
            glUniform1f(g_CompLoc.u_lmap_audio_strength, L.lmapAudioStrength);
            glUniform1i(g_CompLoc.u_lmap_audio_slot, audioSlotIdx);
            glUniform1i(g_CompLoc.u_lmap_invert_luma, slotInvert[0]);
            glUniform1f(g_CompLoc.u_lmap_uv_scale, slotUvScale[0]);
            glUniform1f(g_CompLoc.u_lmap_uv_offset_x, slotUvOff[0]);
            glUniform1f(g_CompLoc.u_lmap_uv_offset_y, slotUvOff[1]);
            glUniform1f(g_CompLoc.u_disperse_amount, L.disperseAmount);
            glUniform1f(g_CompLoc.u_disperse_seed, L.disperseSeed);
            glUniform1f(g_CompLoc.u_disperse_lmap_strength, L.disperseLmapStrength);
            glUniform1f(g_CompLoc.u_twist_amount, L.twistAmount);
            glUniform1i(g_CompLoc.u_twist_axis, L.twistAxis);
            glUniform1i(g_CompLoc.u_kaleido_mode, L.kaleidoMode);
            glUniform3f(g_CompLoc.u_kaleido_offset, L.kaleidoOffsetX, L.kaleidoOffsetY, L.kaleidoOffsetZ);
            glUniform1iv(g_CompLoc.u_sf_enabled, 4, sfEnabledArr);
            glUniform3fv(g_CompLoc.u_sf_pos, 4, sfPosArr);
            glUniform1fv(g_CompLoc.u_sf_radius, 4, sfRadArr);
            glUniform1fv(g_CompLoc.u_sf_strength, 4, sfStrArr);
            glUniform1fv(g_CompLoc.u_sf_feather, 4, sfFeaArr);
            glUniform1i(g_CompLoc.u_audio_map_axis, L.audioMapAxis);
            glUniform1f(g_CompLoc.u_audio_freq_min, L.audioFreqMin);
            glUniform1f(g_CompLoc.u_audio_freq_max, L.audioFreqMax);
            glUniform1f(g_CompLoc.u_audio_target_displace, L.audioTargetDisplace);
            glUniform1f(g_CompLoc.u_audio_target_size, L.audioTargetSize);
            glUniform1f(g_CompLoc.u_audio_target_opacity, L.audioTargetOpacity);
            glUniform1f(g_CompLoc.u_audio_target_disperse, L.audioTargetDisperse);
            glUniform3f(g_CompLoc.u_wind_vec, L.windX, L.windY, L.windZ);
            glUniform1f(g_CompLoc.u_wind_affect_disperse, L.windAffectDisperse);
            glUniform1i(g_CompLoc.u_fluid_enabled, L.fluidEnabled ? 1 : 0);
            glUniform1f(g_CompLoc.u_fluid_strength, L.fluidStrength);
            glUniform1f(g_CompLoc.u_fluid_scale, L.fluidScale);
            glUniform1f(g_CompLoc.u_fluid_speed, L.fluidSpeed);
            glUniform1f(g_CompLoc.u_fluid_swirl, L.fluidSwirl);
            glUniform1f(g_CompLoc.u_time_val, global_time_val);
            glUniform1f(g_CompLoc.u_real_time_sec, quadAnimTimeSec);
            glUniform1f(g_CompLoc.u_flow_speed, L.flowSpeed);
            glUniform1i(g_CompLoc.u_fractal_flow_loop, L.fractalFlowLoop ? 1 : 0);
            glUniform1f(g_CompLoc.u_fractal_loop_seconds, L.fractalLoopSeconds);
            glUniform1f(g_CompLoc.u_fractal_affect_size, L.fractalAffectSize);
            glUniform1f(g_CompLoc.u_fractal_affect_opacity, L.fractalAffectOpacity);
            glUniform1i(g_CompLoc.u_fractal_disp_mode, L.fractalDispMode);
            bool resetVelNow = (!lCache.velocityInitialized) || globalTimeJumped;
            glUniform1i(g_CompLoc.u_reset_velocity, resetVelNow ? 1 : 0);
            glUniform1f(g_CompLoc.current_bass, local_bass_render);
            glUniform1i(g_CompLoc.total_particles, layerTotalPts);
            glUniform1i(g_CompLoc.u_particle_stride, activeParticleStride);
            glUniform1i(g_CompLoc.u_fractal_mode, L.fractalType);
            glUniform1i(g_CompLoc.u_form_generation_mode, L.formGenerationMode);
            glUniform1f(g_CompLoc.u_base_jitter, L.baseJitter);
            glUniform1f(g_CompLoc.u_react_jitter, L.reactJitter);
            glUniform1i(g_CompLoc.u_base_form_type, L.baseFormType);
            glUniform1f(g_CompLoc.u_form_size_x, L.formSizeX);
            glUniform1f(g_CompLoc.u_form_size_y, L.formSizeY);
            glUniform1f(g_CompLoc.u_form_size_z, L.formSizeZ);
            glUniform1i(g_CompLoc.u_grid_x, layerGx);
            glUniform1i(g_CompLoc.u_grid_y, layerGy);
            glUniform1i(g_CompLoc.u_grid_z, layerGz);
            glUniform1f(g_CompLoc.u_form_sphere_radius, L.formSphereRadius);
            glUniform1f(g_CompLoc.u_form_sphere_hollow, L.formSphereHollow);
            glUniform1f(g_CompLoc.u_form_strings_density, L.formStringsDensity);
            glUniform1i(g_CompLoc.u_form_strings_axis, L.formStringsAxis);
            glUniform1i(g_CompLoc.u_obj_vert_count, lCache.objVertexCount);
            glUniform1f(g_CompLoc.u_obj_scale, L.objScale);
            glUniform1i(g_CompLoc.u_obj_solid_base_en, (L.baseFormType == FORM_OBJ_MODEL && L.objSolidBaseEnabled && lCache.objSolidVertCount > 0) ? 1 : 0);
            glUniform1f(g_CompLoc.u_obj_solid_dissolve_thresh, L.objSolidDissolveThresh);
            glUniform1f(g_CompLoc.u_sph_radius, L.sphericalFields[0].radius);
            glUniform1f(g_CompLoc.u_sph_feather, L.sphericalFields[0].feather);
            glUniform1f(g_CompLoc.u_frac_displace, L.fracDisplace);
            glUniform1f(g_CompLoc.u_react_frac, L.reactFrac);
            glUniform1f(g_CompLoc.u_react_sph, L.reactSph);
            glUniform1f(g_CompLoc.u_noise_scale, L.noiseScale);
            glUniform1f(g_CompLoc.u_flow_x, L.flowX);
            glUniform1f(g_CompLoc.u_flow_y, L.flowY);
            glUniform1f(g_CompLoc.u_flow_z, L.flowZ);

            bool qmapAnySize = L.quickMap.sizeCurves[0].enabled || L.quickMap.sizeCurves[1].enabled || L.quickMap.sizeCurves[2].enabled;
            bool qmapAnyOpac = L.quickMap.opacityCurves[0].enabled || L.quickMap.opacityCurves[1].enabled || L.quickMap.opacityCurves[2].enabled;
            bool qmapColorActive = (L.quickMap.colorAxis != QMAP_COL_OFF && L.quickMap.colorStrength > 0.0005f);
            bool qmapAnyActive = qmapAnySize || qmapAnyOpac || qmapColorActive;
            bool taperSizeActive = (L.baseFormType == FORM_BOX_STRINGS && L.stringTaperSize > 0.0005f);
            bool taperOpacActive = (L.baseFormType == FORM_BOX_STRINGS && L.stringTaperOpacity > 0.0005f);

            glActiveTexture(GL_TEXTURE4);
            glBindTexture(GL_TEXTURE_2D, (lCache.quickMapLutTex != 0) ? lCache.quickMapLutTex : dummyWhiteTex);
            glUniform1i(g_CompLoc.u_qmap_lut_tex, 4);
            glUniform1i(g_CompLoc.u_qmap_any_active, qmapAnyActive ? 1 : 0);
            glUniform1i(g_CompLoc.u_qmap_color_axis, L.quickMap.colorAxis);
            glUniform1f(g_CompLoc.u_qmap_color_strength, L.quickMap.colorStrength);
            glUniform1f(g_CompLoc.u_string_taper_size, L.stringTaperSize);
            glUniform1f(g_CompLoc.u_string_taper_opacity, L.stringTaperOpacity);
            glUniform1f(g_CompLoc.u_string_taper_curve, L.stringTaperCurve);
            if (g_CompLoc.u_layer_world_matrix >= 0) {
                glUniformMatrix4fv(g_CompLoc.u_layer_world_matrix, 1, GL_FALSE, layerModelMats[li].m);
            }

            if (!skipComputeUpdate) {
                glDispatchCompute((layerActiveCount + 255) / 256, 1, 1);
                lCache.velocityInitialized = true;
            }

            float lModH = std::fmod(L.ptHue + local_bass_render * (L.reactHue / 100.0f) * 180.0f, 360.0f);
            if (lModH < 0.0f) lModH += 360.0f;
            float lModS = std::clamp((L.ptSat / 100.0f) + local_bass_render * (L.reactSat / 100.0f), 0.0f, 1.0f);
            float lModV = std::clamp((L.ptVal / 100.0f) + local_bass_render * (L.reactVal / 100.0f), 0.0f, 1.0f);
            float lRgb[3] = { L.color[0], L.color[1], L.color[2] };
            ImGui::ColorConvertHSVtoRGB(lModH / 360.0f, lModS, lModV, lRgb[0], lRgb[1], lRgb[2]);

            float lmapColMix = (slotActive[colSlotIdx] != 0 && L.lmapColorEn) ? std::clamp(L.lmapColorStrength / 100.0f, 0.0f, 1.0f) : 0.0f;
            float qmColMix = qmapColorActive ? std::clamp(L.quickMap.colorStrength, 0.0f, 1.0f) : 0.0f;
            float effColorMix = (lmapColMix > 0.0001f && qmColMix > 0.0001f)
                ? std::clamp(lmapColMix + qmColMix * (1.0f - lmapColMix), 0.0f, 1.0f)
                : std::max(lmapColMix, qmColMix);
            bool effSizeEn = (slotActive[sizeSlotIdx] != 0 && L.lmapSizeEn) || (L.audioTargetSize > 0.001f)
                || qmapAnySize || taperSizeActive || (L.fractalAffectSize > 0.0005f);
            bool effAlphaEn = (slotActive[opacSlotIdx] != 0 && L.lmapOpacityEn)
                || (L.audioTargetOpacity > 0.001f) || qmapAnyOpac || qmapColorActive
                || taperOpacActive || (L.fractalAffectOpacity > 0.0005f);

            int prepIdx = preparedCount++;
            preparedForLayer[li] = prepIdx;
            PreparedLayerPass& pl = preparedLayers[prepIdx];
            pl.layerIdx = li;
            pl.totalPts = layerTotalPts;
            pl.activeCount = layerActiveCount;
            pl.rgb[0] = lRgb[0]; pl.rgb[1] = lRgb[1]; pl.rgb[2] = lRgb[2];
            pl.alpha = lModA;
            pl.effColorMix = effColorMix;
            pl.effSizeEn = effSizeEn;
            pl.effAlphaEn = effAlphaEn;
            GLuint effSpriteTex = lCache.spriteTex;
            if ((L.particleType == PARTICLE_CUSTOM_SPRITE || L.particleType == PARTICLE_TEXTURED_POLYGON_3D) && L.spriteIsVideo && !L.spriteFilePath.empty()) {
                int sw = 0, sh = 0;
                GLuint vidSprTex = UpdateAndGetSpriteVideoTexture(L, quadAnimTimeSec, isRendering, sw, sh);
                if (vidSprTex != 0) effSpriteTex = vidSprTex;
            }
            pl.spriteTex = (effSpriteTex != 0) ? effSpriteTex : dummyWhiteTex;
            pl.hasSprite = (effSpriteTex != 0);
            for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
                pl.slotTex[s] = slotTex[s];
                pl.slotActive[s] = slotActive[s];
                pl.slotAxis[s] = slotAxis[s];
                pl.slotInvert[s] = slotInvert[s];
                pl.slotUvScale[s] = slotUvScale[s];
                pl.slotUvOff[s * 2 + 0] = slotUvOff[s * 2 + 0];
                pl.slotUvOff[s * 2 + 1] = slotUvOff[s * 2 + 1];
            }
        }
        if (preparedCount > 0) {
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        }

        // 4) Phase 2: 3단계 다중 광원 2x2 Shadow Map Atlas 패스 (최대 4개 3D 조명 동시 Shadowlets · 비활성 사분면 완전 스킵)
        Mat4f lightViewProjMats[4];
        float lightViewProjFloats[64];
        for (int li = 0; li < 4; ++li) {
            std::memcpy(lightViewProjFloats + li * 16, lightViewProjMats[li].m, sizeof(float) * 16);
        }
        int shadowLightMask = 0;
        bool shadowMapReadyNow = false;
        if (u_shadowlets_enabled && u_shadowlets_opacity > 0.001f && anyLightActive && preparedCount > 0) {
            EnsureShadowMapFBO();
            glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LESS);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glEnable(GL_SCISSOR_TEST);

            glUseProgram(shadowMapProgram);
            glUniform1f(g_ShadowLoc.u_shadowlets_radius, u_shadowlets_radius);
            glUniform1f(g_ShadowLoc.u_pos_x, u_pos_x);
            glUniform1f(g_ShadowLoc.u_pos_y, u_pos_y);
            glUniform1f(g_ShadowLoc.u_zoom, u_zoom);
            glUniform1f(g_ShadowLoc.u_rot_x, u_rot_x);
            glUniform1f(g_ShadowLoc.u_rot_y, u_rot_y);
            glUniform1f(g_ShadowLoc.u_rot_z, u_rot_z);
            glUniform1i(g_ShadowLoc.u_particle_stride, activeParticleStride);
            glBindVertexArray(particleVAO);

            for (int lightIdx = 0; lightIdx < MAX_SCENE_LIGHTS; ++lightIdx) {
                const auto& pLight = g_SceneLights[lightIdx];
                if (!pLight.enabled) continue; // 비활성 광원 사분면 완전 스킵

                Vec3f lEye = { pLight.posX, pLight.posY, pLight.posZ };
                Vec3f lTgt = (pLight.type == LIGHT_SPOT)
                    ? Vec3f{ pLight.targetX, pLight.targetY, pLight.targetZ }
                    : Vec3f{ 0.0f, 0.0f, 0.0f };
                float distToTgt = Vec3Length(lEye - lTgt);
                if (distToTgt < 5.0f) { lTgt = { lEye.x, lEye.y, lEye.z - 500.0f }; distToTgt = 500.0f; }
                float lFov = (pLight.type == LIGHT_SPOT) ? std::clamp(pLight.spotConeAngle + 16.0f, 35.0f, 125.0f) : 95.0f;
                float lNear = 10.0f;
                float lFar = std::max(pLight.falloffDist * 1.6f, distToTgt + 1600.0f);
                Mat4f lView = MakeLookAtMatrix(lEye, lTgt);
                Mat4f lProj = MakePerspectiveMatrix(lFov, 1.0f, lNear, lFar);
                lightViewProjMats[lightIdx] = Mat4Mul(lProj, lView);
                std::memcpy(lightViewProjFloats + lightIdx * 16, lightViewProjMats[lightIdx].m, sizeof(float) * 16);

                int qx = (lightIdx & 1) * SHADOW_QUAD_SIZE;
                int qy = (lightIdx >> 1) * SHADOW_QUAD_SIZE;
                glViewport(qx, qy, SHADOW_QUAD_SIZE, SHADOW_QUAD_SIZE);
                glScissor(qx, qy, SHADOW_QUAD_SIZE, SHADOW_QUAD_SIZE);
                glClear(GL_DEPTH_BUFFER_BIT);

                glUniformMatrix4fv(g_ShadowLoc.u_light_view_proj, 1, GL_FALSE, lightViewProjMats[lightIdx].m);

                for (int pi = 0; pi < preparedCount; ++pi) {
                    const PreparedLayerPass& pl = preparedLayers[pi];
                    if (isHiddenMatteSource[pl.layerIdx]) continue;
                    const FormLayer& L = compLayers[pl.layerIdx];
                    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, g_CompLayerGpu[compIdx][pl.layerIdx].particleSSBO);
                    glUniform1f(g_ShadowLoc.u_pt_size, L.ptSize);
                    glUniform1f(g_ShadowLoc.u_particle_size_random, L.particleSizeRandom);
                    glUniform1f(g_ShadowLoc.u_particle_opacity_random, L.particleOpacityRandom);
                    glUniform1f(g_ShadowLoc.u_lmap_color_mix, pl.effColorMix);
                    glUniform1i(g_ShadowLoc.u_lmap_size_en, pl.effSizeEn ? 1 : 0);
                    glUniform1i(g_ShadowLoc.u_audio_opacity_en, pl.effAlphaEn ? 1 : 0);
                    glUniform4f(g_ShadowLoc.u_color, pl.rgb[0], pl.rgb[1], pl.rgb[2], pl.alpha);
                    glUniform3f(g_ShadowLoc.u_layer_pos, L.layerPosX, L.layerPosY, L.layerPosZ);
                    glUniform3f(g_ShadowLoc.u_layer_rot, L.layerRotX, L.layerRotY, L.layerRotZ);
                    glUniform1f(g_ShadowLoc.u_layer_scale, layerEffScales[pl.layerIdx]);
                    glUniformMatrix4fv(g_ShadowLoc.u_layer_world_matrix, 1, GL_FALSE, layerModelMats[pl.layerIdx].m);
                    glUniform1i(g_ShadowLoc.u_total_particles, pl.totalPts);
                    glDrawArrays(GL_POINTS, 0, pl.activeCount);
                }
                shadowLightMask |= (1 << lightIdx);
            }
            glDisable(GL_SCISSOR_TEST);
            shadowMapReadyNow = (shadowLightMask != 0);
        }

        // 단일 시각 레이어(Form / Solid / Pre-Comp / Media)를 현재 바인딩된 FBO로 그리는 공통 헬퍼
        auto drawSingleVisualLayer = [&](int li, bool overrideToAlphaBlend) -> bool {
            const FormLayer& L = compLayers[li];
            int effBlend = overrideToAlphaBlend ? LAYER_BLEND_ALPHA : L.blendMode;
            const bool use2DCam = (!L.is3DLayer && L.layerType != LAYER_NULL && L.layerType != LAYER_ADJUSTMENT);
            const Mat4f& layerViewMat = use2DCam ? cam2DViewMat : camViewMat;
            const Mat4f& layerProjMat = use2DCam ? cam2DOrthoMat : camProjMat;
            const Mat4f& layerOrthoMat = use2DCam ? cam2DOrthoMat : camOrthoMat;
            const float  layerOrthoBlend = use2DCam ? 1.0f : effOrthoBlend;
            const Vec3f& layerCamEye = use2DCam ? cam2DEyeVec : camEyeVec;
            const Vec3f& layerCamRight = use2DCam ? cam2DRightVec : camRightVec;
            const Vec3f& layerCamUp = use2DCam ? cam2DUpVec : camUpVec;
            const Vec3f& layerCamFwd = use2DCam ? cam2DFwdVec : camFwdVec;
            const float  layerTanHalfFov = use2DCam ? cam2DTanHalfFov : effTanHalfFov;
            const float  layerCamDist = use2DCam ? DEFAULT_CAM_POS_Z : camDistVal;
            const float  layerCamNear = use2DCam ? 1.0f : effCamNear;
            const bool   layerDofEn = use2DCam ? false : effDofEnabled;
            const bool   layerVisEn = use2DCam ? false : u_vis_enabled;

            if (L.layerType == LAYER_SOLID || L.layerType == LAYER_PRECOMP || L.layerType == LAYER_MEDIA) {
                float op = std::clamp(L.layerOpacity / 100.0f, 0.0f, 1.0f);
                if (op <= 0.0005f) return false;
                GLuint preSceneTex = dummyWhiteTex, preBrightTex = dummyWhiteTex;
                bool usePlaneTex = false;
                bool isStraightAlphaTex = false;
                float uvMinX = 0.0f, uvMinY = 0.0f, uvMaxX = 1.0f, uvMaxY = 1.0f;
                float planeW = L.solidWidth;
                float planeH = L.solidHeight;

                if (L.layerType == LAYER_PRECOMP) {
                    int childIdx = FindCompositionIndexById(L.precompSourceCompId);
                    if (childIdx < 0 || childIdx == compIdx || g_Compositions[childIdx].colorTex[0] == 0) return false;
                    preSceneTex = g_Compositions[childIdx].colorTex[0];
                    preBrightTex = g_Compositions[childIdx].colorTex[1];
                    usePlaneTex = true;
                }
                else if (L.layerType == LAYER_MEDIA) {
                    int mw = 1, mh = 1;
                    GLuint mediaTex = resolveMediaLayerTexture(L, false, mw, mh);
                    if (mediaTex == 0) return false;
                    preSceneTex = mediaTex;
                    preBrightTex = mediaTex;
                    usePlaneTex = true;
                    isStraightAlphaTex = true;

                    uvMinX = std::clamp(L.mediaUvMin[0], 0.0f, 0.99f);
                    uvMinY = std::clamp(L.mediaUvMin[1], 0.0f, 0.99f);
                    uvMaxX = std::clamp(L.mediaUvMax[0], uvMinX + 0.01f, 1.0f);
                    uvMaxY = std::clamp(L.mediaUvMax[1], uvMinY + 0.01f, 1.0f);

                    float cropPxW = std::max(1.0f, (float)mw * (uvMaxX - uvMinX));
                    float cropPxH = std::max(1.0f, (float)mh * (uvMaxY - uvMinY));
                    float mediaAspect = cropPxW / cropPxH;
                    float screenH3D = 2.0f * DEFAULT_CAM_POS_Z * std::tan(45.0f * 0.5f * (PI_F / 180.0f));
                    float screenW3D = screenH3D * std::max(0.1f, current_aspect);

                    if (L.mediaFitMode == MEDIA_FIT_COVER) {
                        if (mediaAspect > current_aspect) {
                            planeH = screenH3D;
                            planeW = screenH3D * mediaAspect;
                        }
                        else {
                            planeW = screenW3D;
                            planeH = screenW3D / std::max(0.01f, mediaAspect);
                        }
                    }
                    else if (L.mediaFitMode == MEDIA_FIT_CONTAIN) {
                        if (mediaAspect > current_aspect) {
                            planeW = screenW3D;
                            planeH = screenW3D / std::max(0.01f, mediaAspect);
                        }
                        else {
                            planeH = screenH3D;
                            planeW = screenH3D * mediaAspect;
                        }
                    }
                    else if (L.mediaFitMode == MEDIA_FIT_STRETCH) {
                        planeW = screenW3D;
                        planeH = screenH3D;
                    }
                    else { // MEDIA_FIT_NATIVE
                        float refH = (u_aspect_ratio_idx == 4) ? (float)std::clamp(u_custom_aspect_h, MIN_CUSTOM_RES, MAX_CUSTOM_RES) : 1080.0f;
                        float pxToWorld = screenH3D / std::max(1.0f, refH);
                        planeW = cropPxW * pxToWorld;
                        planeH = cropPxH * pxToWorld;
                    }
                }

                applyLayerBlendMode(effBlend);
                if (use2DCam) glDisable(GL_DEPTH_TEST);
                glUseProgram(solidPlaneProgram);
                glUniformMatrix4fv(g_SolidLoc.u_layer_world_matrix, 1, GL_FALSE, layerModelMats[li].m);
                glUniformMatrix4fv(g_SolidLoc.u_view, 1, GL_FALSE, layerViewMat.m);
                glUniformMatrix4fv(g_SolidLoc.u_proj, 1, GL_FALSE, layerProjMat.m);
                glUniformMatrix4fv(g_SolidLoc.u_ortho_proj, 1, GL_FALSE, layerOrthoMat.m);
                glUniform1f(g_SolidLoc.u_ortho_blend, layerOrthoBlend);
                glUniform2f(g_SolidLoc.u_solid_size, planeW, planeH);
                glUniform4fv(g_SolidLoc.u_solid_color, 1, L.solidColor);
                glUniform4fv(g_SolidLoc.u_solid_color2, 1, L.solidColor2);
                glUniform1i(g_SolidLoc.u_solid_grad_en, L.solidGradEnabled ? 1 : 0);
                glUniform1i(g_SolidLoc.u_use_plane_tex, usePlaneTex ? 1 : 0);
                glUniform1i(g_SolidLoc.u_plane_tex_straight_alpha, isStraightAlphaTex ? 1 : 0);
                glUniform2f(g_SolidLoc.u_plane_uv_min, uvMinX, uvMinY);
                glUniform2f(g_SolidLoc.u_plane_uv_max, uvMaxX, uvMaxY);
                glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, preSceneTex);
                glUniform1i(g_SolidLoc.u_plane_tex, 6);
                glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, preBrightTex);
                glUniform1i(g_SolidLoc.u_plane_bright_tex, 7);
                glUniform1f(g_SolidLoc.u_layer_opacity, op);
                glUniform1f(g_SolidLoc.u_layer_glow_weight, L.glowWeight);
                glUniform1i(g_SolidLoc.u_vis_enabled, layerVisEn ? 1 : 0);
                glUniform1f(g_SolidLoc.u_vis_near_vanish, u_vis_near_vanish);
                glUniform1f(g_SolidLoc.u_vis_near_fade, u_vis_near_fade);
                glUniform1f(g_SolidLoc.u_vis_far_fade, u_vis_far_fade);
                glUniform1f(g_SolidLoc.u_vis_far_vanish, u_vis_far_vanish);
                glUniform1i(g_SolidLoc.u_vis_far_color_fog, u_vis_far_color_fog ? 1 : 0);
                glUniform3fv(g_SolidLoc.u_vis_fog_color, 1, u_vis_fog_color);
                glUniform1i(g_SolidLoc.u_lights_active, (!use2DCam && anyLightActive) ? 1 : 0);
                glUniform3fv(g_SolidLoc.u_ambient_color, 1, u_ambient_color);
                glUniform1f(g_SolidLoc.u_ambient_intensity, u_ambient_intensity);
                glUniform1iv(g_SolidLoc.u_light_enabled, 4, ltEn);
                glUniform1iv(g_SolidLoc.u_light_type, 4, ltType);
                glUniform3fv(g_SolidLoc.u_light_pos, 4, ltPos);
                glUniform3fv(g_SolidLoc.u_light_target, 4, ltTgt);
                glUniform3fv(g_SolidLoc.u_light_color, 4, ltCol);
                glUniform1fv(g_SolidLoc.u_light_intensity, 4, ltInt);
                glUniform1fv(g_SolidLoc.u_light_falloff, 4, ltFall);
                glUniform1fv(g_SolidLoc.u_light_cone, 4, ltCone);
                glUniform1fv(g_SolidLoc.u_light_feather, 4, ltFea);
                glBindVertexArray(unitQuadVAO);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                if (use2DCam) glEnable(GL_DEPTH_TEST);
                return true;
            }

            int pi = preparedForLayer[li];
            if (pi < 0) return false;
            const PreparedLayerPass& pl = preparedLayers[pi];
            const FormLayerGpuCache& formCache = g_CompLayerGpu[compIdx][pl.layerIdx];

            // Part B-2: .OBJ 고체(Solid) -> 가루 분해 하이브리드 베이스 패스 (Disperse=0일 때 빈틈없는 고체 메쉬, 상승 시 3D 노이즈 디졸브 + 고밀도 입자 크로스페이드)
            if (L.baseFormType == FORM_OBJ_MODEL && L.objSolidBaseEnabled &&
                formCache.objSolidVAO != 0 && formCache.objSolidVertCount > 0 && objSolidMeshProgram != 0)
            {
                glDepthMask(GL_TRUE);
                glEnable(GL_DEPTH_TEST);
                glDepthFunc(GL_LESS);
                applyLayerBlendMode(LAYER_BLEND_ALPHA);
                glUseProgram(objSolidMeshProgram);
                glUniformMatrix4fv(g_ObjSolidLoc.u_layer_world_matrix, 1, GL_FALSE, layerModelMats[li].m);
                glUniformMatrix4fv(g_ObjSolidLoc.u_view, 1, GL_FALSE, layerViewMat.m);
                glUniformMatrix4fv(g_ObjSolidLoc.u_proj, 1, GL_FALSE, layerProjMat.m);
                glUniformMatrix4fv(g_ObjSolidLoc.u_ortho_proj, 1, GL_FALSE, layerOrthoMat.m);
                glUniform1f(g_ObjSolidLoc.u_ortho_blend, layerOrthoBlend);
                glUniform1f(g_ObjSolidLoc.u_obj_scale, L.objScale);
                glUniform4f(g_ObjSolidLoc.u_color, pl.rgb[0], pl.rgb[1], pl.rgb[2], pl.alpha);
                glUniform1f(g_ObjSolidLoc.u_layer_opacity, 1.0f);
                glUniform1f(g_ObjSolidLoc.u_layer_glow_weight, L.glowWeight);
                glUniform3f(g_ObjSolidLoc.u_cam_pos, layerCamEye.x, layerCamEye.y, layerCamEye.z);

                glUniform1f(g_ObjSolidLoc.u_disperse_amount, L.disperseAmount);
                glUniform1f(g_ObjSolidLoc.u_disperse_seed, L.disperseSeed);
                glUniform1f(g_ObjSolidLoc.u_disperse_lmap_strength, L.disperseLmapStrength);
                glUniform1f(g_ObjSolidLoc.u_frac_displace, L.fracDisplace);
                glUniform1f(g_ObjSolidLoc.u_react_frac, L.reactFrac);
                glUniform1f(g_ObjSolidLoc.u_current_bass, local_bass_render);
                glUniform1f(g_ObjSolidLoc.u_solid_dissolve_thresh, L.objSolidDissolveThresh);

                glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, pl.slotTex[0] ? pl.slotTex[0] : dummyWhiteTex);
                glUniform1i(g_ObjSolidLoc.u_layer_map_tex, 1);
                glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, pl.slotTex[1] ? pl.slotTex[1] : dummyWhiteTex);
                glUniform1i(g_ObjSolidLoc.u_layer_map_tex_b, 6);
                glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, pl.slotTex[2] ? pl.slotTex[2] : dummyWhiteTex);
                glUniform1i(g_ObjSolidLoc.u_layer_map_tex_c, 7);
                glUniform1iv(g_ObjSolidLoc.u_lmap_slot_active, MAX_LMAP_SLOTS, pl.slotActive);
                glUniform1iv(g_ObjSolidLoc.u_lmap_slot_axis, MAX_LMAP_SLOTS, pl.slotAxis);
                glUniform1iv(g_ObjSolidLoc.u_lmap_slot_invert, MAX_LMAP_SLOTS, pl.slotInvert);
                glUniform1fv(g_ObjSolidLoc.u_lmap_slot_uv_scale, MAX_LMAP_SLOTS, pl.slotUvScale);
                glUniform2fv(g_ObjSolidLoc.u_lmap_slot_uv_offset, MAX_LMAP_SLOTS, pl.slotUvOff);
                glUniform1i(g_ObjSolidLoc.u_lmap_color_en, L.lmapColorEn ? 1 : 0);
                glUniform1f(g_ObjSolidLoc.u_lmap_color_mix, std::clamp(L.lmapColorStrength / 100.0f, 0.0f, 1.0f));
                glUniform1i(g_ObjSolidLoc.u_lmap_color_slot, std::clamp(L.lmapColorSlotIdx, 0, MAX_LMAP_SLOTS - 1));
                glUniform1i(g_ObjSolidLoc.u_lmap_opacity_en, L.lmapOpacityEn ? 1 : 0);
                glUniform1f(g_ObjSolidLoc.u_lmap_opacity_strength, L.lmapOpacityStrength);
                glUniform1i(g_ObjSolidLoc.u_lmap_opacity_invert, L.lmapOpacityInvert ? 1 : 0);
                glUniform1i(g_ObjSolidLoc.u_lmap_opacity_slot, std::clamp(L.lmapOpacitySlotIdx, 0, MAX_LMAP_SLOTS - 1));
                glUniform1i(g_ObjSolidLoc.u_lmap_disperse_slot, std::clamp(L.lmapDisperseSlotIdx, 0, MAX_LMAP_SLOTS - 1));

                glUniform1i(g_ObjSolidLoc.u_lights_active, anyLightActive ? 1 : 0);
                glUniform3fv(g_ObjSolidLoc.u_ambient_color, 1, u_ambient_color);
                glUniform1f(g_ObjSolidLoc.u_ambient_intensity, u_ambient_intensity);
                glUniform1iv(g_ObjSolidLoc.u_light_enabled, 4, ltEn);
                glUniform1iv(g_ObjSolidLoc.u_light_type, 4, ltType);
                glUniform3fv(g_ObjSolidLoc.u_light_pos, 4, ltPos);
                glUniform3fv(g_ObjSolidLoc.u_light_target, 4, ltTgt);
                glUniform3fv(g_ObjSolidLoc.u_light_color, 4, ltCol);
                glUniform1fv(g_ObjSolidLoc.u_light_intensity, 4, ltInt);
                glUniform1fv(g_ObjSolidLoc.u_light_falloff, 4, ltFall);
                glUniform1fv(g_ObjSolidLoc.u_light_cone, 4, ltCone);
                glUniform1fv(g_ObjSolidLoc.u_light_feather, 4, ltFea);
                glUniform1i(g_ObjSolidLoc.u_shadowlets_enabled, u_shadowlets_enabled ? 1 : 0);
                glUniform1f(g_ObjSolidLoc.u_shadowlets_opacity, u_shadowlets_opacity);
                glUniform1f(g_ObjSolidLoc.u_shadowlets_radius, u_shadowlets_radius);
                glUniform3fv(g_ObjSolidLoc.u_shadowlets_color, 1, u_shadowlets_color);
                glUniform1i(g_ObjSolidLoc.u_shadow_map_tex, 5);
                glUniformMatrix4fv(g_ObjSolidLoc.u_light_view_proj, 4, GL_FALSE, lightViewProjFloats);
                glUniform1i(g_ObjSolidLoc.u_shadow_light_mask, shadowLightMask);
                glUniform1i(g_ObjSolidLoc.u_shadow_map_ready, shadowMapReadyNow ? 1 : 0);

                glUniform1i(g_ObjSolidLoc.u_vis_enabled, layerVisEn ? 1 : 0);
                glUniform1f(g_ObjSolidLoc.u_vis_near_vanish, u_vis_near_vanish);
                glUniform1f(g_ObjSolidLoc.u_vis_near_fade, u_vis_near_fade);
                glUniform1f(g_ObjSolidLoc.u_vis_far_fade, u_vis_far_fade);
                glUniform1f(g_ObjSolidLoc.u_vis_far_vanish, u_vis_far_vanish);
                glUniform1i(g_ObjSolidLoc.u_vis_far_color_fog, u_vis_far_color_fog ? 1 : 0);
                glUniform3fv(g_ObjSolidLoc.u_vis_fog_color, 1, u_vis_fog_color);

                glBindVertexArray(formCache.objSolidVAO);
                glDrawArrays(GL_TRIANGLES, 0, formCache.objSolidVertCount);
                glDepthMask(GL_FALSE);
            }

            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, formCache.particleSSBO);
            applyLayerBlendMode(effBlend);

            if (L.particleType == PARTICLE_TEXTURED_POLYGON_3D) {
                int mbSamp = L.motionBlurEnabled ? std::clamp(L.motionBlurSamples, 2, 8) : 1;
                glUseProgram(particleQuadProgram);
                glActiveTexture(GL_TEXTURE3);
                glBindTexture(GL_TEXTURE_2D, pl.spriteTex);
                glUniform1i(g_QuadLoc.u_sprite_tex, 3);
                glUniform1i(g_QuadLoc.u_has_sprite_tex, pl.hasSprite ? 1 : 0);
                glUniform1i(g_QuadLoc.u_sprite_grid_cols, L.spriteIsVideo ? 1 : std::clamp(L.spriteGridCols, 1, 16));
                glUniform1i(g_QuadLoc.u_sprite_grid_rows, L.spriteIsVideo ? 1 : std::clamp(L.spriteGridRows, 1, 16));
                glUniform1f(g_QuadLoc.u_sprite_anim_fps, std::max(0.1f, L.spriteAnimFps));
                glUniform1i(g_QuadLoc.u_sprite_time_mode, std::clamp(L.spriteTimeMode, 0, 3));
                glUniform1f(g_QuadLoc.u_sprite_time_sec, quadAnimTimeSec);
                glUniform1f(g_QuadLoc.u_particle_feather, L.particleFeather);
                glUniform1f(g_QuadLoc.u_layer_glow_weight, L.glowWeight);
                glUniform1i(g_QuadLoc.u_polygon_orient_to_camera, L.polygonOrientToCamera ? 1 : 0);
                glUniform1i(g_QuadLoc.u_polygon_double_sided_lighting, L.polygonDoubleSidedLighting ? 1 : 0);
                glUniform3f(g_QuadLoc.u_pt_rot, L.ptRotX, L.ptRotY, L.ptRotZ);
                glUniform3f(g_QuadLoc.u_pt_rot_rand, L.ptRotRandomX, L.ptRotRandomY, L.ptRotRandomZ);
                glUniform3f(g_QuadLoc.u_pt_rot_speed, L.ptRotSpeedX, L.ptRotSpeedY, L.ptRotSpeedZ);
                glUniform1f(g_QuadLoc.u_time_sec, quadAnimTimeSec);
                glUniform1i(g_QuadLoc.u_motion_blur_enabled, L.motionBlurEnabled ? 1 : 0);
                glUniform1f(g_QuadLoc.u_motion_blur_shutter, L.motionBlurShutter);
                glUniform1i(g_QuadLoc.u_motion_blur_samples, mbSamp);
                glUniform1f(g_QuadLoc.u_frame_dt_sec, frameDtSec);
                glUniform1f(g_QuadLoc.u_particle_size_random, L.particleSizeRandom);
                glUniform1f(g_QuadLoc.u_particle_opacity_random, L.particleOpacityRandom);
                glUniform1f(g_QuadLoc.u_ortho_blend, layerOrthoBlend);
                glUniform1f(g_QuadLoc.u_pt_size, L.ptSize);
                glUniform4f(g_QuadLoc.u_color, pl.rgb[0], pl.rgb[1], pl.rgb[2], pl.alpha);
                glUniform1f(g_QuadLoc.u_lmap_color_mix, pl.effColorMix);
                glUniform1i(g_QuadLoc.u_lmap_size_en, pl.effSizeEn ? 1 : 0);
                glUniform1i(g_QuadLoc.u_audio_opacity_en, pl.effAlphaEn ? 1 : 0);
                glUniform1f(g_QuadLoc.u_pos_x, u_pos_x);
                glUniform1f(g_QuadLoc.u_pos_y, u_pos_y);
                glUniform1f(g_QuadLoc.u_zoom, u_zoom);
                glUniform1f(g_QuadLoc.u_rot_x, u_rot_x);
                glUniform1f(g_QuadLoc.u_rot_y, u_rot_y);
                glUniform1f(g_QuadLoc.u_rot_z, u_rot_z);
                glUniform3f(g_QuadLoc.u_layer_pos, L.layerPosX, L.layerPosY, L.layerPosZ);
                glUniform3f(g_QuadLoc.u_layer_rot, L.layerRotX, L.layerRotY, L.layerRotZ);
                glUniform1f(g_QuadLoc.u_layer_scale, layerEffScales[li]);
                glUniformMatrix4fv(g_QuadLoc.u_layer_world_matrix, 1, GL_FALSE, layerModelMats[li].m);
                glUniform1f(g_QuadLoc.u_screen_height, (float)destH);
                glUniform1i(g_QuadLoc.u_particle_stride, activeParticleStride);
                glUniform1i(g_QuadLoc.u_total_particles, pl.totalPts);
                glUniformMatrix4fv(g_QuadLoc.u_view, 1, GL_FALSE, layerViewMat.m);
                glUniformMatrix4fv(g_QuadLoc.u_proj, 1, GL_FALSE, layerProjMat.m);
                glUniformMatrix4fv(g_QuadLoc.u_ortho_proj, 1, GL_FALSE, layerOrthoMat.m);
                glUniform3f(g_QuadLoc.u_cam_pos, layerCamEye.x, layerCamEye.y, layerCamEye.z);
                glUniform3f(g_QuadLoc.u_cam_right, layerCamRight.x, layerCamRight.y, layerCamRight.z);
                glUniform3f(g_QuadLoc.u_cam_up, layerCamUp.x, layerCamUp.y, layerCamUp.z);
                glUniform3f(g_QuadLoc.u_cam_forward, layerCamFwd.x, layerCamFwd.y, layerCamFwd.z);
                glUniform1f(g_QuadLoc.u_cam_tan_half_fov, layerTanHalfFov);
                glUniform1f(g_QuadLoc.u_cam_dist, layerCamDist);
                glUniform1f(g_QuadLoc.u_cam_near, layerCamNear);
                glUniform1i(g_QuadLoc.u_cam_dof_enabled, layerDofEn ? 1 : 0);
                glUniform1f(g_QuadLoc.u_cam_focus_dist, u_cam_focus_dist);
                glUniform1f(g_QuadLoc.u_cam_aperture, u_cam_aperture);
                glUniform1f(g_QuadLoc.u_cam_dof_blur_scale, u_cam_dof_blur_scale);
                glUniform1i(g_QuadLoc.u_vis_enabled, layerVisEn ? 1 : 0);
                glUniform1f(g_QuadLoc.u_vis_near_vanish, u_vis_near_vanish);
                glUniform1f(g_QuadLoc.u_vis_near_fade, u_vis_near_fade);
                glUniform1f(g_QuadLoc.u_vis_far_fade, u_vis_far_fade);
                glUniform1f(g_QuadLoc.u_vis_far_vanish, u_vis_far_vanish);
                glUniform1i(g_QuadLoc.u_vis_far_color_fog, u_vis_far_color_fog ? 1 : 0);
                glUniform3fv(g_QuadLoc.u_vis_fog_color, 1, u_vis_fog_color);
                glUniform1i(g_QuadLoc.u_lights_active, anyLightActive ? 1 : 0);
                glUniform3fv(g_QuadLoc.u_ambient_color, 1, u_ambient_color);
                glUniform1f(g_QuadLoc.u_ambient_intensity, u_ambient_intensity);
                glUniform1iv(g_QuadLoc.u_light_enabled, 4, ltEn);
                glUniform1iv(g_QuadLoc.u_light_type, 4, ltType);
                glUniform3fv(g_QuadLoc.u_light_pos, 4, ltPos);
                glUniform3fv(g_QuadLoc.u_light_target, 4, ltTgt);
                glUniform3fv(g_QuadLoc.u_light_color, 4, ltCol);
                glUniform1fv(g_QuadLoc.u_light_intensity, 4, ltInt);
                glUniform1fv(g_QuadLoc.u_light_falloff, 4, ltFall);
                glUniform1fv(g_QuadLoc.u_light_cone, 4, ltCone);
                glUniform1fv(g_QuadLoc.u_light_feather, 4, ltFea);
                glUniform1i(g_QuadLoc.u_shadowlets_enabled, u_shadowlets_enabled ? 1 : 0);
                glUniform1f(g_QuadLoc.u_shadowlets_opacity, u_shadowlets_opacity);
                glUniform1f(g_QuadLoc.u_shadowlets_radius, u_shadowlets_radius);
                glUniform3fv(g_QuadLoc.u_shadowlets_color, 1, u_shadowlets_color);
                glUniform1i(g_QuadLoc.u_shadow_map_tex, 5);
                glUniformMatrix4fv(g_QuadLoc.u_light_view_proj, 4, GL_FALSE, lightViewProjFloats);
                glUniform1i(g_QuadLoc.u_shadow_light_mask, shadowLightMask);
                glUniform1i(g_QuadLoc.u_shadow_map_ready, shadowMapReadyNow ? 1 : 0);
                glBindVertexArray(unitQuadVAO);
                glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, pl.activeCount * mbSamp);
            }
            else if (L.motionBlurEnabled && L.motionBlurShutter > 0.001f) {
                glUseProgram(particleMotionBlurProgram);
                glActiveTexture(GL_TEXTURE3);
                glBindTexture(GL_TEXTURE_2D, pl.spriteTex);
                glUniform1i(g_MbLoc.u_sprite_tex, 3);
                glUniform1i(g_MbLoc.u_has_sprite_tex, pl.hasSprite ? 1 : 0);
                glUniform1i(g_MbLoc.u_sprite_grid_cols, L.spriteIsVideo ? 1 : std::clamp(L.spriteGridCols, 1, 16));
                glUniform1i(g_MbLoc.u_sprite_grid_rows, L.spriteIsVideo ? 1 : std::clamp(L.spriteGridRows, 1, 16));
                glUniform1f(g_MbLoc.u_sprite_anim_fps, std::max(0.1f, L.spriteAnimFps));
                glUniform1i(g_MbLoc.u_sprite_time_mode, std::clamp(L.spriteTimeMode, 0, 3));
                glUniform1f(g_MbLoc.u_sprite_time_sec, quadAnimTimeSec);
                glUniform1i(g_MbLoc.u_particle_type, L.particleType);
                glUniform1f(g_MbLoc.u_particle_feather, L.particleFeather);
                glUniform1f(g_MbLoc.u_particle_size_random, L.particleSizeRandom);
                glUniform1f(g_MbLoc.u_particle_opacity_random, L.particleOpacityRandom);
                glUniform1f(g_MbLoc.u_particle_rotation, L.particleRotation);
                glUniform1f(g_MbLoc.u_particle_rot_random, L.particleRotRandom);
                glUniform1f(g_MbLoc.u_layer_glow_weight, L.glowWeight);
                glUniform1f(g_MbLoc.u_ortho_blend, layerOrthoBlend);
                glUniform1f(g_MbLoc.u_pt_size, L.ptSize);
                glUniform1f(g_MbLoc.u_core_ratio, L.coreRatio);
                glUniform4f(g_MbLoc.u_color, pl.rgb[0], pl.rgb[1], pl.rgb[2], pl.alpha);
                glUniform1f(g_MbLoc.u_lmap_color_mix, pl.effColorMix);
                glUniform1i(g_MbLoc.u_lmap_size_en, pl.effSizeEn ? 1 : 0);
                glUniform1i(g_MbLoc.u_audio_opacity_en, pl.effAlphaEn ? 1 : 0);
                glUniform1f(g_MbLoc.u_pos_x, u_pos_x);
                glUniform1f(g_MbLoc.u_pos_y, u_pos_y);
                glUniform1f(g_MbLoc.u_zoom, u_zoom);
                glUniform1f(g_MbLoc.u_rot_x, u_rot_x);
                glUniform1f(g_MbLoc.u_rot_y, u_rot_y);
                glUniform1f(g_MbLoc.u_rot_z, u_rot_z);
                glUniform3f(g_MbLoc.u_layer_pos, L.layerPosX, L.layerPosY, L.layerPosZ);
                glUniform3f(g_MbLoc.u_layer_rot, L.layerRotX, L.layerRotY, L.layerRotZ);
                glUniform1f(g_MbLoc.u_layer_scale, layerEffScales[li]);
                glUniformMatrix4fv(g_MbLoc.u_layer_world_matrix, 1, GL_FALSE, layerModelMats[li].m);
                glUniform2f(g_MbLoc.u_screen_size, (float)destW, (float)destH);
                glUniform1i(g_MbLoc.u_particle_stride, activeParticleStride);
                glUniform1i(g_MbLoc.u_total_particles, pl.totalPts);
                glUniform1f(g_MbLoc.u_motion_blur_shutter, L.motionBlurShutter);
                glUniform1i(g_MbLoc.u_motion_blur_samples, std::clamp(L.motionBlurSamples, 2, 8));
                glUniformMatrix4fv(g_MbLoc.u_view, 1, GL_FALSE, layerViewMat.m);
                glUniformMatrix4fv(g_MbLoc.u_proj, 1, GL_FALSE, layerProjMat.m);
                glUniformMatrix4fv(g_MbLoc.u_ortho_proj, 1, GL_FALSE, layerOrthoMat.m);
                glUniform1f(g_MbLoc.u_cam_tan_half_fov, layerTanHalfFov);
                glUniform1f(g_MbLoc.u_cam_dist, layerCamDist);
                glUniform1f(g_MbLoc.u_cam_near, layerCamNear);
                glUniform1i(g_MbLoc.u_cam_dof_enabled, layerDofEn ? 1 : 0);
                glUniform1f(g_MbLoc.u_cam_focus_dist, u_cam_focus_dist);
                glUniform1f(g_MbLoc.u_cam_aperture, u_cam_aperture);
                glUniform1f(g_MbLoc.u_cam_dof_blur_scale, u_cam_dof_blur_scale);
                glUniform1i(g_MbLoc.u_vis_enabled, layerVisEn ? 1 : 0);
                glUniform1f(g_MbLoc.u_vis_near_vanish, u_vis_near_vanish);
                glUniform1f(g_MbLoc.u_vis_near_fade, u_vis_near_fade);
                glUniform1f(g_MbLoc.u_vis_far_fade, u_vis_far_fade);
                glUniform1f(g_MbLoc.u_vis_far_vanish, u_vis_far_vanish);
                glUniform1i(g_MbLoc.u_vis_far_color_fog, u_vis_far_color_fog ? 1 : 0);
                glUniform3fv(g_MbLoc.u_vis_fog_color, 1, u_vis_fog_color);
                glUniform1i(g_MbLoc.u_lights_active, anyLightActive ? 1 : 0);
                glUniform3fv(g_MbLoc.u_ambient_color, 1, u_ambient_color);
                glUniform1f(g_MbLoc.u_ambient_intensity, u_ambient_intensity);
                glUniform1iv(g_MbLoc.u_light_enabled, 4, ltEn);
                glUniform1iv(g_MbLoc.u_light_type, 4, ltType);
                glUniform3fv(g_MbLoc.u_light_pos, 4, ltPos);
                glUniform3fv(g_MbLoc.u_light_target, 4, ltTgt);
                glUniform3fv(g_MbLoc.u_light_color, 4, ltCol);
                glUniform1fv(g_MbLoc.u_light_intensity, 4, ltInt);
                glUniform1fv(g_MbLoc.u_light_falloff, 4, ltFall);
                glUniform1fv(g_MbLoc.u_light_cone, 4, ltCone);
                glUniform1fv(g_MbLoc.u_light_feather, 4, ltFea);
                glUniform1i(g_MbLoc.u_shadowlets_enabled, u_shadowlets_enabled ? 1 : 0);
                glUniform1f(g_MbLoc.u_shadowlets_opacity, u_shadowlets_opacity);
                glUniform1f(g_MbLoc.u_shadowlets_radius, u_shadowlets_radius);
                glUniform3fv(g_MbLoc.u_shadowlets_color, 1, u_shadowlets_color);
                glUniform1i(g_MbLoc.u_shadow_map_tex, 5);
                glUniformMatrix4fv(g_MbLoc.u_light_view_proj, 4, GL_FALSE, lightViewProjFloats);
                glUniform1i(g_MbLoc.u_shadow_light_mask, shadowLightMask);
                glUniform1i(g_MbLoc.u_shadow_map_ready, shadowMapReadyNow ? 1 : 0);
                glBindVertexArray(unitQuadVAO);
                glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, pl.activeCount);
            }
            else {
                glUseProgram(particleProgram);
                glActiveTexture(GL_TEXTURE3);
                glBindTexture(GL_TEXTURE_2D, pl.spriteTex);
                glUniform1i(g_PartLoc.u_sprite_tex, 3);
                glUniform1i(g_PartLoc.u_has_sprite_tex, pl.hasSprite ? 1 : 0);
                glUniform1i(g_PartLoc.u_sprite_grid_cols, L.spriteIsVideo ? 1 : std::clamp(L.spriteGridCols, 1, 16));
                glUniform1i(g_PartLoc.u_sprite_grid_rows, L.spriteIsVideo ? 1 : std::clamp(L.spriteGridRows, 1, 16));
                glUniform1f(g_PartLoc.u_sprite_anim_fps, std::max(0.1f, L.spriteAnimFps));
                glUniform1i(g_PartLoc.u_sprite_time_mode, std::clamp(L.spriteTimeMode, 0, 3));
                glUniform1f(g_PartLoc.u_sprite_time_sec, quadAnimTimeSec);
                glUniform1i(g_PartLoc.u_particle_type, L.particleType);
                glUniform1f(g_PartLoc.u_particle_feather, L.particleFeather);
                glUniform1f(g_PartLoc.u_particle_size_random, L.particleSizeRandom);
                glUniform1f(g_PartLoc.u_particle_opacity_random, L.particleOpacityRandom);
                glUniform1f(g_PartLoc.u_particle_rotation, L.particleRotation);
                glUniform1f(g_PartLoc.u_particle_rot_random, L.particleRotRandom);
                glUniform1f(g_PartLoc.u_layer_glow_weight, L.glowWeight);
                glUniform1f(g_PartLoc.u_ortho_blend, layerOrthoBlend);
                glUniform1f(g_PartLoc.u_pt_size, L.ptSize);
                glUniform1f(g_PartLoc.u_core_ratio, L.coreRatio);
                glUniform4f(g_PartLoc.u_color, pl.rgb[0], pl.rgb[1], pl.rgb[2], pl.alpha);
                glUniform1f(g_PartLoc.u_lmap_color_mix, pl.effColorMix);
                glUniform1i(g_PartLoc.u_lmap_size_en, pl.effSizeEn ? 1 : 0);
                glUniform1i(g_PartLoc.u_audio_opacity_en, pl.effAlphaEn ? 1 : 0);
                glUniform1f(g_PartLoc.u_pos_x, u_pos_x);
                glUniform1f(g_PartLoc.u_pos_y, u_pos_y);
                glUniform1f(g_PartLoc.u_zoom, u_zoom);
                glUniform1f(g_PartLoc.u_rot_x, u_rot_x);
                glUniform1f(g_PartLoc.u_rot_y, u_rot_y);
                glUniform1f(g_PartLoc.u_rot_z, u_rot_z);
                glUniform3f(g_PartLoc.u_layer_pos, L.layerPosX, L.layerPosY, L.layerPosZ);
                glUniform3f(g_PartLoc.u_layer_rot, L.layerRotX, L.layerRotY, L.layerRotZ);
                glUniform1f(g_PartLoc.u_layer_scale, layerEffScales[li]);
                glUniformMatrix4fv(g_PartLoc.u_layer_world_matrix, 1, GL_FALSE, layerModelMats[li].m);
                glUniform1f(g_PartLoc.u_aspect, current_aspect);
                glUniform1f(g_PartLoc.u_screen_height, (float)destH);
                glUniform1i(g_PartLoc.u_particle_stride, activeParticleStride);
                glUniform1i(g_PartLoc.u_total_particles, pl.totalPts);
                glUniformMatrix4fv(g_PartLoc.u_view, 1, GL_FALSE, layerViewMat.m);
                glUniformMatrix4fv(g_PartLoc.u_proj, 1, GL_FALSE, layerProjMat.m);
                glUniformMatrix4fv(g_PartLoc.u_ortho_proj, 1, GL_FALSE, layerOrthoMat.m);
                glUniform1f(g_PartLoc.u_cam_tan_half_fov, layerTanHalfFov);
                glUniform1f(g_PartLoc.u_cam_dist, layerCamDist);
                glUniform1f(g_PartLoc.u_cam_near, layerCamNear);
                glUniform1i(g_PartLoc.u_cam_dof_enabled, layerDofEn ? 1 : 0);
                glUniform1f(g_PartLoc.u_cam_focus_dist, u_cam_focus_dist);
                glUniform1f(g_PartLoc.u_cam_aperture, u_cam_aperture);
                glUniform1f(g_PartLoc.u_cam_dof_blur_scale, u_cam_dof_blur_scale);
                glUniform1i(g_PartLoc.u_vis_enabled, layerVisEn ? 1 : 0);
                glUniform1f(g_PartLoc.u_vis_near_vanish, u_vis_near_vanish);
                glUniform1f(g_PartLoc.u_vis_near_fade, u_vis_near_fade);
                glUniform1f(g_PartLoc.u_vis_far_fade, u_vis_far_fade);
                glUniform1f(g_PartLoc.u_vis_far_vanish, u_vis_far_vanish);
                glUniform1i(g_PartLoc.u_vis_far_color_fog, u_vis_far_color_fog ? 1 : 0);
                glUniform3fv(g_PartLoc.u_vis_fog_color, 1, u_vis_fog_color);
                glUniform1i(g_PartLoc.u_lights_active, anyLightActive ? 1 : 0);
                glUniform3fv(g_PartLoc.u_ambient_color, 1, u_ambient_color);
                glUniform1f(g_PartLoc.u_ambient_intensity, u_ambient_intensity);
                glUniform1iv(g_PartLoc.u_light_enabled, 4, ltEn);
                glUniform1iv(g_PartLoc.u_light_type, 4, ltType);
                glUniform3fv(g_PartLoc.u_light_pos, 4, ltPos);
                glUniform3fv(g_PartLoc.u_light_target, 4, ltTgt);
                glUniform3fv(g_PartLoc.u_light_color, 4, ltCol);
                glUniform1fv(g_PartLoc.u_light_intensity, 4, ltInt);
                glUniform1fv(g_PartLoc.u_light_falloff, 4, ltFall);
                glUniform1fv(g_PartLoc.u_light_cone, 4, ltCone);
                glUniform1fv(g_PartLoc.u_light_feather, 4, ltFea);
                glUniform1i(g_PartLoc.u_shadowlets_enabled, u_shadowlets_enabled ? 1 : 0);
                glUniform1f(g_PartLoc.u_shadowlets_opacity, u_shadowlets_opacity);
                glUniform1f(g_PartLoc.u_shadowlets_radius, u_shadowlets_radius);
                glUniform3fv(g_PartLoc.u_shadowlets_color, 1, u_shadowlets_color);
                glUniform1i(g_PartLoc.u_shadow_map_tex, 5);
                glUniformMatrix4fv(g_PartLoc.u_light_view_proj, 4, GL_FALSE, lightViewProjFloats);
                glUniform1i(g_PartLoc.u_shadow_light_mask, shadowLightMask);
                glUniform1i(g_PartLoc.u_shadow_map_ready, shadowMapReadyNow ? 1 : 0);
                glBindVertexArray(particleVAO);
                glDrawArrays(GL_POINTS, 0, pl.activeCount);
            }
            return true;
        };

        // 5) Phase 3: 대상 FBO(destFbo) 초기화 및 스택 순서대로 레이어 합성
        //    (Mask / Track Matte / Per-Layer Effect 모두 비활성 시 제로 오버헤드 직행)
        glBindFramebuffer(GL_FRAMEBUFFER, destFbo);
        GLenum dstAtt[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        GLenum singleAtt[1] = { GL_COLOR_ATTACHMENT0 };
        glDrawBuffers(2, dstAtt);
        glViewport(0, 0, destW, destH);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_FALSE); glEnable(GL_BLEND);

        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, shadowMapReadyNow ? shadowMapDepthTex : dummyWhiteTex);

        auto hasEnabledEffectsFn = [](const FormLayer& L) -> bool {
            for (const auto& fx : L.effects) {
                if (fx.enabled) return true;
            }
            return false;
        };

        auto runLayerEffectStack = [&](const FormLayer& L, int& ioReadIdx) {
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glViewport(0, 0, destW, destH);
            glBindVertexArray(quadVAO);

            for (const auto& fx : L.effects) {
                if (!fx.enabled) continue;
                int writeIdx = 1 - ioReadIdx;

                if (fx.type == FX_COLOR_CORRECTION) {
                    glBindFramebuffer(GL_FRAMEBUFFER, fxPingFBO[writeIdx]);
                    glDrawBuffers(2, dstAtt);
                    glUseProgram(fxColorCorrectionProgram);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][0]); glUniform1i(g_FxCcLoc.u_src_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][1]); glUniform1i(g_FxCcLoc.u_src_bright, 1);
                    glUniform1f(g_FxCcLoc.u_cc_exposure, fx.ccExposure);
                    glUniform1f(g_FxCcLoc.u_cc_brightness, fx.ccBrightness);
                    glUniform1f(g_FxCcLoc.u_cc_contrast, fx.ccContrast);
                    glUniform1f(g_FxCcLoc.u_cc_saturation, fx.ccSaturation);
                    glUniform1f(g_FxCcLoc.u_cc_hue, fx.ccHueShift);
                    glUniform1f(g_FxCcLoc.u_cc_temp, fx.ccTemperature);
                    glUniform1f(g_FxCcLoc.u_cc_tint, fx.ccTint);
                    glUniform1f(g_FxCcLoc.u_cc_black, fx.ccBlackPoint);
                    glUniform1f(g_FxCcLoc.u_cc_white, fx.ccWhitePoint);
                    glUniform1f(g_FxCcLoc.u_cc_gamma, fx.ccGamma);
                    glDrawArrays(GL_TRIANGLES, 0, 6);
                    ioReadIdx = writeIdx;
                }
                else if (fx.type == FX_GAUSSIAN_BLUR) {
                    float radScaled = fx.blurRadius * (isRendering ? 1.0f : activePreviewScale);
                    glUseProgram(fxGaussianBlurProgram);
                    glUniform2f(g_FxGaussLoc.u_resolution, (float)destW, (float)destH);
                    glUniform1f(g_FxGaussLoc.u_radius, radScaled);
                    glUniform1i(g_FxGaussLoc.u_edge_repeat, (fx.blurEdgeMode != 0) ? 1 : 0);
                    glUniform1i(g_FxGaussLoc.u_single_tex_mode, 0);
                    glUniform1i(g_FxGaussLoc.u_optical_mode, 0);

                    // Pass 1: Horizontal (ioReadIdx -> writeIdx)
                    glBindFramebuffer(GL_FRAMEBUFFER, fxPingFBO[writeIdx]);
                    glDrawBuffers(2, dstAtt);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][0]); glUniform1i(g_FxGaussLoc.u_src_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][1]); glUniform1i(g_FxGaussLoc.u_src_bright, 1);
                    glUniform1i(g_FxGaussLoc.u_horizontal, 1);
                    glDrawArrays(GL_TRIANGLES, 0, 6);

                    // Pass 2: Vertical (writeIdx -> ioReadIdx)
                    glBindFramebuffer(GL_FRAMEBUFFER, fxPingFBO[ioReadIdx]);
                    glDrawBuffers(2, dstAtt);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[writeIdx][0]); glUniform1i(g_FxGaussLoc.u_src_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[writeIdx][1]); glUniform1i(g_FxGaussLoc.u_src_bright, 1);
                    glUniform1i(g_FxGaussLoc.u_horizontal, 0);
                    glDrawArrays(GL_TRIANGLES, 0, 6);
                }
                else if (fx.type == FX_DIR_RADIAL_BLUR) {
                    float amtScaled = fx.dirBlurAmount * (isRendering ? 1.0f : activePreviewScale);
                    glBindFramebuffer(GL_FRAMEBUFFER, fxPingFBO[writeIdx]);
                    glDrawBuffers(2, dstAtt);
                    glUseProgram(fxDirRadialBlurProgram);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][0]); glUniform1i(g_FxDirBlurLoc.u_src_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][1]); glUniform1i(g_FxDirBlurLoc.u_src_bright, 1);
                    glUniform2f(g_FxDirBlurLoc.u_resolution, (float)destW, (float)destH);
                    glUniform1i(g_FxDirBlurLoc.u_mode, fx.dirBlurMode);
                    glUniform1f(g_FxDirBlurLoc.u_amount, amtScaled);
                    glUniform1f(g_FxDirBlurLoc.u_angle_rad, fx.dirBlurAngle * (PI_F / 180.0f));
                    glUniform2f(g_FxDirBlurLoc.u_center, fx.dirBlurCenterX, fx.dirBlurCenterY);
                    glUniform1i(g_FxDirBlurLoc.u_samples, std::clamp(fx.dirBlurSamples, 4, 32));
                    glDrawArrays(GL_TRIANGLES, 0, 6);
                    ioReadIdx = writeIdx;
                }
                else if (fx.type == FX_GLOW) {
                    float glowRadScaled = fx.glowRadius * (isRendering ? 1.0f : activePreviewScale);
                    // Pass 1: Threshold Extract -> fxGlowTempFBO[0]
                    glBindFramebuffer(GL_FRAMEBUFFER, fxGlowTempFBO[0]);
                    glDrawBuffers(1, singleAtt);
                    glUseProgram(fxGlowExtractProgram);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][0]); glUniform1i(g_FxGlowExtLoc.u_src_scene, 0);
                    glUniform1f(g_FxGlowExtLoc.u_threshold, fx.glowThreshold);
                    glUniform3f(g_FxGlowExtLoc.u_tint, fx.glowTint[0], fx.glowTint[1], fx.glowTint[2]);
                    glDrawArrays(GL_TRIANGLES, 0, 6);

                    // Pass 2 & 3: Separable Gaussian / Multiscale Optical Blur on fxGlowTempFBO[0 <-> 1]
                    int effGlowMode = std::clamp(fx.glowOpticalMode, 1, 5);
                    glUseProgram(fxGaussianBlurProgram);
                    glUniform2f(g_FxGaussLoc.u_resolution, (float)destW, (float)destH);
                    glUniform1f(g_FxGaussLoc.u_radius, glowRadScaled);
                    glUniform1i(g_FxGaussLoc.u_edge_repeat, 0);
                    glUniform1i(g_FxGaussLoc.u_single_tex_mode, 1);
                    glUniform1i(g_FxGaussLoc.u_optical_mode, effGlowMode);

                    glBindFramebuffer(GL_FRAMEBUFFER, fxGlowTempFBO[1]);
                    glDrawBuffers(1, singleAtt);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxGlowTempTex[0]); glUniform1i(g_FxGaussLoc.u_src_scene, 0);
                    glUniform1i(g_FxGaussLoc.u_horizontal, 1);
                    glDrawArrays(GL_TRIANGLES, 0, 6);

                    glBindFramebuffer(GL_FRAMEBUFFER, fxGlowTempFBO[0]);
                    glDrawBuffers(1, singleAtt);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxGlowTempTex[1]); glUniform1i(g_FxGaussLoc.u_src_scene, 0);
                    glUniform1i(g_FxGaussLoc.u_horizontal, 0);
                    glDrawArrays(GL_TRIANGLES, 0, 6);

                    // Pass 4: Optical Glow (Modes 1~5) Composite -> fxPingFBO[writeIdx]
                    glBindFramebuffer(GL_FRAMEBUFFER, fxPingFBO[writeIdx]);
                    glDrawBuffers(2, dstAtt);
                    glUseProgram(fxGlowCompositeProgram);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][0]); glUniform1i(g_FxGlowCompLoc.u_src_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][1]); glUniform1i(g_FxGlowCompLoc.u_src_bright, 1);
                    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, fxGlowTempTex[0]); glUniform1i(g_FxGlowCompLoc.u_glow_tex, 2);
                    glUniform1f(g_FxGlowCompLoc.u_intensity, fx.glowIntensity);
                    glUniform1i(g_FxGlowCompLoc.u_blend_mode, fx.glowBlendMode);
                    glUniform1i(g_FxGlowCompLoc.u_glow_mode, std::clamp(fx.glowOpticalMode, 1, 5));
                    glUniform1f(g_FxGlowCompLoc.u_shadow_opacity, fx.glowShadowOpacity);
                    glUniform1f(g_FxGlowCompLoc.u_white_hot_mix, fx.glowWhiteHotMix);
                    glUniform1f(g_FxGlowCompLoc.u_chroma_shift, fx.glowChromaShift);
                    glUniform3f(g_FxGlowCompLoc.u_tint, fx.glowTint[0], fx.glowTint[1], fx.glowTint[2]);
                    glDrawArrays(GL_TRIANGLES, 0, 6);
                    ioReadIdx = writeIdx;
                }
                else if (fx.type == FX_CHROMATIC_ABERRATION) {
                    float caAmtScaled = fx.chromaAmount * (isRendering ? 1.0f : activePreviewScale);
                    glBindFramebuffer(GL_FRAMEBUFFER, fxPingFBO[writeIdx]);
                    glDrawBuffers(2, dstAtt);
                    glUseProgram(fxChromaticAberrationProgram);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][0]); glUniform1i(g_FxChromaLoc.u_src_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][1]); glUniform1i(g_FxChromaLoc.u_src_bright, 1);
                    glUniform2f(g_FxChromaLoc.u_resolution, (float)destW, (float)destH);
                    glUniform1f(g_FxChromaLoc.u_amount, caAmtScaled);
                    glUniform1i(g_FxChromaLoc.u_mode, fx.chromaMode);
                    glUniform1f(g_FxChromaLoc.u_angle_rad, fx.chromaAngle * (PI_F / 180.0f));
                    glDrawArrays(GL_TRIANGLES, 0, 6);
                    ioReadIdx = writeIdx;
                }
                else if (fx.type == FX_TURBULENT_DISPLACE) {
                    float turbAmtScaled = fx.turbAmount * (isRendering ? 1.0f : activePreviewScale);
                    float turbSzScaled  = std::max(4.0f, fx.turbSize * (isRendering ? 1.0f : activePreviewScale));
                    glBindFramebuffer(GL_FRAMEBUFFER, fxPingFBO[writeIdx]);
                    glDrawBuffers(2, dstAtt);
                    glUseProgram(fxTurbulentDisplaceProgram);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][0]); glUniform1i(g_FxTurbLoc.u_src_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][1]); glUniform1i(g_FxTurbLoc.u_src_bright, 1);
                    glUniform2f(g_FxTurbLoc.u_resolution, (float)destW, (float)destH);
                    glUniform1f(g_FxTurbLoc.u_amount, turbAmtScaled);
                    glUniform1f(g_FxTurbLoc.u_size, turbSzScaled);
                    glUniform1f(g_FxTurbLoc.u_evolution, fx.turbEvolution);
                    glUniform1f(g_FxTurbLoc.u_glitch_amount, fx.glitchAmount);
                    glUniform1f(g_FxTurbLoc.u_scanlines, fx.glitchScanlines);
                    glUniform1f(g_FxTurbLoc.u_time_sec, quadAnimTimeSec);
                    glDrawArrays(GL_TRIANGLES, 0, 6);
                    ioReadIdx = writeIdx;
                }
                else if (fx.type == FX_DISPLACEMENT_MAP) {
                    GLuint dispTex = dummyWhiteTex;
                    bool hasDispTex = false;
                    if (fx.dmapSourceMode == 1 && fx.dmapPrecompId > 0) {
                        int pcIdx = FindCompositionIndexById(fx.dmapPrecompId);
                        if (pcIdx >= 0 && pcIdx != compIdx && g_Compositions[pcIdx].colorTex[0] != 0) {
                            dispTex = g_Compositions[pcIdx].colorTex[0];
                            hasDispTex = true;
                        }
                    }
                    else {
                        for (int mi = 0; mi < numLayers; ++mi) {
                            if (compLayers[mi].layerType == LAYER_MEDIA && !compLayers[mi].mediaPath.empty()) {
                                int mw = 1, mh = 1;
                                GLuint mt = resolveMediaLayerTexture(compLayers[mi], false, mw, mh);
                                if (mt != 0) {
                                    dispTex = mt;
                                    hasDispTex = true;
                                    break;
                                }
                            }
                        }
                        if (!hasDispTex && showBgAtCurrentTime && bgTexture != 0) {
                            dispTex = bgTexture;
                            hasDispTex = true;
                        }
                    }
                    float maxHScaled = fx.dmapMaxH * (isRendering ? 1.0f : activePreviewScale);
                    float maxVScaled = fx.dmapMaxV * (isRendering ? 1.0f : activePreviewScale);
                    glBindFramebuffer(GL_FRAMEBUFFER, fxPingFBO[writeIdx]);
                    glDrawBuffers(2, dstAtt);
                    glUseProgram(fxDisplacementMapProgram);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][0]); glUniform1i(g_FxDmapLoc.u_src_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, fxPingColorTex[ioReadIdx][1]); glUniform1i(g_FxDmapLoc.u_src_bright, 1);
                    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, dispTex); glUniform1i(g_FxDmapLoc.u_disp_map, 2);
                    glUniform1i(g_FxDmapLoc.u_has_disp_map, hasDispTex ? 1 : 0);
                    glUniform2f(g_FxDmapLoc.u_resolution, (float)destW, (float)destH);
                    glUniform1i(g_FxDmapLoc.u_channel_mode, fx.dmapChannelMode);
                    glUniform1f(g_FxDmapLoc.u_max_h, maxHScaled);
                    glUniform1f(g_FxDmapLoc.u_max_v, maxVScaled);
                    glDrawArrays(GL_TRIANGLES, 0, 6);
                    ioReadIdx = writeIdx;
                }
            }
        };

        bool anyDrawn = false;
        for (int li = 0; li < numLayers; ++li) {
            const FormLayer& L = compLayers[li];
            if (!L.visible || L.layerType == LAYER_NULL || isHiddenMatteSource[li]) continue;
            if (!IsSceneLayerActiveAtTime(curCompIdForTl, L, cur_playhead_sec)) continue;

            int matteSrcIdx = resolvedMatteSrcIdx[li];
            bool hasTrackMatte = (L.trackMatteMode != MATTE_NONE && matteSrcIdx >= 0);
            bool needsMaskOrMatte = L.maskEnabled || hasTrackMatte;
            bool hasFx = hasEnabledEffectsFn(L);

            if (L.layerType == LAYER_ADJUSTMENT) {
                float op = std::clamp(L.layerOpacity / 100.0f, 0.0f, 1.0f);
                if (!anyDrawn || op <= 0.0005f) continue;
                EnsureAdjustmentScratchFBO(destW, destH);

                glBindFramebuffer(GL_READ_FRAMEBUFFER, destFbo);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, adjScratchFBO);
                glReadBuffer(GL_COLOR_ATTACHMENT0); glDrawBuffer(GL_COLOR_ATTACHMENT0);
                glBlitFramebuffer(0, 0, destW, destH, 0, 0, destW, destH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                glReadBuffer(GL_COLOR_ATTACHMENT1); glDrawBuffer(GL_COLOR_ATTACHMENT1);
                glBlitFramebuffer(0, 0, destW, destH, 0, 0, destW, destH, GL_COLOR_BUFFER_BIT, GL_NEAREST);

                GLuint adjTargetFbo = destFbo;
                if (hasFx) {
                    EnsureEffectPingPongFBOs(destW, destH);
                    adjTargetFbo = fxPingFBO[0];
                }
                if (needsMaskOrMatte) {
                    EnsureLayerTempFBOs(destW, destH);
                    if (hasTrackMatte) {
                        glBindFramebuffer(GL_FRAMEBUFFER, matteTempFBO);
                        glDrawBuffers(2, dstAtt);
                        glViewport(0, 0, destW, destH);
                        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                        glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_FALSE); glEnable(GL_BLEND);
                        glActiveTexture(GL_TEXTURE5);
                        glBindTexture(GL_TEXTURE_2D, shadowMapReadyNow ? shadowMapDepthTex : dummyWhiteTex);
                        drawSingleVisualLayer(matteSrcIdx, true);
                    }
                    if (!hasFx) adjTargetFbo = layerTempFBO;
                }

                glBindFramebuffer(GL_FRAMEBUFFER, adjTargetFbo);
                glDrawBuffers(2, dstAtt);
                glViewport(0, 0, destW, destH);
                glDisable(GL_DEPTH_TEST);
                glDisable(GL_BLEND);

                glUseProgram(adjustmentProgram);
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, adjScratchColorTex[0]); glUniform1i(g_AdjLoc.u_src_scene, 0);
                glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, adjScratchColorTex[1]); glUniform1i(g_AdjLoc.u_src_bright, 1);
                glUniform1f(g_AdjLoc.u_adj_brightness, L.adjBrightness);
                glUniform1f(g_AdjLoc.u_adj_contrast, L.adjContrast);
                glUniform1f(g_AdjLoc.u_adj_hue_shift, L.adjHueShift);
                glUniform1f(g_AdjLoc.u_adj_saturation, L.adjSaturation);
                glUniform1f(g_AdjLoc.u_adj_exposure, L.adjExposure);
                glUniform1f(g_AdjLoc.u_adj_glow_boost, L.adjGlowBoost);
                glUniform1f(g_AdjLoc.u_adj_opacity, op);
                glBindVertexArray(quadVAO);
                glDrawArrays(GL_TRIANGLES, 0, 6);

                int fxReadIdx = 0;
                if (hasFx) {
                    runLayerEffectStack(L, fxReadIdx);
                }

                if (needsMaskOrMatte || hasFx) {
                    GLuint srcScTex = hasFx ? fxPingColorTex[fxReadIdx][0] : layerTempColorTex[0];
                    GLuint srcBrTex = hasFx ? fxPingColorTex[fxReadIdx][1] : layerTempColorTex[1];

                    glBindFramebuffer(GL_FRAMEBUFFER, destFbo);
                    glDrawBuffers(2, dstAtt);
                    glViewport(0, 0, destW, destH);
                    glDisable(GL_DEPTH_TEST);
                    if (needsMaskOrMatte) {
                        glEnable(GL_BLEND);
                        applyLayerBlendMode(LAYER_BLEND_ALPHA);
                    }
                    else {
                        glDisable(GL_BLEND);
                    }

                    float maskPtsGpu[MAX_MASK_GPU_VERTS * 2];
                    int maskPtCnt = 0;
                    if (L.maskEnabled && L.maskShape == MASK_POLYGON) {
                        BuildMaskGpuPolygonVerts(L, maskPtsGpu, maskPtCnt);
                    }

                    glUseProgram(maskMatteCompositeProgram);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, srcScTex); glUniform1i(g_MaskMatteLoc.u_layer_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, srcBrTex); glUniform1i(g_MaskMatteLoc.u_layer_bright, 1);
                    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, hasTrackMatte ? matteTempColorTex[0] : dummyWhiteTex); glUniform1i(g_MaskMatteLoc.u_matte_tex, 2);
                    glUniform2f(g_MaskMatteLoc.u_resolution, (float)destW, (float)destH);
                    glUniform1i(g_MaskMatteLoc.u_mask_enabled, L.maskEnabled ? 1 : 0);
                    glUniform1i(g_MaskMatteLoc.u_mask_shape, L.maskShape);
                    glUniform1i(g_MaskMatteLoc.u_mask_mode, L.maskMode);
                    glUniform1f(g_MaskMatteLoc.u_mask_feather, L.maskFeather);
                    glUniform1f(g_MaskMatteLoc.u_mask_expansion, L.maskExpansion);
                    glUniform1f(g_MaskMatteLoc.u_mask_opacity, std::clamp(L.maskOpacity / 100.0f, 0.0f, 1.0f));
                    glUniform2f(g_MaskMatteLoc.u_mask_pos, L.maskPosX, L.maskPosY);
                    glUniform2f(g_MaskMatteLoc.u_mask_scale, std::max(0.01f, L.maskScaleX / 100.0f), std::max(0.01f, L.maskScaleY / 100.0f));
                    glUniform1f(g_MaskMatteLoc.u_mask_rot, L.maskRotation * (PI_F / 180.0f));
                    glUniform1i(g_MaskMatteLoc.u_mask_pt_count, maskPtCnt);
                    if (maskPtCnt > 0) glUniform2fv(g_MaskMatteLoc.u_mask_pts, maskPtCnt, maskPtsGpu);
                    glUniform1i(g_MaskMatteLoc.u_matte_mode, hasTrackMatte ? L.trackMatteMode : 0);
                    glBindVertexArray(quadVAO);
                    glDrawArrays(GL_TRIANGLES, 0, 6);
                }

                glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_FALSE); glEnable(GL_BLEND);
                glActiveTexture(GL_TEXTURE5);
                glBindTexture(GL_TEXTURE_2D, shadowMapReadyNow ? shadowMapDepthTex : dummyWhiteTex);
                continue;
            }

            if (!needsMaskOrMatte && !hasFx) {
                // 고속 직행 경로: Mask/Track Matte/Per-Layer FX 미사용 시 오프스크린 버퍼 없이 destFbo에 직접 렌더
                if (drawSingleVisualLayer(li, false)) anyDrawn = true;
            }
            else {
                if (needsMaskOrMatte) EnsureLayerTempFBOs(destW, destH);
                if (hasFx) EnsureEffectPingPongFBOs(destW, destH);

                // (1) Track Matte 소스가 있으면 matteTempFBO에 매트 소스 레이어 렌더링
                if (hasTrackMatte) {
                    glBindFramebuffer(GL_FRAMEBUFFER, matteTempFBO);
                    glDrawBuffers(2, dstAtt);
                    glViewport(0, 0, destW, destH);
                    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                    glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_FALSE); glEnable(GL_BLEND);
                    glActiveTexture(GL_TEXTURE5);
                    glBindTexture(GL_TEXTURE_2D, shadowMapReadyNow ? shadowMapDepthTex : dummyWhiteTex);
                    drawSingleVisualLayer(matteSrcIdx, true);
                }

                // (2) 대상 레이어를 오프스크린 버퍼(fxPingFBO[0] 또는 layerTempFBO)에 독립 렌더링
                // Part A-1(a): 빈 오프스크린 버퍼에 Multiply/Screen/Additive 누적 왜곡이 발생하지 않도록 내부는 Alpha 블렌드로 정상 렌더하고,
                // 최종 destFbo 합성 단계(3)에서만 L.blendMode를 적용!
                GLuint offTargetFbo = hasFx ? fxPingFBO[0] : layerTempFBO;
                glBindFramebuffer(GL_FRAMEBUFFER, offTargetFbo);
                glDrawBuffers(2, dstAtt);
                glViewport(0, 0, destW, destH);
                glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_FALSE); glEnable(GL_BLEND);
                glActiveTexture(GL_TEXTURE5);
                glBindTexture(GL_TEXTURE_2D, shadowMapReadyNow ? shadowMapDepthTex : dummyWhiteTex);
                bool drewLayer = drawSingleVisualLayer(li, true);

                // (2.5) 11단계: 활성 Per-Layer Effect Stack Ping-Pong GPU 순차 실행
                int fxReadIdx = 0;
                if (drewLayer && hasFx) {
                    runLayerEffectStack(L, fxReadIdx);
                }

                // (3) Mask SDF + Track Matte를 적용해 destFbo로 대상 레이어 블렌드 모드로 최종 합성
                glBindFramebuffer(GL_FRAMEBUFFER, destFbo);
                glDrawBuffers(2, dstAtt);
                glViewport(0, 0, destW, destH);
                if (drewLayer) {
                    GLuint srcScTex = hasFx ? fxPingColorTex[fxReadIdx][0] : layerTempColorTex[0];
                    GLuint srcBrTex = hasFx ? fxPingColorTex[fxReadIdx][1] : layerTempColorTex[1];

                    glDisable(GL_DEPTH_TEST);
                    glEnable(GL_BLEND);
                    applyLayerBlendMode(L.blendMode);

                    float maskPtsGpu[MAX_MASK_GPU_VERTS * 2];
                    int maskPtCnt = 0;
                    if (L.maskEnabled && L.maskShape == MASK_POLYGON) {
                        BuildMaskGpuPolygonVerts(L, maskPtsGpu, maskPtCnt);
                    }

                    glUseProgram(maskMatteCompositeProgram);
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, srcScTex); glUniform1i(g_MaskMatteLoc.u_layer_scene, 0);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, srcBrTex); glUniform1i(g_MaskMatteLoc.u_layer_bright, 1);
                    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, hasTrackMatte ? matteTempColorTex[0] : dummyWhiteTex); glUniform1i(g_MaskMatteLoc.u_matte_tex, 2);
                    glUniform2f(g_MaskMatteLoc.u_resolution, (float)destW, (float)destH);
                    glUniform1i(g_MaskMatteLoc.u_mask_enabled, L.maskEnabled ? 1 : 0);
                    glUniform1i(g_MaskMatteLoc.u_mask_shape, L.maskShape);
                    glUniform1i(g_MaskMatteLoc.u_mask_mode, L.maskMode);
                    glUniform1f(g_MaskMatteLoc.u_mask_feather, L.maskFeather);
                    glUniform1f(g_MaskMatteLoc.u_mask_expansion, L.maskExpansion);
                    glUniform1f(g_MaskMatteLoc.u_mask_opacity, std::clamp(L.maskOpacity / 100.0f, 0.0f, 1.0f));
                    glUniform2f(g_MaskMatteLoc.u_mask_pos, L.maskPosX, L.maskPosY);
                    glUniform2f(g_MaskMatteLoc.u_mask_scale, std::max(0.01f, L.maskScaleX / 100.0f), std::max(0.01f, L.maskScaleY / 100.0f));
                    glUniform1f(g_MaskMatteLoc.u_mask_rot, L.maskRotation * (PI_F / 180.0f));
                    glUniform1i(g_MaskMatteLoc.u_mask_pt_count, maskPtCnt);
                    if (maskPtCnt > 0) glUniform2fv(g_MaskMatteLoc.u_mask_pts, maskPtCnt, maskPtsGpu);
                    glUniform1i(g_MaskMatteLoc.u_matte_mode, hasTrackMatte ? L.trackMatteMode : 0);
                    glBindVertexArray(quadVAO);
                    glDrawArrays(GL_TRIANGLES, 0, 6);
                    anyDrawn = true;
                }
                glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_FALSE); glEnable(GL_BLEND);
                glActiveTexture(GL_TEXTURE5);
                glBindTexture(GL_TEXTURE_2D, shadowMapReadyNow ? shadowMapDepthTex : dummyWhiteTex);
            }
        }

        glDepthMask(GL_TRUE); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
        return anyDrawn;
    };

    bool renderedCompFlags[MAX_COMPOSITIONS] = { false };
    int rootCompIdx = isRendering ? 0 : g_ActiveCompIdx;
    bool anyLayerDrawn = renderCompStack(rootCompIdx, hdrFBO, target_w, target_h, 0, renderedCompFlags, nullptr);

    float totalBlurScale = isRendering ? 1.0f : (activePreviewScale * activeGlowScale);
    int effectiveGlowRad = (u_glow_rad > 0) ? std::max(1, (int)std::round((float)u_glow_rad * totalBlurScale)) : 0;
    // Optical Glow 강도 & 그림자 오라가 모두 0이거나 그려진 레이어가 없으면 2패스 가우시안 블러 FBO 패스 스킵
    bool needBlurPass = anyLayerDrawn && (effectiveGlowRad > 0)
        && ((u_glow_int > 0.0005f) || (u_shadow_opacity > 0.0005f));

    if (needBlurPass) {
        glUseProgram(blurProgram);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(g_BlurLoc.image, 0);
        glUniform1i(g_BlurLoc.u_glow_rad, effectiveGlowRad);
        glUniform1i(g_BlurLoc.u_glow_mode, u_glow_mode);
        glUniform1f(g_BlurLoc.u_white_hot_mix, u_white_hot_mix);
        glUniform2f(g_BlurLoc.u_blur_tex_size, (float)blur_w, (float)blur_h);

        glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[0]);
        glViewport(0, 0, blur_w, blur_h);
        glUniform1i(g_BlurLoc.horizontal, 1);
        glBindTexture(GL_TEXTURE_2D, colorBuffers[1]);
        glBindVertexArray(quadVAO); glDrawArrays(GL_TRIANGLES, 0, 6);

        glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[1]);
        glViewport(0, 0, blur_w, blur_h);
        glUniform1i(g_BlurLoc.horizontal, 0);
        glBindTexture(GL_TEXTURE_2D, pingpongColorbuffers[0]);
        glBindVertexArray(quadVAO); glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, exportFBO);
    glViewport(0, 0, target_w, target_h);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glUseProgram(compositeProgram);
    glUniform1i(g_PostLoc.u_glow_mode, u_glow_mode);
    glUniform1f(g_PostLoc.u_glow_int, u_glow_int);
    glUniform1f(g_PostLoc.u_gamma, mod_gamma);
    glUniform1f(g_PostLoc.u_bg_gamma, u_bg_gamma);
    bool legacyUseBgNow = (showBgAtCurrentTime && bgTexture != 0);
    glUniform1i(g_PostLoc.u_use_bg, legacyUseBgNow ? 1 : 0);
    glUniform1f(g_PostLoc.u_bg_img_alpha, u_bg_img_alpha);
    glUniform4f(g_PostLoc.u_bg_color, u_bg_color[0], u_bg_color[1], u_bg_color[2], u_bg_color[3]);
    glUniform2f(g_PostLoc.u_bg_uv_min, u_bg_uv_min[0], u_bg_uv_min[1]);
    glUniform2f(g_PostLoc.u_bg_uv_max, u_bg_uv_max[0], u_bg_uv_max[1]);
    glUniform1f(g_PostLoc.u_shadow_opacity, u_shadow_opacity);
    glUniform1f(g_PostLoc.u_white_hot_mix, u_white_hot_mix);
    glUniform1f(g_PostLoc.u_chroma_shift, u_chroma_shift);
    glUniform1i(g_PostLoc.u_bg_fit_mode, u_bg_fit_mode);
    glUniform1i(g_PostLoc.u_bg_blend_mode, u_bg_blend_mode);
    glUniform1f(g_PostLoc.u_comp_aspect, current_aspect);
    glUniform1f(g_PostLoc.u_img_aspect, (float)loaded_bg_w / std::max(1.0f, (float)loaded_bg_h));
    glUniform1i(g_PostLoc.u_is_rendering_alpha, (isRendering && u_render_format_idx > 0) ? 1 : 0);

    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, colorBuffers[0]); glUniform1i(g_PostLoc.scene, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, needBlurPass ? pingpongColorbuffers[1] : colorBuffers[1]);
    glUniform1i(g_PostLoc.bloomBlur, 1);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, colorBuffers[1]); glUniform1i(g_PostLoc.rawBright, 3);
    glUniform1i(g_PostLoc.u_has_raw_bright, 1);
    if (legacyUseBgNow) { glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, bgTexture); glUniform1i(g_PostLoc.bgImage, 2); }

    glBindVertexArray(quadVAO); glDrawArrays(GL_TRIANGLES, 0, 6);

    // 12단계-B2: 멀티 카메라 분할 뷰포트 보조 뷰 렌더링 (Export 시 또는 기본 1-View Active Camera 시 완전 스킵 -> 비용 0)
    if (!isRendering) {
        int activePaneCount = (u_viewport_layout == VIEW_LAYOUT_4) ? 4 : ((u_viewport_layout == VIEW_LAYOUT_2) ? 2 : 1);
        for (int pi = 0; pi < activePaneCount; ++pi) {
            ViewportPaneState& pane = g_ViewportPanes[pi];
            if (pane.camType == VCAM_ACTIVE) continue;

            int auxW = std::max(160, (u_viewport_layout == VIEW_LAYOUT_1) ? target_w : (target_w / 2));
            int auxH = std::max(90,  (u_viewport_layout == VIEW_LAYOUT_1) ? target_h : (target_h / 2));
            EnsureViewportPaneFBO(pane, auxW, auxH);
            CameraRenderOverride auxOv = ComputeAuxiliaryCameraOverride(pane, (float)auxW / (float)auxH);
            pane.lastViewMat = auxOv.viewMat;
            pane.lastProjMat = auxOv.isOrtho ? auxOv.orthoMat : auxOv.projMat;
            pane.hasLastMats = true;

            bool auxCompFlags[MAX_COMPOSITIONS] = { false };
            renderCompStack(rootCompIdx, pane.hdrFbo, auxW, auxH, 0, auxCompFlags, &auxOv);

            glBindFramebuffer(GL_FRAMEBUFFER, pane.outFbo);
            glViewport(0, 0, auxW, auxH);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            glUseProgram(compositeProgram);
            glUniform1i(g_PostLoc.u_glow_mode, u_glow_mode);
            glUniform1f(g_PostLoc.u_glow_int, u_glow_int * 0.75f);
            glUniform1f(g_PostLoc.u_gamma, mod_gamma);
            glUniform1f(g_PostLoc.u_bg_gamma, u_bg_gamma);
            glUniform1i(g_PostLoc.u_use_bg, 0); // 보조 3D 뷰는 깔끔한 공간 배경으로 렌더링
            glUniform4f(g_PostLoc.u_bg_color, u_bg_color[0], u_bg_color[1], u_bg_color[2], 1.0f);
            glUniform1f(g_PostLoc.u_shadow_opacity, u_shadow_opacity);
            glUniform1f(g_PostLoc.u_white_hot_mix, u_white_hot_mix);
            glUniform1f(g_PostLoc.u_chroma_shift, u_chroma_shift);
            glUniform1f(g_PostLoc.u_comp_aspect, (float)auxW / (float)auxH);
            glUniform1i(g_PostLoc.u_is_rendering_alpha, 0);

            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, pane.hdrColorTex[0]); glUniform1i(g_PostLoc.scene, 0);
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, pane.hdrColorTex[1]); glUniform1i(g_PostLoc.bloomBlur, 1);
            glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, pane.hdrColorTex[1]); glUniform1i(g_PostLoc.rawBright, 3);
            glUniform1i(g_PostLoc.u_has_raw_bright, 1);
            glBindVertexArray(quadVAO);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }

    // GPU 렌더 패스 완료 즉시 비파괴 모듈레이션 & 표현식 원본 값 복원 (UI/저장/Undo 오염 방지)
    EndNonDestructiveModulationFrame();
    EnsureActiveFormLayerValid();
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    SyncActiveCompFromGlobals();

    if (isRendering && target_w == render_w_fixed && target_h == render_h_fixed) {
        glBindFramebuffer(GL_FRAMEBUFFER, exportFBO);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glPixelStorei(GL_PACK_ROW_LENGTH, 0);
        glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_PACK_SKIP_ROWS, 0);
        glReadPixels(0, 0, render_w_fixed, render_h_fixed, GL_RGBA, GL_UNSIGNED_BYTE, frameBuffer);
        WriteRenderedVideoFrame(std::max(0, render_current_frame - 1));
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, window_width, window_height);
    ImVec4 clearBg = ColU32ToVec4(T.canvasBg);
    glClearColor(clearBg.x, clearBg.y, clearBg.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    if (!isPreviewFullscreen && currentMode != MODE_RENDER) {
        if (ImGui::BeginMainMenuBar()) {
            ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem(Tr("프로젝트 저장 (.avproj)", "Save Project (.avproj)"), "Ctrl+S", false, !isDialogOpen)) {
                    TriggerQuickSaveProject();
                }
                if (ImGui::MenuItem(Tr("다른 이름으로 저장 (.avproj)...", "Save Project As (.avproj)..."), "Ctrl+Shift+S", false, !isDialogOpen)) {
                    RequestSaveFileAsync(7, "AetherVision Project (*.avproj)\0*.avproj\0All Files\0*.*\0", "avproj");
                }
                if (ImGui::MenuItem(Tr("프로젝트 불러오기 (.avproj)...", "Load Project (.avproj)..."), NULL, false, !isDialogOpen)) {
                    RequestOpenFileAsync(8, "AetherVision Project (*.avproj;*.ncsproj)\0*.avproj;*.ncsproj\0All Files\0*.*\0");
                }
                if (ImGui::MenuItem(Tr("이전 버전으로 복원 (.avproj)", "Revert to Previous Version (.avproj)"), NULL, false, !currentProjectPath.empty() && g_HasPreviousVersionInProject)) {
                    LoadProjectSectionFromPath(currentProjectPath, true);
                }
                ImGui::Separator();
                if (ImGui::MenuItem(Tr("프리셋 저장 (.avpreset)...", "Save Preset (.avpreset)..."), NULL, false, !isDialogOpen)) {
                    RequestSaveFileAsync(4, "AetherVision Preset (*.avpreset)\0*.avpreset\0All Files\0*.*\0", "avpreset");
                }
                if (ImGui::MenuItem(Tr("프리셋 불러오기 (.avpreset)...", "Load Preset (.avpreset)..."), NULL, false, !isDialogOpen)) {
                    RequestOpenFileAsync(5, "AetherVision Preset (*.avpreset;*.txt)\0*.avpreset;*.txt\0All Files\0*.*\0");
                }
                ImGui::Separator();
                if (ImGui::MenuItem(Tr("미디어 가져오기 (오디오 / 이미지 / 비디오)...", "Import Media (Audio / Image / Video)..."), NULL, false, !isDialogOpen)) {
                    g_TargetTrackForNewMedia = -1;
                    RequestOpenFileAsync(13, "Media Files\0*.mp3;*.wav;*.flac;*.m4a;*.ogg;*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.mp4;*.avi;*.mov;*.mkv;*.webm\0All Files (*.*)\0*.*\0");
                }
                if (ImGui::MenuItem(Tr("오디오 클립 해제", "Unload Audio Media"), NULL, false, HasAnyAudioClipOnTimeline() || !loadedAudioPath.empty())) UnloadMediaFile();
                if (ImGui::MenuItem(Tr("비주얼 미디어 클립 해제", "Clear Visual Media"), NULL, false, useBgImage)) UnloadBackgroundImage();
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Edit")) {
                if (ImGui::MenuItem("Undo", "Ctrl+Z", false, g_UndoStack.size() > 1)) PerformUndo();
                if (ImGui::MenuItem("Redo", "Ctrl+Y", false, !g_RedoStack.empty())) PerformRedo();
                ImGui::Separator();
                bool hasSelClips = (!g_SelectedTimelineClipIds.empty() || g_SelectedTimelineClipId >= 0);
                if (ImGui::MenuItem(Tr("선택 클립 복제", "Duplicate Selected Clip(s)"), "Ctrl+D", false, hasSelClips)) {
                    DuplicateSelectedTimelineClips();
                }
                if (ImGui::MenuItem(Tr("재생 헤드에서 분할 (Split)", "Split Selected at Playhead"), "Ctrl+Shift+D", false, hasSelClips)) {
                    float curSplitSec = (float)((double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));
                    SplitSelectedClipsAtTime(curSplitSec);
                }
                if (ImGui::MenuItem(Tr("선택 클립 삭제", "Delete Selected Clip(s)"), "Del", false, hasSelClips)) {
                    DeleteSelectedTimelineClips();
                }
                ImGui::Separator();
                if (ImGui::MenuItem(Tr("수식 표현식 편집기 (Expression Editor · fx)...", "Expression Editor (fx)..."), NULL, show_expression_editor)) {
                    show_expression_editor = !show_expression_editor;
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("View")) {
                if (ImGui::MenuItem(Tr("전체화면 프리뷰", "Fullscreen Preview"), "F", isPreviewFullscreen)) {
                    isPreviewFullscreen = !isPreviewFullscreen;
                }
                if (ImGui::MenuItem(Tr("성능 HUD 표시 (Performance HUD)", "Show Performance HUD"), NULL, u_show_perf_hud)) {
                    u_show_perf_hud = !u_show_perf_hud;
                    SaveAppSettings();
                }
                ImGui::Separator();
                if (ImGui::MenuItem(Tr("3분할 레이아웃 초기화", "Reset 3-Pane Workstation Layout"))) {
                    g_ResetWorkstationLayout = true;
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Composition")) {
                bool canRenderTl = HasRenderableTimelineContent();
                if (ImGui::MenuItem(Tr("렌더 설정 (Render Settings)...", "Render Settings..."), NULL, false, canRenderTl)) show_render_settings = true;
                if (ImGui::MenuItem(Tr("비디오 렌더링 시작 (Start Render)...", "Start Render..."), NULL, false, canRenderTl)) show_render_confirm = true;
                ImGui::Separator();
                bool hasAnyMediaLayerMenu = useBgImage;
                if (!hasAnyMediaLayerMenu) {
                    for (const auto& ly : g_FormLayers) {
                        if (ly.layerType == LAYER_MEDIA && !ly.mediaPath.empty()) { hasAnyMediaLayerMenu = true; break; }
                    }
                }
                if (ImGui::MenuItem(Tr("활성 미디어 크롭 편집...", "Crop Active Media..."), NULL, show_crop_window, hasAnyMediaLayerMenu)) {
                    show_crop_window = !show_crop_window;
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Timeline")) {
                if (ImGui::MenuItem(Tr("타임라인 / 미디어 모드", "Timeline / Media Workstation"), "L", currentMode == MODE_MEDIA)) currentMode = MODE_MEDIA;
                if (ImGui::MenuItem(Tr("실시간 오디오 입력 모드", "Real-time Mic/Loopback Audio"), "L", currentMode == MODE_REALTIME)) {
                    currentMode = MODE_REALTIME; isMediaPlaying = false;
                }
                ImGui::Separator();
                if (ImGui::MenuItem(Tr("트랙 추가 (+ Add Track)", "Add Track"))) {
                    int nextNum = (int)g_PlaylistTracks.size() + 1;
                    g_PlaylistTracks.push_back({ "Track " + std::to_string(nextNum), 0, false, false, 64.0f });
                    RecordUndoHistoryIfChanged();
                }
                if (ImGui::MenuItem(Tr("그리드 스냅 전환 (Snap)", "Toggle Grid Snap"), "Backspace", u_snap_enabled)) {
                    SetTimelineSnapEnabled(!u_snap_enabled);
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Window")) {
                if (ImGui::MenuItem(Tr("모듈레이션 매트릭스 (Modulation Matrix)", "Modulation Matrix"), NULL, show_mod_matrix_window)) {
                    show_mod_matrix_window = !show_mod_matrix_window;
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Core Filter (20Hz - 20kHz)", NULL, show_filter_window)) show_filter_window = !show_filter_window;
                if (ImGui::MenuItem("Dynamics Limiter & Compressor", NULL, show_limiter_window)) show_limiter_window = !show_limiter_window;
                if (ImGui::MenuItem("External VST3 Effects Rack", NULL, show_vst_rack_window)) show_vst_rack_window = !show_vst_rack_window;
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Settings")) {
                if (ImGui::BeginMenu(Tr("Theme (테마)", "Theme"))) {
                    if (ImGui::MenuItem("Dark Mode", NULL, u_app_theme == 0)) {
                        u_app_theme = 0;
                        ApplyStudioTheme();
                        SaveAppSettings();
                    }
                    if (ImGui::MenuItem("Light Mode", NULL, u_app_theme == 1)) {
                        u_app_theme = 1;
                        ApplyStudioTheme();
                        SaveAppSettings();
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(Tr("Language (언어)", "Language"))) {
                    if (ImGui::MenuItem(Tr("한국어 (Korean)", "Korean"), NULL, u_app_language == 0)) {
                        u_app_language = 0;
                        SaveAppSettings();
                    }
                    if (ImGui::MenuItem("English", NULL, u_app_language == 1)) {
                        u_app_language = 1;
                        SaveAppSettings();
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(Tr("Spacebar Behavior (스페이스바 동작)", "Spacebar Behavior"))) {
                    if (ImGui::MenuItem("Play / Pause", NULL, u_spacebar_behavior == 0)) {
                        u_spacebar_behavior = 0;
                        SaveAppSettings();
                    }
                    if (ImGui::MenuItem("Play / Stop", NULL, u_spacebar_behavior == 1)) {
                        u_spacebar_behavior = 1;
                        SaveAppSettings();
                    }
                    ImGui::EndMenu();
                }
                ImGui::Separator();
                if (ImGui::MenuItem(Tr("고급 모드 (파라미터 입력 제한 해제)", "Advanced Mode (Unlock Parameter Limits)"), NULL, u_advanced_mode)) {
                    if (!u_advanced_mode) {
                        g_ShowAdvancedModeConfirmModal = true;
                    }
                    else {
                        u_advanced_mode = false;
                        SaveAppSettings();
                    }
                }
                ImGui::Separator();
                if (ImGui::MenuItem(Tr("성능 및 자원 설정 (Performance & Resources)...", "Performance & Resources..."))) {
                    show_perf_settings_modal = true;
                }
                ImGui::EndMenu();
            }

            // Part 1-5: 상단 메뉴바 Undo/Redo 버튼 & [ADV] 배지 & [HINT] 텍스트 픽셀 단위 완벽 수직 중앙 정렬 (ImDrawList 직접 렌더링)
            ImVec2 barPos = ImGui::GetWindowPos();
            float barWidth = ImGui::GetWindowWidth();
            float barHeight = ImGui::GetWindowHeight();
            float btnHeight = 20.0f;
            float centeredBtnY = std::floor((barHeight - btnHeight) * 0.5f);

            ImGui::SameLine(0, 14.0f);
            ImGui::SetCursorPosY(centeredBtnY);
            if (DrawStudioButton("Undo##TopBar", false, ImVec2(54, btnHeight), BTN_ACTION, Tr("마지막 작업 실행 취소 [Ctrl+Z]", "Undo last action [Ctrl+Z]."), g_UndoStack.size() > 1)) {
                PerformUndo();
            }
            ImGui::SameLine(0, 4.0f);
            ImGui::SetCursorPosY(centeredBtnY);
            if (DrawStudioButton("Redo##TopBar", false, ImVec2(54, btnHeight), BTN_ACTION, Tr("작업 다시 실행 [Ctrl+Y]", "Redo action [Ctrl+Y]."), !g_RedoStack.empty())) {
                PerformRedo();
            }
            if (u_advanced_mode) {
                ImGui::SameLine(0, 8.0f);
                ImGui::SetCursorPosY(centeredBtnY);
                if (DrawStudioButton("[ADV]##AdvTopBadge", true, ImVec2(50, btnHeight), BTN_DANGER,
                    Tr("고급 모드 활성화 중 (파라미터 입력 제한 해제) — 클릭하면 일반 안전 클램핑 모드로 복귀합니다.",
                       "Advanced Mode Active (Parameter limits unlocked) — Click to return to safe clamping mode."))) {
                    u_advanced_mode = false;
                    SaveAppSettings();
                }
            }

            ImDrawList* barDl = ImGui::GetWindowDrawList();
            float statusLocalX = std::max(ImGui::GetCursorPosX() + 18.0f, 560.0f);
            float statusScreenX = barPos.x + statusLocalX;
            float statusMaxX = barPos.x + barWidth - 8.0f;
            if (statusScreenX < statusMaxX) {
                float textH = ImGui::CalcTextSize("Ag").y;
                float textScreenY = std::floor(barPos.y + (barHeight - textH) * 0.5f);
                barDl->PushClipRect(ImVec2(statusScreenX, barPos.y), ImVec2(statusMaxX, barPos.y + barHeight), true);
                if (g_SaveStatusTimer > 0.0f) {
                    g_SaveStatusTimer -= io.DeltaTime;
                    std::string statusMsg = "[" + g_SaveStatusText + "]";
                    barDl->AddText(ImVec2(statusScreenX, textScreenY), T.semPlay, statusMsg.c_str());
                }
                else {
                    const char* hintTag = "[HINT]";
                    float tagW = ImGui::CalcTextSize(hintTag).x;
                    barDl->AddText(ImVec2(statusScreenX, textScreenY), T.accent, hintTag);
                    barDl->AddText(ImVec2(statusScreenX + tagW + 7.0f, textScreenY), T.textSecondary, g_HoverHintText.c_str());
                }
                barDl->PopClipRect();
            }
            ImGui::EndMainMenuBar();
        }
    }

    g_PrevRects = g_CurrRects; g_CurrRects.clear();
    ApplyGlassChromeToAllWindows();
    EnsureMainGlContextCurrent(window);
    ImGui::Render(); ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    if (!g_GlobalEyedropper.active) {
        glfwSwapBuffers(window);
    }
    isRenderingFrame = false;
}