#pragma once
#pragma warning(disable: 4819)
#include "AppState.h"
#include "AudioEngine.h"

// ====================================================================================
// --- 1. StudioThemePalette 기반 글래스 컨트롤 & 재생 헤드 디자인 시스템 ---
// ====================================================================================
inline void DrawGlassPanelSurface(ImDrawList* draw, ImVec2 p_min, ImVec2 p_max, ImU32 baseCol, ImU32 accentRimCol = 0, float rounding = 4.0f, uint8_t topSheenAlpha = 0) {
    if (p_max.x <= p_min.x + 1.0f || p_max.y <= p_min.y + 1.0f) return;
    const StudioThemePalette& T = GetTheme();
    if (accentRimCol == 0) accentRimCol = T.subtleRim;
    if (topSheenAlpha == 0) topSheenAlpha = T.sheenAlpha;

    draw->AddRectFilled(p_min, p_max, baseCol, rounding);

    // 미세한 상단 유리 광택 그라데이션 (AddRectFilledMultiColor)
    float insetX = std::min(1.5f, (p_max.x - p_min.x) * 0.15f);
    float sheenH = std::max(2.0f, (p_max.y - p_min.y) * 0.52f);
    ImU32 sheenTop = IM_COL32(255, 255, 255, topSheenAlpha);
    ImU32 sheenBot = IM_COL32(255, 255, 255, 0);
    draw->AddRectFilledMultiColor(
        ImVec2(p_min.x + insetX, p_min.y + 1.0f),
        ImVec2(p_max.x - insetX, p_min.y + sheenH),
        sheenTop, sheenTop, sheenBot, sheenBot);

    // 1px 상단 안쪽 하이라이트 (Dark: rgba(255,255,255,0.06), Light: rgba(255,255,255,0.85))
    float hlPad = std::min(rounding, (p_max.x - p_min.x) * 0.25f);
    draw->AddLine(
        ImVec2(p_min.x + hlPad, p_min.y + 1.0f),
        ImVec2(p_max.x - hlPad, p_min.y + 1.0f),
        T.topHighlight, 1.0f);

    // 안쪽 액센트 림 + 외곽 테두리
    draw->AddRect(ImVec2(p_min.x + 1.0f, p_min.y + 1.0f), ImVec2(p_max.x - 1.0f, p_max.y - 1.0f), accentRimCol, std::max(0.0f, rounding - 1.0f), 0, 1.0f);
    draw->AddRect(p_min, p_max, T.outerRim, rounding, 0, 1.0f);
}

// 테마 통일 5각형 실드 캡 + 1.0px 연속 중심선 + 왼쪽 방향 전용 그라데이션 글로우 재생 헤드
// (그리기 순서: 왼쪽 Glow -> 최상단 yTop~yBot 연속 1.0px 세로선 -> 상단 오각형 캡 순으로 끊김 없이 연결)
inline void DrawStudioPlayhead(ImDrawList* draw, float x, float yTop, float yBot, float capHalfW, float capRectH, float capTipH, float lineThickness = 1.0f, float leftGlowW = 16.0f) {
    const StudioThemePalette& T = GetTheme();
    float px = std::floor(x) + 0.5f;

    // 1) 왼쪽 방향 전용 글로우 + 2) 최상단 끝(yTop)부터 최하단(yBot)까지 끊김 없는 1.0px 세로선
    if (yBot > yTop) {
        if (leftGlowW > 0.5f) {
            ImU32 glowZero = (T.playheadColor & 0x00FFFFFF); // 완전 투명 (alpha = 0)
            ImU32 glowEdge = T.playheadGlow;                 // 반투명 (alpha ~0.29~0.33)
            draw->AddRectFilledMultiColor(
                ImVec2(px - leftGlowW, yTop),
                ImVec2(px, yBot),
                glowZero, glowEdge, glowEdge, glowZero);
        }
        draw->AddLine(ImVec2(px, yTop), ImVec2(px, yBot), T.playheadCore, lineThickness);
    }

    // 3) 5각형/실드형 상단 캡을 맨 위에 겹쳐 그려 세로선·글로우가 오각형 뒤쪽~상단 끝까지 연속 유지되도록 처리
    float midY = yTop + capRectH;
    float tipY = midY + capTipH;
    ImVec2 shield[5] = {
        ImVec2(px - capHalfW, yTop),
        ImVec2(px + capHalfW, yTop),
        ImVec2(px + capHalfW, midY),
        ImVec2(px, tipY),
        ImVec2(px - capHalfW, midY)
    };
    draw->AddConvexPolyFilled(shield, 5, T.playheadCapBot);
    draw->AddRectFilledMultiColor(
        ImVec2(px - capHalfW + 0.5f, yTop + 0.5f),
        ImVec2(px + capHalfW - 0.5f, midY + 0.5f),
        T.playheadCapTop, T.playheadCapTop, T.playheadCapBot, T.playheadCapBot);
    draw->AddLine(ImVec2(px - capHalfW + 1.0f, yTop + 1.0f), ImVec2(px + capHalfW - 1.0f, yTop + 1.0f), T.playheadCapRim, 1.0f);
    draw->AddPolyline(shield, 5, T.outerRim, ImDrawFlags_Closed, 1.0f);
}

// 테마 통일 정밀 슬라이스(Slice) 가이드 바 (1.25px 슬림 중심선 + 양방향 은은한 Glow + 글래스 시간 배지)
inline void DrawStudioSliceGuideBar(ImDrawList* draw, float x, float fullTopY, float fullBotY, float activeTopY, float activeBotY, float sliceSec) {
    const StudioThemePalette& T = GetTheme();
    float px = std::floor(x) + 0.5f;
    ImU32 glowZero = (T.sliceCore & 0x00FFFFFF);
    ImU32 softGlow = (T.sliceCore & 0x00FFFFFF) | (T.isLight ? 0x22000000 : 0x28000000);

    // 1) 전체 트랙 높이 미세 가이드 + 은은한 글로우
    if (fullBotY > fullTopY) {
        const float fullGlowW = 4.5f;
        draw->AddRectFilledMultiColor(ImVec2(px - fullGlowW, fullTopY), ImVec2(px, fullBotY), glowZero, softGlow, softGlow, glowZero);
        draw->AddRectFilledMultiColor(ImVec2(px, fullTopY), ImVec2(px + fullGlowW, fullBotY), softGlow, glowZero, glowZero, softGlow);
        draw->AddLine(ImVec2(px, fullTopY), ImVec2(px, fullBotY), T.sliceTrackGuide, 1.0f);
    }

    // 2) 활성 자르기 구간 양방향 글로우 + 1.25px 정밀 중심선
    float y0 = std::max(fullTopY, activeTopY);
    float y1 = std::min(fullBotY, activeBotY);
    if (y1 > y0) {
        const float glowHalfW = 9.0f;
        draw->AddRectFilledMultiColor(ImVec2(px - glowHalfW, y0), ImVec2(px, y1), glowZero, T.sliceGlow, T.sliceGlow, glowZero);
        draw->AddRectFilledMultiColor(ImVec2(px, y0), ImVec2(px + glowHalfW, y1), T.sliceGlow, glowZero, glowZero, T.sliceGlow);
        draw->AddLine(ImVec2(px, y0), ImVec2(px, y1), T.sliceCore, 1.25f);

        // 상/하단 소형 다이아몬드 정밀 마커
        auto drawDiamond = [&](float cy) {
            ImVec2 pts[4] = { ImVec2(px, cy - 3.5f), ImVec2(px + 3.5f, cy), ImVec2(px, cy + 3.5f), ImVec2(px - 3.5f, cy) };
            draw->AddConvexPolyFilled(pts, 4, T.sliceCore);
            draw->AddPolyline(pts, 4, T.outerRim, ImDrawFlags_Closed, 1.0f);
        };
        drawDiamond(y0);
        drawDiamond(y1);
    }

    // 3) 반투명 글래스 시간 배지
    char sl_buf[64];
    snprintf(sl_buf, sizeof(sl_buf), "SLICE @ %.2fs", sliceSec);
    ImVec2 tSz = ImGui::CalcTextSize(sl_buf);
    ImVec2 tagMin(px + 8.0f, std::clamp(y0 - 2.0f, fullTopY + 4.0f, std::max(fullTopY + 4.0f, fullBotY - tSz.y - 10.0f)));
    ImVec2 tagMax(tagMin.x + tSz.x + 12.0f, tagMin.y + tSz.y + 6.0f);
    DrawGlassPanelSurface(draw, tagMin, tagMax, T.sliceTagBg, (T.sliceCore & 0x00FFFFFF) | 0xB8000000, 4.0f, T.sheenAlpha);
    draw->AddText(ImVec2(tagMin.x + 6.0f, tagMin.y + 3.0f), T.sliceCore, sl_buf);
}

// 모든 활성 ImGui 창·패널·팝업·컨텍스트 메뉴·모달·툴팁에 통일된 글래스모피즘(1px 스펙큘러 하이라이트 + 외곽 깊이 드롭 섀도우) 적용
inline void ApplyGlassChromeToAllWindows() {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!ctx) return;
    const StudioThemePalette& T = GetTheme();
    const ImGuiIO& io = ImGui::GetIO();
    const ImGuiStyle& style = ImGui::GetStyle();

    for (int i = 0; i < ctx->Windows.Size; ++i) {
        ImGuiWindow* win = ctx->Windows[i];
        if (!win || !win->WasActive || win->Hidden || win->SkipItems) continue;
        if (win->Flags & ImGuiWindowFlags_NoBackground) continue;
        if (win->Name && (std::strstr(win->Name, "##MainMenuBar") != nullptr || std::strcmp(win->Name, "Fullscreen View") == 0)) continue;

        ImDrawList* dl = win->DrawList;
        if (!dl) continue;

        ImVec2 pMin = win->Pos;
        ImVec2 pMax(win->Pos.x + win->Size.x, win->Pos.y + win->Size.y);
        if (pMax.x - pMin.x < 16.0f || pMax.y - pMin.y < 16.0f) continue;

        bool isPopupOrModal = (win->Flags & (ImGuiWindowFlags_Popup | ImGuiWindowFlags_Modal | ImGuiWindowFlags_Tooltip)) != 0;
        bool isTooltip = (win->Flags & ImGuiWindowFlags_Tooltip) != 0;
        bool isDockedEdgePane = !isPopupOrModal && (win->Name && (
            std::strcmp(win->Name, "Inspector") == 0 ||
            std::strcmp(win->Name, "Composition (Render Preview)") == 0 ||
            std::strcmp(win->Name, "Timeline & Automation") == 0));

        float r = isPopupOrModal ? style.PopupRounding : style.WindowRounding;
        if (isMonitorFullscreen && isDockedEdgePane) r = 0.0f;

        // 3인자 PushClipRect 규격 엄수 (전체 화면 클립으로 창 외곽 드롭 섀도우 안전 렌더링)
        dl->PushClipRect(ImVec2(0.0f, 0.0f), io.DisplaySize, false);

        // 1) 팝업·컨텍스트 메뉴·모달·툴팁·플로팅 도구 창에 외곽 전용 깊이 드롭 섀도우 (내부 영역 비침범)
        if (isPopupOrModal || !isDockedEdgePane) {
            float sh = isTooltip ? 7.0f : (isPopupOrModal ? 12.0f : 10.0f);
            ImU32 shCol = T.glassShadow;
            ImU32 shMid = (shCol & 0x00FFFFFF) | (ImU32)(((shCol >> 24) * 55 / 100) << 24);
            ImU32 shZero = (shCol & 0x00FFFFFF);
            // 하단 그림자
            dl->AddRectFilledMultiColor(ImVec2(pMin.x + r * 0.5f, pMax.y), ImVec2(pMax.x - r * 0.5f, pMax.y + sh), shCol, shCol, shZero, shZero);
            // 우측 그림자
            dl->AddRectFilledMultiColor(ImVec2(pMax.x, pMin.y + r * 0.5f), ImVec2(pMax.x + sh * 0.85f, pMax.y - r * 0.5f), shMid, shZero, shZero, shMid);
            // 좌측 그림자
            dl->AddRectFilledMultiColor(ImVec2(pMin.x - sh * 0.65f, pMin.y + r * 0.5f), ImVec2(pMin.x, pMax.y - r * 0.5f), shZero, shMid, shMid, shZero);
            // 상단 림 그림자
            dl->AddRectFilledMultiColor(ImVec2(pMin.x + r * 0.5f, pMin.y - sh * 0.45f), ImVec2(pMax.x - r * 0.5f, pMin.y), shZero, shZero, shMid, shMid);
        }

        // 2) 상단 유리 스펙큘러 반사광 그라데이션 + 1px 상단 하이라이트 라인 + 미세 안쪽 유리 테두리
        float sheenH = std::min(14.0f, (pMax.y - pMin.y) * 0.28f);
        uint8_t topSheenA = T.isLight ? 68 : 11;
        dl->AddRectFilledMultiColor(
            ImVec2(pMin.x + 1.5f, pMin.y + 1.0f),
            ImVec2(pMax.x - 1.5f, pMin.y + sheenH),
            IM_COL32(255, 255, 255, topSheenA),
            IM_COL32(255, 255, 255, topSheenA),
            IM_COL32(255, 255, 255, 0),
            IM_COL32(255, 255, 255, 0));

        float hlInset = std::max(2.0f, r * 0.85f);
        if (pMax.x - pMin.x > hlInset * 2.0f + 4.0f) {
            dl->AddLine(ImVec2(pMin.x + hlInset, pMin.y + 1.0f), ImVec2(pMax.x - hlInset, pMin.y + 1.0f), T.topHighlight, 1.0f);
        }

        if (!isMonitorFullscreen || isPopupOrModal || !isDockedEdgePane) {
            ImU32 specRim = T.isLight ? IM_COL32(255, 255, 255, 165) : IM_COL32(255, 255, 255, 22);
            dl->AddRect(ImVec2(pMin.x + 1.0f, pMin.y + 1.0f), ImVec2(pMax.x - 1.0f, pMax.y - 1.0f), specRim, std::max(0.0f, r - 1.0f), 0, 1.0f);
        }

        dl->PopClipRect();
    }
}

// ====================================================================================
// --- 4단계 계층 깊이(Depth 0~3) Inspector 섹션 래퍼 (기본 접힘 + 왼쪽 2px 악센트 바) ---
// ====================================================================================
struct InspectorDepthScope {
    ImVec2 bodyMin = ImVec2(0, 0);
    float boxRightX = 0.0f;
    float prevWorkRectMaxX = 0.0f;
    float prevContentMaxX = 0.0f;
    bool open = false;
};

inline void DrawWrappedHintText(ImU32 col, const char* text) {
    if (!text || text[0] == '\0') return;
    ImGui::PushStyleColor(ImGuiCol_Text, ColU32ToVec4(col));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

// 긴 파일명·레이어명·플러그인명이 우측 경계를 넘지 않도록 폭에 맞춰 클리핑하고 호버 시 전체 텍스트 툴팁 제공
inline void DrawClippedTextWithTooltip(ImU32 col, const char* text, const char* fullTooltip = nullptr, float maxW = -1.0f) {
    if (!text || text[0] == '\0') return;
    float availW = (maxW > 0.0f) ? maxW : std::max(24.0f, ImGui::GetContentRegionAvail().x);
    ImVec2 textSz = ImGui::CalcTextSize(text);
    float drawW = std::min(availW, textSz.x + 2.0f);
    float drawH = std::max(ImGui::GetFontSize(), ImGui::GetFrameHeight() * 0.85f);
    ImVec2 pMin = ImGui::GetCursorScreenPos();
    ImVec2 pMax(pMin.x + drawW, pMin.y + drawH);
    ImGui::Dummy(ImVec2(drawW, drawH));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(pMin, ImVec2(pMin.x + availW, pMax.y), true);
    float ty = std::floor(pMin.y + (drawH - textSz.y) * 0.5f);
    dl->AddText(ImVec2(pMin.x, ty), col, text);
    dl->PopClipRect();
    if (ImGui::IsItemHovered() && (textSz.x > availW - 2.0f || fullTooltip != nullptr)) {
        ImGui::SetTooltip("%s", fullTooltip ? fullTooltip : text);
    }
}

// 현재 줄 남은 폭이 부족할 경우 자동으로 다음 줄로 줄바꿈하는 안전 SameLine 헬퍼
inline void SameLineIfFits(float nextItemW, float gap = 6.0f) {
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    if (!win) { ImGui::SameLine(0.0f, gap); return; }
    float nextX = win->DC.CursorPosPrevLine.x + gap;
    float remain = win->WorkRect.Max.x - nextX;
    if (remain >= nextItemW) {
        ImGui::SameLine(0.0f, gap);
    }
}

// 모든 플로팅 도구 창 공통 ESC 닫기 헬퍼 (텍스트 입력 중·하위 팝업/콤보 열림 시 안전 무시)
inline bool HandleFloatingWindowEscClose(bool* pOpen) {
    if (!pOpen || !(*pOpen)) return false;
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)
        && !ImGui::GetIO().WantTextInput
        && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)
        && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        *pOpen = false;
        return true;
    }
    return false;
}

inline InspectorDepthScope BeginInspectorDepthSection(const char* label) {
    const StudioThemePalette& T = GetTheme();
    InspectorDepthScope s;
    ImGui::PushStyleColor(ImGuiCol_Header, ColU32ToVec4(T.depth1));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ColU32ToVec4(T.isLight ? T.sliderGrab : T.depth2));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ColU32ToVec4(T.isLight ? T.sliderGrabHover : T.tintAccentBg));
    // 모든 세부 섹션은 앱 최초 실행 시 기본 접힘(Collapsed) 상태로 시작
    s.open = ImGui::CollapsingHeader(label, ImGuiTreeNodeFlags_None);
    ImGui::PopStyleColor(3);
    if (s.open) {
        s.bodyMin = ImGui::GetCursorScreenPos();
        ImGuiWindow* win = ImGui::GetCurrentWindow();
        float sbReserve = (win && win->ScrollbarY) ? 4.0f : (ImGui::GetStyle().ScrollbarSize + 4.0f);
        float availW = std::max(120.0f, ImGui::GetContentRegionAvail().x - sbReserve);
        s.boxRightX = s.bodyMin.x + availW;
        float innerMaxX = std::max(s.bodyMin.x + 100.0f, s.boxRightX - 10.0f);
        if (win) {
            s.prevWorkRectMaxX = win->WorkRect.Max.x;
            s.prevContentMaxX = win->ContentRegionRect.Max.x;
            win->WorkRect.Max.x = std::min(win->WorkRect.Max.x, innerMaxX);
            win->ContentRegionRect.Max.x = std::min(win->ContentRegionRect.Max.x, innerMaxX);
        }
        ImGui::Indent(11.0f);
        float innerW = std::max(100.0f, innerMaxX - (s.bodyMin.x + 11.0f));
        ImGui::PushItemWidth(std::max(100.0f, innerW * 0.54f));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ColU32ToVec4(T.depth3));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ColU32ToVec4(T.depth2));
        ImGui::Dummy(ImVec2(0.0f, 3.0f));
    }
    return s;
}

inline void EndInspectorDepthSection(const InspectorDepthScope& s) {
    if (!s.open) return;
    const StudioThemePalette& T = GetTheme();
    ImGui::Dummy(ImVec2(0.0f, 3.0f));
    ImGui::PopStyleColor(2);
    ImGui::PopItemWidth();
    ImGui::Unindent(11.0f);
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    if (win) {
        win->WorkRect.Max.x = s.prevWorkRectMaxX;
        win->ContentRegionRect.Max.x = s.prevContentMaxX;
    }
    ImVec2 bodyMax = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float xLeft = s.bodyMin.x + 2.0f;
    float xRight = std::max(xLeft + 24.0f, s.boxRightX);
    float yTop = s.bodyMin.y;
    float yBot = std::max(yTop + 4.0f, bodyMax.y - 2.0f);
    ImU32 accentBar = (T.accent & 0x00FFFFFF) | (T.isLight ? 0xCC000000 : 0xDC000000);
    ImU32 subTint = (T.depth2 & 0x00FFFFFF) | (T.isLight ? 0x26000000 : 0x24000000);
    dl->AddRectFilled(ImVec2(xLeft + 3.0f, yTop), ImVec2(xRight, yBot), subTint, 4.0f);
    dl->AddRect(ImVec2(xLeft + 3.0f, yTop), ImVec2(xRight, yBot), (T.depth3Border & 0x00FFFFFF) | 0x80000000, 4.0f, 0, 1.0f);
    dl->AddRectFilled(ImVec2(xLeft, yTop + 2.0f), ImVec2(xLeft + 2.0f, yBot - 2.0f), accentBar, 1.0f);
    ImGui::Dummy(ImVec2(0.0f, 3.0f));
}

inline void GetThemeClipPalette(int clipType, ImU32& outBg, ImU32& outBorder) {
    const StudioThemePalette& T = GetTheme();
    if (clipType == CLIP_AUDIO) {
        outBg = T.clipAudioBg;
        outBorder = T.clipAudioBorder;
    }
    else if (clipType == CLIP_AUTOMATION) {
        outBg = T.clipAutoBg;
        outBorder = T.clipAutoBorder;
    }
    else if (clipType == CLIP_LAYER) {
        outBg = T.isLight ? IM_COL32(118, 96, 178, 255) : IM_COL32(94, 78, 152, 255);
        outBorder = T.isLight ? IM_COL32(94, 74, 154, 255) : IM_COL32(142, 122, 206, 255);
    }
    else {
        outBg = T.clipMediaBg;
        outBorder = T.clipMediaBorder;
    }
}

enum StudioBtnRole {
    BTN_TOOL = 0,      // 도구 및 탭 선택 (Primary Accent 틴티드 글래스 + LED)
    BTN_TRANSPORT = 1, // 재생 (Play 틴티드 글래스 + LED)
    BTN_STOP = 2,      // 정지 (Stop 틴티드 글래스 + LED)
    BTN_STATE = 3,     // 상태 토글 - Pause, Snap, Solo, Slope 등 (State 틴티드 글래스 + LED)
    BTN_MUTE = 4,      // 뮤트 토글 (Stop/Mute 틴티드 글래스 + LED)
    BTN_ACTION = 5,    // 일반 실행 액션 - Undo, Redo, Add, Load, Pick
    BTN_DANGER = 6     // 삭제 / 초기화 액션
};

// 클래식 2단 유리 광택(Split Glossy Glass Bevel) 버튼 표면 렌더링 (Light: 아이스 스카이 블루 글래스 / Dark: 훈제 다크 글래스 + 파스텔 블루 글로우)
inline void DrawClassicGlossyButtonSurface(ImDrawList* draw, ImVec2 p_min, ImVec2 p_max, bool hovered, bool held, bool active, bool enabled, int role, float rounding = 4.5f) {
    if (p_max.x <= p_min.x + 1.0f || p_max.y <= p_min.y + 1.0f) return;
    const StudioThemePalette& T = GetTheme();
    auto dimCol = [](ImU32 c, uint8_t a) -> ImU32 { return (c & 0x00FFFFFF) | ((ImU32)a << 24); };

    ImU32 topA, topB, botA, botB, outerRim, innerRim;
    bool recessed = enabled && (held || (active && (role == BTN_TOOL || role == BTN_ACTION)));

    if (!enabled) {
        if (T.isLight) {
            topA = IM_COL32(238, 241, 245, 220); topB = IM_COL32(230, 234, 239, 220);
            botA = IM_COL32(223, 228, 234, 220); botB = IM_COL32(216, 222, 229, 220);
            outerRim = IM_COL32(174, 182, 194, 175); innerRim = IM_COL32(255, 255, 255, 110);
        }
        else {
            topA = IM_COL32(36, 40, 48, 195); topB = IM_COL32(30, 34, 41, 195);
            botA = IM_COL32(26, 29, 36, 195); botB = IM_COL32(22, 25, 31, 195);
            outerRim = IM_COL32(14, 17, 22, 175); innerRim = IM_COL32(255, 255, 255, 14);
        }
    }
    else if (T.isLight) {
        // Light Mode 클래식 2단 유리 광택
        if (held) {
            topA = IM_COL32(196, 229, 246, 255); topB = IM_COL32(176, 220, 243, 255); // #C4E5F6 -> #B0DCF3
            botA = IM_COL32(152, 209, 239, 255); botB = IM_COL32(172, 218, 243, 255); // #98D1EF -> #ACDAF3
            outerRim = IM_COL32(69, 125, 168, 255);
            innerRim = IM_COL32(255, 255, 255, 130);
        }
        else if (active && (role == BTN_TRANSPORT || role == BTN_STATE || role == BTN_MUTE || role == BTN_STOP || role == BTN_DANGER)) {
            if (role == BTN_TRANSPORT) {
                topA = IM_COL32(228, 248, 242, 255); topB = IM_COL32(206, 240, 231, 255);
                botA = IM_COL32(184, 230, 218, 255); botB = IM_COL32(198, 238, 228, 255);
                outerRim = dimCol(T.semPlay, 220);
            }
            else if (role == BTN_STATE) {
                topA = IM_COL32(254, 244, 224, 255); topB = IM_COL32(250, 232, 198, 255);
                botA = IM_COL32(244, 218, 172, 255); botB = IM_COL32(248, 228, 190, 255);
                outerRim = dimCol(T.semState, 220);
            }
            else {
                topA = IM_COL32(253, 234, 238, 255); topB = IM_COL32(248, 214, 220, 255);
                botA = IM_COL32(241, 194, 202, 255); botB = IM_COL32(246, 208, 215, 255);
                outerRim = dimCol(T.semStopMute, 220);
            }
            innerRim = IM_COL32(255, 255, 255, 200);
        }
        else if (active) {
            topA = IM_COL32(204, 232, 247, 255); topB = IM_COL32(184, 222, 244, 255);
            botA = IM_COL32(160, 212, 240, 255); botB = IM_COL32(178, 222, 245, 255);
            outerRim = IM_COL32(74, 130, 174, 255);
            innerRim = IM_COL32(255, 255, 255, 165);
        }
        else if (hovered) {
            if (role == BTN_DANGER || role == BTN_STOP) {
                topA = IM_COL32(254, 239, 242, 255); topB = IM_COL32(250, 224, 229, 255);
                botA = IM_COL32(245, 205, 212, 255); botB = IM_COL32(249, 218, 224, 255);
                outerRim = dimCol(T.semStopMute, 210);
            }
            else {
                // 클래식 아이스 스카이 블루 글래스 호버 글로우
                topA = IM_COL32(234, 246, 253, 255); topB = IM_COL32(217, 240, 252, 255); // #EAF6FD -> #D9F0FC
                botA = IM_COL32(190, 230, 253, 255); botB = IM_COL32(167, 217, 245, 255); // #BEE6FD -> #A7D9F5
                outerRim = IM_COL32(78, 136, 178, 255);                                  // 부드러운 스카이 림
            }
            innerRim = IM_COL32(255, 255, 255, 225);
        }
        else {
            // 기본 상태: #F6F8FA -> #E9EEF4 / #DCE3EC -> #CFD8E4 + #8C99AA
            topA = IM_COL32(246, 248, 250, 255); topB = IM_COL32(233, 238, 244, 255);
            botA = IM_COL32(220, 227, 236, 255); botB = IM_COL32(207, 216, 228, 255);
            outerRim = (role == BTN_DANGER) ? IM_COL32(178, 134, 144, 255) : IM_COL32(140, 153, 170, 255); // #8C99AA
            innerRim = IM_COL32(255, 255, 255, 212);
        }
    }
    else {
        // Dark Mode 훈제 유리(Smoked Glass) 2단 광택 + 파스텔 블루 글로우
        if (held) {
            topA = IM_COL32(34, 51, 71, 255); topB = IM_COL32(28, 43, 61, 255);          // #223347
            botA = IM_COL32(25, 39, 56, 255); botB = IM_COL32(32, 50, 72, 255);
            outerRim = T.accent;                                                         // #82B6EE
            innerRim = IM_COL32(130, 182, 238, 52);
        }
        else if (active && (role == BTN_TRANSPORT || role == BTN_STATE || role == BTN_MUTE || role == BTN_STOP || role == BTN_DANGER)) {
            if (role == BTN_TRANSPORT) {
                topA = IM_COL32(36, 70, 62, 255); topB = IM_COL32(28, 56, 50, 255);
                botA = IM_COL32(22, 46, 41, 255); botB = IM_COL32(28, 58, 52, 255);
                outerRim = dimCol(T.semPlay, 200);
            }
            else if (role == BTN_STATE) {
                topA = IM_COL32(74, 60, 36, 255); topB = IM_COL32(60, 48, 29, 255);
                botA = IM_COL32(48, 38, 22, 255); botB = IM_COL32(60, 48, 28, 255);
                outerRim = dimCol(T.semState, 200);
            }
            else {
                topA = IM_COL32(76, 40, 48, 255); topB = IM_COL32(62, 32, 39, 255);
                botA = IM_COL32(50, 26, 32, 255); botB = IM_COL32(62, 32, 40, 255);
                outerRim = dimCol(T.semStopMute, 200);
            }
            innerRim = IM_COL32(255, 255, 255, 34);
        }
        else if (active) {
            topA = IM_COL32(42, 60, 82, 255); topB = IM_COL32(34, 49, 68, 255);
            botA = IM_COL32(27, 40, 56, 255); botB = IM_COL32(35, 52, 73, 255);
            outerRim = T.accent;
            innerRim = IM_COL32(130, 182, 238, 60);
        }
        else if (hovered) {
            if (role == BTN_DANGER || role == BTN_STOP) {
                topA = IM_COL32(82, 44, 52, 255); topB = IM_COL32(66, 35, 42, 255);
                botA = IM_COL32(54, 28, 34, 255); botB = IM_COL32(68, 36, 44, 255);
                outerRim = dimCol(T.semStopMute, 220);
            }
            else {
                // 파스텔 블루 틴트 다크 글래스 글로우 (#3B4E66 -> #2F4258 / #24364B -> #2C435C, #82B6EE)
                topA = IM_COL32(59, 78, 102, 255); topB = IM_COL32(47, 66, 88, 255);
                botA = IM_COL32(36, 54, 75, 255);  botB = IM_COL32(44, 67, 92, 255);
                outerRim = T.accent;
            }
            innerRim = IM_COL32(255, 255, 255, 42);
        }
        else {
            // 기본 상태: #343B47 -> #292F3A / #212630 -> #1B2028, 외곽 #0E1116, 내부 상단 rgba(255,255,255,0.12)
            topA = IM_COL32(52, 59, 71, 255); topB = IM_COL32(41, 47, 58, 255);
            botA = IM_COL32(33, 38, 48, 255); botB = IM_COL32(27, 32, 40, 255);
            outerRim = (role == BTN_DANGER) ? IM_COL32(118, 52, 64, 255) : IM_COL32(14, 17, 22, 255); // #0E1116
            innerRim = IM_COL32(255, 255, 255, 31);                                                   // ~0.12
        }
    }

    // 둥근 모서리 베이스 채우기 + 내부 2단 스플릿 글래스 그라데이션 (모서리 넘침 방지 인셋)
    draw->AddRectFilled(p_min, p_max, botA, rounding);
    float midY = p_min.y + (p_max.y - p_min.y) * 0.50f;
    ImVec2 iMin(p_min.x + 1.0f, p_min.y + 1.0f);
    ImVec2 iMax(p_max.x - 1.0f, p_max.y - 1.0f);
    if (iMax.x > iMin.x + 1.0f && iMax.y > iMin.y + 1.0f) {
        draw->AddRectFilledMultiColor(iMin, ImVec2(iMax.x, midY), topA, topA, topB, topB);
        draw->AddRectFilledMultiColor(ImVec2(iMin.x, midY), iMax, botA, botA, botB, botB);

        // 눌림(Recessed) 상태: 상단 안쪽 깊이 그림자
        if (recessed) {
            ImU32 shTop = T.isLight ? IM_COL32(32, 68, 104, 58) : IM_COL32(0, 0, 0, 118);
            ImU32 shBot = T.isLight ? IM_COL32(32, 68, 104, 0)  : IM_COL32(0, 0, 0, 0);
            draw->AddRectFilledMultiColor(iMin, ImVec2(iMax.x, std::min(iMax.y, iMin.y + 5.5f)), shTop, shTop, shBot, shBot);
        }
        else {
            // 상단 1px 스펙큘러 하이라이트 라인 + 하단 1px 미세 반사광
            float hlPad = std::min(rounding, (p_max.x - p_min.x) * 0.20f);
            draw->AddLine(ImVec2(p_min.x + hlPad, p_min.y + 1.5f), ImVec2(p_max.x - hlPad, p_min.y + 1.5f), innerRim, 1.0f);
            ImU32 botGlow = T.isLight ? IM_COL32(255, 255, 255, 90) : IM_COL32(255, 255, 255, 16);
            draw->AddLine(ImVec2(p_min.x + hlPad, p_max.y - 1.5f), ImVec2(p_max.x - hlPad, p_max.y - 1.5f), botGlow, 1.0f);
        }
    }

    // 내부 1px 베벨 하이라이트 테두리 + 외곽 1px 선명한 테두리
    draw->AddRect(iMin, iMax, recessed ? dimCol(innerRim, T.isLight ? 95 : 28) : innerRim, std::max(0.0f, rounding - 1.0f), 0, 1.0f);
    draw->AddRect(p_min, p_max, outerRim, rounding, 0, 1.0f);
}

inline bool DrawStudioButton(const char* label, bool active, ImVec2 size, int role = BTN_TOOL, const char* hint_desc = nullptr, bool enabled = true) {
    const StudioThemePalette& T = GetTheme();
    // 매 프레임 std::string 힙 할당 제거: FindRenderedTextEnd로 라벨 표시 범위만 계산
    const char* dispBegin = label ? label : "";
    const char* dispEnd = ImGui::FindRenderedTextEnd(dispBegin);
    ImVec2 t_sz = ImGui::CalcTextSize(dispBegin, dispEnd);

    if (size.x < 0.0f) {
        size.x = std::max(24.0f, ImGui::GetContentRegionAvail().x);
    }
    else if (size.x == 0.0f) {
        size.x = std::ceil(t_sz.x + 18.0f);
    }
    if (size.y <= 0.0f) {
        size.y = ImGui::GetFrameHeight();
    }

    ImVec2 pos = ImGui::GetCursorScreenPos();
    if (!enabled) ImGui::BeginDisabled();
    ImGui::InvisibleButton(dispBegin, size);
    bool clicked = enabled && ImGui::IsItemClicked(0);
    bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
    bool held = enabled && ImGui::IsItemActive();
    if (!enabled) ImGui::EndDisabled();

    ImU32 text_col = enabled ? T.textPrimary : T.textDisabled;
    ImU32 led_col = 0;
    bool show_led = false;
    bool led_lit = false;
    auto dimColor = [](ImU32 c, uint8_t a) -> ImU32 { return (c & 0x00FFFFFF) | ((ImU32)a << 24); };

    if (enabled) {
        switch (role) {
        case BTN_TRANSPORT:
            show_led = true; led_lit = active;
            led_col = active ? T.semPlay : dimColor(T.semPlay, T.isLight ? 125 : 135);
            break;
        case BTN_STOP:
            show_led = true; led_lit = held || hovered;
            led_col = (held || hovered) ? T.semStopMute : dimColor(T.semStopMute, T.isLight ? 125 : 140);
            break;
        case BTN_STATE:
            show_led = true; led_lit = active;
            led_col = active ? T.semState : dimColor(T.semState, T.isLight ? 115 : 130);
            break;
        case BTN_MUTE:
            show_led = true; led_lit = active;
            led_col = active ? T.semStopMute : dimColor(T.semStopMute, T.isLight ? 115 : 130);
            break;
        case BTN_TOOL:
            show_led = active; led_lit = active; led_col = T.accent;
            break;
        default:
            break;
        }
    }

    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImVec2 p_max = ImVec2(pos.x + size.x, pos.y + size.y);
    DrawClassicGlossyButtonSurface(draw, pos, p_max, hovered, held, active, enabled, role, 4.5f);

    float textOffsetX = 0.0f;
    float textOffsetY = 0.0f;
    float pressOffsetY = (enabled && held) ? 0.5f : 0.0f;
    float clipLeft = pos.x + 3.0f;
    float clipRight = p_max.x - 3.0f;
    float clipBot = p_max.y - 1.5f;

    if (show_led && enabled) {
        bool canPlaceSideDot = (size.x - t_sz.x >= 22.0f) && (size.x >= 48.0f);
        if (canPlaceSideDot) {
            ImVec2 ledC(pos.x + 7.5f, pos.y + size.y * 0.5f + pressOffsetY);
            if (led_lit) {
                draw->AddCircleFilled(ledC, 3.5f, (led_col & 0x00FFFFFF) | 0x36000000, 12);
            }
            draw->AddCircleFilled(ledC, 2.0f, led_col, 12);
            textOffsetX = 4.0f;
            clipLeft = pos.x + 12.5f;
        }
        else {
            // 좁은 버튼: 글자 밑단과 절대 겹치지 않도록 1.5px 미니멀 하단 엣지 라인 + 텍스트 1px 상향 보정
            float barW = std::clamp(size.x * 0.36f, 6.0f, 14.0f);
            float bx1 = std::floor(pos.x + (size.x - barW) * 0.5f);
            float by = p_max.y - 2.6f;
            draw->AddRectFilled(ImVec2(bx1, by), ImVec2(bx1 + barW, by + 1.5f), led_col, 0.75f);
            textOffsetY = -1.0f;
            clipBot = by - 0.5f;
        }
    }

    draw->PushClipRect(ImVec2(clipLeft, pos.y + 1.0f), ImVec2(clipRight, clipBot), true);
    float tx = std::floor(pos.x + (size.x - t_sz.x) * 0.5f + textOffsetX);
    float ty = std::floor(pos.y + (size.y - t_sz.y) * 0.5f + textOffsetY + pressOffsetY);
    draw->AddText(ImVec2(tx, ty), text_col, dispBegin, dispEnd);
    draw->PopClipRect();

    if (hovered && hint_desc) g_HoverHintText = hint_desc;
    return clicked;
}

// 인터랙티브 DSP 시그널 체인 모듈 버튼 (고정 크기 + 클래식 유리 광택 + 활성화 LED)
inline bool DrawSignalChainModuleButton(const char* id, const char* label, bool windowOpen, bool dspActive, ImVec2 size, const char* hint_desc = nullptr) {
    const StudioThemePalette& T = GetTheme();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(id, size);
    bool clicked = ImGui::IsItemClicked(0);
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();

    ImU32 text_col = (windowOpen || dspActive) ? T.textPrimary : T.textSecondary;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImVec2 p_max = ImVec2(pos.x + size.x, pos.y + size.y);
    DrawClassicGlossyButtonSurface(draw, pos, p_max, hovered, held, windowOpen, true, BTN_TOOL, 4.5f);

    ImVec2 t_sz = ImGui::CalcTextSize(label);
    float pressOffsetY = held ? 0.5f : 0.0f;
    float textX = pos.x + 8.0f;
    float textY = pos.y + (size.y - t_sz.y) * 0.5f + pressOffsetY;
    draw->AddText(ImVec2(textX, textY), text_col, label);

    ImVec2 ledC(p_max.x - 10.0f, pos.y + size.y * 0.5f + pressOffsetY);
    if (dspActive) {
        draw->AddCircleFilled(ledC, 5.0f, (T.accent & 0x00FFFFFF) | 0x3C000000, 14);
        draw->AddCircleFilled(ledC, 2.6f, T.accent, 14);
    }
    else {
        draw->AddCircleFilled(ledC, 2.5f, T.canvasBg, 12);
        draw->AddCircle(ledC, 2.5f, T.border, 12, 1.0f);
    }

    if (hovered && hint_desc) g_HoverHintText = hint_desc;
    return clicked;
}

// 간결한 글래스 상태 배지 (LED 도트 + 텍스트)
inline void DrawGlassStatusBadge(const char* text, ImU32 ledCol, ImU32 bgCol, ImU32 rimCol) {
    const StudioThemePalette& T = GetTheme();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 t_sz = ImGui::CalcTextSize(text);
    ImVec2 sz(t_sz.x + 22.0f, 20.0f);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImVec2 p_max(pos.x + sz.x, pos.y + sz.y);
    DrawGlassPanelSurface(draw, pos, p_max, bgCol, rimCol, 4.0f, T.sheenAlpha);
    ImVec2 ledC(pos.x + 8.5f, pos.y + sz.y * 0.5f);
    draw->AddCircleFilled(ledC, 4.2f, (ledCol & 0x00FFFFFF) | 0x3E000000, 12);
    draw->AddCircleFilled(ledC, 2.2f, ledCol, 12);
    draw->AddText(ImVec2(pos.x + 15.5f, pos.y + (sz.y - t_sz.y) * 0.5f), T.textPrimary, text);
    ImGui::Dummy(sz);
}

inline bool DrawCenteredToggleButton(const char* label, bool active, ImVec2 size, ImU32 active_bg_col, const char* hint_desc = nullptr) {
    int role = BTN_TOOL;
    if ((active_bg_col & 0xFF) < 50 && ((active_bg_col >> 8) & 0xFF) > 120) role = BTN_STATE;
    return DrawStudioButton(label, active, size, role, hint_desc, true);
}

// ====================================================================================
// --- 2. 미디어 및 타임라인 클립 자동 동기화 보장 ---
// ====================================================================================
inline int FindAvailableUniversalTrack(int preferredTrack = -1) {
    if (g_PlaylistTracks.empty()) {
        for (int i = 0; i < 6; ++i) {
            g_PlaylistTracks.push_back({ "Track " + std::to_string(i + 1), 0, false, false, 64.0f });
        }
    }
    if (preferredTrack >= 0 && preferredTrack < (int)g_PlaylistTracks.size()) return preferredTrack;
    for (size_t t = 0; t < g_PlaylistTracks.size(); ++t) {
        bool occupied = false;
        for (const auto& c : g_PlaylistClips) {
            if (c.trackIdx == (int)t) { occupied = true; break; }
        }
        if (!occupied) return (int)t;
    }
    int newIdx = (int)g_PlaylistTracks.size();
    g_PlaylistTracks.push_back({ "Track " + std::to_string(newIdx + 1), 0, false, false, 64.0f });
    return newIdx;
}

inline void AutoSyncMediaToTimeline() {
    if (g_PlaylistTracks.empty()) {
        for (int i = 0; i < 6; ++i) {
            g_PlaylistTracks.push_back({ "Track " + std::to_string(i + 1), 0, false, false, 64.0f });
        }
    }
    if (mediaDurationSec < 1.0f && fullAudioPCM.empty()) {
        mediaDurationSec = 120.0f;
    }
}

// ====================================================================================
// --- 3. 정교한 창 자석 스냅 (Workstation Move & Resize Magnetic Snap Engine) ---
// ====================================================================================
struct WindowRect { ImGuiID id; float x1, y1, x2, y2; };
inline std::vector<WindowRect> g_PrevRects;
inline std::vector<WindowRect> g_CurrRects;

inline void ApplyMagneticSnap(int screen_w, int screen_h, float min_win_w = 120.0f, float min_win_h = 80.0f) {
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    ImGuiID winId = win ? win->ID : 0;
    ImVec2 pos = ImGui::GetWindowPos();
    ImVec2 size = ImGui::GetWindowSize();
    size_t myRectIdx = g_CurrRects.size();
    g_CurrRects.push_back({ winId, pos.x, pos.y, pos.x + size.x, pos.y + size.y });

    if (!win) return;

    ImGuiIO& io = ImGui::GetIO();
    ImGuiContext* g = ImGui::GetCurrentContext();
    ImGuiID activeId = g ? g->ActiveId : 0;
    bool is_moving_this = (g && g->MovingWindow == win);
    bool is_released = ImGui::IsMouseReleased(0);

    bool curMoveL = false, curMoveR = false, curMoveT = false, curMoveB = false;
    bool is_resizing_this = false;
    if (!(win->Flags & ImGuiWindowFlags_AlwaysAutoResize)) {
        if (win->ResizeBorderHeld != -1) {
            is_resizing_this = true;
            if (win->ResizeBorderHeld == ImGuiDir_Left) curMoveL = true;
            else if (win->ResizeBorderHeld == ImGuiDir_Right) curMoveR = true;
            else if (win->ResizeBorderHeld == ImGuiDir_Up) curMoveT = true;
            else if (win->ResizeBorderHeld == ImGuiDir_Down) curMoveB = true;
        }
        if (activeId != 0) {
            if (activeId == ImGui::GetWindowResizeBorderID(win, ImGuiDir_Left)) { is_resizing_this = true; curMoveL = true; }
            else if (activeId == ImGui::GetWindowResizeBorderID(win, ImGuiDir_Right)) { is_resizing_this = true; curMoveR = true; }
            else if (activeId == ImGui::GetWindowResizeBorderID(win, ImGuiDir_Up)) { is_resizing_this = true; curMoveT = true; }
            else if (activeId == ImGui::GetWindowResizeBorderID(win, ImGuiDir_Down)) { is_resizing_this = true; curMoveB = true; }
            else {
                for (int c = 0; c < 4; ++c) {
                    if (activeId == ImGui::GetWindowResizeCornerID(win, c)) {
                        is_resizing_this = true;
                        ImVec2 clickPos = io.MouseClickedPos[0];
                        ImVec2 center(pos.x + size.x * 0.5f, pos.y + size.y * 0.5f);
                        if (clickPos.x < center.x) curMoveL = true; else curMoveR = true;
                        if (clickPos.y < center.y) curMoveT = true; else curMoveB = true;
                        break;
                    }
                }
            }
        }
    }

    static ImGuiID snapWinId = 0;
    static int snapMode = 0; // 0: None, 1: Move, 2: Resize
    static ImGuiID snapResizeActiveId = 0;
    static bool snapMoveL = false, snapMoveR = false, snapMoveT = false, snapMoveB = false;
    static ImVec2 dragAnchorMouse = ImVec2(0.0f, 0.0f);
    static ImVec2 dragAnchorPos = ImVec2(0.0f, 0.0f);
    static ImVec2 dragAnchorSize = ImVec2(0.0f, 0.0f);

    if (is_moving_this) {
        if (snapWinId != winId || snapMode != 1) {
            snapWinId = winId;
            snapMode = 1;
            snapResizeActiveId = 0;
            dragAnchorMouse = io.MousePos;
            dragAnchorPos = pos;
            dragAnchorSize = size;
        }
    }
    else if (is_resizing_this) {
        if (snapWinId != winId || snapMode != 2 || snapResizeActiveId != activeId) {
            snapWinId = winId;
            snapMode = 2;
            snapResizeActiveId = activeId;
            snapMoveL = curMoveL;
            snapMoveR = curMoveR;
            snapMoveT = curMoveT;
            snapMoveB = curMoveB;
            dragAnchorMouse = io.MousePos;
            dragAnchorPos = pos;
            dragAnchorSize = size;
        }
    }

    if (snapWinId != winId || snapMode == 0) {
        if (!ImGui::IsMouseDown(0) && !is_released) {
            snapWinId = 0;
            snapMode = 0;
            snapResizeActiveId = 0;
        }
        return;
    }

    bool activeNow = (snapMode == 1 && is_moving_this) || (snapMode == 2 && is_resizing_this);
    if (!activeNow) {
        if (is_released || !ImGui::IsMouseDown(0)) {
            snapWinId = 0;
            snapMode = 0;
            snapResizeActiveId = 0;
        }
        return;
    }

    // Alt 키를 누르면 일시적으로 자석 스냅 해제
    if (io.KeyAlt) return;

    const float snapDist = 10.0f;
    float workLeft = 0.0f;
    float workRight = (float)screen_w;
    float workTop = ImGui::GetFrameHeight();
    float workBottom = (float)screen_h;

    struct SnapAxisLine { float coord; float spanA; float spanB; };
    static std::vector<SnapAxisLine> xLines;
    static std::vector<SnapAxisLine> yLines;
    xLines.clear();
    yLines.clear();

    xLines.push_back({ workLeft, workTop, workBottom });
    xLines.push_back({ workRight, workTop, workBottom });
    yLines.push_back({ workTop, workLeft, workRight });
    yLines.push_back({ workBottom, workLeft, workRight });

    for (const auto& other : g_PrevRects) {
        if (other.id == winId) continue;
        xLines.push_back({ other.x1, other.y1, other.y2 });
        xLines.push_back({ other.x2, other.y1, other.y2 });
        yLines.push_back({ other.y1, other.x1, other.x2 });
        yLines.push_back({ other.y2, other.x1, other.x2 });
    }

    float dx = io.MousePos.x - dragAnchorMouse.x;
    float dy = io.MousePos.y - dragAnchorMouse.y;
    float nx1 = pos.x, ny1 = pos.y, nx2 = pos.x + size.x, ny2 = pos.y + size.y;
    bool snappedX = false, snappedY = false;
    float guideX = 0.0f, guideY = 0.0f;
    float guideXSpanA = workTop, guideXSpanB = workBottom;
    float guideYSpanA = workLeft, guideYSpanB = workRight;

    if (snapMode == 1) {
        // 실시간 Sticky Move Snap: 언스냅 원시 좌표 기준으로 임계값(10px) 이내면 즉시 밀착, 벗어나면 부드럽게 이탈
        float rawX = dragAnchorPos.x + dx;
        float rawY = dragAnchorPos.y + dy;
        float curW = size.x, curH = size.y;
        float targetX = rawX, targetY = rawY;
        float bestDx = snapDist + 0.01f;
        float bestDy = snapDist + 0.01f;

        for (const auto& xl : xLines) {
            float dLeft = std::abs(rawX - xl.coord);
            if (dLeft <= snapDist && dLeft < bestDx) {
                bestDx = dLeft; targetX = xl.coord; snappedX = true;
                guideX = xl.coord; guideXSpanA = std::min(rawY, xl.spanA); guideXSpanB = std::max(rawY + curH, xl.spanB);
            }
            float dRight = std::abs((rawX + curW) - xl.coord);
            if (dRight <= snapDist && dRight < bestDx) {
                bestDx = dRight; targetX = xl.coord - curW; snappedX = true;
                guideX = xl.coord; guideXSpanA = std::min(rawY, xl.spanA); guideXSpanB = std::max(rawY + curH, xl.spanB);
            }
        }
        for (const auto& yl : yLines) {
            float dTop = std::abs(rawY - yl.coord);
            if (dTop <= snapDist && dTop < bestDy) {
                bestDy = dTop; targetY = yl.coord; snappedY = true;
                guideY = yl.coord; guideYSpanA = std::min(targetX, yl.spanA); guideYSpanB = std::max(targetX + curW, yl.spanB);
            }
            float dBot = std::abs((rawY + curH) - yl.coord);
            if (dBot <= snapDist && dBot < bestDy) {
                bestDy = dBot; targetY = yl.coord - curH; snappedY = true;
                guideY = yl.coord; guideYSpanA = std::min(targetX, yl.spanA); guideYSpanB = std::max(targetX + curW, yl.spanB);
            }
        }
        nx1 = std::floor(targetX + 0.5f);
        ny1 = std::floor(targetY + 0.5f);
        nx2 = nx1 + curW;
        ny2 = ny1 + curH;

        if (snappedX || snappedY) {
            ImGui::SetWindowPos(win, ImVec2(nx1, ny1), ImGuiCond_Always);
            g_CurrRects[myRectIdx] = { winId, nx1, ny1, nx2, ny2 };
        }
    }
    else if (snapMode == 2) {
        // 실시간 Sticky Resize Snap: 이동 중인 경계선만 10px 이내에서 즉시 밀착
        float minW = std::max({ ImGui::GetStyle().WindowMinSize.x, min_win_w, 120.0f });
        float minH = std::max({ ImGui::GetStyle().WindowMinSize.y, min_win_h, 80.0f });
        float anchorX2 = dragAnchorPos.x + dragAnchorSize.x;
        float anchorY2 = dragAnchorPos.y + dragAnchorSize.y;

        float rawX1 = snapMoveL ? std::min(anchorX2 - minW, dragAnchorPos.x + dx) : dragAnchorPos.x;
        float rawX2 = snapMoveR ? std::max(dragAnchorPos.x + minW, anchorX2 + dx) : anchorX2;
        float rawY1 = snapMoveT ? std::min(anchorY2 - minH, dragAnchorPos.y + dy) : dragAnchorPos.y;
        float rawY2 = snapMoveB ? std::max(dragAnchorPos.y + minH, anchorY2 + dy) : anchorY2;
        nx1 = rawX1; nx2 = rawX2; ny1 = rawY1; ny2 = rawY2;

        float bestDx = snapDist + 0.01f;
        float bestDy = snapDist + 0.01f;

        if (snapMoveL && !snapMoveR) {
            for (const auto& xl : xLines) {
                float d = std::abs(rawX1 - xl.coord);
                if (d <= snapDist && d < bestDx && (anchorX2 - xl.coord) >= minW) {
                    bestDx = d; nx1 = xl.coord; snappedX = true;
                    guideX = xl.coord; guideXSpanA = std::min(ny1, xl.spanA); guideXSpanB = std::max(ny2, xl.spanB);
                }
            }
        }
        else if (snapMoveR && !snapMoveL) {
            for (const auto& xl : xLines) {
                float d = std::abs(rawX2 - xl.coord);
                if (d <= snapDist && d < bestDx && (xl.coord - dragAnchorPos.x) >= minW) {
                    bestDx = d; nx2 = xl.coord; snappedX = true;
                    guideX = xl.coord; guideXSpanA = std::min(ny1, xl.spanA); guideXSpanB = std::max(ny2, xl.spanB);
                }
            }
        }

        if (snapMoveT && !snapMoveB) {
            for (const auto& yl : yLines) {
                float d = std::abs(rawY1 - yl.coord);
                if (d <= snapDist && d < bestDy && (anchorY2 - yl.coord) >= minH) {
                    bestDy = d; ny1 = yl.coord; snappedY = true;
                    guideY = yl.coord; guideYSpanA = std::min(nx1, yl.spanA); guideYSpanB = std::max(nx2, yl.spanB);
                }
            }
        }
        else if (snapMoveB && !snapMoveT) {
            for (const auto& yl : yLines) {
                float d = std::abs(rawY2 - yl.coord);
                if (d <= snapDist && d < bestDy && (yl.coord - dragAnchorPos.y) >= minH) {
                    bestDy = d; ny2 = yl.coord; snappedY = true;
                    guideY = yl.coord; guideYSpanA = std::min(nx1, yl.spanA); guideYSpanB = std::max(nx2, yl.spanB);
                }
            }
        }

        if (snappedX || snappedY) {
            nx1 = std::floor(nx1 + 0.5f); ny1 = std::floor(ny1 + 0.5f);
            nx2 = std::floor(nx2 + 0.5f); ny2 = std::floor(ny2 + 0.5f);
            ImGui::SetWindowPos(win, ImVec2(nx1, ny1), ImGuiCond_Always);
            ImGui::SetWindowSize(win, ImVec2(std::max(minW, nx2 - nx1), std::max(minH, ny2 - ny1)), ImGuiCond_Always);
            g_CurrRects[myRectIdx] = { winId, nx1, ny1, nx2, ny2 };
        }
    }

    // 절제된 시각 피드백: 스냅이 걸린 맞닿은 경계 구간에만 1.0px 단일 헤어라인 가이드선 표시 (박스/원/강렬한 원색 없음)
    if ((snappedX || snappedY) && !is_released) {
        const StudioThemePalette& T = GetTheme();
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        ImU32 hairlineCol = T.isLight
            ? ((T.accent & 0x00FFFFFF) | 0x9E000000)
            : ((T.textSecondary & 0x00FFFFFF) | 0xA8000000);
        if (snappedX) {
            float xLinePx = std::floor(guideX) + 0.5f;
            fg->AddLine(ImVec2(xLinePx, guideXSpanA), ImVec2(xLinePx, guideXSpanB), hairlineCol, 1.0f);
        }
        if (snappedY) {
            float yLinePx = std::floor(guideY) + 0.5f;
            fg->AddLine(ImVec2(guideYSpanA, yLinePx), ImVec2(guideYSpanB, yLinePx), hairlineCol, 1.0f);
        }
    }

    if (is_released || !ImGui::IsMouseDown(0)) {
        snapWinId = 0;
        snapMode = 0;
        snapResizeActiveId = 0;
    }
}

// ====================================================================================
// --- 4. 슬라이더 / 노브 우클릭 컨텍스트 메뉴 & 오토메이션 연결 ---
// ====================================================================================
inline bool AttachControlContextMenu(const char* label, float* p_val, float v_min, float v_max, float default_val, const char* unit_fmt = "%.2f", const char* param_name_override = nullptr) {
    char cleanBuf[128];
    if (param_name_override && param_name_override[0] != '\0') {
        snprintf(cleanBuf, sizeof(cleanBuf), "%s", param_name_override);
    }
    else {
        const char* hp = label ? std::strstr(label, "##") : nullptr;
        if (hp) {
            size_t len = (size_t)(hp - label);
            if (len >= sizeof(cleanBuf)) len = sizeof(cleanBuf) - 1;
            std::memcpy(cleanBuf, label, len);
            cleanBuf[len] = '\0';
        }
        else {
            snprintf(cleanBuf, sizeof(cleanBuf), "%s", label ? label : "");
        }
    }
    if (cleanBuf[0] == '\0') {
        if (auto* existing = FindAutomatableParamByPtr(p_val)) {
            snprintf(cleanBuf, sizeof(cleanBuf), "%s", existing->name.c_str());
        }
        else if (label) {
            const char* hp = std::strstr(label, "##");
            snprintf(cleanBuf, sizeof(cleanBuf), "%s", hp ? (hp + 2) : label);
        }
    }

    // 이미 등록된 포인터면 매 프레임 문자열 생성 없이 O(1) 해시 조회로 스킵 (힙 할당 제거)
    if (!FindAutomatableParamByPtr(p_val)) {
        RegisterAutomatableParam(cleanBuf, p_val, v_min, v_max, default_val, unit_fmt);
    }

    if (ImGui::IsItemDeactivatedAfterEdit()) {
        RecordUndoHistoryIfChanged();
    }

    // 1) Drag & Drop 모듈레이션 타겟 ("MOD_SOURCE" 드롭 시 활성 레이어 ID 기반 고유 키로 라우팅 생성)
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MOD_SOURCE")) {
            if (payload->DataSize == sizeof(int)) {
                int srcIdx = *(const int*)payload->Data;
                std::string scopedKey = ResolveScopedParamKeyForActiveLayer(p_val, cleanBuf);
                AddModulationRoute(srcIdx, scopedKey, 0.25f);
            }
        }
        ImGui::EndDragDropTarget();
    }

    // 2) 슬라이더/노브 위 실시간 모듈레이션 범위 & 최종값(effectiveValue) 오버레이
    if (const ModParamEvalInfo* mEval = GetParamModEval(p_val)) {
        ImVec2 rMin = ImGui::GetItemRectMin();
        ImVec2 rMax = ImGui::GetItemRectMax();
        float span = std::max(0.0001f, v_max - v_min);
        float w = std::max(1.0f, rMax.x - rMin.x);
        float tBase = std::clamp((mEval->baseVal - v_min) / span, 0.0f, 1.0f);
        float tEff  = std::clamp((mEval->effectiveVal - v_min) / span, 0.0f, 1.0f);
        float tLo   = std::clamp((mEval->minModVal - v_min) / span, 0.0f, 1.0f);
        float tHi   = std::clamp((mEval->maxModVal - v_min) / span, 0.0f, 1.0f);

        const StudioThemePalette& T = GetTheme();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float barY0 = rMax.y - 3.5f;
        float barY1 = rMax.y - 1.0f;
        ImU32 rangeCol = (T.modOverlay & 0x00FFFFFF) | 0x62000000;
        ImU32 liveCol  = T.modOverlay;
        dl->AddRectFilled(ImVec2(rMin.x + tLo * w, barY0), ImVec2(rMin.x + tHi * w, barY1), rangeCol, 1.0f);
        float x0 = rMin.x + std::min(tBase, tEff) * w;
        float x1 = rMin.x + std::max(tBase, tEff) * w;
        dl->AddRectFilled(ImVec2(x0, barY0), ImVec2(std::max(x0 + 2.0f, x1), barY1), liveCol, 1.0f);
        float effX = rMin.x + tEff * w;
        dl->AddLine(ImVec2(effX, rMin.y + 2.0f), ImVec2(effX, rMax.y - 1.0f), liveCol, 1.6f);
    }

    // 2.5) 12단계-B1: 수식 표현식(Expression) 활성 배지 ("fx") 표시 (슬라이더 트랙 우측 내부에 배치해 라벨·중앙 수치와 겹침 방지)
    if (const ParamExpression* pExpr = FindParamExpressionByPtr(p_val)) {
        if (pExpr->enabled) {
            ImVec2 rMin = ImGui::GetItemRectMin();
            ImVec2 rMax = ImGui::GetItemRectMax();
            const ImGuiStyle& st = ImGui::GetStyle();
            const char* dispEnd = label ? ImGui::FindRenderedTextEnd(label) : nullptr;
            float lblW = (label && dispEnd && dispEnd > label)
                ? (st.ItemInnerSpacing.x + ImGui::CalcTextSize(label, dispEnd).x)
                : 0.0f;
            float trackRightX = (rMax.x - rMin.x - lblW >= 32.0f) ? (rMax.x - lblW) : rMax.x;
            const StudioThemePalette& T = GetTheme();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImU32 badgeBg = pExpr->valid
                ? ((T.accent & 0x00FFFFFF) | 0xDC000000)
                : ((T.semStopMute & 0x00FFFFFF) | 0xE6000000);
            float bw = 18.0f, bh = 14.0f;
            ImVec2 bMin(std::max(rMin.x + 2.0f, trackRightX - bw - 3.0f), std::floor(rMin.y + (rMax.y - rMin.y - bh) * 0.5f));
            ImVec2 bMax(bMin.x + bw, bMin.y + bh);
            dl->AddRectFilled(bMin, bMax, badgeBg, 3.0f);
            const char* bTxt = pExpr->valid ? "fx" : "!";
            ImVec2 bTxtSz = ImGui::CalcTextSize(bTxt);
            dl->AddText(ImVec2(std::floor(bMin.x + (bw - bTxtSz.x) * 0.5f), std::floor(bMin.y + (bh - bTxtSz.y) * 0.5f)), IM_COL32(255, 255, 255, 250), bTxt);
        }
    }

    bool modified = false;
    auto syncIfHsva = [&]() {
        if (p_val == &u_pt_hue || p_val == &u_pt_sat || p_val == &u_pt_val || p_val == &u_pt_alpha) {
            SyncHSVAToRGB();
        }
    };

    ImGuiIO& io = ImGui::GetIO();
    if (io.KeyAlt && ((ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) || ImGui::IsItemActivated())) {
        *p_val = default_val;
        ImGui::ClearActiveID();
        syncIfHsva();
        RecordUndoHistoryIfChanged();
        modified = true;
    }

    char popIdBuf[160];
    snprintf(popIdBuf, sizeof(popIdBuf), "AutoCtx##%s", label ? label : "p");
    if (ImGui::BeginPopupContextItem(popIdBuf)) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup();
        }
        const StudioThemePalette& T = GetTheme();
        std::string scopedKey = ResolveScopedParamKeyForActiveLayer(p_val, cleanBuf);
        std::string scopedDisp = FormatScopedParamDisplayName(scopedKey);
        char val_str[64];
        snprintf(val_str, sizeof(val_str), unit_fmt ? unit_fmt : "%.2f", *p_val);
        ImGui::TextColored(ColU32ToVec4(T.accent), "%s [%s]", scopedDisp.c_str(), val_str);
        ImGui::Separator();
        if (ImGui::MenuItem(Tr("오토메이션 클립 생성 (Create automation clip)", "Create automation clip"))) {
            CreateAutomationClipOnTimeline(scopedKey, p_val, v_min, v_max, default_val, unit_fmt);
        }
        {
            ParamExpression* curEx = FindParamExpressionByName(scopedKey);
            if (!curEx && active_form_layer_idx == 0) curEx = FindParamExpressionByName(cleanBuf);
            if (ImGui::MenuItem(curEx ? Tr("수식 표현식 편집 (Edit Expression) [fx]", "Edit Expression [fx]...") : Tr("수식 표현식 추가 (Edit Expression)...", "Edit Expression (fx)..."))) {
                OpenExpressionEditorForParam(curEx ? curEx->paramName : scopedKey);
            }
            if (curEx) {
                if (ImGui::MenuItem(curEx->enabled ? Tr("표현식 일시 정지 (Disable fx)", "Disable Expression") : Tr("표현식 활성화 (Enable fx)", "Enable Expression"))) {
                    curEx->enabled = !curEx->enabled;
                    RecordUndoHistoryIfChanged();
                }
                if (ImGui::MenuItem(Tr("표현식 삭제 (Remove fx)", "Remove Expression"))) {
                    RemoveParamExpressionByName(curEx->paramName);
                }
            }
        }
        if (ImGui::BeginMenu(Tr("모듈레이터 연결 (Link Modulator)", "Link Modulator"))) {
            for (int ms = 0; ms < MOD_SOURCE_COUNT; ++ms) {
                if (ImGui::MenuItem(GetModSourceFullName(ms))) {
                    AddModulationRoute(ms, scopedKey, 0.25f);
                }
            }
            if (GetParamModEval(p_val) != nullptr) {
                ImGui::Separator();
                if (ImGui::MenuItem(Tr("연결된 모듈레이션 모두 해제", "Unlink All Modulators"))) {
                    RemoveModulationRoutesForTarget(scopedKey);
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(Tr("기본값으로 리셋 (Reset to default)", "Reset to default"), "Alt+Click")) {
            *p_val = default_val;
            syncIfHsva();
            RecordUndoHistoryIfChanged();
            modified = true;
        }
        ImGui::Separator();
        if (ImGui::MenuItem(Tr("값 복사 (Copy value)", "Copy value"))) {
            g_ClipboardParamValue = (*p_val - v_min) / std::max(0.0001f, v_max - v_min);
            g_HasClipboardParamValue = true;
        }
        if (ImGui::MenuItem(Tr("값 붙여넣기 (Paste value)", "Paste value"), nullptr, false, g_HasClipboardParamValue)) {
            *p_val = v_min + std::clamp(g_ClipboardParamValue, 0.0f, 1.0f) * (v_max - v_min);
            syncIfHsva();
            RecordUndoHistoryIfChanged();
            modified = true;
        }
        ImGui::EndPopup();
    }
    return modified;
}

inline bool HandleAltClickResetInt(int* p_val, int default_val, bool recordUndo = true) {
    ImGuiIO& io = ImGui::GetIO();
    if (io.KeyAlt && ((ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) || ImGui::IsItemActivated())) {
        *p_val = default_val;
        ImGui::ClearActiveID();
        if (recordUndo) RecordUndoHistoryIfChanged();
        return true;
    }
    return false;
}

inline bool HandleAltClickResetFloat(float* p_val, float default_val, bool recordUndo = true) {
    ImGuiIO& io = ImGui::GetIO();
    if (io.KeyAlt && ((ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) || ImGui::IsItemActivated())) {
        *p_val = default_val;
        ImGui::ClearActiveID();
        if (recordUndo) RecordUndoHistoryIfChanged();
        return true;
    }
    return false;
}

// Part B-2: Dark / Light 모드 공통 파라미터 슬라이더 핸들 2단 입체 유리 광택(Glossy Glass Bevel) 오버레이
inline void DrawGlossySliderGrabOverlay(const char* label, float normT, const char* valueText, int intSpan = 0, float rightBadgeReservePx = 0.0f) {
    ImGuiID itemId = ImGui::GetItemID();
    if (ImGui::TempInputIsActive(itemId)) return; // 직접 텍스트 입력 중일 때는 오버레이 생략

    const StudioThemePalette& T = GetTheme();
    const ImGuiStyle& style = ImGui::GetStyle();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    if (!draw) return;

    ImVec2 itemMin = ImGui::GetItemRectMin();
    ImVec2 itemMax = ImGui::GetItemRectMax();
    const char* dispEnd = label ? ImGui::FindRenderedTextEnd(label) : nullptr;
    float labelW = (label && dispEnd && dispEnd > label)
        ? (style.ItemInnerSpacing.x + ImGui::CalcTextSize(label, dispEnd).x)
        : 0.0f;
    float frameW = (itemMax.x - itemMin.x) - labelW;
    float frameH = itemMax.y - itemMin.y;
    if (frameW < 18.0f || frameH < 8.0f) return;

    ImVec2 frameMin = itemMin;
    ImVec2 frameMax(itemMin.x + frameW, itemMax.y);

    const float grabPad = 2.0f;
    float sliderSz = frameW - grabPad * 2.0f;
    if (sliderSz <= 4.0f) return;
    float grabSz = style.GrabMinSize;
    if (intSpan > 0) {
        grabSz = std::max(sliderSz / (float)(intSpan + 1), style.GrabMinSize);
    }
    grabSz = std::min(grabSz, sliderSz);
    float usableSz = std::max(0.0f, sliderSz - grabSz);
    float grabCx = frameMin.x + grabPad + grabSz * 0.5f + std::clamp(normT, 0.0f, 1.0f) * usableSz;
    ImVec2 gMin(std::floor(grabCx - grabSz * 0.5f), frameMin.y + grabPad);
    ImVec2 gMax(std::floor(grabCx + grabSz * 0.5f), frameMax.y - grabPad);
    if (gMax.x <= gMin.x + 2.0f || gMax.y <= gMin.y + 2.0f) return;

    float grabRound = std::min(style.GrabRounding, (gMax.y - gMin.y) * 0.45f);
    float midY = gMin.y + (gMax.y - gMin.y) * 0.50f;
    bool isHov = ImGui::IsItemHovered();
    bool isAct = ImGui::IsItemActive();

    // 기본 핸들 색상(Light 연회색 / Dark 슬레이트) 위에 2단 입체 유리 광택 + 이중 테두리 오버레이
    ImU32 topGlossA = T.isLight
        ? IM_COL32(255, 255, 255, isAct ? 115 : (isHov ? 142 : 132))
        : IM_COL32(255, 255, 255, isAct ? 92 : (isHov ? 116 : 98));
    ImU32 topGlossB = T.isLight
        ? IM_COL32(255, 255, 255, 32)
        : IM_COL32(255, 255, 255, 22);
    ImU32 botShadeA = T.isLight
        ? IM_COL32(20, 28, 40, 22)
        : IM_COL32(0, 0, 0, 42);
    ImU32 botShadeB = T.isLight
        ? IM_COL32(20, 28, 40, 44)
        : IM_COL32(0, 0, 0, 74);

    ImVec2 giMin(gMin.x + 1.0f, gMin.y + 1.0f);
    ImVec2 giMax(gMax.x - 1.0f, gMax.y - 1.0f);
    if (giMax.x > giMin.x + 1.0f && giMax.y > giMin.y + 1.0f) {
        draw->PushClipRect(gMin, gMax, true);
        draw->AddRectFilledMultiColor(giMin, ImVec2(giMax.x, midY), topGlossA, topGlossA, topGlossB, topGlossB);
        draw->AddRectFilledMultiColor(ImVec2(giMin.x, midY), giMax, botShadeA, botShadeA, botShadeB, botShadeB);
        // 바닥 끝 1px 은은한 반사광
        ImU32 botRimGlow = T.isLight ? IM_COL32(255, 255, 255, 110) : IM_COL32(255, 255, 255, 34);
        draw->AddLine(ImVec2(giMin.x + 1.0f, giMax.y - 0.5f), ImVec2(giMax.x - 1.0f, giMax.y - 0.5f), botRimGlow, 1.0f);
        draw->PopClipRect();
    }

    // 이중 테두리: 내부 1px 밝은 스펙큘러 하이라이트 + 외곽 1px 선명한 윤곽선
    ImU32 innerHl = T.isLight ? IM_COL32(255, 255, 255, 128) : IM_COL32(255, 255, 255, 52);
    ImU32 outerCol = T.isLight
        ? (isAct ? IM_COL32(102, 114, 130, 255) : IM_COL32(142, 151, 164, 255)) // #8E97A4
        : (isAct ? T.accent : IM_COL32(17, 20, 25, 255));                      // #111419
    draw->AddRect(giMin, giMax, innerHl, std::max(0.0f, grabRound - 1.0f), 0, 1.0f);
    draw->AddRect(gMin, gMax, outerCol, grabRound, 0, 1.0f);

    // 핸들 위 수치 텍스트가 광택 및 우측 fx 배지에 묻히지 않도록 선명하게 최상단 재출력
    if (valueText && valueText[0] != '\0') {
        float textAreaW = std::max(12.0f, frameW - rightBadgeReservePx);
        ImVec2 txtSz = ImGui::CalcTextSize(valueText);
        float tx = std::floor(frameMin.x + (textAreaW - txtSz.x) * 0.5f);
        float ty = std::floor(frameMin.y + (frameH - txtSz.y) * 0.5f);
        draw->PushClipRect(frameMin, ImVec2(frameMin.x + textAreaW, frameMax.y), true);
        draw->AddText(ImVec2(tx, ty), T.textPrimary, valueText);
        draw->PopClipRect();
    }
}

inline void DrawGlossySliderGrabFloat(const char* label, float val, float v_min, float v_max, const char* format = "%.2f", float rightBadgeReservePx = 0.0f) {
    char valBuf[64];
    snprintf(valBuf, sizeof(valBuf), format ? format : "%.2f", val);
    float t = (v_max > v_min) ? ((val - v_min) / (v_max - v_min)) : 0.0f;
    DrawGlossySliderGrabOverlay(label, t, valBuf, 0, rightBadgeReservePx);
}

inline void DrawGlossySliderGrabInt(const char* label, int val, int v_min, int v_max, const char* format = "%d") {
    char valBuf[64];
    snprintf(valBuf, sizeof(valBuf), format ? format : "%d", val);
    float t = (v_max > v_min) ? ((float)(val - v_min) / (float)(v_max - v_min)) : 0.0f;
    DrawGlossySliderGrabOverlay(label, t, valBuf, std::max(0, v_max - v_min), 0.0f);
}

inline ImGuiSliderFlags GetParamSliderFlags() {
    return u_advanced_mode ? ImGuiSliderFlags_None : ImGuiSliderFlags_AlwaysClamp;
}

inline bool SliderFloatAuto(const char* label, float* v, float v_min, float v_max, float default_val, const char* format = "%.2f", const char* hint = nullptr) {
    const ParamExpression* pExpr = FindParamExpressionByPtr(v);
    float fxReserve = (pExpr && pExpr->enabled) ? 24.0f : 0.0f;
    bool changed = ImGui::SliderFloat(label, v, v_min, v_max, format, GetParamSliderFlags());
    if (changed && !u_advanced_mode) {
        *v = std::clamp(*v, v_min, v_max);
    }
    DrawGlossySliderGrabFloat(label, *v, v_min, v_max, format, fxReserve);
    bool ctx_changed = AttachControlContextMenu(label, v, v_min, v_max, default_val, format);
    if (hint) SetHoverHint(hint);
    return changed || ctx_changed;
}

inline bool DrawStudioKnob(const char* label, float* p_value, float v_min, float v_max, float default_val, ImU32 arc_color, const char* unit_fmt = "%.1f", const char* hint_desc = nullptr, float radius = 20.0f, float box_w = 58.0f, bool log_scale = false, const char* param_name_override = nullptr) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::PushID(label);

    const char* dispBegin = label ? label : "";
    const char* dispEnd = ImGui::FindRenderedTextEnd(dispBegin);
    bool hasDispLabel = (dispEnd > dispBegin);

    ImVec2 pos = ImGui::GetCursorScreenPos();
    float total_w = std::max(box_w, (radius + 4.0f) * 2.0f);
    ImVec2 center = ImVec2(pos.x + total_w * 0.5f, pos.y + radius + 4.0f);
    float total_h = !hasDispLabel ? (radius * 2.0f + 6.0f) : (radius * 2.0f + 22.0f);

    ImGui::InvisibleButton("##knob", ImVec2(total_w, total_h));
    bool value_changed = false;
    bool is_active = ImGui::IsItemActive();
    bool is_hovered = ImGui::IsItemHovered();

    if (AttachControlContextMenu(label, p_value, v_min, v_max, default_val, unit_fmt, param_name_override)) {
        value_changed = true;
    }
    is_active = ImGui::IsItemActive();

    float t = 0.0f;
    if (log_scale && v_min > 0.0f && v_max > v_min) t = std::log(std::max(*p_value, v_min) / v_min) / std::log(v_max / v_min);
    else t = (*p_value - v_min) / std::max(0.0001f, v_max - v_min);
    t = std::clamp(t, 0.0f, 1.0f);

    if (is_active && !io.KeyAlt && io.MouseDelta.y != 0.0f) {
        float step = 1.0f / 160.0f;
        if (io.KeyShift) step *= 0.2f;
        t = std::clamp(t - io.MouseDelta.y * step, 0.0f, 1.0f);
        if (log_scale && v_min > 0.0f) *p_value = v_min * std::pow(v_max / v_min, t);
        else *p_value = v_min + t * (v_max - v_min);
        value_changed = true;
    }

    const StudioThemePalette& T = GetTheme();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    float angle_min = PI_F * 0.75f, angle_max = PI_F * 2.25f;
    float angle = angle_min + t * (angle_max - angle_min);

    draw->PathArcTo(center, radius + 2.2f, angle_min, angle_max, 24);
    draw->PathStroke(T.knobTrack, 0, 3.0f);
    if (t > 0.005f) {
        draw->PathArcTo(center, radius + 2.2f, angle_min, angle, 24);
        draw->PathStroke(arc_color, 0, 3.0f);
    }

    draw->AddCircleFilled(center, radius - 1.2f, T.knobFaceBot, 32);
    draw->AddCircleFilled(ImVec2(center.x, center.y - 1.2f), radius - 3.6f, T.knobFaceTop, 32);
    draw->AddCircle(center, radius - 2.0f, T.topHighlight, 32, 1.0f);
    draw->AddCircle(center, radius - 1.0f, is_active ? arc_color : T.border, 32, 1.3f);

    ImVec2 ind_in = ImVec2(center.x + std::cos(angle) * (radius * 0.35f), center.y + std::sin(angle) * (radius * 0.35f));
    ImVec2 ind_out = ImVec2(center.x + std::cos(angle) * (radius - 2.2f), center.y + std::sin(angle) * (radius - 2.2f));
    draw->AddLine(ind_in, ind_out, is_hovered || is_active ? arc_color : T.textPrimary, 2.0f);

    if (hasDispLabel) {
        ImVec2 text_sz = ImGui::CalcTextSize(dispBegin, dispEnd);
        draw->AddText(ImVec2(center.x - text_sz.x * 0.5f, pos.y + radius * 2.0f + 5.0f), T.textSecondary, dispBegin, dispEnd);
    }

    if ((is_hovered || is_active) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        char val_buf[128];
        snprintf(val_buf, sizeof(val_buf), unit_fmt, *p_value);
        int dispLen = hasDispLabel ? (int)(dispEnd - dispBegin) : 0;
        ImGui::BeginTooltip();
        if (hasDispLabel) ImGui::Text("%.*s: %s (Right-Click: Automation / Alt+Click: Reset)", dispLen, dispBegin, val_buf);
        else ImGui::Text("Value: %s (Right-Click: Automation / Alt+Click: Reset)", val_buf);
        if (hint_desc) ImGui::TextDisabled("%s", hint_desc);
        ImGui::EndTooltip();
        if (hint_desc) {
            char hintBuf[256];
            snprintf(hintBuf, sizeof(hintBuf), "%.*s [%s] - %s",
                hasDispLabel ? dispLen : 4, hasDispLabel ? dispBegin : "Knob", val_buf, hint_desc);
            g_HoverHintText = hintBuf;
        }
    }

    ImGui::PopID();
    return value_changed;
}

inline void DrawCheckerboardBackground(ImDrawList* draw, ImVec2 p_min, ImVec2 p_max) {
    draw->PushClipRect(p_min, p_max, true);
    draw->AddRectFilled(p_min, p_max, IM_COL32(28, 30, 34, 255));
    float grid = 16.0f;
    for (float y = p_min.y; y < p_max.y; y += grid) {
        int yi = (int)((y - p_min.y) / grid);
        for (float x = p_min.x; x < p_max.x; x += grid) {
            int xi = (int)((x - p_min.x) / grid);
            if ((xi + yi) % 2 == 0) {
                draw->AddRectFilled(ImVec2(x, y), ImVec2(std::min(x + grid, p_max.x), std::min(y + grid, p_max.y)), IM_COL32(44, 47, 52, 255));
            }
        }
    }
    draw->PopClipRect();
}

// ====================================================================================
// --- 5. 타임라인 그리드 Snap 및 클립 Slice(분할) 엔진 ---
// ====================================================================================
inline double g_TimelineVisibleLineSec = 0.5;
inline double g_TimelineVisibleCellSec = 2.0;

inline double GetCurrentSnapIntervalSecDouble() {
    double beatSec = 60.0 / std::max(20.0, (double)u_bpm);
    double stepSec = beatSec * 0.25;
    double barSec = beatSec * 4.0;

    switch (u_snap_mode_idx) {
    case 0: return 0.0;                                           // None (Free)
    case 1: return std::max(1e-5, g_TimelineVisibleLineSec);      // Line (현재 줌의 표시 그리드선)
    case 2: return std::max(1e-5, g_TimelineVisibleCellSec);      // Cell (현재 줌의 주 그리드 셀)
    case 3: return beatSec / 6.0;                                 // 1/6 Beat
    case 4: return beatSec * 0.25;                                // 1/4 Beat
    case 5: return beatSec / 3.0;                                 // 1/3 Beat
    case 6: return beatSec * 0.5;                                 // 1/2 Beat
    case 7: return beatSec;                                       // Beat
    case 8: return barSec;                                        // Bar
    case 9: return stepSec * 0.25;                                // 1/4 Step
    case 10: return stepSec * 0.5;                                // 1/2 Step
    case 11: return stepSec;                                      // Step
    case 12: return 1.0 / (double)std::max(1, target_render_fps); // 1 Frame
    case 13: return 0.1;                                          // 0.1 Sec
    case 14: return 1.0;                                          // 1.0 Sec
    default: return beatSec;
    }
}

inline float GetCurrentSnapIntervalSec() {
    return (float)GetCurrentSnapIntervalSecDouble();
}

inline double SnapTimelineTimeDouble(double timeSec, bool altBypass) {
    timeSec = std::max(0.0, timeSec);
    if (!u_snap_enabled || altBypass || u_snap_mode_idx == 0) return timeSec;
    double step = GetCurrentSnapIntervalSecDouble();
    if (step <= 1e-6) return timeSec;
    return std::max(0.0, std::round(timeSec / step) * step);
}

inline float SnapTimelineTime(float timeSec, bool altBypass) {
    return (float)SnapTimelineTimeDouble((double)timeSec, altBypass);
}

inline void SliceClipAtTime(int clipIdx, float sliceTimeSec) {
    SplitSingleClipAtTimeEngine(clipIdx, sliceTimeSec);
}

// ====================================================================================
// --- 6. 본격적인 멀티트랙 Timeline & Automation 워크스테이션 렌더링 ---
// ====================================================================================
inline void DrawTimelineWindow(int window_width, int window_height) {
    AutoSyncMediaToTimeline();

    ImGuiIO& io = ImGui::GetIO();
    ImGui::Begin("Timeline (Multi-Track Media & Automation Workstation)", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ApplyMagneticSnap(window_width, window_height);

    if (!io.WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        bool tlFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        bool hasSelection = (!g_SelectedTimelineClipIds.empty() || g_SelectedTimelineClipId >= 0);
        // 선택된 클립(단일 또는 다중) 일괄 삭제
        if (hasSelection && (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || (tlFocused && ImGui::IsKeyPressed(ImGuiKey_Backspace, false)))) {
            DeleteSelectedTimelineClips();
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_Backspace, false)) {
            SetTimelineSnapEnabled(!u_snap_enabled);
        }
        if (io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_D, false) && hasSelection) {
            float curSplitSec = (float)((double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));
            SplitSelectedClipsAtTime(curSplitSec);
        }
        else if (tlFocused && io.KeyCtrl && !io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_D, false) && hasSelection) {
            DuplicateSelectedTimelineClips();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
            TransportStop(true);
        }
        if (!io.KeyCtrl && !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_L, false)) {
            currentMode = (currentMode == MODE_REALTIME) ? MODE_MEDIA : MODE_REALTIME;
            if (currentMode == MODE_REALTIME) isMediaPlaying.store(false, std::memory_order_relaxed);
        }
        if (!io.KeyCtrl && !io.KeyAlt && tlFocused) {
            if (ImGui::IsKeyPressed(ImGuiKey_V, false) || ImGui::IsKeyPressed(ImGuiKey_P, false)) u_playlist_tool = 0; // Select / Draw
            if (ImGui::IsKeyPressed(ImGuiKey_B, false)) u_playlist_tool = 1; // Paint
            if (ImGui::IsKeyPressed(ImGuiKey_C, false)) u_playlist_tool = 2; // Cut / Slice
            if (ImGui::IsKeyPressed(ImGuiKey_D, false)) u_playlist_tool = 3; // Delete
            if (ImGui::IsKeyPressed(ImGuiKey_T, false)) u_playlist_tool = 4; // Mute
            if (ImGui::IsKeyPressed(ImGuiKey_S, false)) u_playlist_tool = 5; // Slip
        }
    }

    const StudioThemePalette& T = GetTheme();

    // 1) 상단 트랜스포트 (고정 크기 Play / Pause / Stop 3버튼 분리) & 툴바 (좁은 폭 자동 줄바꿈으로 겹침 원천 차단)
    const float tbWinLeftX = ImGui::GetWindowPos().x;
    const float tbContentRightLocalX = ImGui::GetWindowContentRegionMax().x;
    auto canFitOnSameToolbarLine = [&](float neededW, float gap) -> bool {
        float curRightLocal = ImGui::GetItemRectMax().x - tbWinLeftX;
        return (curRightLocal + gap + neededW <= tbContentRightLocalX);
    };

    bool playingNow = isMediaPlaying.load(std::memory_order_relaxed);
    bool pausedMidTrack = (!playingNow && timeline_pos.load(std::memory_order_relaxed) > 0);
    if (DrawStudioButton("> Play##PlayBtn", playingNow, ImVec2(66, 26), BTN_TRANSPORT,
        Tr("재생 [Space]: 현재 재생 헤드 위치에서 재생을 시작합니다.", "Play [Space]: Start playback from the current playhead position."))) {
        TransportPlay();
    }
    ImGui::SameLine(0, 4.0f);
    if (DrawStudioButton("|| Pause##PauseBtn", pausedMidTrack, ImVec2(72, 26), BTN_STATE,
        Tr("일시정지: 현재 재생 헤드 위치에 그대로 멈춥니다.", "Pause: Pause playback at the current playhead position."))) {
        TransportPause();
    }
    ImGui::SameLine(0, 4.0f);
    if (DrawStudioButton("[] Stop##StopBtn", false, ImVec2(66, 26), BTN_STOP,
        Tr("정지 [Home]: 재생을 멈추고 마지막 시작 지점 또는 0.0초로 복귀하며 미터를 초기화합니다.", "Stop [Home]: Stop playback, return to last start position or 0.0s, and reset meters."))) {
        TransportStop(false);
    }

    ImGui::SameLine(0, 12.0f);
    if (DrawStudioButton(Tr("+ 클립 추가##AddClipTl", "+ Add Clip##AddClipTl"), false, ImVec2(94, 26), BTN_ACTION,
        Tr("오디오·이미지·비디오 미디어 클립 또는 오토메이션 클립을 타임라인에 추가합니다.",
           "Import an Audio, Image, or Video Media Clip or create an Automation Clip on the Timeline."), !isDialogOpen)) {
        ImGui::OpenPopup("TimelineAddClipMenu");
    }
    if (ImGui::BeginPopup("TimelineAddClipMenu")) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        if (ImGui::MenuItem(Tr("미디어 파일 가져오기 (오디오/이미지/비디오)...", "Import Media (Audio / Image / Video)..."))) {
            g_TargetTrackForNewMedia = -1;
            RequestOpenFileAsync(13, "Media Files\0*.mp3;*.wav;*.flac;*.m4a;*.ogg;*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.mp4;*.avi;*.mov;*.mkv;*.webm\0All Files (*.*)\0*.*\0");
        }
        ImGui::Separator();
        if (ImGui::MenuItem(Tr("오디오 클립 가져오기 (.wav/.mp3/.flac/.ogg/.m4a)...", "Import Audio Clip (.wav/.mp3/.flac/.ogg/.m4a)..."))) {
            g_TargetTrackForNewMedia = -1;
            RequestOpenFileAsync(1, "Audio Files (*.wav;*.mp3;*.flac;*.ogg;*.m4a)\0*.wav;*.mp3;*.flac;*.ogg;*.m4a;*.aac\0All Files (*.*)\0*.*\0");
        }
        if (ImGui::MenuItem(Tr("이미지 클립 가져오기...", "Import Image Clip..."))) {
            g_TargetTrackForNewMedia = -1;
            RequestOpenFileAsync(2, "Image\0*.jpg;*.jpeg;*.png;*.bmp;*.webp\0");
        }
        if (ImGui::MenuItem(Tr("비디오 클립 가져오기...", "Import Video Clip..."))) {
            g_TargetTrackForNewMedia = -1;
            RequestOpenFileAsync(3, "Video\0*.mp4;*.avi;*.mov;*.mkv;*.webm\0");
        }
        ImGui::Separator();
        if (ImGui::BeginMenu(Tr("오토메이션 클립 추가", "Add Automation Clip"))) {
            if (g_AutomatableParams.empty()) {
                ImGui::TextDisabled("(No parameters registered yet)");
            }
            else {
                for (const auto& p : g_AutomatableParams) {
                    if (ImGui::MenuItem(p.name.c_str())) {
                        CreateAutomationClipOnTimeline(p.name, p.ptr, p.minVal, p.maxVal, p.defaultVal, p.unitFmt.c_str(), -1);
                    }
                }
            }
            ImGui::EndMenu();
        }
        ImGui::EndPopup();
    }

    if (canFitOnSameToolbarLine(360.0f, 12.0f)) ImGui::SameLine(0, 12.0f);
    const char* tool_labels[] = { "[V]Sel", "[B]Paint", "[C]Cut", "[D]Del", "[T]Mute", "[S]Slip" };
    const char* tool_hints[] = {
        "Select / Draw Tool [V / P]: Move clips (with Magnetic Alignment Guides), Ctrl+Drag marquee multi-select, Ctrl+Shift+Drag additive select, hover clip edges to resize directly, and edit Automation curves.",
        "Paint Tool [B]: Click empty space on a track to duplicate clips.",
        "Cut / Razor Tool [C]: Click or drag vertically across clips to split cleanly (snaps to grid, hold Alt to bypass). Or press Ctrl+Shift+D to split at Playhead!",
        "Delete Tool [D]: Click any clip or automation point to delete it.",
        "Mute Tool [T]: Click any clip to toggle Mute.",
        "Slip Tool [S]: Drag inside an Audio/Video clip to slip its internal start offset."
    };
    for (int t = 0; t < 6; ++t) {
        if (t > 0) ImGui::SameLine(0, 4.0f);
        if (DrawStudioButton(tool_labels[t], u_playlist_tool == t, ImVec2(56, 26), BTN_TOOL, tool_hints[t])) {
            u_playlist_tool = t;
        }
    }

    if (canFitOnSameToolbarLine(396.0f, 12.0f)) ImGui::SameLine(0, 12.0f);
    ImGui::SetNextItemWidth(106.0f);
    if (ImGui::Combo("##GridTimebase", &u_timeline_grid_mode, "BPM (Bars)\0Time & FPS\0\0")) {
        OnTimelineGridModeChanged();
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint("Timeline Grid Mode: Switch between musical BPM (Bars/Beats/Steps) or Time & Frames.");

    ImGui::SameLine(0, 6.0f);
    ImGui::SetNextItemWidth(64.0f);
    if (ImGui::DragFloat("BPM", &u_bpm, 0.5f, 30.0f, 300.0f, "%.1f", GetParamSliderFlags())) {
        u_bpm = u_advanced_mode ? std::max(1.0f, u_bpm) : std::clamp(u_bpm, 30.0f, 300.0f);
    }
    AttachControlContextMenu("Tempo BPM", &u_bpm, 30.0f, 300.0f, 128.0f, "%.1f BPM");

    ImGui::SameLine(0, 12.0f);
    if (DrawStudioButton(u_snap_enabled ? "SNAP: ON##SnapBtn" : "SNAP: OFF##SnapBtn", u_snap_enabled, ImVec2(82, 26), BTN_STATE, "Toggle Grid Snap [Backspace]. Hold [Alt] while dragging to temporarily bypass snap.")) {
        SetTimelineSnapEnabled(!u_snap_enabled);
        RecordUndoHistoryIfChanged();
    }
    ImGui::SameLine(0, 5.0f);
    ImGui::SetNextItemWidth(100.0f);
    {
        // 타임베이스별 Snap 단위 필터링 + None <-> SNAP ON/OFF 자동 양방향 동기화
        if (!u_snap_enabled && u_snap_mode_idx != 0) u_snap_mode_idx = 0;
        else if (u_snap_enabled && (u_snap_mode_idx == 0 || !IsSnapModeValidForGrid(u_snap_mode_idx, u_timeline_grid_mode))) {
            u_snap_mode_idx = GetDefaultSnapModeForGrid(u_timeline_grid_mode);
        }

        static const int kBpmSnapIds[] = { 0, 1, 2, 9, 10, 11, 3, 4, 5, 6, 7, 8 };
        static const char* kBpmSnapNames[] = { "None", "Line", "Cell", "1/4 Step", "1/2 Step", "Step", "1/6 Beat", "1/4 Beat", "1/3 Beat", "1/2 Beat", "Beat", "Bar" };
        static const int kTimeSnapIds[] = { 0, 1, 2, 12, 13, 14 };
        static const char* kTimeSnapNames[] = { "None", "Line", "Cell", "1 Frame", "0.1 Sec", "1.0 Sec" };

        const int* ids = (u_timeline_grid_mode == 0) ? kBpmSnapIds : kTimeSnapIds;
        const char* const* names = (u_timeline_grid_mode == 0) ? kBpmSnapNames : kTimeSnapNames;
        int optCount = (u_timeline_grid_mode == 0) ? (int)IM_ARRAYSIZE(kBpmSnapIds) : (int)IM_ARRAYSIZE(kTimeSnapIds);

        int localIdx = 0;
        for (int k = 0; k < optCount; ++k) {
            if (ids[k] == u_snap_mode_idx) { localIdx = k; break; }
        }
        if (ImGui::Combo("##SnapMode", &localIdx, names, optCount)) {
            SetTimelineSnapMode(ids[std::clamp(localIdx, 0, optCount - 1)]);
            RecordUndoHistoryIfChanged();
        }
    }
    SetHoverHint("Snap Interval: Timebase-filtered quantization grid for Playhead, Clips, Automation, and Loop Region. Selecting None switches SNAP OFF.");

    float current_time_sec = (float)((double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));
    char timeReadoutBuf[64];
    if (u_timeline_grid_mode == 0) {
        float totalBeats = current_time_sec * (u_bpm / 60.0f);
        int bar = (int)(totalBeats / 4.0f) + 1;
        int beat = ((int)totalBeats % 4) + 1;
        int step = ((int)(std::fmod(totalBeats, 1.0f) * 4.0f)) + 1;
        snprintf(timeReadoutBuf, sizeof(timeReadoutBuf), "Bar %03d:%d:%d (%.1fs)", bar, beat, step, current_time_sec);
    }
    else {
        int c_min = (int)current_time_sec / 60;
        int c_sec = (int)current_time_sec % 60;
        int c_frm = (int)(std::fmod(current_time_sec, 1.0f) * target_render_fps);
        snprintf(timeReadoutBuf, sizeof(timeReadoutBuf), "%02d:%02d:%02df (%.1fs)", c_min, c_sec, c_frm, current_time_sec);
    }
    float timeTextW = ImGui::CalcTextSize(timeReadoutBuf).x + 6.0f;
    if (canFitOnSameToolbarLine(timeTextW, 12.0f)) ImGui::SameLine(0, 12.0f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", timeReadoutBuf);

    const float addTrackBtnW = 108.0f;
    float afterTimeLocalX = ImGui::GetItemRectMax().x - tbWinLeftX;
    if (afterTimeLocalX + 12.0f + addTrackBtnW <= tbContentRightLocalX) {
        ImGui::SameLine(std::max(afterTimeLocalX + 12.0f, tbContentRightLocalX - addTrackBtnW));
    }
    if (DrawStudioButton("+ Add Track", false, ImVec2(addTrackBtnW, 26), BTN_ACTION, "Add a new universal track to the Timeline.")) {
        int nextNum = (int)g_PlaylistTracks.size() + 1;
        g_PlaylistTracks.push_back({ "Track " + std::to_string(nextNum), 0, false, false, 64.0f });
        float totalH = 0.0f;
        for (const auto& t : g_PlaylistTracks) totalH += t.height;
        u_timeline_scroll_y = totalH; // Clamped to maxScrollY below so the new track is always scrolled fully into view
        RecordUndoHistoryIfChanged();
        g_SaveStatusText = "Added Track " + std::to_string(nextNum);
        g_SaveStatusTimer = 2.0f;
    }

    ImGui::Spacing();
    ImGui::Separator();

    // 2) 타임라인 캔버스 영역 레이아웃
    ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
    ImVec2 canvas_avail = ImGui::GetContentRegionAvail();
    if (canvas_avail.x < 100.0f || canvas_avail.y < 50.0f) {
        ImGui::End();
        return;
    }

    float header_w = 222.0f;
    float nav_bar_h = 27.0f;
    float ruler_h = 22.0f;
    float top_bars_h = nav_bar_h + ruler_h;
    float track_area_x = canvas_pos.x + header_w;
    float track_area_w = std::max(50.0f, canvas_avail.x - header_w);
    float track_area_y = canvas_pos.y + top_bars_h;
    float track_area_h = std::max(30.0f, canvas_avail.y - top_bars_h);

    float masterDurSec = (float)ComputeMasterTimelineDurationSec();
    float totalProjectSec = std::max(120.0f, std::max(masterDurSec, mediaDurationSec) + 30.0f);
    if (u_loop_enabled) totalProjectSec = std::max(totalProjectSec, u_loop_end_sec + 20.0f);
    for (const auto& c : g_PlaylistClips) {
        totalProjectSec = std::max(totalProjectSec, c.startTimeSec + c.durationSec + 20.0f);
    }

    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(canvas_pos, ImVec2(canvas_pos.x + canvas_avail.x, canvas_pos.y + canvas_avail.y), T.canvasBg);

    // 좌측 상단 코너 정보 박스 (테마 글래스 헤더)
    DrawGlassPanelSurface(draw, canvas_pos, ImVec2(track_area_x, track_area_y), T.panelBg, T.border, 0.0f, T.sheenAlpha);
    draw->PushClipRect(canvas_pos, ImVec2(track_area_x - 2.0f, track_area_y), true);
    char zoom_info[64];
    snprintf(zoom_info, sizeof(zoom_info), "TRACKS (%d) | %.0f px/s", (int)g_PlaylistTracks.size(), u_timeline_zoom);
    draw->AddText(ImVec2(canvas_pos.x + 8.0f, canvas_pos.y + (top_bars_h - ImGui::GetFontSize()) * 0.5f), T.textSecondary, zoom_info);
    draw->PopClipRect();

    // 상단 반투명 좌/우 스크롤 & 줌 네비게이터 바 (고정 썸 폭 + 수평/수직 축 잠금)
    ImVec2 nav_min = ImVec2(track_area_x, canvas_pos.y);
    ImVec2 nav_max = ImVec2(track_area_x + track_area_w, canvas_pos.y + nav_bar_h);
    draw->AddRectFilled(nav_min, nav_max, T.navBarBg);
    draw->AddLine(ImVec2(nav_min.x, nav_max.y - 1.0f), ImVec2(nav_max.x, nav_max.y - 1.0f), T.border, 1.0f);

    const float minThumbPx = 28.0f;
    auto calcNavThumb = [&](float& outVisibleDur, float& outMaxScrollX, float& outThumbW, float& outAvailPx, float& outX1, float& outX2) {
        outVisibleDur = track_area_w / std::max(1.0f, u_timeline_zoom);
        outMaxScrollX = std::max(0.0f, totalProjectSec - outVisibleDur);
        u_timeline_scroll_x = std::clamp(u_timeline_scroll_x, 0.0f, outMaxScrollX);
        outThumbW = std::clamp((outVisibleDur / std::max(1.0f, totalProjectSec)) * track_area_w, minThumbPx, track_area_w);
        outAvailPx = std::max(0.0f, track_area_w - outThumbW);
        float scrollFrac = (outMaxScrollX > 0.001f) ? std::clamp(u_timeline_scroll_x / outMaxScrollX, 0.0f, 1.0f) : 0.0f;
        outX1 = nav_min.x + scrollFrac * outAvailPx;
        outX2 = outX1 + outThumbW;
    };

    float visibleDurSec = 0.0f, maxScrollX = 0.0f, thumbW = 0.0f, availNavPx = 0.0f, thumb_x1 = 0.0f, thumb_x2 = 0.0f;
    calcNavThumb(visibleDurSec, maxScrollX, thumbW, availNavPx, thumb_x1, thumb_x2);

    for (const auto& c : g_PlaylistClips) {
        bool cDim = c.muted || (c.trackIdx >= 0 && c.trackIdx < (int)g_PlaylistTracks.size() && (IsTrackEffectivelyMuted(c.trackIdx) || IsTrackEffectivelyDisabled(c.trackIdx)));
        float mx1 = nav_min.x + (c.startTimeSec / totalProjectSec) * track_area_w;
        float mx2 = nav_min.x + ((c.startTimeSec + c.durationSec) / totalProjectSec) * track_area_w;
        ImU32 palBg = 0, palBrd = 0;
        GetThemeClipPalette(c.clipType, palBg, palBrd);
        ImU32 miniCol = cDim ? ((T.textDisabled & 0x00FFFFFF) | 0x45000000) : ((palBg & 0x00FFFFFF) | (T.isLight ? 0xC4000000 : 0xB0000000));
        draw->AddRectFilled(ImVec2(mx1, nav_min.y + 5.0f), ImVec2(std::max(mx1 + 2.0f, mx2), nav_max.y - 5.0f), miniCol, 2.0f);
    }

    if (u_loop_enabled && u_loop_end_sec > u_loop_start_sec) {
        float nLx1 = nav_min.x + std::clamp(u_loop_start_sec / totalProjectSec, 0.0f, 1.0f) * track_area_w;
        float nLx2 = std::max(nLx1 + 2.0f, nav_min.x + std::clamp(u_loop_end_sec / totalProjectSec, 0.0f, 1.0f) * track_area_w);
        ImU32 navLoopFill = T.isLight ? IM_COL32(220, 52, 74, 48) : IM_COL32(238, 68, 88, 56);
        ImU32 navLoopLine = T.isLight ? IM_COL32(204, 42, 62, 230) : IM_COL32(246, 86, 104, 235);
        draw->AddRectFilled(ImVec2(nLx1, nav_min.y + 1.0f), ImVec2(nLx2, nav_max.y - 1.0f), navLoopFill);
        draw->AddLine(ImVec2(nLx1, nav_min.y + 1.0f), ImVec2(nLx2, nav_min.y + 1.0f), navLoopLine, 1.0f);
        draw->AddLine(ImVec2(nLx1, nav_min.y + 1.0f), ImVec2(nLx1, nav_max.y - 1.0f), navLoopLine, 1.0f);
        draw->AddLine(ImVec2(nLx2, nav_min.y + 1.0f), ImVec2(nLx2, nav_max.y - 1.0f), navLoopLine, 1.0f);
    }

    ImGui::SetCursorScreenPos(nav_min);
    ImGui::InvisibleButton("##TimelineNavBar", ImVec2(track_area_w, nav_bar_h));
    bool navHovered = ImGui::IsItemHovered();
    static int navDragMode = 0;       // 0: None, 1: Center Scroll/Axis-Locked Zoom, 2: Left Handle, 3: Right Handle
    static int navAxisLock = 0;       // 0: Undecided (Scroll only), 1: Locked Horizontal Scroll, 2: Locked Vertical Zoom
    static float navDragStartMouseX = 0.0f;
    static float navDragStartMouseY = 0.0f;
    static float navDragStartScrollX = 0.0f;
    static float navDragStartZoom = 28.0f;
    static float navDragStartCenterSec = 0.0f;

    if (navHovered) {
        g_HoverHintText = "Navigator Bar: Drag center Left/Right to scroll (fixed thumb width). Drag edges or pull cleanly Up/Down to Zoom.";
        if (std::abs(io.MousePos.x - thumb_x1) < 8.0f || std::abs(io.MousePos.x - thumb_x2) < 8.0f) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
        if (ImGui::IsMouseClicked(0)) {
            navDragStartMouseX = io.MousePos.x;
            navDragStartMouseY = io.MousePos.y;
            navDragStartScrollX = u_timeline_scroll_x;
            navDragStartZoom = u_timeline_zoom;
            navDragStartCenterSec = u_timeline_scroll_x + visibleDurSec * 0.5f;
            navAxisLock = 0;

            if (std::abs(io.MousePos.x - thumb_x1) < 8.0f) {
                navDragMode = 2;
            }
            else if (std::abs(io.MousePos.x - thumb_x2) < 8.0f) {
                navDragMode = 3;
            }
            else {
                navDragMode = 1;
                if (io.MousePos.x < thumb_x1 || io.MousePos.x > thumb_x2) {
                    float clickFrac = std::clamp((io.MousePos.x - nav_min.x - thumbW * 0.5f) / std::max(1.0f, availNavPx), 0.0f, 1.0f);
                    u_timeline_scroll_x = std::clamp(clickFrac * maxScrollX, 0.0f, maxScrollX);
                    navDragStartScrollX = u_timeline_scroll_x;
                    navDragStartCenterSec = u_timeline_scroll_x + visibleDurSec * 0.5f;
                }
            }
        }
    }
    if (ImGui::IsMouseDown(0) && navDragMode != 0) {
        float dx = io.MousePos.x - navDragStartMouseX;
        float dy = io.MousePos.y - navDragStartMouseY;
        if (navDragMode == 1) {
            const float verticalDeadzonePx = 18.0f;
            if (navAxisLock == 0) {
                if (std::abs(dx) >= 6.0f && std::abs(dx) >= std::abs(dy)) {
                    navAxisLock = 1; // 수평 스크롤로 축 잠금 (줌 고정)
                }
                else if (std::abs(dy) >= verticalDeadzonePx && std::abs(dy) > std::abs(dx) * 1.6f) {
                    navAxisLock = 2; // 뚜렷한 수직 드래그일 때만 줌 전환
                }
            }

            if (navAxisLock == 2) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
                float effDy = (dy > 0.0f) ? (dy - verticalDeadzonePx) : (dy + verticalDeadzonePx);
                u_timeline_zoom = std::clamp(navDragStartZoom * std::pow(1.015f, -effDy), 4.0f, 64000.0f);
                float newVisDur = track_area_w / std::max(1.0f, u_timeline_zoom);
                float newMaxScroll = std::max(0.0f, totalProjectSec - newVisDur);
                u_timeline_scroll_x = std::clamp(navDragStartCenterSec - newVisDur * 0.5f, 0.0f, newMaxScroll);
            }
            else {
                // 중앙 수평 드래그: 줌은 절대 건드리지 않고 썸 이동과 1:1 매핑
                float origVisDur = track_area_w / std::max(1.0f, navDragStartZoom);
                float origMaxScroll = std::max(0.0f, totalProjectSec - origVisDur);
                float origThumbW = std::clamp((origVisDur / std::max(1.0f, totalProjectSec)) * track_area_w, minThumbPx, track_area_w);
                float origAvailPx = std::max(1.0f, track_area_w - origThumbW);
                float startFrac = (origMaxScroll > 0.001f) ? (navDragStartScrollX / origMaxScroll) : 0.0f;
                float nextFrac = std::clamp(startFrac + (dx / origAvailPx), 0.0f, 1.0f);
                u_timeline_scroll_x = nextFrac * origMaxScroll;
            }
        }
        else if (navDragMode == 2) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            float endSecFixed = std::min(totalProjectSec, navDragStartScrollX + (track_area_w / std::max(1.0f, navDragStartZoom)));
            float minVisDur = track_area_w / 64000.0f;
            float maxVisDur = std::min(totalProjectSec, track_area_w / 4.0f);
            float newStartSec = std::clamp(navDragStartScrollX + (dx / track_area_w) * totalProjectSec,
                std::max(0.0f, endSecFixed - maxVisDur),
                std::max(0.0f, endSecFixed - minVisDur));
            u_timeline_scroll_x = newStartSec;
            u_timeline_zoom = std::clamp(track_area_w / std::max(minVisDur, endSecFixed - newStartSec), 4.0f, 64000.0f);
        }
        else if (navDragMode == 3) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            float origVisDur = track_area_w / std::max(1.0f, navDragStartZoom);
            float minVisDur = track_area_w / 64000.0f;
            float maxVisDur = std::min(totalProjectSec - navDragStartScrollX, track_area_w / 4.0f);
            float newVisDur = std::clamp(origVisDur + (dx / track_area_w) * totalProjectSec, minVisDur, std::max(minVisDur, maxVisDur));
            u_timeline_zoom = std::clamp(track_area_w / newVisDur, 4.0f, 64000.0f);
        }
        // 드래그 직후 썸 좌표 즉시 재계산 (1프레임 지연 및 폭 왜곡 제거)
        calcNavThumb(visibleDurSec, maxScrollX, thumbW, availNavPx, thumb_x1, thumb_x2);
    }
    else if (!ImGui::IsMouseDown(0)) {
        navDragMode = 0;
        navAxisLock = 0;
    }

    ImU32 thumbFill = (navHovered || navDragMode != 0) ? ((T.accent & 0x00FFFFFF) | 0x4C000000) : ((T.accent & 0x00FFFFFF) | 0x30000000);
    ImU32 thumbBorder = (navHovered || navDragMode != 0) ? ((T.accentHover & 0x00FFFFFF) | 0xCC000000) : ((T.accent & 0x00FFFFFF) | 0x8A000000);
    DrawGlassPanelSurface(draw, ImVec2(thumb_x1, nav_min.y + 2.5f), ImVec2(thumb_x2, nav_max.y - 2.5f), thumbFill, thumbBorder, 4.0f, T.sheenAlpha);
    draw->AddRectFilled(ImVec2(thumb_x1 + 1.5f, nav_min.y + 4.5f), ImVec2(thumb_x1 + 6.0f, nav_max.y - 4.5f), thumbBorder, 2.0f);
    draw->AddRectFilled(ImVec2(thumb_x2 - 6.0f, nav_min.y + 4.5f), ImVec2(thumb_x2 - 1.5f, nav_max.y - 4.5f), thumbBorder, 2.0f);
    draw->AddLine(ImVec2(thumb_x1 + 3.8f, nav_min.y + 8.0f), ImVec2(thumb_x1 + 3.8f, nav_max.y - 8.0f), T.topHighlight, 1.0f);
    draw->AddLine(ImVec2(thumb_x2 - 3.8f, nav_min.y + 8.0f), ImVec2(thumb_x2 - 3.8f, nav_max.y - 8.0f), T.topHighlight, 1.0f);

    auto timeToScreenX = [&](float sec) -> float {
        return track_area_x + (sec - u_timeline_scroll_x) * u_timeline_zoom;
        };
    auto screenXToTime = [&](float sx) -> float {
        return std::max(0.0f, u_timeline_scroll_x + (sx - track_area_x) / std::max(1.0f, u_timeline_zoom));
        };

    // 적응형 눈금자 & 세로 그리드 스케일 계산 (BPM 모드 / Time & FPS 모드 공통)
    struct AdaptiveGridScale {
        bool isBpm = true;
        float beatSec = 0.5f;
        float barSec = 2.0f;
        float stepSec = 0.125f;
        int barMajorStep = 1;
        int barSubStep = 1;
        bool drawBarSub = false;
        bool drawBeatLines = false;
        bool showBeatLabels = false;
        bool drawStepLines = false;
        bool showStepLabels = false;
        bool drawFineStepLines = false;

        float majorSec = 5.0f;
        float minorSec = 1.0f;
        bool drawMinor = false;
        bool frameLevel = false;
    } gridScale;

    gridScale.isBpm = (u_timeline_grid_mode == 0);
    const float minSubPx = 12.0f;
    if (gridScale.isBpm) {
        gridScale.beatSec = 60.0f / std::max(20.0f, u_bpm);
        gridScale.barSec = gridScale.beatSec * 4.0f;
        gridScale.stepSec = gridScale.beatSec * 0.25f;
        float barPx = gridScale.barSec * u_timeline_zoom;
        float beatPx = gridScale.beatSec * u_timeline_zoom;
        float stepPx = gridScale.stepSec * u_timeline_zoom;
        float fineStepPx = (gridScale.stepSec * 0.25f) * u_timeline_zoom;

        const float minBpmLabelPx = 68.0f;
        const int barSteps[] = { 1, 2, 4, 8, 16, 32, 64, 128 };
        gridScale.barMajorStep = 128;
        for (int s : barSteps) {
            if (barPx * (float)s >= minBpmLabelPx) {
                gridScale.barMajorStep = s;
                break;
            }
        }
        if (gridScale.barMajorStep > 1) {
            const int subCandidates[] = { 1, 2, 4, 8, 16, 32, 64 };
            for (int sc : subCandidates) {
                if (sc < gridScale.barMajorStep && (gridScale.barMajorStep % sc == 0) && (barPx * (float)sc >= minSubPx)) {
                    gridScale.barSubStep = sc;
                    gridScale.drawBarSub = true;
                    break;
                }
            }
        }
        if (beatPx >= minSubPx) gridScale.drawBeatLines = true;
        if (gridScale.barMajorStep == 1 && beatPx >= 56.0f) gridScale.showBeatLabels = true;
        if (stepPx >= minSubPx) gridScale.drawStepLines = true;
        if (gridScale.barMajorStep == 1 && stepPx >= 64.0f) gridScale.showStepLabels = true;
        if (fineStepPx >= minSubPx) gridScale.drawFineStepLines = true;

        g_TimelineVisibleCellSec = (double)gridScale.barSec * (double)gridScale.barMajorStep;
        g_TimelineDefaultCellSec = (float)std::max(0.25, (double)gridScale.barSec);
        if (gridScale.drawFineStepLines)      g_TimelineVisibleLineSec = (double)gridScale.stepSec * 0.25;
        else if (gridScale.drawStepLines)     g_TimelineVisibleLineSec = (double)gridScale.stepSec;
        else if (gridScale.drawBeatLines)     g_TimelineVisibleLineSec = (double)gridScale.beatSec;
        else if (gridScale.drawBarSub)        g_TimelineVisibleLineSec = (double)gridScale.barSec * (double)gridScale.barSubStep;
        else                                  g_TimelineVisibleLineSec = g_TimelineVisibleCellSec;
    }
    else {
        float frameSec = 1.0f / (float)std::max(1, target_render_fps);
        const float timeSteps[] = { frameSec, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 15.0f, 30.0f, 60.0f, 120.0f, 300.0f, 600.0f };
        const int timeStepCount = IM_ARRAYSIZE(timeSteps);
        const float minTimeLabelPx = 78.0f;

        int chosenIdx = timeStepCount - 1;
        for (int i = 0; i < timeStepCount; ++i) {
            if (timeSteps[i] * u_timeline_zoom >= minTimeLabelPx) {
                chosenIdx = i;
                break;
            }
        }
        gridScale.majorSec = timeSteps[chosenIdx];
        gridScale.frameLevel = (chosenIdx == 0);

        // 표준 간격에 맞는 자연스러운 보조 눈금(최소 12px 이상) 선택
        int divChoices[3] = { 5, 4, 2 };
        if (gridScale.majorSec == 0.25f || gridScale.majorSec == 2.0f || gridScale.majorSec == 120.0f) { divChoices[0] = 4; divChoices[1] = 2; divChoices[2] = 0; }
        else if (gridScale.majorSec == 15.0f) { divChoices[0] = 3; divChoices[1] = 5; divChoices[2] = 0; }
        else if (gridScale.majorSec == 30.0f || gridScale.majorSec == 60.0f) { divChoices[0] = 6; divChoices[1] = 3; divChoices[2] = 2; }
        else if (gridScale.frameLevel) { divChoices[0] = 0; divChoices[1] = 0; divChoices[2] = 0; }

        if (gridScale.majorSec <= 0.26f && !gridScale.frameLevel && frameSec * u_timeline_zoom >= minSubPx) {
            gridScale.minorSec = frameSec;
            gridScale.drawMinor = true;
        }
        else {
            for (int d : divChoices) {
                if (d > 1 && (gridScale.majorSec / (float)d) * u_timeline_zoom >= minSubPx) {
                    gridScale.minorSec = gridScale.majorSec / (float)d;
                    gridScale.drawMinor = true;
                    break;
                }
            }
        }
        g_TimelineVisibleCellSec = std::max(1e-5, (double)gridScale.majorSec);
        g_TimelineDefaultCellSec = (float)std::max(0.5, g_TimelineVisibleCellSec);
        g_TimelineVisibleLineSec = gridScale.drawMinor ? std::max(1e-5, (double)gridScale.minorSec) : g_TimelineVisibleCellSec;
    }

    // 우측 상단 눈금자(Ruler) - 글래스 헤더 마감
    ImVec2 ruler_min = ImVec2(track_area_x, canvas_pos.y + nav_bar_h);
    ImVec2 ruler_max = ImVec2(track_area_x + track_area_w, track_area_y);
    DrawGlassPanelSurface(draw, ruler_min, ruler_max, T.panelBg, T.border, 0.0f, T.sheenAlpha);
    draw->PushClipRect(ruler_min, ruler_max, true);

    float startSec = u_timeline_scroll_x;
    float endSec = startSec + track_area_w / u_timeline_zoom;

    if (gridScale.isBpm) {
        if (gridScale.drawFineStepLines) {
            float fs = gridScale.stepSec * 0.25f;
            int f0 = std::max(0, (int)std::floor(startSec / fs));
            int f1 = (int)std::ceil(endSec / fs) + 1;
            for (int f = f0; f <= f1; ++f) {
                if (f % 4 == 0) continue;
                float fx = timeToScreenX(f * fs);
                draw->AddLine(ImVec2(fx, ruler_max.y - 4.0f), ImVec2(fx, ruler_max.y), T.gridFine, 1.0f);
            }
        }
        if (gridScale.drawStepLines) {
            int s0 = std::max(0, (int)std::floor(startSec / gridScale.stepSec));
            int s1 = (int)std::ceil(endSec / gridScale.stepSec) + 1;
            for (int s = s0; s <= s1; ++s) {
                if (s % 4 == 0) continue;
                float sx = timeToScreenX(s * gridScale.stepSec);
                draw->AddLine(ImVec2(sx, ruler_max.y - 7.0f), ImVec2(sx, ruler_max.y), T.gridSub, 1.0f);
                if (gridScale.showStepLabels) {
                    int barNum = (s / 16) + 1;
                    int beatNum = ((s / 4) % 4) + 1;
                    int stepNum = (s % 4) + 1;
                    char s_lbl[32];
                    snprintf(s_lbl, sizeof(s_lbl), "%d.%d.%d", barNum, beatNum, stepNum);
                    draw->AddText(ImVec2(sx + 3.0f, ruler_min.y + 4.0f), T.textSecondary, s_lbl);
                }
            }
        }
        if (gridScale.drawBeatLines) {
            int bt0 = std::max(0, (int)std::floor(startSec / gridScale.beatSec));
            int bt1 = (int)std::ceil(endSec / gridScale.beatSec) + 1;
            for (int bt = bt0; bt <= bt1; ++bt) {
                if (bt % 4 == 0) continue;
                float btx = timeToScreenX(bt * gridScale.beatSec);
                draw->AddLine(ImVec2(btx, ruler_min.y + 11.0f), ImVec2(btx, ruler_max.y), T.gridMinor, 1.0f);
                if (gridScale.showBeatLabels) {
                    int barNum = (bt / 4) + 1;
                    int beatNum = (bt % 4) + 1;
                    char bt_lbl[32];
                    snprintf(bt_lbl, sizeof(bt_lbl), "%d.%d", barNum, beatNum);
                    draw->AddText(ImVec2(btx + 3.0f, ruler_min.y + 3.0f), T.textSecondary, bt_lbl);
                }
            }
        }
        if (gridScale.drawBarSub) {
            int sb0 = std::max(0, (int)std::floor(startSec / (gridScale.barSec * gridScale.barSubStep))) * gridScale.barSubStep;
            int sb1 = (int)std::ceil(endSec / gridScale.barSec) + gridScale.barSubStep;
            for (int b = sb0; b <= sb1; b += gridScale.barSubStep) {
                if (b % gridScale.barMajorStep == 0) continue;
                float bx = timeToScreenX(b * gridScale.barSec);
                draw->AddLine(ImVec2(bx, ruler_min.y + 10.0f), ImVec2(bx, ruler_max.y), T.gridMinor, 1.0f);
            }
        }
        int firstMajorBar = std::max(0, (int)std::floor(startSec / (gridScale.barSec * gridScale.barMajorStep))) * gridScale.barMajorStep;
        int lastMajorBar = (int)std::ceil(endSec / gridScale.barSec) + gridScale.barMajorStep;
        for (int b = firstMajorBar; b <= lastMajorBar; b += gridScale.barMajorStep) {
            float bx = timeToScreenX(b * gridScale.barSec);
            draw->AddLine(ImVec2(bx, ruler_min.y), ImVec2(bx, ruler_max.y), T.gridMajor, 1.4f);
            char b_lbl[32];
            snprintf(b_lbl, sizeof(b_lbl), "%d", b + 1);
            draw->AddText(ImVec2(bx + 4.0f, ruler_min.y + 3.0f), T.textPrimary, b_lbl);
        }
    }
    else {
        if (gridScale.drawMinor) {
            int m0 = std::max(0, (int)std::floor(startSec / gridScale.minorSec));
            int m1 = (int)std::ceil(endSec / gridScale.minorSec) + 1;
            for (int m = m0; m <= m1; ++m) {
                float mx = timeToScreenX(m * gridScale.minorSec);
                draw->AddLine(ImVec2(mx, ruler_min.y + 13.0f), ImVec2(mx, ruler_max.y), T.gridMinor, 1.0f);
            }
        }
        int firstTick = std::max(0, (int)std::floor(startSec / gridScale.majorSec));
        int lastTick = (int)std::ceil(endSec / gridScale.majorSec) + 1;
        for (int t = firstTick; t <= lastTick; ++t) {
            float sec = t * gridScale.majorSec;
            float tx = timeToScreenX(sec);
            draw->AddLine(ImVec2(tx, ruler_min.y), ImVec2(tx, ruler_max.y), T.gridMajor, 1.4f);
            char t_lbl[32];
            int totalSecInt = (int)std::floor(sec + 1e-4f);
            int mins = totalSecInt / 60;
            int secs = totalSecInt % 60;
            if (gridScale.frameLevel) {
                int frm = (int)std::round(std::fmod(sec, 1.0f) * target_render_fps) % std::max(1, target_render_fps);
                snprintf(t_lbl, sizeof(t_lbl), "%02d:%02d:%02df", mins, secs, frm);
            }
            else if (gridScale.majorSec < 0.2f) {
                snprintf(t_lbl, sizeof(t_lbl), "%02d:%04.1fs", mins, std::fmod(sec, 60.0f));
            }
            else if (gridScale.majorSec < 1.0f) {
                snprintf(t_lbl, sizeof(t_lbl), "%02d:%05.2f", mins, std::fmod(sec, 60.0f));
            }
            else {
                snprintf(t_lbl, sizeof(t_lbl), "%02d:%02d", mins, secs);
            }
            draw->AddText(ImVec2(tx + 4.0f, ruler_min.y + 3.0f), T.textPrimary, t_lbl);
        }
    }
    // 타임라인 루프 구간(Loop Region) 눈금자 슬림 하이라이트 (반투명 채움 + 1.0px 선명 외곽선)
    if (u_loop_enabled && u_loop_end_sec > u_loop_start_sec) {
        float lx1 = timeToScreenX(u_loop_start_sec);
        float lx2 = timeToScreenX(u_loop_end_sec);
        if (lx2 >= ruler_min.x && lx1 <= ruler_max.x) {
            float clx1 = std::max(lx1, ruler_min.x);
            float clx2 = std::min(lx2, ruler_max.x);
            ImU32 loopFill = T.isLight ? IM_COL32(220, 52, 74, 52) : IM_COL32(238, 68, 88, 60);
            ImU32 loopEdge = T.isLight ? IM_COL32(204, 42, 62, 235) : IM_COL32(246, 86, 104, 240);
            draw->AddRectFilled(ImVec2(clx1, ruler_min.y + 0.5f), ImVec2(clx2, ruler_max.y - 0.5f), loopFill);
            draw->AddLine(ImVec2(clx1, ruler_min.y + 0.5f), ImVec2(clx2, ruler_min.y + 0.5f), loopEdge, 1.0f);
            draw->AddLine(ImVec2(clx1, ruler_max.y - 0.5f), ImVec2(clx2, ruler_max.y - 0.5f), loopEdge, 1.0f);
            if (lx1 >= ruler_min.x - 1.0f && lx1 <= ruler_max.x + 1.0f) {
                draw->AddLine(ImVec2(lx1, ruler_min.y + 0.5f), ImVec2(lx1, ruler_max.y - 0.5f), loopEdge, 1.0f);
            }
            if (lx2 >= ruler_min.x - 1.0f && lx2 <= ruler_max.x + 1.0f) {
                draw->AddLine(ImVec2(lx2, ruler_min.y + 0.5f), ImVec2(lx2, ruler_max.y - 0.5f), loopEdge, 1.0f);
            }
        }
    }
    draw->PopClipRect();

    // 재생 헤드 탐색용 고정밀(double) 스냅 계산: 선택된 Snap 단위(None/Line/Cell/1/6..Bar/Step/Frame/Sec)를 100% 반영
    auto computeSeekFrameFromScreenX = [&](float sx, bool altBypass) -> ma_uint64 {
        double rawSec = std::max(0.0, (double)u_timeline_scroll_x + ((double)sx - (double)track_area_x) / std::max(1.0, (double)u_timeline_zoom));
        double targetSec = SnapTimelineTimeDouble(rawSec, altBypass);
        double sr = (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed));
        return (ma_uint64)std::max<long long>(0LL, std::llround(std::max(0.0, targetSec) * sr));
    };

    ImGui::SetCursorScreenPos(ruler_min);
    ImGui::InvisibleButton("##TimelineRulerBtn", ImVec2(track_area_w, ruler_h));
    bool rulerHovered = ImGui::IsItemHovered();
    bool hasValidLoop = u_loop_enabled && (u_loop_end_sec > u_loop_start_sec + 0.01f);
    float loopStartScreenX = timeToScreenX(u_loop_start_sec);
    float loopEndScreenX   = timeToScreenX(u_loop_end_sec);
    bool nearLoopStartEdge = hasValidLoop && (std::abs(io.MousePos.x - loopStartScreenX) <= 6.5f);
    bool nearLoopEndEdge   = hasValidLoop && (std::abs(io.MousePos.x - loopEndScreenX) <= 6.5f);

    if (rulerHovered) {
        g_HoverHintText = Tr(
            "눈금자: 좌클릭/드래그 재생 헤드 탐색(Alt 스냅 해제) | Ctrl+좌드래그: 새 루프 생성 | 우클릭·Shift+좌클릭/드래그: 기존 루프 확장·조절 | 경계 드래그: 미세 조절 | Ctrl+클릭·더블클릭: 루프 해제",
            "Ruler: Left-click/drag to seek playhead (Alt bypasses Snap) | Ctrl+Left-drag: Create Loop | Right-click or Shift+Left-click/drag: Extend/adjust existing Loop | Drag edges: Resize | Ctrl+Click or Double-click: Clear Loop");
        if (nearLoopStartEdge || nearLoopEndEdge) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
    }

    static float rulerClickStartX = 0.0f;
    static bool rulerScrubbing = false;
    static ma_uint64 rulerLastAppliedFrame = UINT64_MAX;
    static int rulerLoopDragMode = 0;   // 0: None, 1: Create Loop, 2: Resize Start, 3: Resize End
    static int rulerLoopDragButton = 0; // 0: Left mouse button, 1: Right mouse button
    static bool rulerLoopFromCtrlLeft = false;
    static float rulerLoopAnchorSec = 0.0f;
    static float rulerLoopMouseStartX = 0.0f;

    auto startExtendExistingLoop = [&](float targetSec, int mouseBtn) {
        if (targetSec < u_loop_start_sec) {
            u_loop_start_sec = std::max(0.0f, targetSec);
            rulerLoopDragMode = 2;
        }
        else if (targetSec > u_loop_end_sec) {
            u_loop_end_sec = std::max(u_loop_start_sec + 0.05f, targetSec);
            rulerLoopDragMode = 3;
        }
        else if ((targetSec - u_loop_start_sec) <= (u_loop_end_sec - targetSec)) {
            u_loop_start_sec = std::clamp(targetSec, 0.0f, std::max(0.0f, u_loop_end_sec - 0.05f));
            rulerLoopDragMode = 2;
        }
        else {
            u_loop_end_sec = std::max(u_loop_start_sec + 0.05f, targetSec);
            rulerLoopDragMode = 3;
        }
        rulerLoopDragButton = mouseBtn;
        rulerLoopFromCtrlLeft = false;
        rulerLoopMouseStartX = io.MousePos.x;
        SyncAudioPlaybackSpans();
    };

    if (rulerHovered && ImGui::IsMouseDoubleClicked(0)) {
        if (u_loop_enabled) {
            u_loop_enabled = false;
            SyncAudioPlaybackSpans();
            RecordUndoHistoryIfChanged();
        }
        rulerLoopDragMode = 0;
        rulerScrubbing = false;
    }
    else if (rulerHovered && ImGui::IsMouseClicked(1)) {
        float targetSec = (float)SnapTimelineTimeDouble(screenXToTime(io.MousePos.x), io.KeyAlt);
        if (hasValidLoop) {
            startExtendExistingLoop(targetSec, 1);
        }
        else {
            rulerLoopDragMode = 1;
            rulerLoopDragButton = 1;
            rulerLoopFromCtrlLeft = false;
            rulerLoopMouseStartX = io.MousePos.x;
            rulerLoopAnchorSec = targetSec;
        }
    }
    else if (ImGui::IsItemActivated()) {
        if (io.KeyCtrl) {
            rulerLoopDragMode = 1;
            rulerLoopDragButton = 0;
            rulerLoopFromCtrlLeft = true;
            rulerLoopMouseStartX = io.MousePos.x;
            rulerLoopAnchorSec = (float)SnapTimelineTimeDouble(screenXToTime(io.MousePos.x), io.KeyAlt);
        }
        else if (io.KeyShift && hasValidLoop) {
            float targetSec = (float)SnapTimelineTimeDouble(screenXToTime(io.MousePos.x), io.KeyAlt);
            startExtendExistingLoop(targetSec, 0);
        }
        else if (nearLoopStartEdge) {
            rulerLoopDragMode = 2;
            rulerLoopDragButton = 0;
            rulerLoopFromCtrlLeft = false;
            rulerLoopMouseStartX = io.MousePos.x;
        }
        else if (nearLoopEndEdge) {
            rulerLoopDragMode = 3;
            rulerLoopDragButton = 0;
            rulerLoopFromCtrlLeft = false;
            rulerLoopMouseStartX = io.MousePos.x;
        }
        else {
            rulerLoopDragMode = 0;
            rulerClickStartX = io.MousePos.x;
            rulerScrubbing = false;
            ma_uint64 targetFrame = computeSeekFrameFromScreenX(io.MousePos.x, io.KeyAlt);
            timeline_pos.store(targetFrame, std::memory_order_relaxed);
            rulerLastAppliedFrame = targetFrame;
        }
    }
    else if (ImGui::IsItemActive() && rulerLoopDragMode == 0) {
        if (!rulerScrubbing && std::abs(io.MousePos.x - rulerClickStartX) >= 6.0f) {
            rulerScrubbing = true;
        }
        if (rulerScrubbing) {
            ma_uint64 targetFrame = computeSeekFrameFromScreenX(io.MousePos.x, io.KeyAlt);
            if (targetFrame != rulerLastAppliedFrame) {
                timeline_pos.store(targetFrame, std::memory_order_relaxed);
                rulerLastAppliedFrame = targetFrame;
            }
        }
    }
    else if (rulerLoopDragMode == 0) {
        rulerScrubbing = false;
    }

    if (rulerLoopDragMode == 1) {
        bool dragging = ImGui::IsMouseDown(rulerLoopDragButton);
        if (dragging) {
            if (std::abs(io.MousePos.x - rulerLoopMouseStartX) >= 4.0f) {
                float curSec = (float)SnapTimelineTimeDouble(screenXToTime(io.MousePos.x), io.KeyAlt);
                float a = std::min(rulerLoopAnchorSec, curSec);
                float b = std::max(rulerLoopAnchorSec, curSec);
                if (b - a >= 0.05f) {
                    u_loop_enabled = true;
                    u_loop_start_sec = a;
                    u_loop_end_sec = b;
                    SyncAudioPlaybackSpans();
                }
            }
        }
        else {
            if (std::abs(io.MousePos.x - rulerLoopMouseStartX) < 4.0f && rulerLoopFromCtrlLeft && u_loop_enabled) {
                u_loop_enabled = false;
                SyncAudioPlaybackSpans();
            }
            rulerLoopDragMode = 0;
            SyncAudioPlaybackSpans();
            RecordUndoHistoryIfChanged();
        }
    }
    else if (rulerLoopDragMode == 2) {
        if (ImGui::IsMouseDown(rulerLoopDragButton)) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            float s = (float)SnapTimelineTimeDouble(screenXToTime(io.MousePos.x), io.KeyAlt);
            u_loop_start_sec = std::clamp(s, 0.0f, std::max(0.0f, u_loop_end_sec - 0.05f));
            SyncAudioPlaybackSpans();
        }
        else {
            rulerLoopDragMode = 0;
            SyncAudioPlaybackSpans();
            RecordUndoHistoryIfChanged();
        }
    }
    else if (rulerLoopDragMode == 3) {
        if (ImGui::IsMouseDown(rulerLoopDragButton)) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            float e = (float)SnapTimelineTimeDouble(screenXToTime(io.MousePos.x), io.KeyAlt);
            u_loop_end_sec = std::max(u_loop_start_sec + 0.05f, e);
            SyncAudioPlaybackSpans();
        }
        else {
            rulerLoopDragMode = 0;
            SyncAudioPlaybackSpans();
            RecordUndoHistoryIfChanged();
        }
    }

    // 3) 범용 트랙 레인 및 클립 / 고해상도 파형 / 매끄러운 오토메이션 곡선 렌더링
    static int activeClipIdx = -1;
    static int activeDragMode = 0; // 0:None, 1:MoveClip, 2:TrimLeft, 3:TrimRight, 4:MovePoint, 5:MoveTension, 6:SlipAudio
    static int activePointIdx = -1;
    static float dragStartMouseSec = 0.0f;
    static float dragOrigStartSec = 0.0f;
    static float dragOrigDurSec = 0.0f;
    static float dragOrigOffsetSec = 0.0f;
    static float dragOrigTension = 0.0f;
    static float dragStartMouseY = 0.0f;
    static std::vector<AutomationPoint> dragOrigPoints;

    static bool isSlicingDrag = false;
    static ImVec2 sliceStartPos = ImVec2(0, 0);
    static ImVec2 sliceEndPos = ImVec2(0, 0);
    bool rightShiftDown = ImGui::IsKeyDown(ImGuiKey_RightShift) || ((GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0);

    static int ctxClipId = -1;
    static int ctxPointIdx = -1;
    static int ctxTrackIdx = -1;
    static int addMediaTrackTarget = -1;
    static bool openTypeInValueModal = false;
    static float typeInRealValueBuf = 0.0f;

    auto findClipIndexById = [](int cid) -> int {
        if (cid < 0) return -1;
        for (int i = 0; i < (int)g_PlaylistClips.size(); ++i) {
            if (g_PlaylistClips[i].id == cid) return i;
        }
        return -1;
    };

    bool anyTrackSoloActive = false;
    for (const auto& t : g_PlaylistTracks) {
        if (!t.disabled && t.solo) { anyTrackSoloActive = true; break; }
    }

    auto rawLinToDb = [](float lin) -> float {
        if (lin <= 1e-5f) return -100.0f; // -100 dBFS 바닥
        return 20.0f * std::log10(lin);
    };
    auto dbToMeterNorm = [](float db) -> float {
        if (db <= -60.0f) return 0.0f;
        return std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
    };

    SanitizeTrackGroupFlags();

    float totalTracksHeight = 0.0f;
    for (int ti = 0; ti < (int)g_PlaylistTracks.size(); ++ti) {
        if (!IsTrackHiddenByCollapsedGroup(ti)) totalTracksHeight += g_PlaylistTracks[ti].height;
    }
    float maxScrollY = std::max(0.0f, totalTracksHeight - track_area_h + 24.0f);
    u_timeline_scroll_y = std::clamp(u_timeline_scroll_y, 0.0f, maxScrollY);

    auto getTrackScreenRect = [&](int targetIdx, float& outTop, float& outHeight) -> bool {
        if (targetIdx < 0 || targetIdx >= (int)g_PlaylistTracks.size() || IsTrackHiddenByCollapsedGroup(targetIdx)) return false;
        float sy = track_area_y - u_timeline_scroll_y;
        for (int k = 0; k < targetIdx; ++k) {
            if (!IsTrackHiddenByCollapsedGroup(k)) sy += g_PlaylistTracks[k].height;
        }
        outTop = sy;
        outHeight = g_PlaylistTracks[targetIdx].height;
        return true;
    };

    ImVec2 tracks_clip_min = ImVec2(canvas_pos.x, track_area_y);
    ImVec2 tracks_clip_max = ImVec2(canvas_pos.x + canvas_avail.x, canvas_pos.y + canvas_avail.y);

    // 마키 다중 선택 상태: 클립 렌더링보다 먼저 확정해 1프레임 지연 및 깜빡임 원천 제거
    static bool marqueeActive = false;
    static bool marqueeAdditive = false;
    static bool marqueeExceededThreshold = false;
    static ImVec2 marqueeStartPos = ImVec2(0, 0);
    static ImVec2 marqueeEndPos = ImVec2(0, 0);
    static std::vector<int> marqueeBaseSelection;
    static int marqueeClickHitClipId = -1;

    if (marqueeActive) {
        marqueeEndPos = io.MousePos;
        float dragDist = std::hypot(marqueeEndPos.x - marqueeStartPos.x, marqueeEndPos.y - marqueeStartPos.y);
        if (dragDist >= 4.0f) {
            marqueeExceededThreshold = true;
        }
        if (ImGui::IsMouseDown(0)) {
            if (marqueeExceededThreshold) {
                ImVec2 boxMin(std::min(marqueeStartPos.x, marqueeEndPos.x), std::min(marqueeStartPos.y, marqueeEndPos.y));
                ImVec2 boxMax(std::max(marqueeStartPos.x, marqueeEndPos.x), std::max(marqueeStartPos.y, marqueeEndPos.y));
                if (marqueeAdditive) {
                    g_SelectedTimelineClipIds = marqueeBaseSelection;
                }
                else {
                    g_SelectedTimelineClipIds.clear();
                }
                g_SelectedTimelineClipId = g_SelectedTimelineClipIds.empty() ? -1 : g_SelectedTimelineClipIds.back();
                for (const auto& c : g_PlaylistClips) {
                    float trTop = 0.0f, trH = 64.0f;
                    if (!getTrackScreenRect(c.trackIdx, trTop, trH)) continue;
                    float trBot = trTop + trH;
                    float cx1 = timeToScreenX(c.startTimeSec);
                    float cx2 = timeToScreenX(c.startTimeSec + c.durationSec);
                    if (cx2 >= boxMin.x && cx1 <= boxMax.x && (trBot - 2.0f) >= boxMin.y && (trTop + 2.0f) <= boxMax.y) {
                        AddClipToSelection(c.id);
                    }
                }
                g_SelectedTimelineClipId = g_SelectedTimelineClipIds.empty() ? -1 : g_SelectedTimelineClipIds.back();
            }
        }
        else {
            if (!marqueeExceededThreshold) {
                if (marqueeClickHitClipId >= 0) {
                    ToggleClipSelection(marqueeClickHitClipId);
                }
                else if (!marqueeAdditive) {
                    ClearClipSelection();
                }
            }
            marqueeActive = false;
            marqueeExceededThreshold = false;
            marqueeClickHitClipId = -1;
            marqueeBaseSelection.clear();
        }
    }

    int hoveredTrackIdx = -1;
    {
        float scan_y = track_area_y - u_timeline_scroll_y;
        for (int i = 0; i < (int)g_PlaylistTracks.size(); ++i) {
            if (IsTrackHiddenByCollapsedGroup(i)) continue;
            if (io.MousePos.y >= scan_y && io.MousePos.y < scan_y + g_PlaylistTracks[i].height) {
                hoveredTrackIdx = i;
                break;
            }
            scan_y += g_PlaylistTracks[i].height;
        }
    }

    // 호버 커서 판정과 좌클릭 드래그 리사이즈 판정이 100% 동일하게 공유하는 히트 테스트 헬퍼
    struct ClipEdgeHit {
        int clipIdx = -1;
        int edgeSide = 0; // 0: None, 1: Left, 2: Right
    };

    auto findAutoHandleHit = [&](ImVec2 pt, int trackIdx, bool allowDeleteTool, int& outClipIdx, int& outPtIdx, int& outTensionIdx) {
        outClipIdx = -1;
        outPtIdx = -1;
        outTensionIdx = -1;
        if (trackIdx < 0 || trackIdx >= (int)g_PlaylistTracks.size()) return;
        float trTop = 0.0f, trH = 64.0f;
        if (!getTrackScreenRect(trackIdx, trTop, trH)) return;
        float trBot = trTop + trH;
        const float ch_bar = 18.0f;
        // 오토메이션 클립 상단 헤더 바에서는 클립 이동/끝단 리사이즈가 포인트보다 항상 우선
        if (pt.y <= trTop + 2.0f + ch_bar) return;

        float body_top = trTop + 2.0f + ch_bar + 2.0f;
        float body_bot = trBot - 4.0f;
        float body_h = std::max(10.0f, body_bot - body_top);

        for (int cIdx = (int)g_PlaylistClips.size() - 1; cIdx >= 0 && outPtIdx == -1; --cIdx) {
            const auto& c = g_PlaylistClips[cIdx];
            if (c.trackIdx != trackIdx || c.clipType != CLIP_AUTOMATION) continue;
            float cx1 = timeToScreenX(c.startTimeSec);
            float cx2 = timeToScreenX(c.startTimeSec + c.durationSec);
            bool nearOuterEdge = (std::abs(pt.x - cx1) <= 6.0f || std::abs(pt.x - cx2) <= 6.0f);
            // 끝선 근처에서는 포인트 중심(6.0px)에 정확히 올라갔을 때만 포인트 우선, 바깥쪽/살짝 떨어진 끝선은 리사이즈 우선
            float hitR2 = nearOuterEdge ? 36.0f : 64.0f;
            for (size_t p = 0; p < c.points.size(); ++p) {
                ImVec2 pt_pos = ImVec2(timeToScreenX(c.startTimeSec + c.points[p].timeOffsetSec), body_bot - c.points[p].valueNorm * body_h);
                float dSq = (pt.x - pt_pos.x) * (pt.x - pt_pos.x) + (pt.y - pt_pos.y) * (pt.y - pt_pos.y);
                if (dSq <= hitR2) {
                    outClipIdx = cIdx;
                    outPtIdx = (int)p;
                    break;
                }
            }
        }
        if (outPtIdx == -1 && !allowDeleteTool) {
            for (int cIdx = (int)g_PlaylistClips.size() - 1; cIdx >= 0 && outTensionIdx == -1; --cIdx) {
                const auto& c = g_PlaylistClips[cIdx];
                if (c.trackIdx != trackIdx || c.clipType != CLIP_AUTOMATION) continue;
                for (size_t p = 0; p + 1 < c.points.size(); ++p) {
                    const auto& p0 = c.points[p];
                    const auto& p1 = c.points[p + 1];
                    float mid_t = (p0.timeOffsetSec + p1.timeOffsetSec) * 0.5f;
                    float mid_v = EvaluateCurveSegment(0.5f, p0.valueNorm, p1.valueNorm, p1.tension, p1.mode);
                    ImVec2 t_pos = ImVec2(timeToScreenX(c.startTimeSec + mid_t), body_bot - mid_v * body_h);
                    float dSq = (pt.x - t_pos.x) * (pt.x - t_pos.x) + (pt.y - t_pos.y) * (pt.y - t_pos.y);
                    if (dSq <= 64.0f) {
                        outClipIdx = cIdx;
                        outTensionIdx = (int)(p + 1);
                        break;
                    }
                }
            }
        }
    };

    auto findClipEdgeHit = [&](ImVec2 pt, int trackIdx) -> ClipEdgeHit {
        ClipEdgeHit best;
        if (trackIdx < 0 || trackIdx >= (int)g_PlaylistTracks.size()) return best;
        float trTop = 0.0f, trH = 64.0f;
        if (!getTrackScreenRect(trackIdx, trTop, trH)) return best;
        float trBot = trTop + trH;
        if (pt.y < trTop + 2.0f || pt.y > trBot - 2.0f) return best;

        int autoC = -1, autoP = -1, autoT = -1;
        findAutoHandleHit(pt, trackIdx, false, autoC, autoP, autoT);
        if (autoP != -1 || autoT != -1) return best;

        float bestDist = 1e9f;
        for (int cIdx = (int)g_PlaylistClips.size() - 1; cIdx >= 0; --cIdx) {
            const auto& c = g_PlaylistClips[cIdx];
            if (c.trackIdx != trackIdx) continue;
            // Part B-1: 비디오 클립도 원본 길이 한도 내 자유 트림/복원을 허용하도록 끝단 히트 오픈
            float cx1 = timeToScreenX(c.startTimeSec);
            float cx2 = timeToScreenX(c.startTimeSec + c.durationSec);
            float clipW = std::max(0.0f, cx2 - cx1);
            float outerReach = 6.0f;
            float innerReach = std::min(6.0f, clipW * 0.25f);

            bool hitLeft  = (pt.x >= cx1 - outerReach && pt.x <= cx1 + innerReach);
            bool hitRight = (pt.x >= cx2 - innerReach && pt.x <= cx2 + outerReach);
            if (hitLeft) {
                float d = std::abs(pt.x - cx1);
                if (d < bestDist) { bestDist = d; best.clipIdx = cIdx; best.edgeSide = 1; }
            }
            if (hitRight) {
                float d = std::abs(pt.x - cx2);
                if (d < bestDist) { bestDist = d; best.clipIdx = cIdx; best.edgeSide = 2; }
            }
        }
        return best;
    };

    bool mouseInTrackCanvasNow = (io.MousePos.x >= track_area_x && io.MousePos.x <= track_area_x + track_area_w &&
                                  io.MousePos.y >= track_area_y && io.MousePos.y <= tracks_clip_max.y);
    bool wantSliceModePre = rightShiftDown || (u_playlist_tool == 2);
    ClipEdgeHit hoveredEdgeHit;
    if (mouseInTrackCanvasNow && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) &&
        u_playlist_tool == 0 && !wantSliceModePre && !isSlicingDrag && !marqueeActive && activeDragMode == 0 && !io.KeyCtrl) {
        hoveredEdgeHit = findClipEdgeHit(io.MousePos, hoveredTrackIdx);
    }

    draw->PushClipRect(tracks_clip_min, tracks_clip_max, true);

    bool tensionHoveredAny = false;
    bool openTrackHeaderPopup = false;
    static bool openRenameTrackModal = false;
    static int renameTrackTargetIdx = -1;
    static char renameTrackBuf[128] = "";

    float cur_y = track_area_y - u_timeline_scroll_y;
    for (int tIdx = 0; tIdx < (int)g_PlaylistTracks.size(); ++tIdx) {
        if (IsTrackHiddenByCollapsedGroup(tIdx)) continue;
        PlaylistTrack& tr = g_PlaylistTracks[tIdx];
        float th = tr.height;
        if (cur_y + th < track_area_y) { cur_y += th; continue; }
        if (cur_y > tracks_clip_max.y) break;

        bool effDisabled = IsTrackEffectivelyDisabled(tIdx);
        bool effMuted = IsTrackEffectivelyMuted(tIdx);
        bool isGrpParent = IsTrackGroupParent(tIdx);
        bool isGrpChild = tr.groupedWithAbove;

        bool trackHasAudio = false;
        for (const auto& c : g_PlaylistClips) {
            if (c.trackIdx == tIdx && c.clipType == CLIP_AUDIO) { trackHasAudio = true; break; }
        }

        float grpIndent = isGrpChild ? 14.0f : 0.0f;
        ImVec2 h_min = ImVec2(canvas_pos.x, cur_y);
        ImVec2 h_max = ImVec2(track_area_x, cur_y + th);
        ImU32 hdrBg = effDisabled ? T.canvasBg : T.panelBg;
        DrawGlassPanelSurface(draw, h_min, h_max, hdrBg, T.border, 0.0f, effDisabled ? (uint8_t)(T.sheenAlpha / 2) : T.sheenAlpha);

        // Part 2-2: 그룹화된 하위 트랙 좌측 들여쓰기 + 계층 브랜치 연결선
        if (isGrpChild) {
            ImU32 branchCol = (T.accent & 0x00FFFFFF) | (T.isLight ? 0x9C000000 : 0x8E000000);
            float bx = h_min.x + 8.0f;
            float midY = h_min.y + 15.0f;
            bool hasNextChild = (tIdx + 1 < (int)g_PlaylistTracks.size() && g_PlaylistTracks[tIdx + 1].groupedWithAbove);
            draw->AddLine(ImVec2(bx, h_min.y), ImVec2(bx, hasNextChild ? h_max.y : midY), branchCol, 1.2f);
            draw->AddLine(ImVec2(bx, midY), ImVec2(bx + 7.0f, midY), branchCol, 1.2f);
        }

        float nameStartX = h_min.x + 10.0f + grpIndent + (isGrpParent ? 20.0f : 0.0f);
        float nameMaxX = trackHasAudio ? (h_max.x - 32.0f) : (h_max.x - 10.0f);
        draw->PushClipRect(ImVec2(nameStartX - 1.0f, h_min.y + 2.0f), ImVec2(std::max(nameStartX + 4.0f, nameMaxX), h_min.y + 28.0f), true);
        if (effDisabled) {
            std::string disName = tr.name + " [OFF]";
            draw->AddText(ImVec2(nameStartX, h_min.y + 8.0f), T.textDisabled, disName.c_str());
        }
        else {
            draw->AddText(ImVec2(nameStartX, h_min.y + 8.0f), T.textPrimary, tr.name.c_str());
        }
        draw->PopClipRect();

        // 트랙 헤더 우클릭(컨텍스트 메뉴) & 이름 영역 더블클릭(즉시 Rename)
        float visHdrTop = std::max(h_min.y, track_area_y);
        float visHdrBot = std::min(h_max.y, tracks_clip_max.y);
        bool inTrackHdrRect = (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)
            && io.MousePos.x >= h_min.x && io.MousePos.x < h_max.x
            && io.MousePos.y >= visHdrTop && io.MousePos.y <= visHdrBot);
        if (inTrackHdrRect && ImGui::IsMouseClicked(1)) {
            ctxTrackIdx = tIdx;
            openTrackHeaderPopup = true;
        }
        if (inTrackHdrRect && ImGui::IsMouseDoubleClicked(0) && io.MousePos.y < h_min.y + 28.0f && io.MousePos.x >= nameStartX - 2.0f) {
            renameTrackTargetIdx = tIdx;
            snprintf(renameTrackBuf, sizeof(renameTrackBuf), "%s", tr.name.c_str());
            openRenameTrackModal = true;
        }

        ImGui::PushID(8000 + tIdx);
        // 부모 트랙 접기/펼치기 화살표 버튼 (고정 크기 17x17)
        if (isGrpParent && h_min.y + 6.0f >= track_area_y - 2.0f && h_min.y + 24.0f <= tracks_clip_max.y + 2.0f) {
            ImGui::SetCursorScreenPos(ImVec2(h_min.x + 8.0f + grpIndent, h_min.y + 6.0f));
            if (DrawStudioButton(tr.groupCollapsed ? ">##GrpExp" : "v##GrpExp", !tr.groupCollapsed, ImVec2(17.0f, 17.0f), BTN_TOOL,
                Tr("하위 그룹 트랙 접기/펼치기", "Collapse or expand grouped child tracks."))) {
                tr.groupCollapsed = !tr.groupCollapsed;
                RecordUndoHistoryIfChanged();
            }
        }
        float hdr_btn_y = h_min.y + 33.0f;
        if (hdr_btn_y >= track_area_y - 2.0f && hdr_btn_y + 22.0f <= tracks_clip_max.y + 2.0f) {
            ImGui::SetCursorScreenPos(ImVec2(h_min.x + 10.0f + grpIndent, hdr_btn_y));
            if (DrawStudioButton("M", effMuted, ImVec2(26, 22), BTN_MUTE,
                Tr("이 트랙(및 하위 그룹)을 음소거합니다.", "Mute this track (and grouped children)."), !effDisabled)) {
                tr.muted = !tr.muted; SyncAudioPlaybackSpans(); RecordUndoHistoryIfChanged();
            }
            ImGui::SameLine(0, 4.0f);
            if (DrawStudioButton("S", tr.solo, ImVec2(26, 22), BTN_STATE,
                Tr("이 트랙만 솔로로 재생합니다.", "Solo this track."), !effDisabled)) {
                tr.solo = !tr.solo; SyncAudioPlaybackSpans(); RecordUndoHistoryIfChanged();
            }
            ImGui::SameLine(0, 6.0f);
            float addBtnW = isGrpChild ? 58.0f : 64.0f;
            if (DrawStudioButton("+ Clip", false, ImVec2(addBtnW, 22), BTN_ACTION,
                Tr("이 범용 트랙에 오디오·비디오·이미지·오토메이션 클립을 추가합니다.", "Insert Audio, Video, Image, or Automation clip into this universal track."), !effDisabled)) {
                addMediaTrackTarget = tIdx;
                ImGui::OpenPopup("UniversalTrackInsertPopup");
            }
        }

        // 오디오 트랙 헤더 우측 실시간 스테레오 레벨 미터 (-60~0dB 고정 다단 그라데이션 + 피크 홀드, 라벨 없음)
        if (trackHasAudio && tIdx < MAX_TRACK_METERS) {
            bool meterMuted = effDisabled || effMuted || (anyTrackSoloActive && !tr.solo);
            float dt = std::clamp(io.DeltaTime, 0.0f, 0.1f);
            float rawL = meterMuted ? 0.0f : g_TrackMeters[tIdx].peakL.load(std::memory_order_relaxed);
            float rawR = meterMuted ? 0.0f : g_TrackMeters[tIdx].peakR.load(std::memory_order_relaxed);
            float dbL = meterMuted ? -100.0f : rawLinToDb(rawL);
            float dbR = meterMuted ? -100.0f : rawLinToDb(rawR);
            float tgtL = dbToMeterNorm(dbL);
            float tgtR = dbToMeterNorm(dbR);

            float barFalloff = dt * 0.90f; // 부드러운 레벨 막대 감쇠
            auto updateMeterChannel = [&](float tgtNorm, float curDb, float& dispNorm, float& peakHoldDb, float& peakTimer) {
                if (meterMuted) {
                    dispNorm = 0.0f;
                    peakHoldDb = -100.0f;
                    peakTimer = 0.0f;
                    return;
                }
                dispNorm = (tgtNorm >= dispNorm) ? tgtNorm : std::max(tgtNorm, dispNorm - barFalloff);

                if (curDb > -60.0f && curDb >= peakHoldDb) {
                    peakHoldDb = std::min(curDb, 1.0f);
                    peakTimer = 0.6f; // 0.6초 피크 홀드 유지
                }
                else if (peakTimer > 0.0f) {
                    peakTimer = std::max(0.0f, peakTimer - dt);
                }
                else if (peakHoldDb > -60.0f) {
                    peakHoldDb -= 32.0f * dt; // 초당 32 dB 부드러운 하강
                    if (peakHoldDb <= -60.0f) peakHoldDb = -100.0f;
                }
            };
            updateMeterChannel(tgtL, dbL, g_TrackMeterDisplayL[tIdx], g_TrackMeterPeakHoldDbL[tIdx], g_TrackMeterPeakTimerL[tIdx]);
            updateMeterChannel(tgtR, dbR, g_TrackMeterDisplayR[tIdx], g_TrackMeterPeakHoldDbR[tIdx], g_TrackMeterPeakTimerR[tIdx]);

            float barW   = 7.0f;
            float barGap = 2.0f;
            float mRight = h_max.x - 8.0f;
            float mLeft  = mRight - (barW * 2.0f + barGap);
            float mTop   = h_min.y + 6.0f;
            float mBot   = h_max.y - 6.0f;

            float innerTop = mTop + 1.0f;
            float innerBot = std::max(innerTop + 4.0f, mBot - 1.0f);
            float innerH   = innerBot - innerTop;

            // -60 dB ~ 0 dB 전체 높이에 고정된 4구간 연속 그라데이션 위치
            float yNeg18 = innerBot - dbToMeterNorm(-18.0f) * innerH; // 70%
            float yNeg6  = innerBot - dbToMeterNorm(-6.0f)  * innerH; // 90%
            float yNeg2  = innerBot - dbToMeterNorm(-2.0f)  * innerH; // 96.7%

            const ImU32 colDeepEmerald = IM_COL32(31, 163, 107, 255); // #1FA36B (-60 dB)
            const ImU32 colBrightGreen = IM_COL32(62, 209, 120, 255); // #3ED178 (-18 dB)
            const ImU32 colYellow      = IM_COL32(217, 212, 72, 255); // #D9D448 (-6 dB)
            const ImU32 colOrange      = IM_COL32(240, 138, 36, 255); // #F08A24 (-2 dB)
            const ImU32 colRed         = IM_COL32(229, 69, 69, 255);  // #E54545 (0 dB)

            ImU32 troughBg = T.isLight
                ? (meterMuted ? IM_COL32(226, 229, 236, 255) : IM_COL32(206, 212, 224, 255))
                : (meterMuted ? IM_COL32(24, 26, 32, 220)    : T.canvasBg);
            ImU32 troughBorder = T.isLight
                ? (meterMuted ? IM_COL32(204, 209, 219, 200) : IM_COL32(174, 182, 198, 255))
                : (meterMuted ? ((T.border & 0x00FFFFFF) | 0x90000000) : T.border);

            auto drawStereoBar = [&](float bx, float normVal, float peakHoldDb) {
                ImVec2 wellMin(bx, mTop);
                ImVec2 wellMax(bx + barW, mBot);
                draw->AddRectFilled(wellMin, wellMax, troughBg, 1.5f);
                draw->AddRect(wellMin, wellMax, troughBorder, 1.5f, 0, 1.0f);

                float innerX0 = bx + 1.0f;
                float innerX1 = bx + barW - 1.0f;

                if (!meterMuted && normVal > 0.002f) {
                    float levelTopY = innerBot - normVal * innerH;
                    if (levelTopY < innerBot - 0.3f) {
                        // 고정 전체 그라데이션을 현재 레벨 영역으로만 3인자 PushClipRect로 클리핑
                        draw->PushClipRect(ImVec2(innerX0, levelTopY), ImVec2(innerX1, innerBot), true);
                        draw->AddRectFilledMultiColor(ImVec2(innerX0, yNeg18),   ImVec2(innerX1, innerBot), colBrightGreen, colBrightGreen, colDeepEmerald, colDeepEmerald);
                        draw->AddRectFilledMultiColor(ImVec2(innerX0, yNeg6),    ImVec2(innerX1, yNeg18),   colYellow,      colYellow,      colBrightGreen, colBrightGreen);
                        draw->AddRectFilledMultiColor(ImVec2(innerX0, yNeg2),    ImVec2(innerX1, yNeg6),    colOrange,      colOrange,      colYellow,      colYellow);
                        draw->AddRectFilledMultiColor(ImVec2(innerX0, innerTop), ImVec2(innerX1, yNeg2),    colRed,         colRed,         colOrange,      colOrange);
                        draw->PopClipRect();
                    }
                }

                if (!meterMuted && peakHoldDb > -60.0f) {
                    float peakNorm = dbToMeterNorm(peakHoldDb);
                    float peakY = std::clamp(innerBot - peakNorm * innerH, innerTop, std::max(innerTop, innerBot - 2.0f));
                    ImU32 peakCol;
                    if (peakHoldDb >= 0.0f) {
                        peakCol = T.isLight ? IM_COL32(226, 42, 42, 255) : IM_COL32(255, 72, 72, 255);
                    }
                    else if (peakHoldDb >= -6.0f) {
                        peakCol = T.isLight ? IM_COL32(224, 146, 18, 255) : IM_COL32(252, 208, 66, 255);
                    }
                    else {
                        peakCol = T.isLight ? IM_COL32(22, 166, 104, 255) : IM_COL32(110, 244, 178, 255);
                    }
                    draw->AddRectFilled(ImVec2(innerX0, peakY), ImVec2(innerX1, peakY + 2.0f), peakCol);
                }
            };

            drawStereoBar(mLeft, g_TrackMeterDisplayL[tIdx], g_TrackMeterPeakHoldDbL[tIdx]);
            drawStereoBar(mLeft + barW + barGap, g_TrackMeterDisplayR[tIdx], g_TrackMeterPeakHoldDbR[tIdx]);
        }
        if (ImGui::BeginPopup("UniversalTrackInsertPopup")) {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); }
            ImGui::TextColored(ColU32ToVec4(T.accent), "Insert into %s", tr.name.c_str());
            ImGui::Separator();
            if (ImGui::MenuItem(Tr("오디오 클립 가져오기...", "Import Audio Clip..."))) {
                g_TargetTrackForNewMedia = addMediaTrackTarget;
                RequestOpenFileAsync(1, "Audio Files (*.wav;*.mp3;*.flac;*.ogg;*.m4a)\0*.wav;*.mp3;*.flac;*.ogg;*.m4a;*.aac\0All Files (*.*)\0*.*\0");
            }
            if (ImGui::MenuItem(Tr("이미지 클립 가져오기...", "Import Image Clip..."))) {
                g_TargetTrackForNewMedia = addMediaTrackTarget;
                RequestOpenFileAsync(2, "Image\0*.jpg;*.jpeg;*.png;*.bmp;*.webp\0");
            }
            if (ImGui::MenuItem(Tr("비디오 클립 가져오기...", "Import Video Clip..."))) {
                g_TargetTrackForNewMedia = addMediaTrackTarget;
                RequestOpenFileAsync(3, "Video\0*.mp4;*.avi;*.mov;*.mkv;*.webm\0");
            }
            ImGui::Separator();
            if (ImGui::BeginMenu("Create Automation Clip")) {
                if (g_AutomatableParams.empty()) {
                    ImGui::TextDisabled("(No parameters registered yet)");
                }
                else {
                    for (const auto& p : g_AutomatableParams) {
                        if (ImGui::MenuItem(p.name.c_str())) {
                            CreateAutomationClipOnTimeline(p.name, p.ptr, p.minVal, p.maxVal, p.defaultVal, p.unitFmt.c_str(), addMediaTrackTarget);
                        }
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();

        // 우측 트랙 레인 배경 및 수직 그리드 (PushClipRect 3인자 규격 엄수)
        ImVec2 l_min = ImVec2(track_area_x, cur_y);
        ImVec2 l_max = ImVec2(track_area_x + track_area_w, cur_y + th);
        draw->AddRectFilled(l_min, l_max, (tIdx % 2 == 0) ? T.trackRowEven : T.trackRowOdd);
        draw->PushClipRect(
            ImVec2(std::max(l_min.x, track_area_x), std::max(l_min.y, track_area_y)),
            ImVec2(l_max.x, std::min(l_max.y, tracks_clip_max.y)),
            true
        );

        // 적응형 눈금자 스케일과 동일한 트랙 배경 세로 그리드 선 렌더링
        if (gridScale.isBpm) {
            if (gridScale.drawFineStepLines) {
                float fs = gridScale.stepSec * 0.25f;
                int f0 = std::max(0, (int)std::floor(startSec / fs));
                int f1 = (int)std::ceil(endSec / fs) + 1;
                for (int f = f0; f <= f1; ++f) {
                    if (f % 4 == 0) continue;
                    float fx = timeToScreenX(f * fs);
                    draw->AddLine(ImVec2(fx, l_min.y), ImVec2(fx, l_max.y), T.gridFine, 1.0f);
                }
            }
            if (gridScale.drawStepLines) {
                int s0 = std::max(0, (int)std::floor(startSec / gridScale.stepSec));
                int s1 = (int)std::ceil(endSec / gridScale.stepSec) + 1;
                for (int s = s0; s <= s1; ++s) {
                    if (s % 4 == 0) continue;
                    float sx = timeToScreenX(s * gridScale.stepSec);
                    draw->AddLine(ImVec2(sx, l_min.y), ImVec2(sx, l_max.y), T.gridSub, 1.0f);
                }
            }
            if (gridScale.drawBeatLines) {
                int bt0 = std::max(0, (int)std::floor(startSec / gridScale.beatSec));
                int bt1 = (int)std::ceil(endSec / gridScale.beatSec) + 1;
                for (int bt = bt0; bt <= bt1; ++bt) {
                    if (bt % 4 == 0) continue;
                    float btx = timeToScreenX(bt * gridScale.beatSec);
                    draw->AddLine(ImVec2(btx, l_min.y), ImVec2(btx, l_max.y), T.gridMinor, 1.0f);
                }
            }
            if (gridScale.drawBarSub) {
                int sb0 = std::max(0, (int)std::floor(startSec / (gridScale.barSec * gridScale.barSubStep))) * gridScale.barSubStep;
                int sb1 = (int)std::ceil(endSec / gridScale.barSec) + gridScale.barSubStep;
                for (int b = sb0; b <= sb1; b += gridScale.barSubStep) {
                    if (b % gridScale.barMajorStep == 0) continue;
                    float bx = timeToScreenX(b * gridScale.barSec);
                    draw->AddLine(ImVec2(bx, l_min.y), ImVec2(bx, l_max.y), T.gridMinor, 1.0f);
                }
            }
            int b0 = std::max(0, (int)std::floor(startSec / (gridScale.barSec * gridScale.barMajorStep))) * gridScale.barMajorStep;
            int b1 = (int)std::ceil(endSec / gridScale.barSec) + gridScale.barMajorStep;
            for (int b = b0; b <= b1; b += gridScale.barMajorStep) {
                float bx = timeToScreenX(b * gridScale.barSec);
                draw->AddLine(ImVec2(bx, l_min.y), ImVec2(bx, l_max.y), T.gridMajor, 1.2f);
            }
        }
        else {
            if (gridScale.drawMinor) {
                int m0 = std::max(0, (int)std::floor(startSec / gridScale.minorSec));
                int m1 = (int)std::ceil(endSec / gridScale.minorSec) + 1;
                for (int m = m0; m <= m1; ++m) {
                    float mx = timeToScreenX(m * gridScale.minorSec);
                    draw->AddLine(ImVec2(mx, l_min.y), ImVec2(mx, l_max.y), T.gridSub, 1.0f);
                }
            }
            int g0 = std::max(0, (int)std::floor(startSec / gridScale.majorSec));
            int g1 = (int)std::ceil(endSec / gridScale.majorSec) + 1;
            for (int g = g0; g <= g1; ++g) {
                float gx = timeToScreenX(g * gridScale.majorSec);
                draw->AddLine(ImVec2(gx, l_min.y), ImVec2(gx, l_max.y), T.gridMajor, 1.2f);
            }
        }
        draw->AddRect(l_min, l_max, T.border);

        // 해당 트랙에 속한 클립들 렌더링
        for (int cIdx = 0; cIdx < (int)g_PlaylistClips.size(); ++cIdx) {
            PlaylistClip& clip = g_PlaylistClips[cIdx];
            if (clip.trackIdx != tIdx) continue;

            float cx1 = timeToScreenX(clip.startTimeSec);
            float cx2 = timeToScreenX(clip.startTimeSec + clip.durationSec);
            if (cx2 < l_min.x || cx1 > l_max.x) continue;

            ImVec2 c_min = ImVec2(cx1, l_min.y + 2.0f);
            ImVec2 c_max = ImVec2(cx2, l_max.y - 2.0f);
            float ch_bar = 18.0f;

            bool isMutedClip = (clip.muted || effMuted || effDisabled);
            ImU32 palBg = 0, palBrd = 0;
            GetThemeClipPalette(clip.clipType, palBg, palBrd);
            bool isAutoClip = (clip.clipType == CLIP_AUTOMATION);

            bool mouseInTrackCanvas = (io.MousePos.x >= track_area_x && io.MousePos.x <= track_area_x + track_area_w &&
                                       io.MousePos.y >= track_area_y && io.MousePos.y <= tracks_clip_max.y);
            bool isClipHovered = mouseInTrackCanvas && (io.MousePos.x >= c_min.x && io.MousePos.x <= c_max.x &&
                                                        io.MousePos.y >= c_min.y && io.MousePos.y <= c_max.y);
            bool isDeleteTargetHover = (u_playlist_tool == 3 && isClipHovered);
            if (isDeleteTargetHover) {
                g_HoverHintText = Tr("[D] 삭제 도구: 좌클릭하여 이 클립(또는 오토메이션 포인트)을 즉시 삭제합니다.",
                                     "[D] Delete Tool: Left-click to delete this clip (or automation point) immediately.");
            }

            // Part B-3: 모든 클립(오디오·비디오·이미지·오토메이션) 바디를 반투명화해 뒤쪽 마디/박/스텝 세로 그리드가 선명히 비치도록 처리
            ImU32 bodyCol = isAutoClip
                ? (isMutedClip
                    ? ((T.depth3Border & 0x00FFFFFF) | 0x16000000)
                    : ((palBg & 0x00FFFFFF) | (T.isLight ? 0x26000000 : 0x24000000)))
                : (isMutedClip
                    ? ((T.depth3Border & 0x00FFFFFF) | 0x24000000)
                    : ((palBg & 0x00FFFFFF) | (T.isLight ? 0x48000000 : 0x44000000)));
            ImU32 titleBg = isMutedClip
                ? ((T.depth2 & 0x00FFFFFF) | 0xC4000000)
                : ((palBg & 0x00FFFFFF) | (T.isLight ? 0xD2000000 : 0xCA000000));
            ImU32 clipRim = isMutedClip ? T.depth3Border : ((palBrd & 0x00FFFFFF) | (isAutoClip ? 0x90000000 : 0xC0000000));

            // 모든 클립 본체는 상단 타이틀 바 아래만 반투명 채우기 -> 뒤쪽 세로 그리드 투과 보장
            draw->AddRectFilled(ImVec2(c_min.x, c_min.y + ch_bar), c_max, bodyCol, 4.5f, ImDrawFlags_RoundCornersBottom);
            if (isDeleteTargetHover) {
                draw->AddRectFilled(c_min, c_max, (T.clipDeleteWarn & 0x00FFFFFF) | (T.isLight ? 0x28000000 : 0x2E000000), 4.5f);
            }
            draw->AddRectFilled(c_min, ImVec2(c_max.x, c_min.y + ch_bar), titleBg, 4.5f, ImDrawFlags_RoundCornersTop);
            if (c_max.x > c_min.x + 3.0f) {
                draw->AddRectFilledMultiColor(
                    ImVec2(c_min.x + 1.0f, c_min.y + 1.0f),
                    ImVec2(c_max.x - 1.0f, c_min.y + ch_bar * 0.65f),
                    IM_COL32(255, 255, 255, T.isLight ? 52 : 24), IM_COL32(255, 255, 255, T.isLight ? 52 : 24),
                    IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 0));
                draw->AddLine(ImVec2(c_min.x + 4.0f, c_min.y + 1.0f), ImVec2(c_max.x - 4.0f, c_min.y + 1.0f), T.topHighlight, 1.0f);
                draw->AddLine(ImVec2(c_min.x + 1.0f, c_min.y + ch_bar), ImVec2(c_max.x - 1.0f, c_min.y + ch_bar), T.outerRim, 1.0f);
            }
            bool isSelectedClip = IsClipSelected(clip.id);
            if (!isSelectedClip && !isDeleteTargetHover) {
                draw->AddRect(ImVec2(c_min.x + 1.0f, c_min.y + 1.0f), ImVec2(c_max.x - 1.0f, c_max.y - 1.0f), clipRim, 3.5f, 0, 1.0f);
            }
            if (isSelectedClip && !isDeleteTargetHover) {
                ImU32 selTint = T.isLight ? IM_COL32(226, 62, 82, 36) : IM_COL32(242, 74, 94, 44);
                draw->AddRectFilled(c_min, c_max, selTint, 4.5f);
            }
            ImU32 selBorderCol = T.isLight ? IM_COL32(208, 44, 64, 240) : IM_COL32(248, 92, 110, 245);
            ImU32 outerBorderCol = isDeleteTargetHover ? T.clipDeleteWarn : (isSelectedClip ? selBorderCol : T.outerRim);
            float outerBorderThk = isDeleteTargetHover ? 1.8f : (isSelectedClip ? 1.2f : 1.0f);
            draw->AddRect(c_min, c_max, outerBorderCol, 4.5f, 0, outerBorderThk);

            draw->PushClipRect(
                ImVec2(std::max(c_min.x, track_area_x), std::max(c_min.y, track_area_y)),
                ImVec2(std::min(c_max.x, l_max.x), std::min(c_max.y, tracks_clip_max.y)),
                true
            );
            if (clip.clipType == CLIP_AUTOMATION) {
                bool isLinked = (CountAutomationClipsInGroup(clip.autoGroupId) > 1);
                bool customRange = (std::abs(clip.autoMinNorm) > 0.005f || std::abs(clip.autoMaxNorm - 1.0f) > 0.005f);
                std::string baseTitle = (clip.linkedLayerId > 0)
                    ? (FormatScopedParamDisplayName(clip.targetParamName) + " (Auto)")
                    : clip.name;
                char dynTitleBuf[240];
                if (isLinked && customRange) {
                    snprintf(dynTitleBuf, sizeof(dynTitleBuf), "[L] %s [%.0f-%.0f%%]",
                        baseTitle.c_str(), clip.autoMinNorm * 100.0f, clip.autoMaxNorm * 100.0f);
                }
                else if (isLinked) {
                    snprintf(dynTitleBuf, sizeof(dynTitleBuf), "[L] %s", baseTitle.c_str());
                }
                else if (customRange) {
                    snprintf(dynTitleBuf, sizeof(dynTitleBuf), "%s [%.0f-%.0f%%]",
                        baseTitle.c_str(), clip.autoMinNorm * 100.0f, clip.autoMaxNorm * 100.0f);
                }
                else {
                    snprintf(dynTitleBuf, sizeof(dynTitleBuf), "%s", baseTitle.c_str());
                }
                draw->AddText(ImVec2(c_min.x + 6.0f, c_min.y + 1.0f), T.clipTitleText, dynTitleBuf);
            }
            else {
                draw->AddText(ImVec2(c_min.x + 6.0f, c_min.y + 1.0f), T.clipTitleText, clip.name.c_str());
            }

            float body_top = c_min.y + ch_bar + 2.0f;
            float body_bot = c_max.y - 2.0f;
            float body_h = std::max(10.0f, body_bot - body_top);

            // 다중 오디오 클립 독립 파형 캐시 조회 + 고해상도 다단계 LOD + 픽셀 단위 직접 PCM 스캔 + 초확대 연속 폴리라인
            if (clip.clipType == CLIP_AUDIO) {
                std::shared_ptr<AudioAssetBuffer> clipAsset = GetCachedAudioAsset(clip.mediaPath);
                const std::vector<float>* pcmPtr = (clipAsset && !clipAsset->pcm.empty()) ? &clipAsset->pcm : (!fullAudioPCM.empty() ? &fullAudioPCM : nullptr);
                const std::vector<WaveformLodLevel>* lodsPtr = (clipAsset && !clipAsset->lods.empty()) ? &clipAsset->lods : (!g_WaveformLods.empty() ? &g_WaveformLods : nullptr);
                const std::vector<WaveformPeak>* peaksPtr = (clipAsset && !clipAsset->peaks.empty()) ? &clipAsset->peaks : (!waveformPeaks.empty() ? &waveformPeaks : nullptr);
                double assetDur = (clipAsset && clipAsset->durationSec > 0.01f) ? (double)clipAsset->durationSec : (double)mediaDurationSec;
                double sr = (clipAsset && clipAsset->sampleRate > 0)
                    ? (double)clipAsset->sampleRate
                    : (double)std::max(1, decodedAudioSampleRate > 0 ? decodedAudioSampleRate : audioSampleRate.load(std::memory_order_relaxed));
                size_t ch = (clipAsset && clipAsset->channels > 0) ? (size_t)clipAsset->channels : (size_t)std::max(1, audioChannels);
                ma_uint64 totalFrames = (pcmPtr && !pcmPtr->empty()) ? (ma_uint64)(pcmPtr->size() / ch) : 0;
                float gainVis = std::clamp(clip.gain, 0.0f, 2.0f);

                if (assetDur > 0.01 && (pcmPtr || peaksPtr)) {
                float mid_y = body_top + body_h * 0.5f;
                float half_h = body_h * 0.45f;
                draw->AddLine(ImVec2(c_min.x, mid_y), ImVec2(c_max.x, mid_y), T.waveZero, 1.0f);

                ImU32 colPeak = isMutedClip ? ((T.textSecondary & 0x00FFFFFF) | 0x6E000000) : T.wavePeak;
                ImU32 colRms  = isMutedClip ? ((T.textSecondary & 0x00FFFFFF) | 0x9C000000) : T.waveRms;
                ImU32 colLine = isMutedClip ? ((T.textSecondary & 0x00FFFFFF) | 0xD0000000) : T.waveLine;

                int px_start = (int)std::floor(std::max(c_min.x, l_min.x));
                int px_end = (int)std::ceil(std::min(c_max.x, l_max.x));
                double zoomD = std::max(1.0, (double)u_timeline_zoom);
                double samplesPerPx = sr / zoomD;

                auto readMonoSample = [&](ma_uint64 fIdx) -> float {
                    if (!pcmPtr) return 0.0f;
                    size_t idx = (size_t)fIdx * ch;
                    if (idx >= pcmPtr->size()) return 0.0f;
                    float L = (*pcmPtr)[idx];
                    float R = (ch > 1 && idx + 1 < pcmPtr->size()) ? (*pcmPtr)[idx + 1] : L;
                    return std::clamp((L + R) * 0.5f * gainVis, -1.0f, 1.0f);
                };

                if (totalFrames > 0 && samplesPerPx <= 1.0) {
                    // 극단 확대(픽셀당 1샘플 이하): 원본 PCM 샘플을 부드러운 연속 폴리라인으로 연결
                    double tStart = (double)u_timeline_scroll_x + ((double)px_start - (double)track_area_x) / zoomD - (double)clip.startTimeSec + (double)clip.sourceOffsetSec;
                    double tEnd   = (double)u_timeline_scroll_x + ((double)px_end   - (double)track_area_x) / zoomD - (double)clip.startTimeSec + (double)clip.sourceOffsetSec;
                    long long f0 = std::max<long long>(0LL, (long long)std::floor(tStart * sr) - 1LL);
                    long long f1 = std::min<long long>((long long)totalFrames - 1LL, (long long)std::ceil(tEnd * sr) + 1LL);
                    if (f1 >= f0) {
                        static std::vector<ImVec2> wavePoly;
                        wavePoly.clear();
                        wavePoly.reserve((size_t)(f1 - f0 + 1));
                        for (long long f = f0; f <= f1; ++f) {
                            double clipSec = ((double)f / sr) - (double)clip.sourceOffsetSec + (double)clip.startTimeSec;
                            float sx = track_area_x + (float)((clipSec - (double)u_timeline_scroll_x) * zoomD);
                            float sample = readMonoSample((ma_uint64)f);
                            float sy = std::clamp(mid_y - sample * half_h, body_top, body_bot);
                            wavePoly.push_back(ImVec2(sx, sy));
                        }
                        if (wavePoly.size() >= 2) {
                            ImDrawListFlags prevFlags = draw->Flags;
                            draw->Flags |= ImDrawListFlags_AntiAliasedLines;
                            for (size_t i = 0; i + 1 < wavePoly.size(); ++i) {
                                ImVec2 q[4] = { ImVec2(wavePoly[i].x, mid_y), wavePoly[i], wavePoly[i + 1], ImVec2(wavePoly[i + 1].x, mid_y) };
                                draw->AddConvexPolyFilled(q, 4, (colPeak & 0x00FFFFFF) | 0x32000000);
                            }
                            draw->AddPolyline(wavePoly.data(), (int)wavePoly.size(), colLine, 0, 1.35f);
                            draw->Flags = prevFlags;
                        }
                    }
                }
                else if (totalFrames > 0 && samplesPerPx < 1024.0) {
                    // 확대 뷰(픽셀당 1024샘플 미만): PCM 원본에서 픽셀 열(px) 단위로 직접 Min/Max/RMS 계산
                    float prevLastSample = 0.0f;
                    bool hasPrevCol = false;
                    for (int px = px_start; px < px_end; ++px) {
                        double t0 = (double)u_timeline_scroll_x + ((double)px - (double)track_area_x) / zoomD - (double)clip.startTimeSec + (double)clip.sourceOffsetSec;
                        double t1 = t0 + (1.0 / zoomD);
                        long long f0 = (long long)std::floor(t0 * sr);
                        long long f1 = (long long)std::ceil(t1 * sr);
                        if (f1 <= 0 || f0 >= (long long)totalFrames) { hasPrevCol = false; continue; }
                        f0 = std::clamp<long long>(f0, 0LL, (long long)totalFrames - 1LL);
                        f1 = std::clamp<long long>(f1, f0 + 1LL, (long long)totalFrames);

                        float mn = readMonoSample((ma_uint64)f0);
                        float mx = mn;
                        float sumSq = 0.0f;
                        long long cnt = 0;
                        float lastS = mn;
                        for (long long f = f0; f < f1; ++f) {
                            float s = readMonoSample((ma_uint64)f);
                            if (s < mn) mn = s;
                            if (s > mx) mx = s;
                            sumSq += s * s;
                            lastS = s;
                            ++cnt;
                        }
                        if (hasPrevCol && (f1 - f0) <= 2) {
                            mn = std::min(mn, prevLastSample);
                            mx = std::max(mx, prevLastSample);
                        }
                        prevLastSample = lastS;
                        hasPrevCol = true;

                        float rms = (cnt > 0) ? std::sqrt(sumSq / (float)cnt) : 0.0f;
                        float y_top_pk  = std::clamp(mid_y - mx * half_h, body_top, body_bot);
                        float y_bot_pk  = std::clamp(mid_y - mn * half_h, body_top, body_bot);
                        float y_top_rms = std::clamp(mid_y - rms * half_h, body_top, body_bot);
                        float y_bot_rms = std::clamp(mid_y + rms * half_h, body_top, body_bot);
                        if (y_bot_pk - y_top_pk < 1.0f) { y_top_pk -= 0.5f; y_bot_pk += 0.5f; }

                        float xCol = (float)px + 0.5f;
                        draw->AddLine(ImVec2(xCol, y_top_pk), ImVec2(xCol, y_bot_pk), colPeak, 1.0f);
                        draw->AddLine(ImVec2(xCol, y_top_rms), ImVec2(xCol, y_bot_rms), colRms, 1.0f);
                    }
                }
                else if (lodsPtr && !lodsPtr->empty() && totalFrames > 0) {
                    // 축소 뷰: 픽셀당 샘플 수에 맞는 최적 LOD 레벨(64 / 512 / 4096) 선택
                    const WaveformLodLevel* chosenLod = &lodsPtr->front();
                    for (const auto& lvl : *lodsPtr) {
                        if ((double)lvl.blockSize <= samplesPerPx * 0.5) {
                            chosenLod = &lvl;
                        }
                    }
                    const auto& peaks = chosenLod->peaks;
                    const double blk = (double)std::max(1, chosenLod->blockSize);
                    const int nBuckets = (int)peaks.size();

                    for (int px = px_start; px < px_end; ++px) {
                        double t0 = (double)u_timeline_scroll_x + ((double)px - (double)track_area_x) / zoomD - (double)clip.startTimeSec + (double)clip.sourceOffsetSec;
                        double t1 = t0 + (1.0 / zoomD);
                        int b0 = (int)std::floor((t0 * sr) / blk);
                        int b1 = (int)std::ceil((t1 * sr) / blk) - 1;
                        if (b1 < 0 || b0 >= nBuckets) continue;
                        b0 = std::clamp(b0, 0, nBuckets - 1);
                        b1 = std::clamp(b1, b0, nBuckets - 1);

                        float mn = peaks[b0].minVal;
                        float mx = peaks[b0].maxVal;
                        float sumRmsSq = 0.0f;
                        int cnt = 0;
                        for (int b = b0; b <= b1; ++b) {
                            if (peaks[b].minVal < mn) mn = peaks[b].minVal;
                            if (peaks[b].maxVal > mx) mx = peaks[b].maxVal;
                            float r = peaks[b].rmsVal;
                            sumRmsSq += r * r;
                            ++cnt;
                        }
                        mn = std::clamp(mn * gainVis, -1.0f, 1.0f);
                        mx = std::clamp(mx * gainVis, -1.0f, 1.0f);
                        float rms = (cnt > 0) ? std::clamp(std::sqrt(sumRmsSq / (float)cnt) * gainVis, 0.0f, 1.0f) : 0.0f;
                        float y_top_pk  = std::clamp(mid_y - mx * half_h, body_top, body_bot);
                        float y_bot_pk  = std::clamp(mid_y - mn * half_h, body_top, body_bot);
                        float y_top_rms = std::clamp(mid_y - rms * half_h, body_top, body_bot);
                        float y_bot_rms = std::clamp(mid_y + rms * half_h, body_top, body_bot);
                        if (y_bot_pk - y_top_pk < 1.0f) { y_top_pk -= 0.5f; y_bot_pk += 0.5f; }

                        float xCol = (float)px + 0.5f;
                        draw->AddLine(ImVec2(xCol, y_top_pk), ImVec2(xCol, y_bot_pk), colPeak, 1.0f);
                        draw->AddLine(ImVec2(xCol, y_top_rms), ImVec2(xCol, y_bot_rms), colRms, 1.0f);
                    }
                }
                else if (peaksPtr && !peaksPtr->empty()) {
                    // 폴백 (기존 8192 버킷)
                    int totalBuckets = (int)peaksPtr->size();
                    for (int px = px_start; px < px_end; ++px) {
                        float t0 = screenXToTime((float)px) - clip.startTimeSec + clip.sourceOffsetSec;
                        float t1 = screenXToTime((float)(px + 1)) - clip.startTimeSec + clip.sourceOffsetSec;
                        int b0 = (int)std::floor((t0 / (float)assetDur) * totalBuckets);
                        int b1 = (int)std::ceil((t1 / (float)assetDur) * totalBuckets);
                        if (b1 < 0 || b0 >= totalBuckets) continue;
                        b0 = std::clamp(b0, 0, totalBuckets - 1);
                        b1 = std::clamp(b1, b0, totalBuckets - 1);

                        float mn = 0.0f, mx = 0.0f, rms = 0.0f;
                        for (int b = b0; b <= b1; ++b) {
                            mn = std::min(mn, (*peaksPtr)[b].minVal);
                            mx = std::max(mx, (*peaksPtr)[b].maxVal);
                            rms = std::max(rms, (*peaksPtr)[b].rmsVal);
                        }
                        mn = std::clamp(mn * gainVis, -1.0f, 1.0f);
                        mx = std::clamp(mx * gainVis, -1.0f, 1.0f);
                        rms = std::clamp(rms * gainVis, 0.0f, 1.0f);
                        float y_top_pk  = std::clamp(mid_y - mx * half_h, body_top, body_bot);
                        float y_bot_pk  = std::clamp(mid_y - mn * half_h, body_top, body_bot);
                        float y_top_rms = std::clamp(mid_y - rms * half_h, body_top, body_bot);
                        float y_bot_rms = std::clamp(mid_y + rms * half_h, body_top, body_bot);
                        float xCol = (float)px + 0.5f;
                        draw->AddLine(ImVec2(xCol, y_top_pk), ImVec2(xCol, y_bot_pk), colPeak, 1.0f);
                        draw->AddLine(ImVec2(xCol, y_top_rms), ImVec2(xCol, y_bot_rms), colRms, 1.0f);
                    }
                }
                }
            }
            // 비디오 / 이미지 클립 안내 뱃지
            else if (clip.clipType == CLIP_IMAGE || clip.clipType == CLIP_VIDEO) {
                const char* badge = (clip.clipType == CLIP_VIDEO) ? "[VIDEO MEDIA]" : "[STILL IMAGE]";
                draw->AddText(ImVec2(c_min.x + 8.0f, body_top + body_h * 0.5f - 7.0f), T.textSecondary, badge);
            }
            // Part 2-1: 씬 레이어(Form / Solid / Adjustment / Pre-Comp) 타임라인 클립 뱃지
            else if (clip.clipType == CLIP_LAYER) {
                const char* lBadge = "[SCENE LAYER]";
                int ci = FindCompositionIndexById(clip.linkedCompId);
                if (ci >= 0 && ci < (int)g_Compositions.size()) {
                    const auto& lVec = (ci == g_ActiveCompIdx) ? g_FormLayers : g_Compositions[ci].layers;
                    for (const auto& sl : lVec) {
                        if (sl.layerId == clip.linkedLayerId) {
                            if (sl.layerType == LAYER_FORM) lBadge = "[FORM LAYER]";
                            else if (sl.layerType == LAYER_SOLID) lBadge = "[SOLID LAYER]";
                            else if (sl.layerType == LAYER_ADJUSTMENT) lBadge = "[ADJUSTMENT LAYER]";
                            else if (sl.layerType == LAYER_PRECOMP) lBadge = "[PRE-COMP LAYER]";
                            break;
                        }
                    }
                }
                draw->AddText(ImVec2(c_min.x + 8.0f, body_top + body_h * 0.5f - 7.0f), T.textSecondary, lBadge);
            }
            // 12단계 Part A-1: 오토메이션 곡선 슬림화(1.35px), 상/하 명암 대비 채움 & 저채도 반투명 링 텐션 핸들
            else if (clip.clipType == CLIP_AUTOMATION && !clip.points.empty()) {
                ImDrawListFlags prevFlags = draw->Flags;
                draw->Flags |= ImDrawListFlags_AntiAliasedLines;
                ImU32 baseCurveRgb = (isMutedClip ? T.textDisabled : T.clipAutoCurve) & 0x00FFFFFF;
                ImU32 curveStrokeCol = baseCurveRgb | (isMutedClip ? 0x99000000 : 0xEB000000);
                ImU32 belowFillCol   = baseCurveRgb | (isMutedClip ? 0x18000000 : (T.isLight ? 0x42000000 : 0x44000000));
                ImU32 aboveShadeCol  = T.isLight ? IM_COL32(18, 22, 30, 16) : IM_COL32(4, 6, 10, 20);

                bool clipAutoHandleHovered = false;
                bool mouseInTracks = (io.MousePos.x >= track_area_x && io.MousePos.x <= track_area_x + track_area_w &&
                                      io.MousePos.y >= track_area_y && io.MousePos.y <= tracks_clip_max.y);

                for (size_t p = 0; p + 1 < clip.points.size(); ++p) {
                    const auto& p0 = clip.points[p];
                    const auto& p1 = clip.points[p + 1];
                    float x0 = timeToScreenX(clip.startTimeSec + p0.timeOffsetSec);
                    float x1 = timeToScreenX(clip.startTimeSec + p1.timeOffsetSec);
                    float seg_px = std::max(2.0f, x1 - x0);
                    int steps = std::clamp((int)(seg_px / 2.0f), 16, 240);

                    static std::vector<ImVec2> polyPts;
                    polyPts.resize(steps + 1);
                    for (int s = 0; s <= steps; ++s) {
                        float u = s / (float)steps;
                        float t_sec = p0.timeOffsetSec + u * (p1.timeOffsetSec - p0.timeOffsetSec);
                        float v_norm = EvaluateCurveSegment(u, p0.valueNorm, p1.valueNorm, p1.tension, p1.mode);
                        polyPts[s] = ImVec2(timeToScreenX(clip.startTimeSec + t_sec), body_bot - v_norm * body_h);
                        if (s > 0) {
                            // 곡선 아래쪽: 클립 고유 색상 기반 반투명 채움 (~26%)
                            ImVec2 qBelow[4] = { ImVec2(polyPts[s - 1].x, body_bot), polyPts[s - 1], polyPts[s], ImVec2(polyPts[s].x, body_bot) };
                            draw->AddConvexPolyFilled(qBelow, 4, belowFillCol);
                            // 곡선 위쪽: 은은하게 어두운 반투명 음영 (~6-8%)으로 상/하 명암 경계 대비 강화
                            ImVec2 qAbove[4] = { ImVec2(polyPts[s - 1].x, body_top), ImVec2(polyPts[s].x, body_top), polyPts[s], polyPts[s - 1] };
                            draw->AddConvexPolyFilled(qAbove, 4, aboveShadeCol);
                        }
                    }
                    draw->AddPolyline(polyPts.data(), steps + 1, curveStrokeCol, 0, 1.35f);

                    // 텐션 핸들: 평소에는 테마/클립에 녹아드는 저채도 반투명 링(1.0px), 호버/드래그 시에만 선명히 점등
                    float mid_t = (p0.timeOffsetSec + p1.timeOffsetSec) * 0.5f;
                    float mid_v = EvaluateCurveSegment(0.5f, p0.valueNorm, p1.valueNorm, p1.tension, p1.mode);
                    ImVec2 tension_pos = ImVec2(timeToScreenX(clip.startTimeSec + mid_t), body_bot - mid_v * body_h);
                    float distSq = (io.MousePos.x - tension_pos.x) * (io.MousePos.x - tension_pos.x) + (io.MousePos.y - tension_pos.y) * (io.MousePos.y - tension_pos.y);
                    bool tHov = mouseInTracks && (distSq <= 72.25f);
                    bool tDrag = (activeDragMode == 5 && activeClipIdx == cIdx && activePointIdx == (int)(p + 1));
                    bool tHi = tHov || tDrag;
                    if (tHov) { tensionHoveredAny = true; clipAutoHandleHovered = true; }

                    ImU32 idleRing = T.isLight
                        ? ((T.textSecondary & 0x00FFFFFF) | 0x82000000)
                        : (baseCurveRgb | 0x7A000000);
                    ImU32 idleFill = T.isLight
                        ? ((T.panelBg & 0x00FFFFFF) | 0x62000000)
                        : ((T.canvasBg & 0x00FFFFFF) | 0x78000000);
                    ImU32 hiFill = (T.tintAccentBg & 0x00FFFFFF) | 0xDC000000;
                    ImU32 hiRing = T.accent;

                    float rRing = tHi ? 4.8f : 3.7f;
                    draw->AddCircleFilled(tension_pos, rRing, tHi ? hiFill : idleFill, 16);
                    draw->AddCircle(tension_pos, rRing, tHi ? hiRing : idleRing, 16, tHi ? 1.6f : 1.0f);
                    if (tHi) {
                        draw->AddCircleFilled(tension_pos, 1.8f, T.accent, 12);
                    }
                }
                draw->Flags = prevFlags;

                // 제어점(Control Points) 렌더링 (얇고 정교한 크기 + Del 도구 호버 시 경고색 하이라이트)
                for (size_t p = 0; p < clip.points.size(); ++p) {
                    const auto& pt = clip.points[p];
                    ImVec2 pt_pos = ImVec2(timeToScreenX(clip.startTimeSec + pt.timeOffsetSec), body_bot - pt.valueNorm * body_h);
                    float pdSq = (io.MousePos.x - pt_pos.x) * (io.MousePos.x - pt_pos.x) + (io.MousePos.y - pt_pos.y) * (io.MousePos.y - pt_pos.y);
                    bool ptHov = mouseInTracks && (io.MousePos.y > c_min.y + ch_bar) && (pdSq <= 64.0f);
                    if (ptHov) { clipAutoHandleHovered = true; }
                    bool ptDelWarn = (ptHov && u_playlist_tool == 3);
                    ImU32 ptFill = ptDelWarn ? T.clipDeleteWarn : (baseCurveRgb | 0xEA000000);
                    ImU32 ptRim  = ptDelWarn ? T.textPrimary : (ptHov ? T.accent : ((T.textPrimary & 0x00FFFFFF) | 0xA8000000));
                    draw->AddCircleFilled(pt_pos, ptHov ? 5.2f : 4.2f, ptFill, 16);
                    draw->AddCircle(pt_pos, ptHov ? 5.2f : 4.2f, ptRim, 16, ptHov ? 1.6f : 1.15f);
                }
            }
            draw->PopClipRect();

            // 클립 좌/우 끝단 리사이즈 호버 및 드래그 시 은은한 1.5px 하이라이트 피드백
            int hiEdge = 0;
            if (activeClipIdx == cIdx && activeDragMode == 2) hiEdge = 1;
            else if (activeClipIdx == cIdx && activeDragMode == 3) hiEdge = 2;
            else if (hoveredEdgeHit.clipIdx == cIdx) hiEdge = hoveredEdgeHit.edgeSide;
            if (hiEdge != 0) {
                float edgeX = (hiEdge == 1) ? c_min.x : c_max.x;
                ImU32 edgeHiCol = (T.accent & 0x00FFFFFF) | 0xE8000000;
                draw->AddLine(ImVec2(edgeX, c_min.y + 2.0f), ImVec2(edgeX, c_max.y - 2.0f), edgeHiCol, 1.5f);
            }
        }
        if (effDisabled) {
            draw->AddRectFilled(l_min, l_max, T.isLight ? IM_COL32(212, 216, 226, 95) : IM_COL32(10, 11, 14, 120));
        }
        draw->PopClipRect();
        cur_y += th;
    }
    draw->PopClipRect();

    // 트랙 헤더 우클릭 컨텍스트 메뉴 (Rename, Group with above, Disable/Enable, Insert Below, Delete)
    if (openTrackHeaderPopup) {
        ImGui::OpenPopup("TrackHeaderCtxPopup");
    }
    if (ImGui::BeginPopup("TrackHeaderCtxPopup")) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); }
        if (ctxTrackIdx >= 0 && ctxTrackIdx < (int)g_PlaylistTracks.size()) {
            PlaylistTrack& ctr = g_PlaylistTracks[ctxTrackIdx];
            ImGui::TextColored(ColU32ToVec4(T.accent), "%s", ctr.name.c_str());
            ImGui::Separator();

            if (ImGui::MenuItem(Tr("트랙 이름 변경 (Rename Track)...", "Rename Track..."))) {
                renameTrackTargetIdx = ctxTrackIdx;
                snprintf(renameTrackBuf, sizeof(renameTrackBuf), "%s", ctr.name.c_str());
                openRenameTrackModal = true;
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::MenuItem(ctr.groupedWithAbove
                ? Tr("위 트랙과 그룹 해제 (Ungroup from above)", "Ungroup from above track")
                : Tr("위 트랙과 그룹화 (Group with above track)", "Group with above track"),
                nullptr, ctr.groupedWithAbove, ctxTrackIdx > 0)) {
                ctr.groupedWithAbove = !ctr.groupedWithAbove;
                SanitizeTrackGroupFlags();
                SyncAudioPlaybackSpans();
                RecordUndoHistoryIfChanged();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(ctr.disabled
                ? Tr("트랙 활성화 (Enable Track)", "Enable Track")
                : Tr("트랙 비활성화 (Disable Track)", "Disable Track"))) {
                ctr.disabled = !ctr.disabled;
                SyncAudioPlaybackSpans();
                RecordUndoHistoryIfChanged();
            }
            if (ImGui::MenuItem(Tr("아래에 트랙 삽입 (Insert Track Below)", "Insert Track Below"))) {
                int insertAt = ctxTrackIdx + 1;
                PlaylistTrack newTr;
                newTr.name = "Track " + std::to_string(insertAt + 1);
                newTr.height = 64.0f;
                newTr.groupedWithAbove = (insertAt < (int)g_PlaylistTracks.size() && g_PlaylistTracks[insertAt].groupedWithAbove);
                g_PlaylistTracks.insert(g_PlaylistTracks.begin() + insertAt, newTr);
                for (auto& c : g_PlaylistClips) {
                    if (c.trackIdx >= insertAt) c.trackIdx++;
                }
                SanitizeTrackGroupFlags();
                RenumberDefaultTrackNames();
                ResetTrackMeterUiState();
                SyncAudioPlaybackSpans();
                RecordUndoHistoryIfChanged();
                g_SaveStatusText = std::string(Tr("트랙 삽입 완료: ", "Inserted Track: ")) + g_PlaylistTracks[insertAt].name;
                g_SaveStatusTimer = 2.0f;
            }
            ImGui::Separator();
            bool canDeleteTrack = (g_PlaylistTracks.size() > 1);
            if (ImGui::MenuItem(Tr("트랙 삭제 (Delete Track)", "Delete Track"), nullptr, false, canDeleteTrack)) {
                std::string removedName = ctr.name;
                bool wasUnGroupedParent = !ctr.groupedWithAbove;
                g_PlaylistClips.erase(
                    std::remove_if(g_PlaylistClips.begin(), g_PlaylistClips.end(),
                        [&](const PlaylistClip& c) { return c.trackIdx == ctxTrackIdx; }),
                    g_PlaylistClips.end());
                for (auto& c : g_PlaylistClips) {
                    if (c.trackIdx > ctxTrackIdx) c.trackIdx--;
                }
                g_PlaylistTracks.erase(g_PlaylistTracks.begin() + ctxTrackIdx);
                if (wasUnGroupedParent && ctxTrackIdx < (int)g_PlaylistTracks.size()) {
                    g_PlaylistTracks[ctxTrackIdx].groupedWithAbove = false;
                }
                SanitizeTrackGroupFlags();
                RenumberDefaultTrackNames();
                activeDragMode = 0;
                activeClipIdx = -1;
                activePointIdx = -1;
                ResetAllTrackMeters();
                ResetTrackMeterUiState();
                SyncAudioPlaybackSpans();
                RecordUndoHistoryIfChanged();
                g_SaveStatusText = std::string(Tr("트랙 삭제 및 재정렬 완료: ", "Deleted & Renumbered Track: ")) + removedName;
                g_SaveStatusTimer = 2.0f;
            }
        }
        ImGui::EndPopup();
    }

    // Part 2-2: 트랙 이름 변경 모달 (Enter 확정, ESC 취소, hasCustomName 보호)
    static bool focusRenameTrackInput = false;
    if (openRenameTrackModal) {
        ImGui::OpenPopup("Rename Track###RenameTrackModal");
        openRenameTrackModal = false;
        focusRenameTrackInput = true;
    }
    if (ImGui::BeginPopupModal("Rename Track###RenameTrackModal", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (renameTrackTargetIdx >= 0 && renameTrackTargetIdx < (int)g_PlaylistTracks.size()) {
            ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("트랙 새 이름을 입력하세요:", "Enter new track name:"));
            ImGui::SetNextItemWidth(240.0f);
            if (focusRenameTrackInput) {
                ImGui::SetKeyboardFocusHere();
                focusRenameTrackInput = false;
            }
            bool enterPressed = ImGui::InputText("##RenameTrackInput", renameTrackBuf, sizeof(renameTrackBuf), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::Spacing();
            if (enterPressed || DrawStudioButton(Tr("적용##RnTrOk", "Apply##RnTrOk"), false, ImVec2(100, 28), BTN_TRANSPORT)) {
                std::string newName = renameTrackBuf;
                if (!newName.empty()) {
                    g_PlaylistTracks[renameTrackTargetIdx].name = newName;
                    g_PlaylistTracks[renameTrackTargetIdx].hasCustomName = true;
                    RecordUndoHistoryIfChanged();
                }
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (DrawStudioButton(Tr("취소##RnTrCancel", "Cancel##RnTrCancel"), false, ImVec2(90, 28), BTN_DANGER) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                ImGui::CloseCurrentPopup();
            }
        }
        else {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // 오토메이션 텐션/포인트 우선 + 클립 끝단 리사이즈 즉시 커서 변경
    if (tensionHoveredAny || activeDragMode == 5) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    }
    else if (hoveredEdgeHit.clipIdx >= 0 || activeDragMode == 2 || activeDragMode == 3) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }

    // 4) 타임라인 전체 마우스 인터랙션 (상하 휠 스크롤, 휠버튼 클릭 드래그 팬, 스냅 슬라이스, 포인트 편집)
    ImVec2 tl_body_min = ImVec2(track_area_x, track_area_y);
    ImVec2 tl_body_max = ImVec2(track_area_x + track_area_w, canvas_pos.y + canvas_avail.y);
    ImGui::SetCursorScreenPos(tl_body_min);
    ImGui::InvisibleButton("##TimelineCanvasBody", ImVec2(track_area_w, std::max(10.0f, tl_body_max.y - tl_body_min.y)));

    bool bodyHovered = ImGui::IsItemHovered();
    ImVec2 mpos = io.MousePos;

    // [요청 8] 마우스 휠 = 트랙 상/하 스크롤, Shift+휠 = 좌/우 스크롤, Ctrl+휠 = 커서 기준 가로 줌
    bool overTrackHeaders = (mpos.x >= canvas_pos.x && mpos.x < track_area_x && mpos.y >= track_area_y && mpos.y <= tracks_clip_max.y);
    if ((bodyHovered || overTrackHeaders) && io.MouseWheel != 0.0f) {
        if (io.KeyCtrl && bodyHovered) {
            float anchorTime = screenXToTime(mpos.x);
            u_timeline_zoom = std::clamp(u_timeline_zoom * std::pow(1.18f, io.MouseWheel), 4.0f, 64000.0f);
            float newMaxScrollX = std::max(0.0f, totalProjectSec - (track_area_w / std::max(1.0f, u_timeline_zoom)));
            u_timeline_scroll_x = std::clamp(anchorTime - (mpos.x - track_area_x) / std::max(1.0f, u_timeline_zoom), 0.0f, newMaxScrollX);
        }
        else if (io.KeyShift) {
            u_timeline_scroll_x = std::clamp(u_timeline_scroll_x - io.MouseWheel * (100.0f / u_timeline_zoom), 0.0f, maxScrollX);
        }
        else {
            u_timeline_scroll_y = std::clamp(u_timeline_scroll_y - io.MouseWheel * 36.0f, 0.0f, maxScrollY);
        }
    }

    // [요청 8] 마우스 휠 버튼(중간 버튼) 클릭한 채로 드래그 시 상/하/좌/우 이동
    static bool isMiddlePanning = false;
    static ImVec2 panStartMouse = ImVec2(0, 0);
    static float panStartScrollX = 0.0f;
    static float panStartScrollY = 0.0f;
    if (bodyHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) {
        isMiddlePanning = true;
        panStartMouse = mpos;
        panStartScrollX = u_timeline_scroll_x;
        panStartScrollY = u_timeline_scroll_y;
    }
    if (isMiddlePanning) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        if (ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
            float dx = mpos.x - panStartMouse.x;
            float dy = mpos.y - panStartMouse.y;
            u_timeline_scroll_x = std::clamp(panStartScrollX - dx / std::max(1.0f, u_timeline_zoom), 0.0f, maxScrollX);
            u_timeline_scroll_y = std::clamp(panStartScrollY - dy, 0.0f, maxScrollY);
        }
        else {
            isMiddlePanning = false;
        }
    }

    // 12단계 Part A-3 & A-4: 다중 선택 그룹 이동 원본 상태 및 자석 정렬 가이드
    struct MultiClipDragOrig {
        int clipId = -1;
        float origStartSec = 0.0f;
        int origTrackIdx = 0;
    };
    static std::vector<MultiClipDragOrig> dragMultiOrig;
    static int dragOrigLeadTrackIdx = 0;

    g_HasActiveAlignGuide = false;

    auto snapWithMagneticGuides = [&](float rawSec, float clipDur, bool checkEndEdge, bool altBypass, const std::vector<int>& ignoreIds) -> float {
        rawSec = std::max(0.0f, rawSec);
        if (altBypass) {
            g_HasActiveAlignGuide = false;
            return rawSec;
        }
        float threshSec = 8.0f / std::max(1.0f, u_timeline_zoom);
        float bestDist = threshSec + 1e-4f;
        float bestAlignedStart = rawSec;
        float bestGuideSec = 0.0f;
        bool foundMag = false;

        auto testTarget = [&](float targetSec) {
            float dStart = std::abs(rawSec - targetSec);
            if (dStart <= threshSec && dStart < bestDist) {
                bestDist = dStart;
                bestAlignedStart = targetSec;
                bestGuideSec = targetSec;
                foundMag = true;
            }
            if (checkEndEdge && clipDur > 0.01f) {
                float dEnd = std::abs((rawSec + clipDur) - targetSec);
                if (dEnd <= threshSec && dEnd < bestDist) {
                    bestDist = dEnd;
                    bestAlignedStart = std::max(0.0f, targetSec - clipDur);
                    bestGuideSec = targetSec;
                    foundMag = true;
                }
            }
        };

        // 1) 현재 플레이헤드 위치
        float phSec = (float)((double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));
        testTarget(phSec);

        // 2) 선택/드래그 중이지 않은 다른 모든 클립의 시작점·끝점
        for (const auto& oc : g_PlaylistClips) {
            bool ignored = false;
            for (int iid : ignoreIds) { if (oc.id == iid) { ignored = true; break; } }
            if (ignored) continue;
            testTarget(oc.startTimeSec);
            testTarget(oc.startTimeSec + oc.durationSec);
        }

        if (foundMag) {
            g_HasActiveAlignGuide = true;
            g_ActiveAlignGuideSec = bestGuideSec;
            return std::max(0.0f, bestAlignedStart);
        }
        g_HasActiveAlignGuide = false;
        return SnapTimelineTime(rawSec, false);
    };

    static const std::vector<int> kEmptyIgnoreIdsForSlice;
    auto computeSliceSnapTime = [&](float rawSec) -> float {
        rawSec = std::max(0.0f, rawSec);
        if (!u_snap_enabled || io.KeyAlt) {
            g_HasActiveAlignGuide = false;
            return rawSec;
        }
        return snapWithMagneticGuides(rawSec, 0.0f, false, false, kEmptyIgnoreIdsForSlice);
    };

    // Part B-2: Slice([C]Cut / Right-Shift + 드래그) 시 클립 시작·끝 경계 & 플레이헤드 자석 스냅 + 정렬 가이드 표시
    bool wantSliceMode = rightShiftDown || (u_playlist_tool == 2);
    if (bodyHovered && wantSliceMode && ImGui::IsMouseClicked(0)) {
        isSlicingDrag = true;
        float snappedStartSec = computeSliceSnapTime(screenXToTime(mpos.x));
        sliceStartPos = ImVec2(timeToScreenX(snappedStartSec), mpos.y);
        sliceEndPos = sliceStartPos;
    }
    if (isSlicingDrag) {
        float sliceSec = computeSliceSnapTime(screenXToTime(mpos.x));
        float snappedSliceX = timeToScreenX(sliceSec);
        sliceEndPos = ImVec2(snappedSliceX, mpos.y);
        float y_top = std::min(sliceStartPos.y, sliceEndPos.y);
        float y_bot = std::max(sliceStartPos.y, sliceEndPos.y);
        if (std::abs(y_bot - y_top) < 12.0f) {
            y_top -= 20.0f; y_bot += 20.0f;
        }

        DrawStudioSliceGuideBar(draw, snappedSliceX, track_area_y, tracks_clip_max.y, y_top, y_bot, sliceSec);

        if (ImGui::IsMouseReleased(0)) {
            isSlicingDrag = false;
            bool isSingleClickSlice = (std::abs(sliceEndPos.y - sliceStartPos.y) < 6.0f);
            int initialCount = (int)g_PlaylistClips.size();
            for (int cIdx = 0; cIdx < initialCount; ++cIdx) {
                const auto& c = g_PlaylistClips[cIdx];
                float trTop = 0.0f, trH = 64.0f;
                if (!getTrackScreenRect(c.trackIdx, trTop, trH)) continue;
                float trBot = trTop + trH;

                bool trackHit = isSingleClickSlice
                    ? (c.trackIdx == hoveredTrackIdx)
                    : (std::max(y_top, trTop) <= std::min(y_bot, trBot));

                if (trackHit) {
                    if (sliceSec > c.startTimeSec + 0.05f && sliceSec < c.startTimeSec + c.durationSec - 0.05f) {
                        SliceClipAtTime(cIdx, sliceSec);
                    }
                }
            }
            SyncAudioPlaybackSpans();
            RecordUndoHistoryIfChanged();
        }
    }

    // Part A-3: 전문 타임라인 Paint [B] 브러시 연속 페인팅 / 우클릭 드래그 연속 지우개 상태
    static bool paintDragActive = false;
    static int  paintStartTrack = 0;
    static float paintAnchorSec = 0.0f;
    static float paintStepSec = 4.0f;
    static PlaylistClip paintBrushClip;
    static std::vector<int> paintPlacedClipIds;

    static bool paintEraseActive = false;
    static bool paintErasedAny = false;
    static float paintErasePrevSec = 0.0f;
    static int   paintErasePrevTrack = -1;

    if (paintDragActive) {
        if (ImGui::IsMouseDown(0) && u_playlist_tool == 1) {
            float curSec = std::max(0.0f, screenXToTime(mpos.x));
            int curTrk = io.KeyShift ? paintStartTrack : std::clamp(hoveredTrackIdx >= 0 ? hoveredTrackIdx : paintStartTrack, 0, std::max(0, (int)g_PlaylistTracks.size() - 1));
            float step = std::max(0.05f, paintStepSec);
            int desiredCount = 1;
            if (curSec >= paintAnchorSec) {
                desiredCount = std::clamp(1 + (int)std::floor((curSec - paintAnchorSec) / step), 1, 256);
            }
            // 뒤로 되돌아오면 마지막 배치 클립 취소
            while ((int)paintPlacedClipIds.size() > desiredCount && paintPlacedClipIds.size() > 1) {
                int popId = paintPlacedClipIds.back();
                paintPlacedClipIds.pop_back();
                g_PlaylistClips.erase(std::remove_if(g_PlaylistClips.begin(), g_PlaylistClips.end(),
                    [&](const PlaylistClip& c) { return c.id == popId; }), g_PlaylistClips.end());
            }
            // 앞으로 드래그하면 durationSec 간격으로 빈틈없이 연속 생성
            while ((int)paintPlacedClipIds.size() < desiredCount) {
                int idx = (int)paintPlacedClipIds.size();
                float placeSec = paintAnchorSec + (float)idx * step;
                bool dupExists = false;
                for (const auto& ec : g_PlaylistClips) {
                    if (ec.trackIdx == curTrk && std::abs(ec.startTimeSec - placeSec) < 0.01f) {
                        dupExists = true;
                        break;
                    }
                }
                if (!dupExists) {
                    PlaylistClip nc = paintBrushClip;
                    nc.id = g_NextClipId++;
                    nc.trackIdx = curTrk;
                    nc.startTimeSec = placeSec;
                    g_PlaylistClips.push_back(nc);
                    paintPlacedClipIds.push_back(nc.id);
                }
                else {
                    paintPlacedClipIds.push_back(-1);
                }
            }
        }
        else {
            paintDragActive = false;
            paintPlacedClipIds.clear();
            SyncAudioPlaybackSpans();
            RecordUndoHistoryIfChanged();
        }
    }

    if (paintEraseActive) {
        if (ImGui::IsMouseDown(1) && u_playlist_tool == 1) {
            float curSec = std::max(0.0f, screenXToTime(mpos.x));
            float segMin = std::min(paintErasePrevSec, curSec);
            float segMax = std::max(paintErasePrevSec, curSec);
            int trA = (paintErasePrevTrack >= 0) ? paintErasePrevTrack : hoveredTrackIdx;
            int trB = (hoveredTrackIdx >= 0) ? hoveredTrackIdx : trA;
            int trMin = std::min(trA, trB);
            int trMax = std::max(trA, trB);
            if (trMin >= 0) {
                size_t beforeCnt = g_PlaylistClips.size();
                g_PlaylistClips.erase(std::remove_if(g_PlaylistClips.begin(), g_PlaylistClips.end(),
                    [&](const PlaylistClip& c) {
                        if (c.trackIdx < trMin || c.trackIdx > trMax) return false;
                        bool overlap = (c.startTimeSec <= segMax && (c.startTimeSec + c.durationSec) >= segMin);
                        if (overlap) {
                            g_SelectedTimelineClipIds.erase(
                                std::remove(g_SelectedTimelineClipIds.begin(), g_SelectedTimelineClipIds.end(), c.id),
                                g_SelectedTimelineClipIds.end());
                            if (g_SelectedTimelineClipId == c.id) {
                                g_SelectedTimelineClipId = g_SelectedTimelineClipIds.empty() ? -1 : g_SelectedTimelineClipIds.back();
                            }
                        }
                        return overlap;
                    }), g_PlaylistClips.end());
                if (g_PlaylistClips.size() != beforeCnt) paintErasedAny = true;
            }
            paintErasePrevSec = curSec;
            paintErasePrevTrack = hoveredTrackIdx;
        }
        else {
            paintEraseActive = false;
            if (paintErasedAny) {
                paintErasedAny = false;
                SyncAudioPlaybackSpans();
                RecordUndoHistoryIfChanged();
            }
        }
    }

    if (bodyHovered && !wantSliceMode && (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1))) {
        float clickSec = screenXToTime(mpos.x);

        // Ctrl + 좌클릭 드래그: 새 마키 다중 선택 / Ctrl+Shift+좌클릭 드래그: 기존 선택 유지+추가 / 단일 클릭: 개별 토글
        if (ImGui::IsMouseClicked(0) && io.KeyCtrl) {
            int ctrlHitClipId = -1;
            for (int cIdx = (int)g_PlaylistClips.size() - 1; cIdx >= 0; --cIdx) {
                const auto& c = g_PlaylistClips[cIdx];
                if (c.trackIdx == hoveredTrackIdx && clickSec >= c.startTimeSec && clickSec <= c.startTimeSec + c.durationSec) {
                    ctrlHitClipId = c.id;
                    break;
                }
            }
            marqueeActive = true;
            marqueeAdditive = io.KeyShift;
            marqueeExceededThreshold = false;
            marqueeStartPos = mpos;
            marqueeEndPos = mpos;
            marqueeBaseSelection = g_SelectedTimelineClipIds;
            if (marqueeBaseSelection.empty() && g_SelectedTimelineClipId >= 0) {
                marqueeBaseSelection.push_back(g_SelectedTimelineClipId);
            }
            marqueeClickHitClipId = ctrlHitClipId;
        }
        else {

        // [최우선 Hit-Test] 오토메이션 포인트 및 텐션 핸들 (상단 헤더 바 및 바깥 끝선은 리사이즈 우선)
        int priAutoClip = -1;
        int priAutoPt = -1;
        int priAutoTensionPt = -1;
        if (hoveredTrackIdx >= 0 && hoveredTrackIdx < (int)g_PlaylistTracks.size() && u_playlist_tool != 4) {
            findAutoHandleHit(mpos, hoveredTrackIdx, (u_playlist_tool == 3), priAutoClip, priAutoPt, priAutoTensionPt);
        }

        // 호버 판정과 100% 동일한 끝단 리사이즈 히트 존 공유 (미선택 클립에서도 호버 즉시 원클릭 드래그 리사이즈)
        ClipEdgeHit clickEdgeHit;
        if (priAutoPt == -1 && priAutoTensionPt == -1 && ImGui::IsMouseClicked(0) && u_playlist_tool == 0 && !io.KeyShift) {
            clickEdgeHit = findClipEdgeHit(mpos, hoveredTrackIdx);
        }

        if (priAutoPt != -1) {
            if (ImGui::IsMouseClicked(0)) {
                if (u_playlist_tool == 3) {
                    // [D] Del 도구: 오토메이션 포인트 좌클릭 즉시 삭제 (최소 2개 유지)
                    auto& pts = g_PlaylistClips[priAutoClip].points;
                    if (pts.size() > 2 && priAutoPt >= 0 && priAutoPt < (int)pts.size()) {
                        pts.erase(pts.begin() + priAutoPt);
                        EvaluateTimelineAutomationsLiveNow();
                        RecordUndoHistoryIfChanged();
                    }
                }
                else {
                    activeClipIdx = priAutoClip;
                    activePointIdx = priAutoPt;
                    activeDragMode = 4; // Move Automation Point
                }
            }
            else if (ImGui::IsMouseClicked(1)) {
                ctxClipId = g_PlaylistClips[priAutoClip].id;
                ctxPointIdx = priAutoPt;
                ImGui::OpenPopup("AutoPointCtxPopup");
            }
        }
        else if (priAutoTensionPt != -1) {
            if (ImGui::IsMouseClicked(0)) {
                if (io.KeyAlt) {
                    g_PlaylistClips[priAutoClip].points[priAutoTensionPt].tension = 0.0f;
                    SyncLinkedAutomationGroupFromClip(g_PlaylistClips[priAutoClip].id);
                    EvaluateTimelineAutomationsLiveNow();
                    RecordUndoHistoryIfChanged();
                }
                else {
                    activeClipIdx = priAutoClip;
                    activePointIdx = priAutoTensionPt;
                    activeDragMode = 5; // Move Tension Handle
                    dragOrigTension = g_PlaylistClips[priAutoClip].points[priAutoTensionPt].tension;
                    dragStartMouseY = mpos.y;
                }
            }
        }
        else if (clickEdgeHit.clipIdx >= 0 && clickEdgeHit.clipIdx < (int)g_PlaylistClips.size()) {
            PlaylistClip& clip = g_PlaylistClips[clickEdgeHit.clipIdx];
            if (!IsClipSelected(clip.id)) {
                SelectSingleClip(clip.id);
            }
            else {
                g_SelectedTimelineClipId = clip.id;
            }
            if (clip.clipType == CLIP_LAYER || clip.clipType == CLIP_IMAGE || clip.clipType == CLIP_VIDEO) {
                SelectSceneLayerForClip(clip);
            }
            activeClipIdx = clickEdgeHit.clipIdx;
            activeDragMode = (clickEdgeHit.edgeSide == 1) ? 2 : 3; // Trim Left / Trim Right
            dragStartMouseSec = clickSec;
            dragOrigStartSec = clip.startTimeSec;
            dragOrigDurSec = clip.durationSec;
            dragOrigOffsetSec = clip.sourceOffsetSec;
            dragOrigPoints = clip.points;
        }
        else {
        int hitClip = -1;
        for (int cIdx = (int)g_PlaylistClips.size() - 1; cIdx >= 0; --cIdx) {
            const auto& c = g_PlaylistClips[cIdx];
            if (c.trackIdx == hoveredTrackIdx && clickSec >= c.startTimeSec && clickSec <= c.startTimeSec + c.durationSec) {
                hitClip = cIdx;
                break;
            }
        }

        if (hitClip != -1) {
            PlaylistClip& clip = g_PlaylistClips[hitClip];
            RememberPaintBrushClip(clip);
            if (ImGui::IsMouseClicked(1) && u_playlist_tool == 1) {
                // Paint [B] 도구 우클릭 + 드래그 연속 삭제 시작
                int delId = clip.id;
                g_PlaylistClips.erase(g_PlaylistClips.begin() + hitClip);
                g_SelectedTimelineClipIds.erase(
                    std::remove(g_SelectedTimelineClipIds.begin(), g_SelectedTimelineClipIds.end(), delId),
                    g_SelectedTimelineClipIds.end());
                if (g_SelectedTimelineClipId == delId) {
                    g_SelectedTimelineClipId = g_SelectedTimelineClipIds.empty() ? -1 : g_SelectedTimelineClipIds.back();
                }
                paintEraseActive = true;
                paintErasedAny = true;
                paintErasePrevSec = clickSec;
                paintErasePrevTrack = hoveredTrackIdx;
            }
            else {
            if (ImGui::IsMouseClicked(0) && io.KeyShift) {
                ToggleClipSelection(clip.id);
            }
            else if (!IsClipSelected(clip.id)) {
                SelectSingleClip(clip.id);
            }
            else {
                g_SelectedTimelineClipId = clip.id;
            }
            if (clip.clipType == CLIP_LAYER || clip.clipType == CLIP_IMAGE || clip.clipType == CLIP_VIDEO) {
                SelectSceneLayerForClip(clip);
            }
            float trTop = 0.0f, trH = 64.0f;
            if (!getTrackScreenRect(clip.trackIdx, trTop, trH)) { trTop = track_area_y; trH = 64.0f; }
            float trBot = trTop + trH;
            float ch_bar = 18.0f;
            float body_top = trTop + 2.0f + ch_bar + 2.0f;
            float body_bot = trBot - 4.0f;
            float body_h = std::max(10.0f, body_bot - body_top);

            bool inHeaderBar = (mpos.y <= trTop + 2.0f + ch_bar);

            if (ImGui::IsMouseClicked(0) && u_playlist_tool == 3) {
                int delCid = clip.id;
                activeDragMode = 0;
                activeClipIdx = -1;
                activePointIdx = -1;
                DeleteTimelineClipById(delCid);
            }
            else if (ImGui::IsMouseClicked(1) && (inHeaderBar || clip.clipType != CLIP_AUTOMATION)) {
                ctxClipId = clip.id;
                ImGui::OpenPopup("TimelineClipCtxPopup");
            }
            else if (ImGui::IsMouseClicked(0) && u_playlist_tool == 4) {
                clip.muted = !clip.muted;
                SyncAudioPlaybackSpans();
                RecordUndoHistoryIfChanged();
            }
            else if (clip.clipType == CLIP_AUTOMATION && !inHeaderBar && ImGui::IsMouseClicked(1)) {
                float newPtTime = SnapTimelineTime(clickSec, io.KeyAlt) - clip.startTimeSec;
                newPtTime = std::clamp(newPtTime, 0.0f, clip.durationSec);
                float newPtVal = std::clamp((body_bot - mpos.y) / body_h, 0.0f, 1.0f);
                clip.points.push_back({ newPtTime, newPtVal, 0.0f, CURVE_SINGLE });
                std::sort(clip.points.begin(), clip.points.end(), [](const AutomationPoint& a, const AutomationPoint& b) {
                    return a.timeOffsetSec < b.timeOffsetSec;
                    });
                SyncLinkedAutomationGroupFromClip(clip.id);
                EvaluateTimelineAutomationsLiveNow();
                RecordUndoHistoryIfChanged();
            }
            else if (ImGui::IsMouseClicked(0)) {
                if (u_playlist_tool == 5 && (clip.clipType == CLIP_AUDIO || clip.clipType == CLIP_VIDEO)) {
                    activeClipIdx = hitClip;
                    activeDragMode = 6;
                    dragStartMouseSec = clickSec;
                    dragOrigOffsetSec = clip.sourceOffsetSec;
                }
                else if (inHeaderBar || clip.clipType != CLIP_AUTOMATION) {
                    activeClipIdx = hitClip;
                    activeDragMode = 1; // Move Clip (단일 또는 다중 선택 그룹 동시 이동)
                    dragStartMouseSec = clickSec;
                    dragOrigStartSec = clip.startTimeSec;
                    dragOrigDurSec = clip.durationSec;
                    dragOrigLeadTrackIdx = clip.trackIdx;
                    dragMultiOrig.clear();
                    for (const auto& sc : g_PlaylistClips) {
                        if (IsClipSelected(sc.id)) {
                            dragMultiOrig.push_back({ sc.id, sc.startTimeSec, sc.trackIdx });
                        }
                    }
                    if (dragMultiOrig.empty()) {
                        dragMultiOrig.push_back({ clip.id, clip.startTimeSec, clip.trackIdx });
                    }
                }
            }
            } // end else (not Paint right-click erase)
        }
        else if (ImGui::IsMouseClicked(0)) {
            // 빈 트랙 공간 좌클릭 시 선택 해제만 수행 (재생 헤드 이동은 오직 상단 눈금자에서만 동작)
            ClearClipSelection();
            if (u_playlist_tool == 1 && hoveredTrackIdx >= 0) {
                // Part A-3: Paint [B] 연속 페인팅 시작 (기억된 브러시 클립 -> 현재 트랙 마지막 클립 -> 전체 마지막 클립)
                bool hasSrc = false;
                PlaylistClip srcBrush;
                if (g_HasPaintBrushTemplate) {
                    srcBrush = g_PaintBrushClipTemplate;
                    hasSrc = true;
                }
                if (!hasSrc) {
                    for (int cIdx = (int)g_PlaylistClips.size() - 1; cIdx >= 0; --cIdx) {
                        if (g_PlaylistClips[cIdx].trackIdx == hoveredTrackIdx) {
                            srcBrush = g_PlaylistClips[cIdx];
                            hasSrc = true;
                            break;
                        }
                    }
                }
                if (!hasSrc && !g_PlaylistClips.empty()) {
                    srcBrush = g_PlaylistClips.back();
                    hasSrc = true;
                }
                if (hasSrc) {
                    if (srcBrush.clipType == CLIP_AUTOMATION && srcBrush.autoGroupId <= 0) {
                        int newGrp = g_NextAutoGroupId++;
                        srcBrush.autoGroupId = newGrp;
                        if (g_HasPaintBrushTemplate && g_PaintBrushClipTemplate.id == srcBrush.id) {
                            g_PaintBrushClipTemplate.autoGroupId = newGrp;
                        }
                        for (auto& ec : g_PlaylistClips) {
                            if (ec.id == srcBrush.id) { ec.autoGroupId = newGrp; break; }
                        }
                    }
                    float placeSec = SnapTimelineTime(clickSec, io.KeyAlt);
                    PlaylistClip firstC = srcBrush;
                    firstC.id = g_NextClipId++;
                    firstC.trackIdx = hoveredTrackIdx;
                    firstC.startTimeSec = placeSec;
                    g_PlaylistClips.push_back(firstC);
                    RememberPaintBrushClip(firstC);
                    paintDragActive = true;
                    paintStartTrack = hoveredTrackIdx;
                    paintAnchorSec = placeSec;
                    paintStepSec = std::max(0.05f, firstC.durationSec);
                    paintBrushClip = firstC;
                    paintPlacedClipIds.clear();
                    paintPlacedClipIds.push_back(firstC.id);
                }
            }
        }
        else if (ImGui::IsMouseClicked(1) && hoveredTrackIdx >= 0) {
            if (u_playlist_tool == 1) {
                // Paint [B] 빈 공간 우클릭 드래그 지우개 스위프 시작
                paintEraseActive = true;
                paintErasedAny = false;
                paintErasePrevSec = clickSec;
                paintErasePrevTrack = hoveredTrackIdx;
            }
            else {
                addMediaTrackTarget = hoveredTrackIdx;
                ImGui::OpenPopup("EmptyTrackSpacePopup");
            }
        }
        } // end else (not priAutoPt / priAutoTensionPt / clickEdgeHit)
        } // end else (not Ctrl+Marquee)
    }

    // 마키 다중 선택 영역 박스 오버레이 렌더링 (선택 상태 자체는 클립 렌더링 전 이미 확정됨)
    if (marqueeActive && marqueeExceededThreshold && ImGui::IsMouseDown(0)) {
        ImVec2 boxMin(std::min(marqueeStartPos.x, marqueeEndPos.x), std::min(marqueeStartPos.y, marqueeEndPos.y));
        ImVec2 boxMax(std::max(marqueeStartPos.x, marqueeEndPos.x), std::max(marqueeStartPos.y, marqueeEndPos.y));
        draw->PushClipRect(ImVec2(track_area_x, track_area_y), ImVec2(track_area_x + track_area_w, canvas_pos.y + canvas_avail.y), true);
        ImU32 marqFill = (T.accent & 0x00FFFFFF) | (T.isLight ? 0x1E000000 : 0x24000000);
        ImU32 marqLine = (T.accent & 0x00FFFFFF) | 0xD8000000;
        draw->AddRectFilled(boxMin, boxMax, marqFill, 2.0f);
        draw->AddRect(boxMin, boxMax, marqLine, 2.0f, 0, 1.0f);
        draw->PopClipRect();
    }

    if (ImGui::BeginPopup("TimelineClipCtxPopup")) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); }
        int resolvedIdx = findClipIndexById(ctxClipId);
        if (resolvedIdx >= 0 && resolvedIdx < (int)g_PlaylistClips.size()) {
            PlaylistClip& c = g_PlaylistClips[resolvedIdx];
            int cid = c.id;
            int selCount = (int)g_SelectedTimelineClipIds.size();
            if (selCount > 1 && IsClipSelected(cid)) {
                ImGui::TextColored(ColU32ToVec4(T.accent), Tr("%d개 클립 선택됨 (%s)", "%d Clips Selected (%s)"), selCount, c.name.c_str());
            }
            else {
                ImGui::TextColored(ColU32ToVec4(T.accent), "%s", c.name.c_str());
            }
            ImGui::Separator();
            if (ImGui::MenuItem(selCount > 1 ? Tr("선택 클립 모두 복제 (Duplicate)", "Duplicate Selected Clips") : Tr("클립 복제 (Duplicate)", "Duplicate Clip"), "Ctrl+D")) {
                if (selCount > 1 && IsClipSelected(cid)) DuplicateSelectedTimelineClips();
                else DuplicateTimelineClipById(cid);
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::MenuItem(Tr("재생 헤드 위치에서 분할 (Split at Playhead)", "Split at Playhead"), "Ctrl+Shift+D")) {
                if (selCount > 1 && IsClipSelected(cid)) {
                    SplitSelectedClipsAtTime(current_time_sec);
                }
                else if (current_time_sec > c.startTimeSec + 0.02f && current_time_sec < c.startTimeSec + c.durationSec - 0.02f) {
                    SliceClipAtTime(resolvedIdx, current_time_sec);
                    SyncAudioPlaybackSpans();
                    RecordUndoHistoryIfChanged();
                }
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::MenuItem(c.muted ? Tr("음소거 해제 (Unmute)", "Unmute Clip") : Tr("음소거 (Mute)", "Mute Clip"))) {
                c.muted = !c.muted;
                SyncAudioPlaybackSpans();
                RecordUndoHistoryIfChanged();
                ImGui::CloseCurrentPopup();
            }
            if (c.clipType == CLIP_AUTOMATION) {
                ImGui::Separator();
                int linkedCnt = CountAutomationClipsInGroup(c.autoGroupId);
                char uniqueLbl[128];
                if (linkedCnt > 1) {
                    snprintf(uniqueLbl, sizeof(uniqueLbl), "%s (x%d)",
                        Tr("Make Unique (독립 클립으로 분리)", "Make Unique (Unlink Instance)"), linkedCnt);
                }
                else {
                    snprintf(uniqueLbl, sizeof(uniqueLbl), "%s",
                        Tr("Make Unique (이미 독립 상태)", "Make Unique (Already Unique)"));
                }
                if (ImGui::MenuItem(uniqueLbl, nullptr, false, linkedCnt > 1)) {
                    MakeAutomationClipUniqueById(cid);
                    ImGui::CloseCurrentPopup();
                }

                ImGui::Separator();
                ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
                    Tr("출력 범위 제한 / 반전 (Output Range)", "Output Range (Min / Max)"));
                float minPct = c.autoMinNorm * 100.0f;
                float maxPct = c.autoMaxNorm * 100.0f;
                ImGui::SetNextItemWidth(165.0f);
                if (ImGui::SliderFloat(Tr("출력 하한 (Output Min)##AutoOutMin", "Output Min##AutoOutMin"), &minPct, 0.0f, 100.0f, "%.0f%%", GetParamSliderFlags())) {
                    c.autoMinNorm = std::clamp(minPct * 0.01f, 0.0f, 1.0f);
                    EvaluateTimelineAutomationsLiveNow();
                }
                if (ImGui::IsItemHovered() && io.KeyAlt && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    c.autoMinNorm = 0.0f;
                    ImGui::ClearActiveID();
                    EvaluateTimelineAutomationsLiveNow();
                    RecordUndoHistoryIfChanged();
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

                ImGui::SetNextItemWidth(165.0f);
                if (ImGui::SliderFloat(Tr("출력 상한 (Output Max)##AutoOutMax", "Output Max##AutoOutMax"), &maxPct, 0.0f, 100.0f, "%.0f%%", GetParamSliderFlags())) {
                    c.autoMaxNorm = std::clamp(maxPct * 0.01f, 0.0f, 1.0f);
                    EvaluateTimelineAutomationsLiveNow();
                }
                if (ImGui::IsItemHovered() && io.KeyAlt && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    c.autoMaxNorm = 1.0f;
                    ImGui::ClearActiveID();
                    EvaluateTimelineAutomationsLiveNow();
                    RecordUndoHistoryIfChanged();
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

                if (DrawStudioButton(Tr("반전##AutoInvRng", "Invert##AutoInvRng"), c.autoMinNorm > c.autoMaxNorm, ImVec2(78.0f, 22.0f), BTN_TOOL,
                    Tr("출력 Min과 Max를 맞바꿔 곡선 형태는 유지한 채 출력만 반전합니다.", "Swap Output Min and Max to invert the curve output non-destructively."))) {
                    std::swap(c.autoMinNorm, c.autoMaxNorm);
                    EvaluateTimelineAutomationsLiveNow();
                    RecordUndoHistoryIfChanged();
                }
                ImGui::SameLine(0, 6.0f);
                if (DrawStudioButton(Tr("범위 초기화##AutoRstRng", "Reset 0-100%##AutoRstRng"), false, ImVec2(94.0f, 22.0f), BTN_ACTION)) {
                    c.autoMinNorm = 0.0f;
                    c.autoMaxNorm = 1.0f;
                    EvaluateTimelineAutomationsLiveNow();
                    RecordUndoHistoryIfChanged();
                }
            }
            if (c.clipType == CLIP_AUDIO) {
                ImGui::Separator();
                float gainPct = c.gain * 100.0f;
                ImGui::SetNextItemWidth(135.0f);
                if (ImGui::SliderFloat(Tr("클립 게인##ClipGainCtx", "Clip Gain##ClipGainCtx"), &gainPct, 0.0f, 200.0f, "%.0f%%", GetParamSliderFlags())) {
                    c.gain = u_advanced_mode ? std::max(0.0f, gainPct * 0.01f) : std::clamp(gainPct * 0.01f, 0.0f, 2.0f);
                    SyncAudioPlaybackSpans();
                }
                if (ImGui::IsItemHovered() && io.KeyAlt && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    c.gain = 1.0f;
                    ImGui::ClearActiveID();
                    SyncAudioPlaybackSpans();
                    RecordUndoHistoryIfChanged();
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    RecordUndoHistoryIfChanged();
                }
            }
            if (c.clipType == CLIP_IMAGE || c.clipType == CLIP_VIDEO) {
                ImGui::Separator();
                if (c.clipType == CLIP_VIDEO && c.linkedLayerId > 0) {
                    FormLayer* linkedL = nullptr;
                    for (auto& L : g_FormLayers) {
                        if (L.layerId == c.linkedLayerId) { linkedL = &L; break; }
                    }
                    if (linkedL) {
                        ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("비디오 배속 & 역재생 (Speed / Reverse)", "Video Speed & Reverse"));
                        auto applyVidSpeed = [&](float newSpd) {
                            float safeSpd = u_advanced_mode ? std::max(0.05f, newSpd) : std::clamp(newSpd, 0.1f, 8.0f);
                            linkedL->mediaPlaybackSpeed = safeSpd;
                            if (active_form_layer_idx >= 0 && active_form_layer_idx < (int)g_FormLayers.size() &&
                                g_FormLayers[active_form_layer_idx].layerId == linkedL->layerId) {
                                u_media_playback_speed = safeSpd;
                            }
                            SyncVideoClipDurationsForLayer(linkedL->layerId, safeSpd);
                            SyncActiveCompFromGlobals();
                        };
                        const float presets[6] = { 0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 4.0f };
                        const char* presetLbls[6] = { "0.25x", "0.5x", "1x", "1.5x", "2x", "4x" };
                        for (int pi = 0; pi < 6; ++pi) {
                            if (pi > 0) ImGui::SameLine(0, 3.0f);
                            bool isCur = (std::abs(linkedL->mediaPlaybackSpeed - presets[pi]) < 0.01f);
                            char pId[32]; snprintf(pId, sizeof(pId), "%s##CtxSpd%d", presetLbls[pi], pi);
                            if (DrawStudioButton(pId, isCur, ImVec2(38.0f, 20.0f), isCur ? BTN_TRANSPORT : BTN_TOOL)) {
                                applyVidSpeed(presets[pi]);
                                RecordUndoHistoryIfChanged();
                            }
                        }
                        ImGui::SetNextItemWidth(175.0f);
                        float spdVal = linkedL->mediaPlaybackSpeed;
                        if (ImGui::SliderFloat(Tr("배속##CtxVidSpd", "Speed##CtxVidSpd"), &spdVal, 0.1f, 8.0f, "%.2fx", GetParamSliderFlags())) {
                            applyVidSpeed(spdVal);
                        }
                        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
                        bool revVal = linkedL->mediaReverse;
                        if (ImGui::Checkbox(Tr("역재생 (Reverse Playback)##CtxVidRev", "Reverse Playback##CtxVidRev"), &revVal)) {
                            linkedL->mediaReverse = revVal;
                            if (active_form_layer_idx >= 0 && active_form_layer_idx < (int)g_FormLayers.size() &&
                                g_FormLayers[active_form_layer_idx].layerId == linkedL->layerId) {
                                u_media_reverse = revVal;
                            }
                            SyncActiveCompFromGlobals();
                            RecordUndoHistoryIfChanged();
                        }
                        ImGui::Separator();
                    }
                }
                if (ImGui::MenuItem(Tr("미디어 크롭 / 비율 편집...", "Crop & Fit Media..."))) {
                    SelectSceneLayerForClip(c);
                    show_crop_window = true;
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem(selCount > 1 ? Tr("선택 클립 모두 삭제 (Delete)", "Delete Selected Clips") : Tr("클립 삭제 (Delete)", "Delete Clip"), "Del")) {
                activeDragMode = 0;
                activeClipIdx = -1;
                activePointIdx = -1;
                ctxClipId = -1;
                if (selCount > 1 && IsClipSelected(cid)) DeleteSelectedTimelineClips();
                else DeleteTimelineClipById(cid);
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }

    if (ImGui::BeginPopup("EmptyTrackSpacePopup")) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); }
        ImGui::TextColored(ColU32ToVec4(T.accent), "Track %d Menu", addMediaTrackTarget + 1);
        ImGui::Separator();
        if (ImGui::MenuItem(Tr("여기에 미디어 가져오기 (오디오/이미지/비디오)...", "Import Media Here (Audio / Image / Video)..."))) {
            g_TargetTrackForNewMedia = addMediaTrackTarget;
            RequestOpenFileAsync(13, "Media Files\0*.mp3;*.wav;*.flac;*.m4a;*.ogg;*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.mp4;*.avi;*.mov;*.mkv;*.webm\0All Files (*.*)\0*.*\0");
        }
        if (ImGui::MenuItem(Tr("오디오 클립 추가 (.wav/.mp3/.flac/.ogg/.m4a)...", "Add Audio Clip Here..."))) {
            g_TargetTrackForNewMedia = addMediaTrackTarget;
            RequestOpenFileAsync(1, "Audio Files (*.wav;*.mp3;*.flac;*.ogg;*.m4a)\0*.wav;*.mp3;*.flac;*.ogg;*.m4a;*.aac\0All Files (*.*)\0*.*\0");
        }
        if (ImGui::MenuItem(Tr("이미지 클립 추가...", "Add Image Clip Here..."))) {
            g_TargetTrackForNewMedia = addMediaTrackTarget;
            RequestOpenFileAsync(2, "Image\0*.jpg;*.jpeg;*.png;*.bmp;*.webp\0");
        }
        if (ImGui::MenuItem(Tr("비디오 클립 추가...", "Add Video Clip Here..."))) {
            g_TargetTrackForNewMedia = addMediaTrackTarget;
            RequestOpenFileAsync(3, "Video\0*.mp4;*.avi;*.mov;*.mkv;*.webm\0");
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Create Automation Clip Here")) {
            if (g_AutomatableParams.empty()) {
                ImGui::TextDisabled("(No parameters registered yet)");
            }
            else {
                for (const auto& p : g_AutomatableParams) {
                    if (ImGui::MenuItem(p.name.c_str())) {
                        CreateAutomationClipOnTimeline(p.name, p.ptr, p.minVal, p.maxVal, p.defaultVal, p.unitFmt.c_str(), addMediaTrackTarget);
                    }
                }
            }
            ImGui::EndMenu();
        }
        ImGui::EndPopup();
    }

    // 5) 드래그 중인 클립 / 오토메이션 제어점 / 텐션 핸들 실시간 업데이트
    if (ImGui::IsMouseDown(0) && activeDragMode != 0 && activeClipIdx >= 0 && activeClipIdx < (int)g_PlaylistClips.size()) {
        PlaylistClip& clip = g_PlaylistClips[activeClipIdx];
        float curMouseSec = screenXToTime(mpos.x);
        float deltaSec = curMouseSec - dragStartMouseSec;

        float trTop = 0.0f, trH = 64.0f;
        if (!getTrackScreenRect(clip.trackIdx, trTop, trH)) { trTop = track_area_y; trH = 64.0f; }
        float body_top = trTop + 22.0f;
        float body_bot = trTop + trH - 4.0f;
        float body_h = std::max(10.0f, body_bot - body_top);
        float minClipDur = (u_snap_enabled && u_snap_mode_idx > 0)
            ? std::min(0.05f, std::max(0.01f, (float)GetCurrentSnapIntervalSecDouble()))
            : 0.02f;

        if (activeDragMode == 1) { // Move Clip (단일/다중 선택 동시 이동 + 자석 정렬 가이드)
            std::vector<int> ignoreIds;
            ignoreIds.reserve(dragMultiOrig.size());
            for (const auto& mo : dragMultiOrig) ignoreIds.push_back(mo.clipId);

            float rawLeadStart = std::max(0.0f, dragOrigStartSec + deltaSec);
            float snappedLeadStart = snapWithMagneticGuides(rawLeadStart, dragOrigDurSec, true, io.KeyAlt, ignoreIds);
            float appliedDeltaSec = snappedLeadStart - dragOrigStartSec;

            // 그룹 내 어떤 클립도 0초 이전으로 가지 않도록 안전 클램핑
            float minOrigStart = 1e9f;
            int minOrigTr = 9999, maxOrigTr = -9999;
            for (const auto& mo : dragMultiOrig) {
                minOrigStart = std::min(minOrigStart, mo.origStartSec);
                minOrigTr = std::min(minOrigTr, mo.origTrackIdx);
                maxOrigTr = std::max(maxOrigTr, mo.origTrackIdx);
            }
            if (minOrigStart + appliedDeltaSec < 0.0f) {
                appliedDeltaSec = -minOrigStart;
            }
            int deltaTrack = 0;
            if (hoveredTrackIdx >= 0 && hoveredTrackIdx < (int)g_PlaylistTracks.size()) {
                deltaTrack = hoveredTrackIdx - dragOrigLeadTrackIdx;
                int maxAllowedTrack = std::max(0, (int)g_PlaylistTracks.size() - 1);
                if (minOrigTr + deltaTrack < 0) deltaTrack = -minOrigTr;
                if (maxOrigTr + deltaTrack > maxAllowedTrack) deltaTrack = maxAllowedTrack - maxOrigTr;
            }
            for (const auto& mo : dragMultiOrig) {
                int idx = findClipIndexById(mo.clipId);
                if (idx >= 0 && idx < (int)g_PlaylistClips.size()) {
                    g_PlaylistClips[idx].startTimeSec = std::max(0.0f, mo.origStartSec + appliedDeltaSec);
                    g_PlaylistClips[idx].trackIdx = std::clamp(mo.origTrackIdx + deltaTrack, 0, std::max(0, (int)g_PlaylistTracks.size() - 1));
                }
            }
        }
        else if (activeDragMode == 2) { // Trim Left (+ 자석 정렬 가이드, 비디오 원본 시작점 0.0s 한도 클램핑)
            std::vector<int> ignoreIds = { clip.id };
            float newStart = snapWithMagneticGuides(std::max(0.0f, dragOrigStartSec + deltaSec), 0.0f, false, io.KeyAlt, ignoreIds);
            float maxStart = dragOrigStartSec + dragOrigDurSec - minClipDur;
            if (clip.clipType == CLIP_VIDEO) {
                float vidSpd = 1.0f, fullSrcDur = 0.0f;
                GetVideoClipSourceLimits(clip, vidSpd, fullSrcDur);
                // sourceOffsetSec는 원본 영상 초 단위 -> diff * vidSpd >= -dragOrigOffsetSec
                float minStart = std::max(0.0f, dragOrigStartSec - (dragOrigOffsetSec / vidSpd));
                newStart = std::clamp(newStart, minStart, maxStart);
                float diff = newStart - dragOrigStartSec;
                clip.startTimeSec = newStart;
                clip.durationSec = std::max(minClipDur, dragOrigDurSec - diff);
                clip.sourceOffsetSec = std::max(0.0f, dragOrigOffsetSec + diff * vidSpd);
                clip.origMediaDurationSec = clip.durationSec * vidSpd;
            }
            else {
                newStart = std::min(newStart, maxStart);
                float diff = newStart - dragOrigStartSec;
                clip.startTimeSec = newStart;
                clip.durationSec = dragOrigDurSec - diff;
                if (clip.clipType == CLIP_AUDIO) {
                    clip.sourceOffsetSec = std::max(0.0f, dragOrigOffsetSec + diff);
                }
                else if (clip.clipType == CLIP_AUTOMATION && !dragOrigPoints.empty()) {
                    clip.points = dragOrigPoints;
                    for (auto& pt : clip.points) {
                        pt.timeOffsetSec = std::clamp(pt.timeOffsetSec - diff, 0.0f, clip.durationSec);
                    }
                }
            }
        }
        else if (activeDragMode == 3) { // Trim Right (+ 자석 정렬 가이드, 비디오 원본 끝 한도 클램핑)
            std::vector<int> ignoreIds = { clip.id };
            float newEnd = snapWithMagneticGuides(dragOrigStartSec + dragOrigDurSec + deltaSec, 0.0f, false, io.KeyAlt, ignoreIds);
            float newDur = std::max(minClipDur, newEnd - clip.startTimeSec);
            if (clip.clipType == CLIP_VIDEO) {
                float vidSpd = 1.0f, fullSrcDur = 0.0f;
                GetVideoClipSourceLimits(clip, vidSpd, fullSrcDur);
                if (fullSrcDur > 0.05f) {
                    float maxRightDur = std::max(minClipDur, (fullSrcDur - clip.sourceOffsetSec) / vidSpd);
                    newDur = std::clamp(newDur, minClipDur, maxRightDur);
                }
                clip.durationSec = newDur;
                clip.origMediaDurationSec = clip.durationSec * vidSpd;
            }
            else {
                clip.durationSec = newDur;
            }
        }
        else if (activeDragMode == 4 && activePointIdx >= 0 && activePointIdx < (int)clip.points.size()) { // Move Automation Point
            AutomationPoint& pt = clip.points[activePointIdx];
            if (!io.KeyCtrl) {
                float rawT = SnapTimelineTime(curMouseSec, io.KeyAlt) - clip.startTimeSec;
                float minT = (activePointIdx > 0) ? clip.points[activePointIdx - 1].timeOffsetSec : 0.0f;
                float maxT = (activePointIdx + 1 < (int)clip.points.size()) ? clip.points[activePointIdx + 1].timeOffsetSec : clip.durationSec;
                pt.timeOffsetSec = std::clamp(rawT, minT, maxT);
            }
            if (!io.KeyShift) {
                pt.valueNorm = std::clamp((body_bot - mpos.y) / body_h, 0.0f, 1.0f);
            }
            SyncLinkedAutomationGroupFromClip(clip.id);
            EvaluateTimelineAutomationsLiveNow();
        }
        else if (activeDragMode == 5 && activePointIdx >= 1 && activePointIdx < (int)clip.points.size()) { // Move Tension Handle (stored on right point p1)
            float dy = dragStartMouseY - mpos.y; // 위로 드래그할수록 dy > 0
            // ApplySmoothRationalTension: tension 감소 -> shaped_t 증가, tension 증가 -> shaped_t 감소
            // 상승 구간(v1 >= v0)에서 위로 볼록하려면 tension 감소(-1), 하강 구간(v1 < v0)에서 위로 볼록하려면 tension 증가(+1)
            float dir = (clip.points[activePointIdx].valueNorm >= clip.points[activePointIdx - 1].valueNorm) ? -1.0f : 1.0f;
            clip.points[activePointIdx].tension = std::clamp(dragOrigTension + (dy / std::max(20.0f, body_h)) * dir, -1.0f, 1.0f);
            SyncLinkedAutomationGroupFromClip(clip.id);
            EvaluateTimelineAutomationsLiveNow();
        }
        else if (activeDragMode == 6) { // Slip Audio/Video Offset
            if (clip.clipType == CLIP_VIDEO) {
                float vidSpd = 1.0f, fullSrcDur = 0.0f;
                GetVideoClipSourceLimits(clip, vidSpd, fullSrcDur);
                float maxOff = (fullSrcDur > 0.05f) ? std::max(0.0f, fullSrcDur - clip.durationSec * vidSpd) : 1e9f;
                clip.sourceOffsetSec = std::clamp(dragOrigOffsetSec - deltaSec * vidSpd, 0.0f, maxOff);
            }
            else {
                clip.sourceOffsetSec = std::max(0.0f, dragOrigOffsetSec - deltaSec);
            }
        }
    }
    else if (!ImGui::IsMouseDown(0) && activeDragMode != 0) {
        activeDragMode = 0;
        activeClipIdx = -1;
        activePointIdx = -1;
        SyncAudioPlaybackSpans();
        RecordUndoHistoryIfChanged();
    }

    // 6) [요청 6 & 11] 오토메이션 포인트 우클릭 메뉴 (ID 기반 안전 조회)
    if (ImGui::BeginPopup("AutoPointCtxPopup")) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); }
        int resolvedAutoIdx = findClipIndexById(ctxClipId);
        if (resolvedAutoIdx >= 0 && resolvedAutoIdx < (int)g_PlaylistClips.size()) {
            PlaylistClip& clip = g_PlaylistClips[resolvedAutoIdx];
            if (ctxPointIdx >= 0 && ctxPointIdx < (int)clip.points.size()) {
                AutomationPoint& pt = clip.points[ctxPointIdx];
                int targetCurvePtIdx = (ctxPointIdx > 0) ? ctxPointIdx : ((clip.points.size() > 1) ? 1 : 0);
                AutomationPoint& curvePt = clip.points[targetCurvePtIdx];

                float realVal = clip.paramMin + pt.valueNorm * (clip.paramMax - clip.paramMin);
                const char* uFmt = "%.2f";
                if (auto* desc = FindAutomatableParamByName(clip.targetParamName)) {
                    uFmt = desc->unitFmt.c_str();
                }
                char realValStr[64];
                snprintf(realValStr, sizeof(realValStr), uFmt, realVal);

                ImGui::TextColored(ColU32ToVec4(T.accent), "Point #%d : %s (%.0f%%)", ctxPointIdx + 1, realValStr, pt.valueNorm * 100.0f);
                ImGui::Separator();

                if (ImGui::MenuItem("Type in value (Slider Unit)...")) {
                    typeInRealValueBuf = realVal;
                    openTypeInValueModal = true;
                    ImGui::CloseCurrentPopup();
                }
                if (ImGui::MenuItem("Delete Point", nullptr, false, clip.points.size() > 1)) {
                    clip.points.erase(clip.points.begin() + ctxPointIdx);
                    SyncLinkedAutomationGroupFromClip(clip.id);
                    EvaluateTimelineAutomationsLiveNow();
                    RecordUndoHistoryIfChanged();
                    ImGui::CloseCurrentPopup();
                }
                if (ImGui::MenuItem("Copy value")) {
                    g_ClipboardParamValue = pt.valueNorm;
                    g_HasClipboardParamValue = true;
                }
                if (ImGui::MenuItem("Paste value", nullptr, false, g_HasClipboardParamValue)) {
                    pt.valueNorm = std::clamp(g_ClipboardParamValue, 0.0f, 1.0f);
                    SyncLinkedAutomationGroupFromClip(clip.id);
                    EvaluateTimelineAutomationsLiveNow();
                    RecordUndoHistoryIfChanged();
                }
                if (ImGui::MenuItem("Reset left curve tension (0%)")) {
                    curvePt.tension = 0.0f;
                    SyncLinkedAutomationGroupFromClip(clip.id);
                    EvaluateTimelineAutomationsLiveNow();
                    RecordUndoHistoryIfChanged();
                }

                ImGui::Separator();
                ImGui::TextDisabled(ctxPointIdx > 0 ? "Left Segment Curve Shape:" : "First Segment Curve Shape:");
                const char* curve_modes[] = {
                    "Smooth (S-Curve)",
                    "Single curve",
                    "Double curve",
                    "Hold",
                    "Stairs"
                };
                for (int m = 0; m < IM_ARRAYSIZE(curve_modes); ++m) {
                    bool selected = (curvePt.mode == m);
                    if (ImGui::MenuItem(curve_modes[m], nullptr, selected)) {
                        curvePt.mode = m;
                        SyncLinkedAutomationGroupFromClip(clip.id);
                        EvaluateTimelineAutomationsLiveNow();
                        RecordUndoHistoryIfChanged();
                    }
                }
            }
        }
        ImGui::EndPopup();
    }

    // [요청 6] 슬라이더 실제 단위로 오토메이션 값을 직접 입력하는 모달 창
    static bool focusTypeInInput = false;
    if (openTypeInValueModal) {
        ImGui::OpenPopup("Type In Automation Value");
        openTypeInValueModal = false;
        focusTypeInInput = true;
    }
    if (ImGui::BeginPopupModal("Type In Automation Value", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        int resolvedTypeInIdx = findClipIndexById(ctxClipId);
        if (resolvedTypeInIdx >= 0 && resolvedTypeInIdx < (int)g_PlaylistClips.size()) {
            PlaylistClip& clip = g_PlaylistClips[resolvedTypeInIdx];
            if (ctxPointIdx >= 0 && ctxPointIdx < (int)clip.points.size()) {
                const char* uFmt = "%.2f";
                if (auto* desc = FindAutomatableParamByName(clip.targetParamName)) uFmt = desc->unitFmt.c_str();
                char rangeBuf[128], minStr[64], maxStr[64];
                snprintf(minStr, sizeof(minStr), uFmt, clip.paramMin);
                snprintf(maxStr, sizeof(maxStr), uFmt, clip.paramMax);
                snprintf(rangeBuf, sizeof(rangeBuf), "Parameter: %s (Range: %s ~ %s)", clip.targetParamName.c_str(), minStr, maxStr);
                ImGui::TextColored(ColU32ToVec4(T.accent), "%s", rangeBuf);
                ImGui::Spacing();
                ImGui::SetNextItemWidth(200.0f);
                if (focusTypeInInput) {
                    ImGui::SetKeyboardFocusHere();
                    focusTypeInInput = false;
                }
                ImGui::InputFloat("Value", &typeInRealValueBuf, 0.0f, 0.0f, uFmt);
                ImGui::Spacing();
                if (DrawStudioButton("Apply Value", false, ImVec2(110, 30), BTN_ACTION) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) {
                    float clampedReal = std::clamp(typeInRealValueBuf, clip.paramMin, clip.paramMax);
                    clip.points[ctxPointIdx].valueNorm = (clampedReal - clip.paramMin) / std::max(0.0001f, clip.paramMax - clip.paramMin);
                    SyncLinkedAutomationGroupFromClip(clip.id);
                    EvaluateTimelineAutomationsLiveNow();
                    RecordUndoHistoryIfChanged();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (DrawStudioButton("Cancel", false, ImVec2(90, 30), BTN_DANGER) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                    ImGui::CloseCurrentPopup();
                }
            }
        }
        ImGui::EndPopup();
    }

    // 6.5) 루프 구간 하단 트랙 은은한 반투명 오버레이(alpha 13~15) & 1.0px 얇은 경계 수직 가이드선
    if (u_loop_enabled && u_loop_end_sec > u_loop_start_sec) {
        float lx1 = timeToScreenX(u_loop_start_sec);
        float lx2 = timeToScreenX(u_loop_end_sec);
        if (lx2 >= track_area_x && lx1 <= track_area_x + track_area_w) {
            draw->PushClipRect(ImVec2(track_area_x, track_area_y), ImVec2(track_area_x + track_area_w, canvas_pos.y + canvas_avail.y), true);
            ImU32 laneFill = T.isLight ? IM_COL32(220, 52, 72, 13) : IM_COL32(238, 66, 86, 15);
            ImU32 laneGuide = T.isLight ? IM_COL32(204, 44, 64, 135) : IM_COL32(246, 84, 102, 150);
            draw->AddRectFilled(ImVec2(std::max(lx1, track_area_x), track_area_y), ImVec2(std::min(lx2, track_area_x + track_area_w), canvas_pos.y + canvas_avail.y), laneFill);
            draw->AddLine(ImVec2(lx1, track_area_y), ImVec2(lx1, canvas_pos.y + canvas_avail.y), laneGuide, 1.0f);
            draw->AddLine(ImVec2(lx2, track_area_y), ImVec2(lx2, canvas_pos.y + canvas_avail.y), laneGuide, 1.0f);
            draw->PopClipRect();
        }
    }

    // 6.6) 12단계 Part A-3: 클립 이동/트림 자석 정렬 수직 가이드선 (1.0px, 눈금자~트랙 전체 관통)
    if (g_HasActiveAlignGuide) {
        float gx = timeToScreenX(g_ActiveAlignGuideSec);
        if (gx >= track_area_x && gx <= track_area_x + track_area_w) {
            float gTopY = canvas_pos.y + nav_bar_h;
            float gBotY = canvas_pos.y + canvas_avail.y;
            draw->PushClipRect(ImVec2(track_area_x, gTopY), ImVec2(track_area_x + track_area_w, gBotY), true);
            ImU32 guideCol = T.isLight ? IM_COL32(22, 128, 240, 235) : IM_COL32(84, 214, 255, 235);
            draw->AddLine(ImVec2(gx, gTopY), ImVec2(gx, gBotY), guideCol, 1.0f);
            ImVec2 dia[4] = { ImVec2(gx, gTopY + 1.0f), ImVec2(gx + 3.5f, gTopY + 4.5f), ImVec2(gx, gTopY + 8.0f), ImVec2(gx - 3.5f, gTopY + 4.5f) };
            draw->AddConvexPolyFilled(dia, 4, guideCol);
            draw->PopClipRect();
        }
    }

    // 7) 테마 통일 상단 네비게이터 바 & 메인 타임라인 5각형 실드 캡 + 1.0px 슬림선 + 왼쪽 방향 글로우 재생 헤드 렌더링
    double live_playhead_sec = (double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed));

    // 상단 네비게이터 바 오버뷰 재생 헤드 (최상단~최하단 연속 1.0px 중심선 + 9.0px 왼쪽 방향 글로우)
    float navPlayheadFrac = std::clamp((float)(live_playhead_sec / std::max(1.0, (double)totalProjectSec)), 0.0f, 1.0f);
    float navPlayheadX = nav_min.x + navPlayheadFrac * track_area_w;
    draw->PushClipRect(nav_min, nav_max, true);
    DrawStudioPlayhead(draw, navPlayheadX, nav_min.y, nav_max.y, 3.8f, 3.5f, 3.8f, 1.0f, 9.0f);
    draw->PopClipRect();

    // 메인 눈금자 & 트랙 재생 헤드 (1.0px 중심선 + 16.0px 왼쪽 방향 글로우, 트랙 영역 내 클리핑)
    float playhead_x = timeToScreenX((float)live_playhead_sec);
    if (playhead_x >= track_area_x && playhead_x <= track_area_x + track_area_w + 18.0f) {
        float phTopY = canvas_pos.y + nav_bar_h;
        draw->PushClipRect(ImVec2(track_area_x, phTopY), ImVec2(track_area_x + track_area_w, canvas_pos.y + canvas_avail.y), true);
        DrawStudioPlayhead(draw, playhead_x, phTopY, canvas_pos.y + canvas_avail.y, 4.2f, 4.2f, 4.2f, 1.0f, 16.0f);
        draw->PopClipRect();
    }

    ImGui::End();
}

// ====================================================================================
// --- 7. Win32 전체 가상 화면 글로벌 스포이드 (외부 프로그램·멀티모니터·DPI 대응) ---
// ====================================================================================
struct GlobalScreenEyedropper {
    HWND hwnd = NULL;
    HDC snapshotDC = NULL;
    HBITMAP snapshotBmp = NULL;
    HGDIOBJ oldSnapshotBmp = NULL;
    uint32_t* pixels = nullptr;

    HDC loupeDC = NULL;
    HBITMAP loupeBmp = NULL;
    HGDIOBJ oldLoupeBmp = NULL;
    HFONT uiFont = NULL;

    int vx = 0, vy = 0, vw = 0, vh = 0;
    int curX = 0, curY = 0;
    RECT lastLoupeRect = { 0, 0, 0, 0 };
    bool hasLastLoupe = false;
    bool waitLButtonUp = false;
    bool active = false;
    float* targetColor = nullptr;

    static constexpr int GRID_N = 11;
    static constexpr int CELL_PX = 14;
    static constexpr int PAD_PX = 8;
    static constexpr int LOUPE_W = GRID_N * CELL_PX + PAD_PX * 2;
    static constexpr int LOUPE_H = GRID_N * CELL_PX + PAD_PX * 2 + 44;

    RECT CalcLoupeRect(int lx, int ly) const {
        int rx = lx + 22;
        int ry = ly + 22;
        if (rx + LOUPE_W > vw - 8) rx = lx - LOUPE_W - 22;
        if (ry + LOUPE_H > vh - 8) ry = ly - LOUPE_H - 22;
        rx = std::clamp(rx, 4, std::max(4, vw - LOUPE_W - 4));
        ry = std::clamp(ry, 4, std::max(4, vh - LOUPE_H - 4));
        return { rx, ry, rx + LOUPE_W, ry + LOUPE_H };
    }

    uint32_t SamplePixel(int lx, int ly) const {
        if (!pixels || vw <= 0 || vh <= 0) return 0;
        int sx = std::clamp(lx, 0, vw - 1);
        int sy = std::clamp(ly, 0, vh - 1);
        return pixels[(size_t)sy * (size_t)vw + (size_t)sx];
    }

    void DrawLoupeIntoBuffer() {
        if (!loupeDC) return;
        const bool isLight = (u_app_theme == 1);
        COLORREF bgCol     = isLight ? RGB(244, 245, 248) : RGB(27, 29, 34);
        COLORREF borderCol = isLight ? RGB(180, 187, 200) : RGB(62, 68, 82);
        COLORREF textCol   = isLight ? RGB(27, 30, 38)    : RGB(230, 232, 238);
        COLORREF subCol    = isLight ? RGB(93, 100, 117)  : RGB(147, 153, 168);
        COLORREF gridLine  = isLight ? RGB(205, 210, 220) : RGB(44, 48, 56);

        RECT fullRc = { 0, 0, LOUPE_W, LOUPE_H };
        HBRUSH hBg = CreateSolidBrush(bgCol);
        FillRect(loupeDC, &fullRc, hBg);
        DeleteObject(hBg);

        // 11x11 확대 픽셀 격자
        const int halfN = GRID_N / 2;
        for (int gy = 0; gy < GRID_N; ++gy) {
            for (int gx = 0; gx < GRID_N; ++gx) {
                uint32_t px = SamplePixel(curX + (gx - halfN), curY + (gy - halfN));
                int r = (px >> 16) & 0xFF;
                int g = (px >> 8) & 0xFF;
                int b = px & 0xFF;
                RECT cellRc = {
                    PAD_PX + gx * CELL_PX,
                    PAD_PX + gy * CELL_PX,
                    PAD_PX + (gx + 1) * CELL_PX,
                    PAD_PX + (gy + 1) * CELL_PX
                };
                HBRUSH hCell = CreateSolidBrush(RGB(r, g, b));
                FillRect(loupeDC, &cellRc, hCell);
                DeleteObject(hCell);
            }
        }

        // 미세 격자선
        HPEN hGridPen = CreatePen(PS_SOLID, 1, gridLine);
        HGDIOBJ oldPen = SelectObject(loupeDC, hGridPen);
        int gridRight = PAD_PX + GRID_N * CELL_PX;
        int gridBot = PAD_PX + GRID_N * CELL_PX;
        for (int i = 0; i <= GRID_N; ++i) {
            int p = PAD_PX + i * CELL_PX;
            MoveToEx(loupeDC, p, PAD_PX, NULL); LineTo(loupeDC, p, gridBot);
            MoveToEx(loupeDC, PAD_PX, p, NULL); LineTo(loupeDC, gridRight, p);
        }

        // 중앙 픽셀 타겟 레티클 (외곽 어두운 링 + 내부 밝은 링)
        int cLeft = PAD_PX + halfN * CELL_PX;
        int cTop  = PAD_PX + halfN * CELL_PX;
        HGDIOBJ oldBrush = SelectObject(loupeDC, GetStockObject(HOLLOW_BRUSH));
        HPEN hRetOut = CreatePen(PS_SOLID, 2, RGB(15, 18, 24));
        SelectObject(loupeDC, hRetOut);
        Rectangle(loupeDC, cLeft - 1, cTop - 1, cLeft + CELL_PX + 2, cTop + CELL_PX + 2);
        HPEN hRetIn = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
        SelectObject(loupeDC, hRetIn);
        Rectangle(loupeDC, cLeft, cTop, cLeft + CELL_PX + 1, cTop + CELL_PX + 1);

        // 하단 색상 스와치 + HEX / RGB 텍스트
        uint32_t cpx = SamplePixel(curX, curY);
        int cr = (cpx >> 16) & 0xFF, cg = (cpx >> 8) & 0xFF, cb = cpx & 0xFF;

        int infoY = gridBot + 7;
        RECT swRc = { PAD_PX, infoY + 2, PAD_PX + 28, infoY + 30 };
        HBRUSH hSw = CreateSolidBrush(RGB(cr, cg, cb));
        FillRect(loupeDC, &swRc, hSw);
        DeleteObject(hSw);
        HPEN hBorderPen = CreatePen(PS_SOLID, 1, borderCol);
        SelectObject(loupeDC, hBorderPen);
        Rectangle(loupeDC, swRc.left, swRc.top, swRc.right, swRc.bottom);

        HGDIOBJ oldFont = uiFont ? SelectObject(loupeDC, uiFont) : NULL;
        SetBkMode(loupeDC, TRANSPARENT);
        char hexStr[32], rgbStr[48];
        snprintf(hexStr, sizeof(hexStr), "#%02X%02X%02X", cr, cg, cb);
        snprintf(rgbStr, sizeof(rgbStr), "RGB %d, %d, %d", cr, cg, cb);
        SetTextColor(loupeDC, textCol);
        TextOutA(loupeDC, PAD_PX + 36, infoY + 1, hexStr, (int)strlen(hexStr));
        SetTextColor(loupeDC, subCol);
        TextOutA(loupeDC, PAD_PX + 36, infoY + 17, rgbStr, (int)strlen(rgbStr));
        if (oldFont) SelectObject(loupeDC, oldFont);

        // 외곽 카드 테두리
        SelectObject(loupeDC, hBorderPen);
        Rectangle(loupeDC, 0, 0, LOUPE_W, LOUPE_H);

        SelectObject(loupeDC, oldBrush);
        SelectObject(loupeDC, oldPen);
        DeleteObject(hGridPen);
        DeleteObject(hRetOut);
        DeleteObject(hRetIn);
        DeleteObject(hBorderPen);
    }

    void Close(bool restoreMainFocus = true) {
        active = false;
        isColorPicking = false;
        if (hwnd) {
            if (GetCapture() == hwnd) ReleaseCapture();
            DestroyWindow(hwnd);
            hwnd = NULL;
        }
        if (loupeDC) {
            if (oldLoupeBmp) SelectObject(loupeDC, oldLoupeBmp);
            if (loupeBmp) DeleteObject(loupeBmp);
            DeleteDC(loupeDC);
            loupeDC = NULL; loupeBmp = NULL; oldLoupeBmp = NULL;
        }
        if (snapshotDC) {
            if (oldSnapshotBmp) SelectObject(snapshotDC, oldSnapshotBmp);
            if (snapshotBmp) DeleteObject(snapshotBmp);
            DeleteDC(snapshotDC);
            snapshotDC = NULL; snapshotBmp = NULL; oldSnapshotBmp = NULL;
            pixels = nullptr;
        }
        if (uiFont) { DeleteObject(uiFont); uiFont = NULL; }
        hasLastLoupe = false;
        if (restoreMainFocus && g_Window) {
            HWND mainHwnd = glfwGetWin32Window(g_Window);
            if (mainHwnd) {
                SetForegroundWindow(mainHwnd);
                SetFocus(mainHwnd);
            }
        }
    }

    void CommitCurrentPixel() {
        uint32_t cpx = SamplePixel(curX, curY);
        int cr = (cpx >> 16) & 0xFF;
        int cg = (cpx >> 8) & 0xFF;
        int cb = cpx & 0xFF;
        if (targetColor) {
            targetColor[0] = cr / 255.0f;
            targetColor[1] = cg / 255.0f;
            targetColor[2] = cb / 255.0f;
            if (targetColor == u_color) SyncRGBToHSVA();
            RecordUndoHistoryIfChanged();
        }
        char msgBuf[96];
        snprintf(msgBuf, sizeof(msgBuf), "%s #%02X%02X%02X (%d,%d,%d)",
            Tr("색상 추출 완료:", "Picked Color:"), cr, cg, cb, cr, cg, cb);
        g_SaveStatusText = msgBuf;
        g_SaveStatusTimer = 2.5f;
        Close(true);
    }

    static LRESULT CALLBACK OverlayWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp);

    bool Start(float* target) {
        Close(false);
        targetColor = target;
        vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
        vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        if (vw <= 0 || vh <= 0) return false;

        HDC screenDC = GetDC(NULL);
        if (!screenDC) return false;

        snapshotDC = CreateCompatibleDC(screenDC);
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = vw;
        bmi.bmiHeader.biHeight = -vh; // Top-down DIB
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* rawBits = nullptr;
        snapshotBmp = CreateDIBSection(screenDC, &bmi, DIB_RGB_COLORS, &rawBits, NULL, 0);
        if (!snapshotDC || !snapshotBmp || !rawBits) {
            ReleaseDC(NULL, screenDC);
            Close(false);
            return false;
        }
        pixels = static_cast<uint32_t*>(rawBits);
        oldSnapshotBmp = SelectObject(snapshotDC, snapshotBmp);
        BitBlt(snapshotDC, 0, 0, vw, vh, screenDC, vx, vy, SRCCOPY | CAPTUREBLT);

        loupeDC = CreateCompatibleDC(screenDC);
        loupeBmp = CreateCompatibleBitmap(screenDC, LOUPE_W, LOUPE_H);
        oldLoupeBmp = SelectObject(loupeDC, loupeBmp);
        ReleaseDC(NULL, screenDC);

        uiFont = CreateFontA(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, "Segoe UI");

        static bool classReg = false;
        if (!classReg) {
            WNDCLASSA wc = {};
            wc.lpfnWndProc = OverlayWndProc;
            wc.hInstance = GetModuleHandleA(NULL);
            wc.lpszClassName = "AetherVisionGlobalEyedropperWnd";
            wc.hCursor = LoadCursor(NULL, IDC_CROSS);
            wc.hbrBackground = NULL;
            RegisterClassA(&wc);
            classReg = true;
        }

        POINT pt = {};
        GetCursorPos(&pt);
        curX = std::clamp((int)pt.x - vx, 0, vw - 1);
        curY = std::clamp((int)pt.y - vy, 0, vh - 1);
        lastLoupeRect = CalcLoupeRect(curX, curY);
        hasLastLoupe = true;
        waitLButtonUp = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);

        // 불투명(Opaque) 최상위 오버레이 윈도우 생성 (WS_EX_LAYERED 제거로 F11 보더리스 OpenGL Direct Flip 가려짐 원천 차단)
        hwnd = CreateWindowExA(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
            "AetherVisionGlobalEyedropperWnd",
            "Global Eyedropper",
            WS_POPUP | WS_VISIBLE,
            vx, vy, vw, vh,
            NULL, NULL, GetModuleHandleA(NULL), NULL);

        if (!hwnd) {
            Close(false);
            return false;
        }

        active = true;
        isColorPicking = true;
        SetWindowPos(hwnd, HWND_TOPMOST, vx, vy, vw, vh, SWP_SHOWWINDOW | SWP_FRAMECHANGED);
        BringWindowToTop(hwnd);
        SetForegroundWindow(hwnd);
        SetFocus(hwnd);
        SetCapture(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        UpdateWindow(hwnd);
        return true;
    }
};

inline GlobalScreenEyedropper g_GlobalEyedropper;

inline LRESULT CALLBACK GlobalScreenEyedropper::OverlayWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto& E = g_GlobalEyedropper;
    switch (msg) {
    case WM_SETCURSOR:
        SetCursor(LoadCursor(NULL, IDC_CROSS));
        return TRUE;
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE: {
        if (!E.active) return 0;
        POINT pt = {};
        GetCursorPos(&pt);
        int nx = std::clamp((int)pt.x - E.vx, 0, std::max(0, E.vw - 1));
        int ny = std::clamp((int)pt.y - E.vy, 0, std::max(0, E.vh - 1));
        if (nx != E.curX || ny != E.curY) {
            RECT prevRc = E.lastLoupeRect;
            E.curX = nx;
            E.curY = ny;
            RECT nextRc = E.CalcLoupeRect(nx, ny);
            E.lastLoupeRect = nextRc;
            if (E.hasLastLoupe) {
                RECT dirtyRc = {};
                UnionRect(&dirtyRc, &prevRc, &nextRc);
                InvalidateRect(h, &dirtyRc, FALSE);
            }
            else {
                InvalidateRect(h, &nextRc, FALSE);
            }
            E.hasLastLoupe = true;
            UpdateWindow(h);
        }
        return 0;
    }
    case WM_LBUTTONUP:
        E.waitLButtonUp = false;
        return 0;
    case WM_LBUTTONDOWN:
        if (E.active && !E.waitLButtonUp) {
            POINT pt = {};
            GetCursorPos(&pt);
            E.curX = std::clamp((int)pt.x - E.vx, 0, std::max(0, E.vw - 1));
            E.curY = std::clamp((int)pt.y - E.vy, 0, std::max(0, E.vh - 1));
            E.CommitCurrentPixel();
        }
        return 0;
    case WM_RBUTTONDOWN:
        if (E.active) E.Close(true);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE && E.active) E.Close(true);
        return 0;
    case WM_CANCELMODE:
        if (E.active) E.Close(false);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(h, &ps);
        if (E.snapshotDC) {
            int px = ps.rcPaint.left;
            int py = ps.rcPaint.top;
            int rw = ps.rcPaint.right - px;
            int rh = ps.rcPaint.bottom - py;
            if (rw > 0 && rh > 0) {
                // 더블 버퍼링 GDI 합성: 캡처 배경 + 확대경 UI를 오프스크린 DC에 합성 후 단일 BitBlt로 깜빡임 없이 출력
                HDC memDC = CreateCompatibleDC(hdc);
                HBITMAP memBmp = CreateCompatibleBitmap(hdc, rw, rh);
                if (memDC && memBmp) {
                    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);
                    BitBlt(memDC, 0, 0, rw, rh, E.snapshotDC, px, py, SRCCOPY);
                    RECT lRc = E.CalcLoupeRect(E.curX, E.curY);
                    RECT inter = {};
                    if (IntersectRect(&inter, &ps.rcPaint, &lRc)) {
                        E.DrawLoupeIntoBuffer();
                        BitBlt(memDC, lRc.left - px, lRc.top - py, LOUPE_W, LOUPE_H, E.loupeDC, 0, 0, SRCCOPY);
                    }
                    BitBlt(hdc, px, py, rw, rh, memDC, 0, 0, SRCCOPY);
                    SelectObject(memDC, oldBmp);
                    DeleteObject(memBmp);
                    DeleteDC(memDC);
                }
                else {
                    if (memBmp) DeleteObject(memBmp);
                    if (memDC) DeleteDC(memDC);
                    BitBlt(hdc, px, py, rw, rh, E.snapshotDC, px, py, SRCCOPY);
                }
            }
        }
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcA(h, msg, wp, lp);
}

inline void StartGlobalEyedropper(float* target) {
    g_GlobalEyedropper.Start(target);
}

// ====================================================================================
// --- 8. Composition View 실시간 성능 HUD 및 Performance & Resources 설정 모달 ---
// ====================================================================================
inline void DrawPerformanceHudOverlay(ImDrawList* draw, ImVec2 previewMin, ImVec2 previewMax) {
    if (!u_show_perf_hud || isRendering || !draw) return;
    float previewW = previewMax.x - previewMin.x;
    float previewH = previewMax.y - previewMin.y;
    if (previewW < 180.0f || previewH < 80.0f) return;

    const StudioThemePalette& T = GetTheme();
    const char* activeScaleLbl = GetPreviewScaleShortLabel(g_ActivePreviewScaleIdx);
    bool isAdaptiveDown = (u_adaptive_res && g_ActivePreviewScaleIdx > u_preview_res_scale);
    const char* glowLbl = GetGlowScaleShortLabel(u_preview_glow_scale);
    int densityPct = (u_preview_particle_density == 1) ? 50 : ((u_preview_particle_density == 2) ? 25 : 100);

    char line1[96], line2[96], line3[96];
    snprintf(line1, sizeof(line1), "%.1f FPS  |  %.1f ms%s",
        g_PerfDisplayFps, g_PerfDisplayFrameMs, g_IdleThrottledNow ? "  [IDLE]" : "");
    snprintf(line2, sizeof(line2), "FBO: %dx%d  |  %s: %s%s",
        current_fbo_w, current_fbo_h,
        Tr("스케일", "Scale"), activeScaleLbl, isAdaptiveDown ? " (Auto)" : "");
    snprintf(line3, sizeof(line3), "CPU: %d/%d %s  |  Glow: %s  |  Pts: %d%%",
        g_AssignedLogicalCores, g_TotalLogicalCores,
        Tr("코어", "Cores"), glowLbl, densityPct);

    ImVec2 s1 = ImGui::CalcTextSize(line1);
    ImVec2 s2 = ImGui::CalcTextSize(line2);
    ImVec2 s3 = ImGui::CalcTextSize(line3);
    float padX = 10.0f, padY = 7.0f, lineGap = 3.0f;
    float hudW = std::max({ s1.x, s2.x, s3.x }) + padX * 2.0f;
    float hudH = s1.y + s2.y + s3.y + lineGap * 2.0f + padY * 2.0f;

    ImVec2 hMax(previewMax.x - 10.0f, previewMin.y + 10.0f + hudH);
    ImVec2 hMin(hMax.x - hudW, previewMin.y + 10.0f);
    if (hMin.x < previewMin.x + 6.0f) {
        hMin.x = previewMin.x + 6.0f;
        hMax.x = std::min(previewMax.x - 6.0f, hMin.x + hudW);
    }

    ImU32 hudBg = T.isLight ? IM_COL32(244, 245, 248, 214) : IM_COL32(20, 22, 27, 206);
    ImU32 hudBorder = T.isLight ? IM_COL32(178, 184, 198, 220) : IM_COL32(62, 68, 82, 220);
    DrawGlassPanelSurface(draw, hMin, hMax, hudBg, hudBorder, 6.0f, T.isLight ? 38 : 16);

    int targetFps = GetTargetFpsFromLimitIdx(u_preview_fps_limit);
    float budgetMs = (targetFps == 30) ? 36.0f : ((targetFps == 120) ? 10.5f : 19.0f);
    // Part A-2: 4단계 성능 스펙트럼 (최적: 파랑 -> 양호: 초록 -> 주의: 노랑/주황 -> 심각: 빨강 · 유휴 절전: 보조 텍스트)
    ImU32 colOptimalBlue = T.isLight ? IM_COL32(28, 118, 232, 255) : IM_COL32(77, 166, 255, 255);
    ImU32 fpsCol = T.textSecondary;
    if (!g_IdleThrottledNow) {
        if (g_PerfDisplayFrameMs <= budgetMs * 1.05f)      fpsCol = colOptimalBlue;
        else if (g_PerfDisplayFrameMs <= budgetMs * 1.35f) fpsCol = T.semPlay;
        else if (g_PerfDisplayFrameMs <= budgetMs * 1.85f) fpsCol = T.semState;
        else                                               fpsCol = T.semStopMute;
    }

    draw->PushClipRect(hMin, hMax, true);
    float tx = hMin.x + padX;
    float ty = hMin.y + padY;
    draw->AddText(ImVec2(tx, ty), fpsCol, line1);
    ty += s1.y + lineGap;
    draw->AddText(ImVec2(tx, ty), T.textPrimary, line2);
    ty += s2.y + lineGap;
    draw->AddText(ImVec2(tx, ty), T.textSecondary, line3);
    draw->PopClipRect();
}

inline void DrawPerformanceSettingsContents(bool inModalPopup) {
    const StudioThemePalette& T = GetTheme();
    float comboW = inModalPopup ? 340.0f : -1.0f;

    ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
        Tr("GPU 프리뷰 품질 및 자원 프로필 (GPU Resource Profile)", "GPU Resource Profile & Preview Quality"));
    ImGui::Separator();

    const char* profileItemsKo[] = {
        "Eco (저전력 / 저 GPU 부하)",
        "Balanced (기본 권장)",
        "Maximum (최고 프리뷰 화질)",
        "Custom (사용자 지정)"
    };
    const char* profileItemsEn[] = {
        "Eco (Low GPU)",
        "Balanced (Default)",
        "Maximum (Full Quality)",
        "Custom"
    };
    const char** profileItems = (u_app_language == 0) ? profileItemsKo : profileItemsEn;
    ImGui::SetNextItemWidth(comboW);
    if (ImGui::Combo(Tr("GPU 프로필##PerfProf", "GPU Profile##PerfProf"), &u_gpu_perf_profile, profileItems, 4)) {
        if (u_gpu_perf_profile < 3) {
            ApplyGpuPerfProfile(u_gpu_perf_profile);
        }
        SaveAppSettings();
    }
    SetHoverHint(Tr("프리뷰 해상도, Glow 다운샘플, 목표 FPS, 유휴 스로틀링을 일괄 적용합니다. 개별 옵션을 변경하면 Custom으로 전환됩니다.",
        "Applies preset combinations for preview resolution, glow downsampling, frame cap, and idle throttling. Editing individual items switches to Custom."));

    ImGui::Spacing();

    const char* resScaleItems[] = { "Full (100%)", "Half (50%)", "Third (33%)", "Quarter (25%)" };
    ImGui::SetNextItemWidth(comboW);
    if (ImGui::Combo(Tr("프리뷰 해상도##PerfResScale", "Preview Resolution##PerfResScale"), &u_preview_res_scale, resScaleItems, IM_ARRAYSIZE(resScaleItems))) {
        g_ActivePreviewScaleIdx = u_preview_res_scale;
        g_AdaptiveRecoverTimer = 0.0f;
        u_gpu_perf_profile = 3;
        SaveAppSettings();
    }
    SetHoverHint(Tr("Composition View 프리뷰 FBO 해상도만 축소합니다. 최종 영상 렌더링에는 영향을 주지 않습니다.",
        "Scales only the Composition View preview FBO. Final video export always renders at 100% full resolution."));

    if (ImGui::Checkbox(Tr("적응형 해상도 (Adaptive Resolution)##PerfAdapt", "Adaptive Resolution (Auto-Scale Under Load)##PerfAdapt"), &u_adaptive_res)) {
        if (!u_adaptive_res) g_ActivePreviewScaleIdx = u_preview_res_scale;
        g_AdaptiveRecoverTimer = 0.0f;
        u_gpu_perf_profile = 3;
        SaveAppSettings();
    }
    SetHoverHint(Tr("재생 또는 슬라이더 조작 중 프레임 시간이 예산(60fps 기준 18ms)을 초과하면 해상도를 자동 축소하고, 정지 후 0.3초 뒤 원래 해상도로 복구합니다.",
        "Automatically steps preview resolution down (Full -> Half -> Quarter) when frame time exceeds budget during playback/dragging, then restores 0.3s after idle."));

    const char* glowScaleItemsKo[] = { "Full (100%)", "Half (50%, 기본 권장)", "Quarter (25%)" };
    const char* glowScaleItemsEn[] = { "Full (100%)", "Half (50%, Recommended)", "Quarter (25%)" };
    ImGui::SetNextItemWidth(comboW);
    if (ImGui::Combo(Tr("Glow 블러 프리뷰 품질##PerfGlow", "Glow Blur Preview##PerfGlow"), &u_preview_glow_scale,
        (u_app_language == 0) ? glowScaleItemsKo : glowScaleItemsEn, 3)) {
        u_gpu_perf_profile = 3;
        SaveAppSettings();
    }
    SetHoverHint(Tr("블러 FBO를 다운샘플링하고 반경을 비례 보정해 시각적 범위를 유지하면서 GPU 픽셀 연산을 4~16배 줄입니다. 최종 렌더링은 항상 100% Full을 사용합니다.",
        "Downsamples blur FBOs while proportionally scaling radius to preserve visual spread with 4x-16x lower GPU pixel cost. Final render always uses 100% Full."));

    const char* densityItems[] = { "100% (All Particles)", "50% (1/2 Stride)", "25% (1/4 Stride)" };
    ImGui::SetNextItemWidth(comboW);
    if (ImGui::Combo(Tr("프리뷰 파티클 밀도##PerfDensity", "Preview Particle Density##PerfDensity"), &u_preview_particle_density, densityItems, IM_ARRAYSIZE(densityItems))) {
        u_gpu_perf_profile = 3;
        SaveAppSettings();
    }
    SetHoverHint(Tr("프리뷰 시 파티클 연산/렌더링 밀도를 낮춰 프레임 드랍을 방지합니다. 최종 렌더링 시 항상 100% 모두 출력합니다.",
        "Reduces particle compute/draw density during preview to prevent frame drops. Final render always draws 100% of particles."));

    ImGui::TextColored(ColU32ToVec4(T.semPlay), "%s",
        Tr("* 최종 영상 렌더링(MP4 / MOV / WebM)은 항상 100% 원본 해상도·Full Glow·100% 밀도로 출력됩니다.",
           "* Final video export (MP4 / MOV / WebM) always renders at 100% full resolution, Full Glow, and 100% particle density."));

    ImGui::Spacing();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
        Tr("프레임 페이싱 및 절전 스로틀링 (Frame Pacing & Power)", "Frame Pacing & Idle Throttling"));
    ImGui::Separator();

    const char* fpsLimitItems[] = { "30 FPS", "60 FPS", "120 FPS", "Unlimited" };
    ImGui::SetNextItemWidth(comboW);
    if (ImGui::Combo(Tr("프리뷰 프레임 제한##PerfFpsCap", "Preview Frame Rate Limit##PerfFpsCap"), &u_preview_fps_limit, fpsLimitItems, IM_ARRAYSIZE(fpsLimitItems))) {
        u_gpu_perf_profile = 3;
        SaveAppSettings();
    }
    SetHoverHint(Tr("정밀 steady_clock 프레임 페이싱으로 GPU 사용률을 안정적으로 제한합니다.",
        "Limits preview frame rate with steady_clock precision pacing to keep GPU utilization stable."));

    if (ImGui::Checkbox(Tr("수직 동기화 (VSync / glfwSwapInterval)##PerfVsync", "VSync (glfwSwapInterval)##PerfVsync"), &u_vsync_enabled)) {
        ApplyVsyncSetting();
        SaveAppSettings();
    }
    SetHoverHint(Tr("모니터 주사율에 맞춰 화면 찢어짐을 방지합니다. 120 FPS 이상 테스트 시 해제할 수 있습니다.",
        "Synchronizes frame swap with monitor refresh rate to prevent tearing. Disable to test uncapped or 120 FPS pacing."));

    if (ImGui::Checkbox(Tr("유휴 / 백그라운드 절전 스로틀링 (20 FPS)##PerfIdle", "Idle & Unfocused Throttling (20 FPS)##PerfIdle"), &u_idle_throttle)) {
        u_gpu_perf_profile = 3;
        SaveAppSettings();
    }
    SetHoverHint(Tr("일시정지 유휴 상태이거나 창이 비활성화되었을 때 프리뷰 갱신을 20 FPS로 자동 낮춥니다(렌더링 중 제외).",
        "Automatically lowers preview refresh to 20 FPS when paused and idle or when window loses focus (never throttled during render)."));

    if (ImGui::Checkbox(Tr("Composition 실시간 성능 HUD 표시##PerfHudChk", "Show Real-Time Performance HUD##PerfHudChk"), &u_show_perf_hud)) {
        SaveAppSettings();
    }

    ImGui::Spacing();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
        Tr("CPU 자원 활용률 제어 (CPU Resource Management)", "CPU Resource Management"));
    ImGui::Separator();

    const char* cpuLimitItems[] = { "25%", "50%", "75%", "100%" };
    ImGui::SetNextItemWidth(comboW);
    if (ImGui::Combo(Tr("CPU 코어 활용 제한##PerfCpuLim", "CPU Core Utilization Limit##PerfCpuLim"), &u_cpu_core_limit_idx, cpuLimitItems, IM_ARRAYSIZE(cpuLimitItems))) {
        ApplyCpuResourceSettings();
        SaveAppSettings();
    }
    SetHoverHint(Tr("프로세스 CPU 어피니티 마스크를 적용합니다. 실시간 오디오 안정성을 위해 최소 2개 논리 코어는 항상 유지됩니다.",
        "Applies Windows process affinity mask proportional to logical cores. At least 2 logical cores are always kept for real-time audio stability."));

    ImGui::TextColored(ColU32ToVec4(T.textSecondary),
        Tr("현재 할당된 논리 코어: %d / %d 개 (오디오 보호 최소 2코어 유지)",
           "Active Logical Cores Assigned: %d / %d (min 2 reserved for real-time audio)"),
        g_AssignedLogicalCores, g_TotalLogicalCores);

    const char* prioItems[] = { "Below Normal", "Normal", "Above Normal" };
    ImGui::SetNextItemWidth(comboW);
    if (ImGui::Combo(Tr("프로세스 우선순위##PerfPrio", "Process Priority##PerfPrio"), &u_process_priority_idx, prioItems, IM_ARRAYSIZE(prioItems))) {
        ApplyCpuResourceSettings();
        SaveAppSettings();
    }
    SetHoverHint(Tr("Windows 프로세스 스케줄링 우선순위(SetPriorityClass)를 설정합니다.",
        "Sets Windows process scheduling priority class (SetPriorityClass)."));

    ImGui::Spacing();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
        Tr("고급 파라미터 입력 (Advanced Mode)", "Advanced Parameter Limits"));
    ImGui::Separator();
    bool advChk = u_advanced_mode;
    if (ImGui::Checkbox(Tr("고급 모드 (파라미터 입력 제한 해제)##PerfAdvMode", "Advanced Mode (Unlock Parameter Limits)##PerfAdvMode"), &advChk)) {
        if (advChk && !u_advanced_mode) {
            g_ShowAdvancedModeConfirmModal = true;
        }
        else if (!advChk && u_advanced_mode) {
            u_advanced_mode = false;
            SaveAppSettings();
        }
    }
    SetHoverHint(Tr("기본값 OFF: Ctrl+클릭 직접 입력 시 모든 파라미터가 안전 최솟값/최댓값 범위로 자동 보정됩니다. ON 시 범위 제한이 해제됩니다(첫 활성화 시 경고창 표시).",
        "Default OFF: Ctrl+Click direct inputs auto-clamp safely to [min, max]. Enabling unlocks out-of-range numeric entry (shows a confirmation warning first)."));

    ImGui::Spacing();
    if (DrawStudioButton(Tr("Balanced 기본값 복원##PerfReset", "Reset Balanced##PerfReset"), false, ImVec2(155, 28), BTN_STATE)) {
        ApplyGpuPerfProfile(1);
        u_vsync_enabled = true;
        u_cpu_core_limit_idx = 3;
        u_process_priority_idx = 1;
        ApplyVsyncSetting();
        ApplyCpuResourceSettings();
        SaveAppSettings();
    }
    if (inModalPopup) {
        ImGui::SameLine(0, 10.0f);
        if (DrawStudioButton(Tr("닫기##PerfClose", "Close##PerfClose"), false, ImVec2(110, 28), BTN_ACTION) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup();
        }
    }
}

inline void DrawPerformanceSettingsModal() {
    if (show_perf_settings_modal) {
        ImGui::OpenPopup("Performance & Resources");
        show_perf_settings_modal = false;
    }
    if (!ImGui::BeginPopupModal("Performance & Resources", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    DrawPerformanceSettingsContents(true);
    ImGui::EndPopup();
}

// ====================================================================================
// --- 9. Inspector Base Form (3D 지오메트리 / .OBJ) & 3D Camera / Depth of Field ---
// ====================================================================================
inline void DrawInspectorBaseFormSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("베이스 폼 (Base Form 3D Geometry / .OBJ)###BaseFormHeader",
                               "Base Form (3D Geometry / .OBJ)###BaseFormHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    const char* formNamesKo[] = {
        "Box Grid (3D/2D 격자)",
        "Box Strings (스트링 / 리본)",
        "Sphere (3D 구체 분포)",
        "3D OBJ Model (.obj 정점)"
    };
    const char* formNamesEn[] = {
        "Box Grid (3D/2D Lattice)",
        "Box Strings (Continuous Strands)",
        "Sphere (3D Spherical Volume)",
        "3D OBJ Model (.obj Vertices)"
    };
    const char** formNames = (u_app_language == 0) ? formNamesKo : formNamesEn;

    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("##BaseFormCombo", &u_base_form_type, formNames, 4)) {
        RebuildParticleBuffer();
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("파티클 기본 3D 지오메트리 형태를 선택합니다 (모든 형태에 프랙탈 노이즈·스피어 변위·3D 카메라·DOF·5모드 Glow 동일 적용).",
        "Choose the base 3D particle geometry form (Fractal Noise, Sphere Displacement, 3D Camera, DOF, and 5-Mode Glow apply uniformly to all forms)."));

    ImGui::TextColored(ColU32ToVec4(T.textSecondary),
        Tr("활성 파티클 수: %d / %d (안전 상한)", "Active Particles: %d / %d (Safe Cap)"),
        total_particles, MAX_TOTAL_PARTICLES);
    ImGui::Spacing();

    if (u_base_form_type == FORM_BOX_GRID || u_base_form_type == FORM_BOX_STRINGS) {
        SliderFloatAuto("Form Size X", &u_form_size_x, 50.0f, 1200.0f, 400.0f, "%.1f",
            Tr("베이스 폼 X축 크기 (우클릭 오토메이션 / Alt+클릭 리셋)", "Base Form X span (Right-click Automation / Alt+Click Reset)."));
        SliderFloatAuto("Form Size Y", &u_form_size_y, 50.0f, 1200.0f, 400.0f, "%.1f",
            Tr("베이스 폼 Y축 크기 (우클릭 오토메이션 / Alt+클릭 리셋)", "Base Form Y span (Right-click Automation / Alt+Click Reset)."));
        SliderFloatAuto("Form Size Z", &u_form_size_z, 0.0f, 1200.0f, 200.0f, "%.1f",
            Tr("베이스 폼 Z축 깊이 (우클릭 오토메이션 / Alt+클릭 리셋)", "Base Form Z depth (Right-click Automation / Alt+Click Reset)."));

        ImGui::Separator();
        bool gridDimChanged = false;
        if (ImGui::SliderInt(Tr("분할 X (Particles X)##FormPx", "Particles X##FormPx"), &u_form_particles_x, 1, 500, "%d", GetParamSliderFlags())) {
            u_form_particles_x = u_advanced_mode ? std::max(1, u_form_particles_x) : std::clamp(u_form_particles_x, 1, 500);
            gridDimChanged = true;
        }
        DrawGlossySliderGrabInt(Tr("분할 X (Particles X)##FormPx", "Particles X##FormPx"), u_form_particles_x, 1, 500, "%d");
        if (HandleAltClickResetInt(&u_form_particles_x, 100)) gridDimChanged = true;
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

        if (ImGui::SliderInt(Tr("분할 Y (Particles Y)##FormPy", "Particles Y##FormPy"), &u_form_particles_y, 1, 500, "%d", GetParamSliderFlags())) {
            u_form_particles_y = u_advanced_mode ? std::max(1, u_form_particles_y) : std::clamp(u_form_particles_y, 1, 500);
            gridDimChanged = true;
        }
        DrawGlossySliderGrabInt(Tr("분할 Y (Particles Y)##FormPy", "Particles Y##FormPy"), u_form_particles_y, 1, 500, "%d");
        if (HandleAltClickResetInt(&u_form_particles_y, 100)) gridDimChanged = true;
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

        if (ImGui::SliderInt(Tr("분할 Z (Particles Z)##FormPz", "Particles Z##FormPz"), &u_form_particles_z, 1, 120, "%d", GetParamSliderFlags())) {
            u_form_particles_z = u_advanced_mode ? std::max(1, u_form_particles_z) : std::clamp(u_form_particles_z, 1, 120);
            gridDimChanged = true;
        }
        DrawGlossySliderGrabInt(Tr("분할 Z (Particles Z)##FormPz", "Particles Z##FormPz"), u_form_particles_z, 1, 120, "%d");
        if (HandleAltClickResetInt(&u_form_particles_z, 3)) gridDimChanged = true;
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

        if (gridDimChanged) {
            RebuildParticleBuffer();
        }
        if (u_form_particles_x * u_form_particles_y * u_form_particles_z > MAX_TOTAL_PARTICLES) {
            ImGui::TextColored(ColU32ToVec4(T.semState),
                Tr("* 안전 상한 적용 중: %dx%dx%d (%d)", "* Clamped to Safe Grid: %dx%dx%d (%d)"),
                g_SafeGridX, g_SafeGridY, g_SafeGridZ, total_particles);
        }

        if (u_base_form_type == FORM_BOX_STRINGS) {
            ImGui::Separator();
            const char* axisItemsKo[] = { "X축 연속 스트링 (Horizontal)", "Z축 연속 스트링 (Depth)" };
            const char* axisItemsEn[] = { "X-Axis Strings (Horizontal)", "Z-Axis Strings (Depth)" };
            if (ImGui::Combo(Tr("스트링 방향##StrAxis", "String Axis##StrAxis"), &u_form_strings_axis,
                (u_app_language == 0) ? axisItemsKo : axisItemsEn, 2)) {
                RecordUndoHistoryIfChanged();
            }
            SliderFloatAuto("Strings Density", &u_form_strings_density, 1.0f, 16.0f, 4.0f, "%.1f",
                Tr("스트링 가닥 밀도 (높을수록 스트링 가닥 수가 많아져 촘촘해지고, 낮을수록 성기게 배치됨)",
                   "String strand density (higher = more densely packed strands, lower = sparser strands)."));
            ImGui::Spacing();
            ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("스트링 끝단 감쇠 (String Taper)", "String Endpoint Taper"));
            SliderFloatAuto("String Taper Size", &u_string_taper_size, 0.0f, 1.0f, 0.0f, "%.2f",
                Tr("스트링 양 끝단(u=0, u=1)으로 갈수록 파티클 크기가 부드럽게 가늘어지는 강도.",
                   "Tapers particle size smoothly toward both ends of each Box String (0 = off, 1 = full pinch)."));
            SliderFloatAuto("String Taper Opacity", &u_string_taper_opacity, 0.0f, 1.0f, 0.0f, "%.2f",
                Tr("스트링 양 끝단으로 갈수록 투명도가 부드럽게 페이드아웃되는 강도.",
                   "Fades particle opacity smoothly toward both ends of each Box String."));
            SliderFloatAuto("String Taper Curve", &u_string_taper_curve, 0.5f, 4.0f, 1.5f, "%.2f",
                Tr("끝단 감쇠 곡선 기울기 (낮을수록 완만, 높을수록 끝단이 날카롭게 좁아짐).",
                   "Exponent controlling the endpoint taper falloff curve (0.5 = broad, 4.0 = sharp)."));
        }
    }
    else if (u_base_form_type == FORM_SPHERE) {
        SliderFloatAuto("Form Sphere Radius", &u_form_sphere_radius, 20.0f, 800.0f, 220.0f, "%.1f",
            Tr("3D 구체 기본 반지름 (우클릭 오토메이션 / Alt+클릭 리셋)", "Base 3D sphere radius (Right-click Automation / Alt+Click Reset)."));
        SliderFloatAuto("Sphere Hollow", &u_form_sphere_hollow, 0.0f, 1.0f, 1.0f, "%.2f",
            Tr("0.0 = 속이 찬 3D 구체 볼륨 ~ 1.0 = 표면 껍질 분포", "0.0 = filled volumetric sphere ~ 1.0 = hollow surface shell."));

        ImGui::Separator();
        bool spDimChanged = false;
        if (ImGui::SliderInt(Tr("구체 분할 X##SphPx", "Sphere Count X##SphPx"), &u_form_particles_x, 10, 500, "%d", GetParamSliderFlags())) {
            u_form_particles_x = u_advanced_mode ? std::max(1, u_form_particles_x) : std::clamp(u_form_particles_x, 10, 500);
            spDimChanged = true;
        }
        DrawGlossySliderGrabInt(Tr("구체 분할 X##SphPx", "Sphere Count X##SphPx"), u_form_particles_x, 10, 500, "%d");
        if (HandleAltClickResetInt(&u_form_particles_x, 300)) spDimChanged = true;
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

        if (ImGui::SliderInt(Tr("구체 분할 Y##SphPy", "Sphere Count Y##SphPy"), &u_form_particles_y, 10, 500, "%d", GetParamSliderFlags())) {
            u_form_particles_y = u_advanced_mode ? std::max(1, u_form_particles_y) : std::clamp(u_form_particles_y, 10, 500);
            spDimChanged = true;
        }
        DrawGlossySliderGrabInt(Tr("구체 분할 Y##SphPy", "Sphere Count Y##SphPy"), u_form_particles_y, 10, 500, "%d");
        if (HandleAltClickResetInt(&u_form_particles_y, 300)) spDimChanged = true;
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

        if (spDimChanged) {
            RebuildParticleBuffer();
        }
    }
    else if (u_base_form_type == FORM_OBJ_MODEL) {
        if (DrawStudioButton(Tr(".OBJ 모델 불러오기...##LoadObjBtn", "Load .OBJ Model...##LoadObjBtn"), false, ImVec2(175.0f, 26.0f), BTN_ACTION,
            Tr("Wavefront .obj 3D 모델 파일을 불러와 정점·모서리·표면 좌표를 파티클 초기 위치로 사용합니다 (번호 시퀀스 및 드래그 앤 드롭 지원).",
               "Load a Wavefront .obj 3D model and distribute particles over its vertices, edges, or faces (supports numbered sequences & drag-and-drop)."), !isDialogOpen)) {
            RequestOpenFileAsync(10, "Wavefront OBJ Model (*.obj)\0*.obj\0All Files (*.*)\0*.*\0");
        }
        ImGui::Spacing();
        if (g_ObjVertexCount > 0 && !u_obj_file_path.empty()) {
            std::string shortObj = GetShortFileName(u_obj_file_path);
            char objBuf[256];
            snprintf(objBuf, sizeof(objBuf), "%s %s (%d pts)",
                Tr("로드된 모델:", "Loaded Model:"), shortObj.c_str(), g_ObjVertexCount);
            DrawClippedTextWithTooltip(T.semPlay, objBuf, u_obj_file_path.c_str());
        }
        else {
            DrawWrappedHintText(T.semState,
                Tr("* .obj 파일을 불러오거나 창에 드래그 앤 드롭하세요 (미로드 시 격자 폴백).",
                   "* Load an .obj file or drag-and-drop it onto the window (falls back to Box Grid until loaded)."));
        }

        const char* objDistKo[] = {
            "0: 정점만 (Vertices Only)",
            "1: 모서리 균등 (Edges Uniform)",
            "2: 표면 면적 균등 (Surface / Faces)"
        };
        const char* objDistEn[] = {
            "0: Vertices Only",
            "1: Edges (Uniform)",
            "2: Surface / Faces (Area-Weighted)"
        };
        if (ImGui::Combo(Tr("분포 모드##ObjSampleMode", "Distribution##ObjSampleMode"), &u_obj_sample_mode,
            (u_app_language == 0) ? objDistKo : objDistEn, 3)) {
            if (!u_obj_file_path.empty()) LoadObjModelFromPath(u_obj_file_path, false);
            RecordUndoHistoryIfChanged();
        }
        SetHoverHint(Tr("Vertices: 원본 정점 위치 · Edges: 메쉬 모서리 길이 균등(와이어프레임) · Surface: 삼각형 면적 가중 무게중심 표면 균등 분포.",
            "Vertices: raw mesh vertices; Edges: length-weighted wireframe edges; Surface: area-weighted barycentric uniform face sampling."));

        if (u_obj_sample_mode != OBJ_SAMPLE_VERTICES) {
            if (ImGui::SliderInt(Tr("목표 파티클 수##ObjSurfCnt", "Target Particles##ObjSurfCnt"), &u_obj_surface_count, 1000, MAX_TOTAL_PARTICLES, "%d", GetParamSliderFlags())) {
                u_obj_surface_count = std::clamp(u_obj_surface_count, 1000, MAX_TOTAL_PARTICLES);
            }
            DrawGlossySliderGrabInt(Tr("목표 파티클 수##ObjSurfCnt", "Target Particles##ObjSurfCnt"), u_obj_surface_count, 1000, MAX_TOTAL_PARTICLES, "%d");
            if (HandleAltClickResetInt(&u_obj_surface_count, 30000)) {
                if (!u_obj_file_path.empty()) LoadObjModelFromPath(u_obj_file_path, false);
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                if (!u_obj_file_path.empty()) LoadObjModelFromPath(u_obj_file_path, false);
                RecordUndoHistoryIfChanged();
            }
        }

        ImGui::Separator();
        if (ImGui::Checkbox(Tr(".OBJ 시퀀스 애니메이션 사용 (Load as .OBJ Sequence)##ObjSeqEn", "Load as .OBJ Sequence##ObjSeqEn"), &u_obj_sequence_enabled)) {
            if (!u_obj_file_path.empty()) LoadObjModelFromPath(u_obj_file_path, false);
            RecordUndoHistoryIfChanged();
        }
        SetHoverHint(Tr("번호가 붙은 .obj 파일(예: mesh_0001.obj, mesh_0002.obj...)을 자동 탐색해 타임라인 시간에 맞춰 3D 메쉬를 실시간 전환합니다.",
            "Auto-detects sibling numbered .obj files (e.g. mesh_0001.obj, mesh_0002.obj...) and animates mesh frames along the timeline."));
        if (u_obj_sequence_enabled) {
            SliderFloatAuto("OBJ Sequence FPS", &u_obj_sequence_fps, 1.0f, 60.0f, 24.0f, "%.1f fps",
                Tr(".OBJ 시퀀스 재생 프레임레이트.", "Playback frame rate for the .OBJ mesh sequence."));
            if (ImGui::Checkbox(Tr("시퀀스 반복 (Loop Sequence)##ObjSeqLoop", "Loop Sequence##ObjSeqLoop"), &u_obj_sequence_loop)) {
                RecordUndoHistoryIfChanged();
            }
            if (g_ObjSequenceCount > 1) {
                ImGui::TextColored(ColU32ToVec4(T.accent), Tr("시퀀스 프레임: %d / %d", "Sequence Frame: %d / %d"),
                    g_ObjSequenceCurFrame + 1, g_ObjSequenceCount);
            }
            else if (!u_obj_file_path.empty()) {
                DrawWrappedHintText(T.textSecondary,
                    Tr("* 동일 폴더에 연속 번호 .obj 파일이 1개만 감지되었습니다.",
                       "* Only 1 numbered .obj frame detected in this folder."));
            }
        }

        SliderFloatAuto("OBJ Model Scale", &u_obj_scale, 20.0f, 1500.0f, 260.0f, "%.1f",
            Tr("정규화된 3D .obj 모델의 공간 크기 배율 (우클릭 오토메이션 / Alt+클릭 리셋)", "Scale multiplier for the normalized 3D .obj model."));

        ImGui::Separator();
        if (ImGui::Checkbox(Tr("고체 메쉬 베이스 (Solid Mesh Base · Pre-Disperse)##ObjSolidBase", "Solid Mesh Base (Pre-Disperse)##ObjSolidBase"), &u_obj_solid_base_enabled)) {
            RecordUndoHistoryIfChanged();
        }
        SetHoverHint(Tr("Disperse가 0일 때는 빈틈없는 완전한 고체(Solid) 3D 모델로 렌더링하고, Disperse나 Slot B 그라데이션 맵이 커지면 노이즈 디졸브와 함께 고밀도 가루 파티클로 자연스럽게 분해됩니다.",
            "Renders a gapless solid 3D mesh at Disperse = 0 and crossfades via 3D dissolve into high-density dispersing particles as Disperse or a Layer Map rises."));
        if (u_obj_solid_base_enabled) {
            SliderFloatAuto("OBJ Solid Dissolve Threshold", &u_obj_solid_dissolve_thresh, 0.01f, 1.0f, 0.12f, "%.2f",
                Tr("고체 메쉬가 가루 입자로 완전히 분해되는 분산 임계 구간 (낮을수록 빠르게 분해, 높을수록 완만한 전환).",
                   "Dissolve transition threshold from solid mesh into dispersing particles (lower = faster breakup, higher = gradual crossfade)."));
        }
    }
    EndInspectorDepthSection(sec);
}

inline void DrawInspectorParticleSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("파티클 (Particle Type · 크기 · 색상 & 투명도)###ParticleTypeHeader",
                               "Particle (Type, Size, Color & Opacity)###ParticleTypeHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    const char* typeNamesKo[] = {
        "Sphere (기본 원형 구체)",
        "Glow Sphere (발광 광원 구체)",
        "Star (별빛 플레어)",
        "Cloudlet (연기 / 구름 입자)",
        "Polygon (다각형 보케)",
        "Custom Sprite (사용자 PNG/JPG)",
        "3D Textured Polygon (3D 회전 입체 카드)"
    };
    const char* typeNamesEn[] = {
        "Sphere (Smooth Orb)",
        "Glow Sphere (Luminous Halo)",
        "Star (4-Point Flare)",
        "Cloudlet (Soft Noise Smoke)",
        "Polygon (Faceted Bokeh)",
        "Custom Sprite (External PNG/JPG)",
        "3D Textured Polygon (Instanced 3D Quad)"
    };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("##ParticleTypeCombo", &u_particle_type, (u_app_language == 0) ? typeNamesKo : typeNamesEn, 7)) {
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("파티클 렌더링 형태를 선택합니다 (3D Textured Polygon은 실제 3축 회전과 3D 법선 라이팅을 지원합니다).",
        "Select particle rendering shape (3D Textured Polygon uses Instanced 3D Quads with true 3-axis rotation and 3D normal lighting)."));

    if (u_particle_type == PARTICLE_CUSTOM_SPRITE || u_particle_type == PARTICLE_TEXTURED_POLYGON_3D) {
        ImGui::Spacing();
        if (DrawStudioButton(Tr("스프라이트/비디오 불러오기...##LoadSpriteBtn", "Load Sprite / Video...##LoadSpriteBtn"), false, ImVec2(204.0f, 26.0f), BTN_ACTION,
            Tr("외부 PNG/JPG 이미지, 스프라이트 시트, 또는 MP4/MOV/WEBM/AVI 동영상을 파티클 텍스처로 불러옵니다.",
               "Load an external PNG/JPG image, sprite sheet, or MP4/MOV/WEBM/AVI video as an animated particle texture."), !isDialogOpen)) {
            RequestOpenFileAsync(12, "Image or Video\0*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.mp4;*.mov;*.webm;*.avi;*.mkv\0All Files (*.*)\0*.*\0");
        }
        SameLineIfFits(120.0f, 8.0f);
        if (!u_sprite_file_path.empty() && (customSpriteTexture != 0 || u_sprite_is_video)) {
            std::string shortSpr = GetShortFileName(u_sprite_file_path);
            char sprBuf[256];
            snprintf(sprBuf, sizeof(sprBuf), "%s%s (%dx%d)",
                u_sprite_is_video ? "[VIDEO] " : "", shortSpr.c_str(), customSpriteTexW, customSpriteTexH);
            DrawClippedTextWithTooltip(T.semPlay, sprBuf, u_sprite_file_path.c_str());
        }
        else {
            DrawClippedTextWithTooltip(T.semState,
                (u_particle_type == PARTICLE_TEXTURED_POLYGON_3D)
                    ? Tr("미로드 (절차적 3D 카드)", "Not loaded (Procedural 3D Card)")
                    : Tr("미로드 (Sphere 폴백)", "Not loaded (Sphere fallback)"));
        }

        if (!u_sprite_is_video) {
            ImGui::Spacing();
            ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
                Tr("애니메이션 스프라이트 시트 (Sprite Sheet Grid)", "Animated Sprite Sheet Grid"));
            if (ImGui::SliderInt(Tr("시트 가로 칸 (Cols)##SprCols", "Sheet Cols##SprCols"), &u_sprite_grid_cols, 1, 16, "%d", GetParamSliderFlags())) {
                u_sprite_grid_cols = std::clamp(u_sprite_grid_cols, 1, 16);
            }
            DrawGlossySliderGrabInt(Tr("시트 가로 칸 (Cols)##SprCols", "Sheet Cols##SprCols"), u_sprite_grid_cols, 1, 16, "%d");
            HandleAltClickResetInt(&u_sprite_grid_cols, 1);
            if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

            if (ImGui::SliderInt(Tr("시트 세로 칸 (Rows)##SprRows", "Sheet Rows##SprRows"), &u_sprite_grid_rows, 1, 16, "%d", GetParamSliderFlags())) {
                u_sprite_grid_rows = std::clamp(u_sprite_grid_rows, 1, 16);
            }
            DrawGlossySliderGrabInt(Tr("시트 세로 칸 (Rows)##SprRows", "Sheet Rows##SprRows"), u_sprite_grid_rows, 1, 16, "%d");
            HandleAltClickResetInt(&u_sprite_grid_rows, 1);
            if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

            if (u_sprite_grid_cols * u_sprite_grid_rows > 1) {
                SliderFloatAuto("Sprite Anim FPS", &u_sprite_anim_fps, 1.0f, 60.0f, 24.0f, "%.1f fps",
                    Tr("스프라이트 시트 셀 전환 속도 (FPS).", "Sprite sheet frame rate (FPS)."));
                const char* sprTimeKo[] = {
                    "Loop (반복 재생)",
                    "Play Once (1회 재생)",
                    "Random Still Frame (파티클별 무작위 정지)",
                    "Random Loop Offset (파티클별 무작위 루프 시작)"
                };
                const char* sprTimeEn[] = {
                    "Loop",
                    "Play Once",
                    "Random Still Frame",
                    "Random Loop Offset"
                };
                if (ImGui::Combo(Tr("시트 재생 모드##SprTimeMd", "Sheet Time Mode##SprTimeMd"), &u_sprite_time_mode,
                    (u_app_language == 0) ? sprTimeKo : sprTimeEn, 4)) {
                    RecordUndoHistoryIfChanged();
                }
            }
        }
    }

    ImGui::Spacing();
    SliderFloatAuto("Particle Size", &u_pt_size, 0.5f, 40.0f, 2.0f, "%.2f px",
        Tr("파티클 기본 크기 (Star/Cloudlet/Polygon/Sprite/3D 카드에는 4~20px 이상 권장, 우클릭 오토메이션 / Alt+클릭 리셋).",
           "Base particle diameter (4-20+ px recommended for Star, Cloudlet, Polygon, Sprite, and 3D Textured Polygon)."));
    if (u_particle_type != PARTICLE_TEXTURED_POLYGON_3D) {
        SliderFloatAuto("Core Sharpness", &u_core_ratio, 0.01f, 1.0f, 0.5f, "%.2f",
            Tr("입자 중심 코어의 선명도 비율 (높을수록 중심부가 또렷하고 단단해짐).",
               "Core sharpness ratio of each particle (higher = crisper, denser bright center)."));
    }
    SliderFloatAuto("Particle Feather", &u_particle_feather, 0.0f, 1.0f, 0.5f, "%.2f",
        Tr("입자 외곽 부드러움 (0.0 = 선명한 경계 ~ 1.0 = 부드러운 페더 감쇠).",
           "Particle edge softness (0.0 = crisp edge to 1.0 = soft feathered falloff)."));
    SliderFloatAuto("Size Random", &u_particle_size_random, 0.0f, 1.0f, 0.0f, "%.2f",
        Tr("입자별 크기 무작위 편차 (0.0 = 균일 ~ 1.0 = 최대 편차).",
           "Per-particle random size variation (0.0 = uniform to 1.0 = maximum variation)."));
    SliderFloatAuto("Opacity Random", &u_particle_opacity_random, 0.0f, 1.0f, 0.0f, "%.2f",
        Tr("입자별 투명도 무작위 편차 (0.0 = 균일 ~ 1.0 = 최대 편차).",
           "Per-particle random opacity variation (0.0 = uniform to 1.0 = maximum variation)."));

    if (u_particle_type == PARTICLE_TEXTURED_POLYGON_3D) {
        ImGui::Separator();
        ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
            Tr("3D 입체 폴리곤 회전 & 양면 라이팅 (3D Polygon Rotation)", "3D Polygon Rotation & Lighting"));
        if (ImGui::Checkbox(Tr("카메라 정면 지향 (Orient to Camera)##PolyOrientCam", "Orient to Camera##PolyOrientCam"), &u_polygon_orient_to_camera)) {
            RecordUndoHistoryIfChanged();
        }
        SetHoverHint(Tr("켜면 카드가 항상 카메라를 정면으로 향합니다(Z 회전 유지). 끄면 완전한 3D 월드 X/Y/Z 회전이 적용됩니다.",
            "When ON, cards billboard toward the camera (keeping Z spin). When OFF, full 3D world X/Y/Z rotation is applied."));
        if (ImGui::Checkbox(Tr("양면 3D 조명 반응 (Double-Sided Lighting)##PolyDblLit", "Double-Sided 3D Lighting##PolyDblLit"), &u_polygon_double_sided_lighting)) {
            RecordUndoHistoryIfChanged();
        }
        SetHoverHint(Tr("켜면 폴리곤 뒷면도 법선을 반전해 3D 조명과 스펙큘러 반사에 반응합니다.",
            "When ON, polygon backfaces flip their normal to catch 3D lights and specular glints cleanly."));

        SliderFloatAuto("3D Rot X", &u_pt_rot_x, -360.0f, 360.0f, 0.0f, "%.1f deg", Tr("입자 X축 기본 3D 회전각.", "Base 3D X-axis rotation."));
        SliderFloatAuto("3D Rot Y", &u_pt_rot_y, -360.0f, 360.0f, 0.0f, "%.1f deg", Tr("입자 Y축 기본 3D 회전각.", "Base 3D Y-axis rotation."));
        SliderFloatAuto("3D Rot Z", &u_pt_rot_z, -360.0f, 360.0f, 0.0f, "%.1f deg", Tr("입자 Z축 기본 3D 회전각.", "Base 3D Z-axis rotation."));
        SliderFloatAuto("3D Rot Rand X", &u_pt_rot_random_x, 0.0f, 1.0f, 0.0f, "%.2f", Tr("입자별 X축 무작위 회전 편차.", "Per-particle random X rotation spread."));
        SliderFloatAuto("3D Rot Rand Y", &u_pt_rot_random_y, 0.0f, 1.0f, 0.0f, "%.2f", Tr("입자별 Y축 무작위 회전 편차.", "Per-particle random Y rotation spread."));
        SliderFloatAuto("3D Rot Rand Z", &u_pt_rot_random_z, 0.0f, 1.0f, 0.0f, "%.2f", Tr("입자별 Z축 무작위 회전 편차.", "Per-particle random Z rotation spread."));
        SliderFloatAuto("3D Rot Speed X", &u_pt_rot_speed_x, -360.0f, 360.0f, 0.0f, "%.1f deg/s", Tr("시간에 따른 X축 연속 자전 속도 (deg/sec).", "Continuous X-axis spin speed (deg/sec)."));
        SliderFloatAuto("3D Rot Speed Y", &u_pt_rot_speed_y, -360.0f, 360.0f, 0.0f, "%.1f deg/s", Tr("시간에 따른 Y축 연속 자전 속도 (deg/sec).", "Continuous Y-axis spin speed (deg/sec)."));
        SliderFloatAuto("3D Rot Speed Z", &u_pt_rot_speed_z, -360.0f, 360.0f, 0.0f, "%.1f deg/s", Tr("시간에 따른 Z축 연속 자전 속도 (deg/sec).", "Continuous Z-axis spin speed (deg/sec)."));
    }
    else {
        SliderFloatAuto("Particle Rotation", &u_particle_rotation, -360.0f, 360.0f, 0.0f, "%.1f deg",
            Tr("Star / Polygon / Custom Sprite / Cloudlet 입자의 기본 회전각 (-360 ~ 360 deg).",
               "Base rotation angle for Star, Polygon, Custom Sprite, and Cloudlet particles (-360 to 360 deg)."));
        SliderFloatAuto("Rotation Random", &u_particle_rot_random, 0.0f, 1.0f, 0.0f, "%.2f",
            Tr("입자별 무작위 회전 편차 (0.0 = 고정 ~ 1.0 = 360도 무작위 회전).",
               "Per-particle random rotation spread (0.0 = locked to 1.0 = full 360 deg random rotation)."));
    }

    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("파티클 색상 & 오토메이션 HSVA (Color & Opacity)", "Particle Color & Automatable HSVA"));
    if (ImGui::ColorEdit4("Particle Color", u_color, ImGuiColorEditFlags_DisplayHSV | ImGuiColorEditFlags_AlphaBar)) {
        SyncRGBToHSVA();
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
    ImGui::SameLine();
    if (DrawStudioButton("Pick##Pt", false, ImVec2(48, 22), BTN_ACTION,
        Tr("글로벌 화면 스포이드: 바탕화면·브라우저·외부 창 어디서나 색상을 추출합니다 (좌클릭 추출 / 우클릭·ESC 취소).",
           "Global Screen Eyedropper: Pick colors from anywhere on your screen including external apps (Left-Click pick / Right-Click or ESC cancel)."))) {
        StartGlobalEyedropper(u_color);
    }

    bool hsv_changed = false;
    if (SliderFloatAuto("Color Hue (H)", &u_pt_hue, 0.0f, 360.0f, 92.0f, "%.1f deg", "Automatable Particle Hue (0 to 360 deg). Drag Audio Modulator pill or Right-click to Link Modulator.")) hsv_changed = true;
    if (SliderFloatAuto("Color Saturation (S)", &u_pt_sat, 0.0f, 100.0f, 85.0f, "%.1f%%", "Automatable Particle Saturation (0% to 100%). Drag Audio Modulator pill or Right-click to Link Modulator.")) hsv_changed = true;
    if (SliderFloatAuto("Color Brightness (V)", &u_pt_val, 0.0f, 100.0f, 100.0f, "%.1f%%", "Automatable Particle Brightness/Value (0% to 100%). Drag Audio Modulator pill or Right-click to Link Modulator.")) hsv_changed = true;
    if (SliderFloatAuto("Color Alpha (A)", &u_pt_alpha, 0.0f, 100.0f, 100.0f, "%.1f%%", "Automatable Particle Opacity/Alpha (0% to 100%). Drag Audio Modulator pill or Right-click to Link Modulator.")) hsv_changed = true;
    if (hsv_changed) SyncHSVAToRGB();

    EndInspectorDepthSection(sec);
}

inline void DrawInspectorLayerMapsSection() {
    EnsureActiveFormLayerValid();
    EnsureCompositionsInitialized();
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("레이어 맵 & 내장 텍스트 (Layer Maps · Slot A/B/C)###LayerMapsHeader",
                               "Layer Maps & Built-in Text (Slot A / B / C)###LayerMapsHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    u_lmap_active_slot_tab = std::clamp(u_lmap_active_slot_tab, 0, MAX_LMAP_SLOTS - 1);

    // 원클릭 헬퍼: Slot A = Built-in Text (Color & Alpha) + Slot B = Gradient Wipe Pre-Comp (Disperse + Fractal + Opacity Invert)
    if (DrawStudioButton(Tr("텍스트 가루 날리기 원클릭 세팅 (Slot A+B)##TextDisintBtn", "Apply Text Disintegration Setup (Slot A + B)##TextDisintBtn"), false, ImVec2(-1.0f, 26.0f), BTN_TRANSPORT,
        Tr("Slot A에 내장 텍스트(Color & Alpha)를, Slot B에 그라데이션 와이프 Pre-Comp(Disperse + Fractal + Opacity 반전)를 자동 연결합니다. 이후 Disperse·Fractal 또는 Slot B UV Offset X를 움직여 텍스트가 가루로 흩어지며 사라지는 연출을 즉시 구현할 수 있습니다.",
           "One-click setup: configures Slot A with Built-in Text (Color & Alpha) and auto-links Slot B to a Gradient Wipe Pre-Comp driving Disperse, Fractal, and inverted Opacity Map."))) {
        // Slot A: Built-in Text -> Color & Alpha
        u_lmap_slots[0].sourceMode = LMAP_BUILTIN_TEXT;
        u_lmap_slots[0].axis = LMAP_AXIS_XY;
        u_lmap_slots[0].invertLuma = false;
        u_lmap_uv_scale = 1.0f;
        u_lmap_uv_offset_x = 0.0f;
        u_lmap_uv_offset_y = 0.0f;
        u_lmap_slots[0].uvScale = 1.0f;
        u_lmap_slots[0].uvOffsetX = 0.0f;
        u_lmap_slots[0].uvOffsetY = 0.0f;
        u_lmap_color_en = true;
        u_lmap_color_strength = 100.0f;
        u_lmap_color_slot = 0;

        // Slot B: 재사용 가능한 "Wipe Gradient Pre-Comp" 탐색 또는 자동 생성
        int curCompId = g_Compositions[g_ActiveCompIdx].compId;
        int wipeCompId = -1;
        for (const auto& comp : g_Compositions) {
            if (comp.compId != curCompId && !WouldCreateCompCycle(curCompId, comp.compId) && comp.name == "Wipe Gradient Pre-Comp") {
                wipeCompId = comp.compId;
                break;
            }
        }
        if (wipeCompId < 0 && (int)g_Compositions.size() < MAX_COMPOSITIONS) {
            int newPcId = AddNewPreComp(false);
            int pcIdx = FindCompositionIndexById(newPcId);
            if (pcIdx >= 0) {
                g_Compositions[pcIdx].name = "Wipe Gradient Pre-Comp";
                FormLayer wipeSolid;
                wipeSolid.layerId = g_NextLayerId++;
                wipeSolid.name = "Gradient Wipe Plane";
                wipeSolid.layerType = LAYER_SOLID;
                wipeSolid.visible = true;
                wipeSolid.blendMode = LAYER_BLEND_ALPHA;
                wipeSolid.is3DLayer = false;
                wipeSolid.hasTimelineClipBound = false;
                wipeSolid.solidWidth = 2200.0f;
                wipeSolid.solidHeight = 1300.0f;
                wipeSolid.solidColor[0] = 1.0f; wipeSolid.solidColor[1] = 1.0f; wipeSolid.solidColor[2] = 1.0f; wipeSolid.solidColor[3] = 1.0f;
                wipeSolid.solidColor2[0] = 0.0f; wipeSolid.solidColor2[1] = 0.0f; wipeSolid.solidColor2[2] = 0.0f; wipeSolid.solidColor2[3] = 1.0f;
                wipeSolid.solidGradEnabled = true;
                wipeSolid.layerRotZ = 90.0f; // 좌->우 수평 그라데이션 와이프
                g_Compositions[pcIdx].layers.clear();
                g_Compositions[pcIdx].layers.push_back(wipeSolid);
                g_Compositions[pcIdx].activeLayerIdx = 0;
                wipeCompId = newPcId;
            }
        }

        if (wipeCompId > 0) {
            u_lmap_slots[1].sourceMode = LMAP_PRECOMP;
            u_lmap_slots[1].precompId = wipeCompId;
            u_lmap_slots[1].axis = LMAP_AXIS_XY;
            u_lmap_slots[1].invertLuma = false;
            u_lmap_slots[1].uvScale = 1.0f;
            u_lmap_slots[1].uvOffsetX = 0.0f;
            u_lmap_slots[1].uvOffsetY = 0.0f;
            u_lmap_fractal_en = true;
            u_lmap_fractal_strength = 100.0f;
            u_lmap_fractal_slot = 1;
            u_disperse_lmap_strength = 1.0f;
            u_lmap_disperse_slot = 1;
            u_lmap_opacity_en = true;
            u_lmap_opacity_strength = 100.0f;
            u_lmap_opacity_invert = true;
            u_lmap_opacity_slot = 1;
        }
        else {
            u_lmap_fractal_en = true;
            u_lmap_fractal_strength = 100.0f;
            u_lmap_fractal_slot = 0;
            u_disperse_lmap_strength = 1.0f;
            u_lmap_disperse_slot = 0;
            u_lmap_opacity_en = true;
            u_lmap_opacity_strength = 100.0f;
            u_lmap_opacity_invert = true;
            u_lmap_opacity_slot = 1;
        }

        if (u_base_form_type == FORM_BOX_GRID) {
            u_form_size_x = 800.0f;
            u_form_size_y = 400.0f;
            RebuildParticleBuffer();
        }
        g_TextMapDirty = true;
        SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
        SyncActiveCompFromGlobals();
        RecordUndoHistoryIfChanged();
        g_SaveStatusText = Tr("Slot A(텍스트) + Slot B(그라데이션 와이프) 분해 세팅 완료! Disperse/Fractal 및 Slot B UV Offset을 조절해 보세요.",
                              "Text Disintegration Setup ready (Slot A: Text, Slot B: Wipe Gradient)! Raise Disperse/Fractal or animate Map B UV Offset.");
        g_SaveStatusTimer = 3.8f;
    }

    ImGui::Spacing();

    // Slot A | Slot B | Slot C 전환 탭 바 (활성 슬롯 LED 표시)
    {
        float availW = std::max(180.0f, ImGui::GetContentRegionAvail().x);
        const float gap = 5.0f;
        float btnW = std::floor((availW - gap * 2.0f) / 3.0f);
        const char* slotTabLabels[3] = { "Slot A", "Slot B", "Slot C" };
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
            if (s > 0) ImGui::SameLine(0, gap);
            float w = (s == MAX_LMAP_SLOTS - 1) ? std::max(56.0f, availW - (btnW + gap) * 2.0f) : btnW;
            bool isSel = (u_lmap_active_slot_tab == s);
            bool isActive = (u_lmap_slots[s].sourceMode != LMAP_NONE);
            char lbl[48];
            snprintf(lbl, sizeof(lbl), "  %s##LMapSlotTab%d", slotTabLabels[s], s);
            if (DrawStudioButton(lbl, isSel, ImVec2(w, 25.0f), isSel ? BTN_ACTION : BTN_TOOL,
                Tr("독립 Layer Map 소스 슬롯을 전환합니다 (각 채널은 Slot A/B/C 중 원하는 소스를 개별 지정할 수 있습니다).",
                   "Switch independent Layer Map source slot (each channel can choose Slot A, B, or C independently)."))) {
                u_lmap_active_slot_tab = s;
            }
            ImVec2 rMin = ImGui::GetItemRectMin();
            ImVec2 rMax = ImGui::GetItemRectMax();
            ImVec2 ledPos(rMin.x + 11.0f, (rMin.y + rMax.y) * 0.5f);
            ImU32 ledCol = isActive ? T.semPlay : T.border;
            dl->AddCircleFilled(ledPos, 3.5f, ledCol, 12);
        }

        // 3개 슬롯 요약 상태 표시
        auto shortSrcName = [&](int s) -> std::string {
            const LayerMapSlot& sl = u_lmap_slots[s];
            if (sl.sourceMode == LMAP_NONE) return "Off";
            if (sl.sourceMode == LMAP_TIMELINE_MEDIA) return Tr("미디어", "Media");
            if (sl.sourceMode == LMAP_CUSTOM_IMAGE) return sl.customPath.empty() ? Tr("이미지(미로드)", "Image(Empty)") : GetShortFileName(sl.customPath);
            if (sl.sourceMode == LMAP_BUILTIN_TEXT) return Tr("텍스트", "Text");
            if (sl.sourceMode == LMAP_PRECOMP) {
                int pcIdx = FindCompositionIndexById(sl.precompId);
                return (pcIdx >= 0) ? g_Compositions[pcIdx].name : "Pre-Comp";
            }
            return "Off";
        };
        std::string slotSummary = "A: " + shortSrcName(0) + "  |  B: " + shortSrcName(1) + "  |  C: " + shortSrcName(2);
        ImGui::TextColored(ColU32ToVec4(T.textSecondary), "%s", slotSummary.c_str());
    }

    ImGui::Spacing();
    const int curS = u_lmap_active_slot_tab;
    LayerMapSlot& curSlot = u_lmap_slots[curS];
    const char* slotShortNames[3] = { "Slot A", "Slot B", "Slot C" };

    ImGui::PushID(4200 + curS);
    const char* srcItemsKo[] = {
        "사용 안 함 (None)",
        "씬 미디어 레이어 (Scene Media Layer)",
        "사용자 이미지 (Custom Image)",
        "내장 텍스트 (Built-in Text)",
        "프리컴프 실시간 출력 (Pre-Comp Source)"
    };
    const char* srcItemsEn[] = {
        "None",
        "Scene Media Layer (Image / Video)",
        "Custom Image",
        "Built-in Text",
        "Pre-Comp Source (Live FBO)"
    };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("##LMapSrcCombo", &curSlot.sourceMode, (u_app_language == 0) ? srcItemsKo : srcItemsEn, 5)) {
        if (curSlot.sourceMode == LMAP_BUILTIN_TEXT) g_TextMapDirty = true;
        if (curSlot.sourceMode == LMAP_PRECOMP) {
            int curCompId = g_Compositions[g_ActiveCompIdx].compId;
            if (FindCompositionIndexById(curSlot.precompId) < 0 || WouldCreateCompCycle(curCompId, curSlot.precompId)) {
                curSlot.precompId = -1;
                for (const auto& c : g_Compositions) {
                    if (!WouldCreateCompCycle(curCompId, c.compId)) { curSlot.precompId = c.compId; break; }
                }
            }
        }
        if (curS == 0) {
            u_lmap_source_mode = curSlot.sourceMode;
            u_lmap_precomp_id = curSlot.precompId;
        }
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("현재 선택된 슬롯(Slot A/B/C)의 텍스처 소스를 지정합니다.",
                    "Select the texture source for the currently selected Layer Map slot (Slot A / B / C)."));

    if (curSlot.sourceMode == LMAP_CUSTOM_IMAGE) {
        ImGui::Spacing();
        if (DrawStudioButton(Tr("맵 이미지 불러오기...##LoadLMapBtn", "Load Map Image...##LoadLMapBtn"), false, ImVec2(175.0f, 26.0f), BTN_ACTION,
            Tr("이 슬롯 전용 이미지 파일(PNG/JPG/BMP/WEBP)을 불러옵니다.", "Load a dedicated Layer Map image file for this slot (PNG/JPG/BMP/WEBP)."), !isDialogOpen)) {
            RequestOpenFileAsync(11, "Image\0*.png;*.jpg;*.jpeg;*.bmp;*.webp\0All Files (*.*)\0*.*\0", curS);
        }
        SameLineIfFits(110.0f, 8.0f);
        int slotW = (active_form_layer_idx >= 0 && active_form_layer_idx < MAX_FORM_LAYERS) ? g_FormLayerGpu[active_form_layer_idx].slotLmapW[curS] : 0;
        int slotH = (active_form_layer_idx >= 0 && active_form_layer_idx < MAX_FORM_LAYERS) ? g_FormLayerGpu[active_form_layer_idx].slotLmapH[curS] : 0;
        if (!curSlot.customPath.empty()) {
            std::string shortLm = GetShortFileName(curSlot.customPath);
            char lmBuf[256];
            snprintf(lmBuf, sizeof(lmBuf), "%s (%dx%d)", shortLm.c_str(), slotW, slotH);
            DrawClippedTextWithTooltip(T.semPlay, lmBuf, curSlot.customPath.c_str());
        }
        else {
            DrawClippedTextWithTooltip(T.semState, Tr("이미지 미로드", "No image loaded"));
        }
    }
    else if (curSlot.sourceMode == LMAP_TIMELINE_MEDIA) {
        ImGui::Spacing();
        int selMediaIdx = FindSceneLayerIndexById(curSlot.mediaLayerId);
        if (selMediaIdx >= 0 && g_FormLayers[selMediaIdx].layerType != LAYER_MEDIA) selMediaIdx = -1;
        int mediaCount = 0;
        for (const auto& ly : g_FormLayers) {
            if (ly.layerType == LAYER_MEDIA && !ly.mediaPath.empty()) ++mediaCount;
        }
        std::string mPreview = (selMediaIdx >= 0)
            ? g_FormLayers[selMediaIdx].name
            : std::string(Tr("자동: 첫 번째 활성 미디어 레이어", "Auto: First Active Media Layer"));
        ImGui::SetNextItemWidth(std::max(140.0f, ImGui::GetContentRegionAvail().x - 86.0f));
        if (ImGui::BeginCombo(Tr("미디어 레이어##LMapMediaLayerCmb", "Media Layer##LMapMediaLayerCmb"), mPreview.c_str())) {
            if (ImGui::Selectable(Tr("자동: 첫 번째 활성 미디어 레이어##AutoMediaL", "Auto: First Active Media Layer##AutoMediaL"), curSlot.mediaLayerId <= 0)) {
                curSlot.mediaLayerId = -1;
                RecordUndoHistoryIfChanged();
            }
            for (const auto& ly : g_FormLayers) {
                if (ly.layerType != LAYER_MEDIA || ly.mediaPath.empty()) continue;
                bool sel = (curSlot.mediaLayerId == ly.layerId);
                char opt[160];
                snprintf(opt, sizeof(opt), "[%s] %s##LMML%d", ly.mediaIsVideo ? "VID" : "IMG", ly.name.c_str(), ly.layerId);
                if (ImGui::Selectable(opt, sel)) {
                    curSlot.mediaLayerId = ly.layerId;
                    RecordUndoHistoryIfChanged();
                }
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine(0, 6.0f);
        if (DrawStudioButton("+ Media##LMapAddMediaBtn", false, ImVec2(76.0f, 22.0f), BTN_ACTION,
            Tr("새 이미지/비디오 미디어 레이어를 가져옵니다.", "Import a new image/video media layer."), !isDialogOpen && (int)g_FormLayers.size() < MAX_FORM_LAYERS)) {
            g_TargetTrackForNewMedia = -1;
            RequestOpenFileAsync(14, "Visual Media (*.png;*.jpg;*.bmp;*.webp;*.mp4;*.mov;*.avi;*.mkv;*.webm)\0*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.mp4;*.avi;*.mov;*.mkv;*.webm\0All Files (*.*)\0*.*\0");
        }
        if (mediaCount == 0 && !useBgImage) {
            ImGui::TextColored(ColU32ToVec4(T.semState), "%s",
                Tr("* 씬에 미디어 레이어를 먼저 추가해 주세요 (+ Media 버튼 또는 드래그 앤 드롭).",
                   "* Add a Media Layer first (+ Media button or drag & drop)."));
        }
    }
    else if (curSlot.sourceMode == LMAP_PRECOMP) {
        ImGui::Spacing();
        int curCompId = g_Compositions[g_ActiveCompIdx].compId;
        int selIdx = FindCompositionIndexById(curSlot.precompId);
        std::string preview = (selIdx >= 0 && !WouldCreateCompCycle(curCompId, curSlot.precompId))
            ? g_Compositions[selIdx].name
            : std::string(Tr("프리컴프 선택 안 됨", "No Pre-Comp Selected"));
        ImGui::SetNextItemWidth(std::max(140.0f, ImGui::GetContentRegionAvail().x - 108.0f));
        if (ImGui::BeginCombo(Tr("소스 프리컴프##LMapPreCompCombo", "Pre-Comp##LMapPreCompCombo"), preview.c_str())) {
            for (int ci = 0; ci < (int)g_Compositions.size(); ++ci) {
                const auto& cand = g_Compositions[ci];
                if (WouldCreateCompCycle(curCompId, cand.compId)) continue;
                bool sel = (curSlot.precompId == cand.compId);
                char opt[128];
                snprintf(opt, sizeof(opt), "%s##LMPC%d", cand.name.c_str(), cand.compId);
                if (ImGui::Selectable(opt, sel)) {
                    curSlot.precompId = cand.compId;
                    if (curS == 0) u_lmap_precomp_id = cand.compId;
                    RecordUndoHistoryIfChanged();
                }
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine(0, 6.0f);
        if (DrawStudioButton("+ Pre-Comp##LMapNewPC", false, ImVec2(96.0f, 22.0f), BTN_ACTION,
            Tr("새 Pre-Comp를 생성하고 현재 슬롯에 즉시 연결합니다.", "Create a new Pre-Comp and link it to this slot."),
            (int)g_Compositions.size() < MAX_COMPOSITIONS)) {
            int newId = AddNewPreComp(false);
            if (newId > 0) {
                curSlot.precompId = newId;
                if (curS == 0) u_lmap_precomp_id = newId;
                RecordUndoHistoryIfChanged();
            }
        }
        DrawWrappedHintText(T.textSecondary,
            Tr("* 선택한 Pre-Comp의 실시간 오프스크린 출력이 이 슬롯에 연결된 모든 채널로 직접 공급됩니다.",
               "* Live offscreen output of the selected Pre-Comp feeds all channels assigned to this slot."));
    }
    else if (curSlot.sourceMode == LMAP_BUILTIN_TEXT) {
        ImGui::Spacing();
        ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
            Tr("내장 텍스트 생성기 (UTF-8 한글/영문/기호 · 2048x1024)", "Built-in Text Generator (UTF-8 Multiline · 2048x1024)"));

        static char textInputBuf[2048] = { 0 };
        if (u_text_content != textInputBuf) {
            std::strncpy(textInputBuf, u_text_content.c_str(), sizeof(textInputBuf) - 1);
            textInputBuf[sizeof(textInputBuf) - 1] = '\0';
        }
        if (ImGui::InputTextMultiline("##BuiltInTextInput", textInputBuf, sizeof(textInputBuf), ImVec2(-1.0f, 66.0f))) {
            u_text_content = textInputBuf;
            g_TextMapDirty = true;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
        SetHoverHint(Tr("한글, 영문, 기호 및 줄바꿈(Enter)을 자유롭게 입력하면 고해상도 텍스처로 변환됩니다.",
            "Enter multiline UTF-8 text (Korean, English, symbols). Texture regenerates only on change."));

        const char* fontPresets[] = { "Malgun Gothic", "Arial", "Impact", "Segoe UI", "Consolas", "Times New Roman", "Georgia" };
        int presetIdx = -1;
        for (int i = 0; i < IM_ARRAYSIZE(fontPresets); ++i) {
            if (u_text_font_name == fontPresets[i]) { presetIdx = i; break; }
        }
        const char* presetPreview = (presetIdx >= 0) ? fontPresets[presetIdx] : Tr("사용자 지정 폰트", "Custom Font");
        if (ImGui::BeginCombo(Tr("폰트 프리셋##TextFontPreset", "Font Preset##TextFontPreset"), presetPreview)) {
            for (int i = 0; i < IM_ARRAYSIZE(fontPresets); ++i) {
                bool sel = (presetIdx == i);
                if (ImGui::Selectable(fontPresets[i], sel)) {
                    u_text_font_name = fontPresets[i];
                    g_TextMapDirty = true;
                    RecordUndoHistoryIfChanged();
                }
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        static char fontNameBuf[128] = { 0 };
        if (u_text_font_name != fontNameBuf) {
            std::strncpy(fontNameBuf, u_text_font_name.c_str(), sizeof(fontNameBuf) - 1);
            fontNameBuf[sizeof(fontNameBuf) - 1] = '\0';
        }
        if (ImGui::InputText(Tr("폰트 이름##TextFontCustom", "Font Family##TextFontCustom"), fontNameBuf, sizeof(fontNameBuf))) {
            u_text_font_name = fontNameBuf;
            g_TextMapDirty = true;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

        if (ImGui::Checkbox(Tr("굵게 (Bold)##TextBold", "Bold##TextBold"), &u_text_bold)) {
            g_TextMapDirty = true;
            RecordUndoHistoryIfChanged();
        }
        ImGui::SameLine(0, 14.0f);
        ImGui::SetNextItemWidth(130.0f);
        const char* alignItemsKo[] = { "왼쪽 정렬", "가운데 정렬", "오른쪽 정렬" };
        const char* alignItemsEn[] = { "Align Left", "Align Center", "Align Right" };
        if (ImGui::Combo("##TextAlignCombo", &u_text_align, (u_app_language == 0) ? alignItemsKo : alignItemsEn, 3)) {
            g_TextMapDirty = true;
            RecordUndoHistoryIfChanged();
        }

        if (SliderFloatAuto("Font Size", &u_text_font_size, 24.0f, 560.0f, 240.0f, "%.0f px",
            Tr("오프스크린 텍스트 캔버스(2048x1024) 기준 글자 크기.", "Font pixel height on the 2048x1024 text canvas."))) {
            g_TextMapDirty = true;
        }
        if (SliderFloatAuto("Letter Spacing", &u_text_letter_spacing, -40.0f, 120.0f, 0.0f, "%.1f px",
            Tr("글자 간격 (자간 조절).", "Extra horizontal tracking between characters."))) {
            g_TextMapDirty = true;
        }
        if (SliderFloatAuto("Line Spacing", &u_text_line_spacing, 0.6f, 2.5f, 1.15f, "%.2f x",
            Tr("멀티라인 줄 간격 배율.", "Vertical line height multiplier for multiline text."))) {
            g_TextMapDirty = true;
        }

        GLuint activeTxtPreview = (active_form_layer_idx >= 0 && active_form_layer_idx < MAX_FORM_LAYERS && g_FormLayerGpu[active_form_layer_idx].textTex != 0)
            ? g_FormLayerGpu[active_form_layer_idx].textTex : textMapTex;
        if (activeTxtPreview != 0) {
            float prevW = std::min(220.0f, std::max(120.0f, ImGui::GetContentRegionAvail().x));
            float prevH = prevW * 0.5f;
            ImVec2 pMin = ImGui::GetCursorScreenPos();
            ImDrawList* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(pMin, ImVec2(pMin.x + prevW, pMin.y + prevH), IM_COL32(8, 10, 14, 255), 3.0f);
            ImGui::Image((void*)(intptr_t)activeTxtPreview, ImVec2(prevW, prevH), ImVec2(0, 1), ImVec2(1, 0));
            draw->AddRect(pMin, ImVec2(pMin.x + prevW, pMin.y + prevH), T.border, 3.0f);
        }
    }

    if (curSlot.sourceMode != LMAP_NONE) {
        ImGui::Spacing();
        const char* axisItemsKo[] = {
            "XY 평면 (Front Projection)",
            "XZ 평면 (Top-Down Projection)",
            "YZ 평면 (Side Projection)",
            "구면 투영 (Spherical UV)",
            "원통형 투영 (Cylindrical UV)"
        };
        const char* axisItemsEn[] = {
            "XY (Front Projection)",
            "XZ (Top-Down Projection)",
            "YZ (Side Projection)",
            "Spherical (360 Equirectangular UV)",
            "Cylindrical (Wrap Around Y UV)"
        };
        if (ImGui::Combo(Tr("투영 방식 (Projection)##LMapAxis", "Projection Mode##LMapAxis"), &curSlot.axis,
            (u_app_language == 0) ? axisItemsKo : axisItemsEn, 5)) {
            if (curS == 0) u_lmap_axis = curSlot.axis;
            RecordUndoHistoryIfChanged();
        }
        SetHoverHint(Tr("이 슬롯의 평면(XY/XZ/YZ), 구면(Spherical), 원통형(Cylindrical) UV 투영 방식을 선택합니다.",
            "Select planar (XY/XZ/YZ), Spherical, or Cylindrical UV projection for this slot."));

        if (curSlot.sourceMode == LMAP_TIMELINE_MEDIA) {
            const char* timeModesKo[] = { "현재 시간 (Current Time)", "루프 (Loop)", "정지 프레임 (Freeze Frame)" };
            const char* timeModesEn[] = { "Current Time", "Loop", "Freeze Frame" };
            if (ImGui::Combo(Tr("시간 샘플링##LMapTimeMode", "Time Sampling##LMapTimeMode"), &curSlot.timeMode,
                (u_app_language == 0) ? timeModesKo : timeModesEn, 3)) {
                if (curS == 0) u_lmap_time_mode = curSlot.timeMode;
                RecordUndoHistoryIfChanged();
            }
            if (curSlot.timeMode == LMAP_TIME_FREEZE) {
                if (curS == 0) {
                    SliderFloatAuto("Map Freeze Time", &u_lmap_freeze_time, 0.0f, 300.0f, 0.0f, "%.2f s",
                        Tr("Freeze Frame 모드에서 추출할 비디오 타임스탬프 (초).", "Timestamp (seconds) to freeze for video Layer Map."));
                    curSlot.freezeTime = u_lmap_freeze_time;
                }
                else {
                    const char* frzParamName = (curS == 1) ? "Map B Freeze Time" : "Map C Freeze Time";
                    SliderFloatAuto(frzParamName, &curSlot.freezeTime, 0.0f, 300.0f, 0.0f, "%.2f s",
                        Tr("Freeze Frame 모드에서 추출할 비디오 타임스탬프 (초).", "Timestamp (seconds) to freeze for video Layer Map."));
                }
            }
        }

        if (ImGui::Checkbox(Tr("휘도 반전 (Invert Luminance)##LMapInv", "Invert Luminance##LMapInv"), &curSlot.invertLuma)) {
            if (curS == 0) u_lmap_invert_luma = curSlot.invertLuma;
            RecordUndoHistoryIfChanged();
        }
        if (curS == 0) {
            SliderFloatAuto("Layer Map UV Scale", &u_lmap_uv_scale, 0.1f, 5.0f, 1.0f, "%.2f x",
                Tr("Slot A 텍스처 투영 확대/축소 배율.", "Slot A UV zoom scale."));
            SliderFloatAuto("Layer Map UV Offset X", &u_lmap_uv_offset_x, -2.0f, 2.0f, 0.0f, "%.2f",
                Tr("Slot A 텍스처 수평 UV 오프셋.", "Slot A horizontal UV offset."));
            SliderFloatAuto("Layer Map UV Offset Y", &u_lmap_uv_offset_y, -2.0f, 2.0f, 0.0f, "%.2f",
                Tr("Slot A 텍스처 수직 UV 오프셋.", "Slot A vertical UV offset."));
            curSlot.uvScale = u_lmap_uv_scale;
            curSlot.uvOffsetX = u_lmap_uv_offset_x;
            curSlot.uvOffsetY = u_lmap_uv_offset_y;
        }
        else {
            const char* pScale = (curS == 1) ? "Map B UV Scale" : "Map C UV Scale";
            const char* pOffX  = (curS == 1) ? "Map B UV Offset X" : "Map C UV Offset X";
            const char* pOffY  = (curS == 1) ? "Map B UV Offset Y" : "Map C UV Offset Y";
            SliderFloatAuto(pScale, &curSlot.uvScale, 0.1f, 5.0f, 1.0f, "%.2f x",
                Tr("이 슬롯의 텍스처 투영 확대/축소 배율.", "UV zoom scale for this slot."));
            SliderFloatAuto(pOffX, &curSlot.uvOffsetX, -2.0f, 2.0f, 0.0f, "%.2f",
                Tr("이 슬롯의 수평 UV 오프셋 (와이프 애니메이션에 활용 가능).", "Horizontal UV offset for this slot (great for animating wipe transitions)."));
            SliderFloatAuto(pOffY, &curSlot.uvOffsetY, -2.0f, 2.0f, 0.0f, "%.2f",
                Tr("이 슬롯의 수직 UV 오프셋.", "Vertical UV offset for this slot."));
        }
    }
    ImGui::PopID();

    bool anySlotActive = (u_lmap_slots[0].sourceMode != LMAP_NONE)
                      || (u_lmap_slots[1].sourceMode != LMAP_NONE)
                      || (u_lmap_slots[2].sourceMode != LMAP_NONE);
    if (!anySlotActive) {
        SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
        EndInspectorDepthSection(sec);
        return;
    }

    // 채널별 독립 슬롯 선택 헬퍼 (우측 정렬 68px 콤보)
    auto drawChannelSlotSelector = [&](const char* comboId, int* slotIdxPtr) {
        *slotIdxPtr = std::clamp(*slotIdxPtr, 0, MAX_LMAP_SLOTS - 1);
        float rightLocalX = ImGui::GetWindowContentRegionMax().x;
        float curEndLocalX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
        float comboW = 70.0f;
        if (rightLocalX - curEndLocalX >= comboW + 6.0f) {
            ImGui::SameLine(rightLocalX - comboW);
        }
        else {
            ImGui::SameLine(0, 6.0f);
        }
        ImGui::SetNextItemWidth(comboW);
        if (ImGui::Combo(comboId, slotIdxPtr, slotShortNames, MAX_LMAP_SLOTS)) {
            RecordUndoHistoryIfChanged();
        }
        SetHoverHint(Tr("이 채널이 샘플링할 Layer Map 소스 슬롯 (Slot A / B / C)을 선택합니다.",
                        "Choose which Layer Map source slot (Slot A, B, or C) drives this channel."));
    };

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
        Tr("채널별 슬롯 매핑 (Per-Channel Map Assignment)", "Per-Channel Map Assignment (Slot A / B / C)"));

    // 1) Color & Alpha Map
    if (ImGui::Checkbox(Tr("Color & Alpha Map##LMapColEn", "Color & Alpha Map##LMapColEn"), &u_lmap_color_en)) {
        RecordUndoHistoryIfChanged();
    }
    drawChannelSlotSelector("##SlotCol", &u_lmap_color_slot);
    if (u_lmap_color_en) {
        SliderFloatAuto("Map Color Strength", &u_lmap_color_strength, 0.0f, 100.0f, 100.0f, "%.0f%%",
            Tr("텍스처 RGB/Alpha를 파티클 색상에 혼합하는 강도 (0~100%).", "Blend strength of texture RGB/Alpha onto particles (0-100%)."));
    }

    // 2) Opacity Map (NEW - Part B)
    ImGui::Separator();
    if (ImGui::Checkbox(Tr("Opacity Map (투명도 맵)##LMapOpacEn", "Opacity Map##LMapOpacEn"), &u_lmap_opacity_en)) {
        RecordUndoHistoryIfChanged();
    }
    drawChannelSlotSelector("##SlotOpac", &u_lmap_opacity_slot);
    if (u_lmap_opacity_en) {
        if (ImGui::Checkbox(Tr("투명도 반전 (밝은 영역을 투명하게)##LMapOpacInv", "Invert Opacity (Bright = Transparent)##LMapOpacInv"), &u_lmap_opacity_invert)) {
            RecordUndoHistoryIfChanged();
        }
        SetHoverHint(Tr("체크 시 그라데이션의 밝은(흰색) 영역이 지나간 뒤 파티클이 투명하게 사라집니다.",
                        "When enabled, bright texture regions fade particles out to transparent (ideal for disintegration wipes)."));
        SliderFloatAuto("Map Opacity Strength", &u_lmap_opacity_strength, 0.0f, 100.0f, 100.0f, "%.0f%%",
            Tr("Opacity Map이 파티클 알파(0.0~1.0)에 미치는 강도.", "Strength of Opacity Map attenuation on particle alpha (0-100%)."));
    }

    // 3) Size Map
    ImGui::Separator();
    if (ImGui::Checkbox(Tr("Size Map##LMapSizeEn", "Size Map##LMapSizeEn"), &u_lmap_size_en)) {
        RecordUndoHistoryIfChanged();
    }
    drawChannelSlotSelector("##SlotSize", &u_lmap_size_slot);
    if (u_lmap_size_en) {
        SliderFloatAuto("Map Size Strength", &u_lmap_size_strength, 0.0f, 200.0f, 100.0f, "%.0f%%",
            Tr("텍스처 밝기(Luminance)에 따라 파티클 크기를 조절합니다 (어두울수록 작아짐).",
               "Modulates particle size by texture luminance (darker = smaller, brighter = larger)."));
    }

    // 4) Displace Map
    ImGui::Separator();
    if (ImGui::Checkbox(Tr("Displace Map##LMapDispEn", "Displace Map##LMapDispEn"), &u_lmap_disp_en)) {
        RecordUndoHistoryIfChanged();
    }
    drawChannelSlotSelector("##SlotDisp", &u_lmap_disp_slot);
    if (u_lmap_disp_en) {
        if (ImGui::Checkbox(Tr("양방향 변위 (0.5 기준 ± Bipolar)##LMapBip", "Bipolar Displacement (+/- around 0.5)##LMapBip"), &u_lmap_disp_bipolar)) {
            RecordUndoHistoryIfChanged();
        }
        SliderFloatAuto("Map Displace X", &u_lmap_disp_x, -500.0f, 500.0f, 0.0f, "%.1f",
            Tr("텍스처 밝기 기반 X축 3D 위치 변위 강도.", "X-axis 3D displacement amount driven by texture luminance."));
        SliderFloatAuto("Map Displace Y", &u_lmap_disp_y, -500.0f, 500.0f, 0.0f, "%.1f",
            Tr("텍스처 밝기 기반 Y축 3D 위치 변위 강도.", "Y-axis 3D displacement amount driven by texture luminance."));
        SliderFloatAuto("Map Displace Z", &u_lmap_disp_z, -500.0f, 500.0f, 120.0f, "%.1f",
            Tr("텍스처 밝기 기반 Z축 3D 위치 변위 강도.", "Z-axis 3D displacement amount driven by texture luminance."));
    }

    // 5) Fractal Strength Map
    ImGui::Separator();
    if (ImGui::Checkbox(Tr("Fractal Strength Map##LMapFracEn", "Fractal Strength Map##LMapFracEn"), &u_lmap_fractal_en)) {
        RecordUndoHistoryIfChanged();
    }
    drawChannelSlotSelector("##SlotFrac", &u_lmap_fractal_slot);
    if (u_lmap_fractal_en) {
        SliderFloatAuto("Map Fractal Strength", &u_lmap_fractal_strength, 0.0f, 100.0f, 100.0f, "%.0f%%",
            Tr("텍스처 밝기가 높은 영역에만 프랙탈 노이즈 변위를 강하게 적용합니다.",
               "Masks fractal noise displacement so brighter texture regions receive stronger turbulence."));
    }

    // 6) Disperse Mask Map
    ImGui::Separator();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ColU32ToVec4(T.textPrimary), "%s", Tr("Disperse Mask (분산 마스크)", "Disperse Mask"));
    drawChannelSlotSelector("##SlotDisperse", &u_lmap_disperse_slot);
    SliderFloatAuto("Disperse Layer Map", &u_disperse_lmap_strength, 0.0f, 2.0f, 0.0f, "%.2f",
        Tr("지정된 슬롯의 텍스처 밝기가 높은 영역에만 Disperse(가루 분산)를 집중 적용합니다.",
           "Masks particle Disperse scatter intensity using the luminance of the assigned Layer Map slot."));

    // 7) Rotation Map
    ImGui::Separator();
    if (ImGui::Checkbox(Tr("Rotation Map##LMapRotEn", "Rotation Map##LMapRotEn"), &u_lmap_rot_en)) {
        RecordUndoHistoryIfChanged();
    }
    drawChannelSlotSelector("##SlotRot", &u_lmap_rot_slot);
    if (u_lmap_rot_en) {
        SliderFloatAuto("Map Rotation Strength", &u_lmap_rot_strength, -360.0f, 360.0f, 180.0f, "%.1f deg",
            Tr("텍스처 밝기에 따라 개별 파티클의 2D/3D 회전각을 제어합니다.",
               "Controls individual 2D/3D particle rotation angle from texture luminance."));
    }

    // 8) Twist Map
    ImGui::Separator();
    if (ImGui::Checkbox(Tr("Twist Map##LMapTwEn", "Twist Map##LMapTwEn"), &u_lmap_twist_en)) {
        RecordUndoHistoryIfChanged();
    }
    drawChannelSlotSelector("##SlotTwist", &u_lmap_twist_slot);
    if (u_lmap_twist_en) {
        SliderFloatAuto("Map Twist Strength", &u_lmap_twist_strength, 0.0f, 100.0f, 100.0f, "%.0f%%",
            Tr("텍스처 밝기가 높은 영역에만 Twist 비틀림이 강하게 적용되도록 마스킹합니다.",
               "Masks Twist deformation so brighter texture regions receive stronger twist."));
    }

    // 9) Audio Strength Map
    ImGui::Separator();
    if (ImGui::Checkbox(Tr("Audio Strength Map##LMapAudEn", "Audio Strength Map##LMapAudEn"), &u_lmap_audio_en)) {
        RecordUndoHistoryIfChanged();
    }
    drawChannelSlotSelector("##SlotAud", &u_lmap_audio_slot);
    if (u_lmap_audio_en) {
        SliderFloatAuto("Map Audio Strength", &u_lmap_audio_strength, 0.0f, 100.0f, 100.0f, "%.0f%%",
            Tr("텍스처 밝기가 높은 영역에만 오디오 반응(스펙트럼/지터/프랙탈/스피어)이 적용되도록 마스킹합니다.",
               "Masks audio reactivity so only brighter texture regions respond to audio input."));
    }

    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    SyncActiveCompFromGlobals();
    EndInspectorDepthSection(sec);
}

// ====================================================================================
// --- 8단계-A3: 속도 벡터 기반 실시간 모션 블러 (Velocity Motion Blur / Streaklet) ---
// ====================================================================================
inline void DrawInspectorMotionBlurSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("모션 블러 (Velocity Motion Blur · Streaklet)###MotionBlurHeader",
                               "Motion Blur (Velocity Streaklet)###MotionBlurHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    if (ImGui::Checkbox(Tr("속도 기반 모션 블러 활성화##MbEnable", "Enable Velocity Motion Blur##MbEnable"), &u_motion_blur_enabled)) {
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("이전/현재 프레임 3D 위치 차이로 각 파티클의 속도 벡터를 계산해 이동 방향 잔상(Streaklet / 3D 멀티샘플)을 실시간 렌더링합니다.",
        "Computes per-particle 3D velocity between frames to render energy-conserving motion streaks (and 3D temporal blur on 3D Polygons)."));

    if (u_motion_blur_enabled) {
        SliderFloatAuto("Motion Blur Shutter", &u_motion_blur_shutter, 0.0f, 2.0f, 1.0f, "%.2f",
            Tr("셔터 개방 각도/잔상 길이 배율 (0.0 = 없음 ~ 2.0 = 긴 잔상).",
               "Shutter exposure / streak length multiplier (0.0 = none to 2.0 = long streak)."));
        if (ImGui::SliderInt(Tr("샘플 수 (Samples)##MbSamples", "Samples##MbSamples"), &u_motion_blur_samples, 2, 8, "%d", GetParamSliderFlags())) {
            u_motion_blur_samples = std::clamp(u_motion_blur_samples, 2, 8);
        }
        DrawGlossySliderGrabInt(Tr("샘플 수 (Samples)##MbSamples", "Samples##MbSamples"), u_motion_blur_samples, 2, 8, "%d");
        HandleAltClickResetInt(&u_motion_blur_samples, 5);
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
        SetHoverHint(Tr("모션 블러 품질 샘플 수 (2~8). 높을수록 부드럽고 정밀한 잔상이 생성됩니다.",
            "Motion blur quality tap count (2 to 8). Higher values produce smoother velocity trails."));
    }
    DrawWrappedHintText(T.textSecondary,
        Tr("* 비활성 시 기존 초고속 포인트 경로가 유지되며 활성 레이어별로 독립 설정됩니다.",
           "* Configured per active Form Layer; zero GPU overhead when disabled."));
    EndInspectorDepthSection(sec);
}

// ====================================================================================
// --- 7단계-B: Quick Maps (Size / Opacity / Color over X, Y, Z 인터랙티브 에디터) ---
// ====================================================================================
inline void DrawInspectorQuickMapsSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("퀵 맵 (Quick Maps · Over X / Y / Z)###QuickMapsHeader",
                               "Quick Maps (Over X / Y / Z)###QuickMapsHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    static int s_QmMode = 0;          // 0: Size, 1: Opacity
    static int s_QmAxis = 0;          // 0: X, 1: Y, 2: Z
    static int s_DragCurvePt = -1;
    static bool s_DragCurveDirty = false;
    static int s_SelectedStop = 0;
    static int s_DragStopIdx = -1;
    static bool s_DragStopDirty = false;
    static float s_QMapPickBuf[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    static bool s_QMapPickPending = false;
    static int s_QMapPickStopIdx = -1;

    // 글로벌 스포이드 픽업 완료 동기화 (안전한 정적 버퍼 경유 -> LUT Dirty 갱신 + Undo)
    if (s_QMapPickPending && !g_GlobalEyedropper.active) {
        if (s_QMapPickStopIdx >= 0 && s_QMapPickStopIdx < (int)g_QuickMap.colorStops.size()) {
            auto& st = g_QuickMap.colorStops[s_QMapPickStopIdx];
            st.rgba[0] = s_QMapPickBuf[0];
            st.rgba[1] = s_QMapPickBuf[1];
            st.rgba[2] = s_QMapPickBuf[2];
            g_QuickMap.revision++;
            RecordUndoHistoryIfChanged();
        }
        s_QMapPickPending = false;
        s_QMapPickStopIdx = -1;
    }

    // --- 1) Size / Opacity Curve over X, Y, Z ---
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
        Tr("공간 축 커브 (Size / Opacity over X, Y, Z)", "Spatial Axis Curves (Size / Opacity over X, Y, Z)"));

    if (DrawStudioButton(Tr("크기 (Size)##QmModeSize", "Size##QmModeSize"), s_QmMode == 0, ImVec2(82.0f, 24.0f),
        (s_QmMode == 0) ? BTN_ACTION : BTN_TOOL)) {
        s_QmMode = 0; s_DragCurvePt = -1;
    }
    ImGui::SameLine(0, 5.0f);
    if (DrawStudioButton(Tr("투명도 (Opacity)##QmModeOpac", "Opacity##QmModeOpac"), s_QmMode == 1, ImVec2(106.0f, 24.0f),
        (s_QmMode == 1) ? BTN_ACTION : BTN_TOOL)) {
        s_QmMode = 1; s_DragCurvePt = -1;
    }
    if (ImGui::GetContentRegionAvail().x >= 142.0f) {
        ImGui::SameLine(0, 10.0f);
    }

    const char* axisLbls[3] = { "X", "Y", "Z" };
    QuickMapAxisCurve* curveGroup = (s_QmMode == 0) ? g_QuickMap.sizeCurves : g_QuickMap.opacityCurves;
    for (int a = 0; a < 3; ++a) {
        if (a > 0) ImGui::SameLine(0, 5.0f);
        char bid[32];
        snprintf(bid, sizeof(bid), "%s%s##QmAx%d", axisLbls[a], curveGroup[a].enabled ? " *" : "", a);
        if (DrawStudioButton(bid, s_QmAxis == a, ImVec2(40.0f, 24.0f),
            curveGroup[a].enabled ? BTN_TRANSPORT : ((s_QmAxis == a) ? BTN_ACTION : BTN_TOOL))) {
            s_QmAxis = a;
            s_DragCurvePt = -1;
        }
    }

    QuickMapAxisCurve& curCurve = curveGroup[s_QmAxis];
    if (curCurve.points.size() < 2) {
        curCurve.points = { {0.0f, 1.0f}, {1.0f, 1.0f} };
    }

    ImGui::Spacing();
    if (ImGui::Checkbox(Tr("현재 축 커브 활성화##QmCurveEn", "Enable Curve on Axis##QmCurveEn"), &curCurve.enabled)) {
        g_QuickMap.revision++;
        RecordUndoHistoryIfChanged();
    }
    float qmComboRemain = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x - ImGui::GetItemRectMax().x;
    if (qmComboRemain >= 150.0f) {
        ImGui::SameLine(0, 10.0f);
        ImGui::SetNextItemWidth(std::min(156.0f, qmComboRemain - 12.0f));
    }
    else {
        ImGui::SetNextItemWidth(std::min(180.0f, ImGui::GetContentRegionAvail().x));
    }
    const char* presetLabelsKo[] = { "프리셋 선택...", "Linear (평탄 1.0)", "Bell Curve (종형)", "Fade Ends (양끝 감쇠)", "Ramp Up (상승)", "Ramp Down (하강)" };
    const char* presetLabelsEn[] = { "Apply Preset...", "Linear (Flat 1.0)", "Bell Curve", "Fade Ends", "Ramp Up", "Ramp Down" };
    int presetChoice = 0;
    if (ImGui::Combo("##QmPresetCombo", &presetChoice, (u_app_language == 0) ? presetLabelsKo : presetLabelsEn, 6)) {
        if (presetChoice > 0) {
            ApplyQuickMapCurvePreset(curCurve, presetChoice - 1);
            g_QuickMap.revision++;
            RecordUndoHistoryIfChanged();
        }
    }
    SetHoverHint(Tr("자주 쓰는 커브 형태를 즉시 적용합니다 (256x4 GPU LUT 자동 베이크).",
        "Apply a curve preset immediately (baked into the 256x4 GPU LUT texture)."));

    // 인터랙티브 커브 캔버스
    {
        float canvasW = std::max(220.0f, ImGui::GetContentRegionAvail().x);
        float canvasH = 104.0f;
        ImVec2 cMin = ImGui::GetCursorScreenPos();
        ImVec2 cMax = ImVec2(cMin.x + canvasW, cMin.y + canvasH);
        ImDrawList* draw = ImGui::GetWindowDrawList();

        draw->AddRectFilled(cMin, cMax, T.canvasBg, 5.0f);
        draw->PushClipRect(cMin, cMax, true);

        const float padX = 8.0f;
        const float padY = 8.0f;
        float plotW = std::max(10.0f, canvasW - padX * 2.0f);
        float plotH = std::max(10.0f, canvasH - padY * 2.0f);
        auto tvToScreen = [&](float t, float v) -> ImVec2 {
            return ImVec2(cMin.x + padX + std::clamp(t, 0.0f, 1.0f) * plotW,
                          cMax.y - padY - std::clamp(v, 0.0f, 1.0f) * plotH);
        };
        auto screenToTv = [&](ImVec2 p, float& outT, float& outV) {
            outT = std::clamp((p.x - (cMin.x + padX)) / plotW, 0.0f, 1.0f);
            outV = std::clamp(((cMax.y - padY) - p.y) / plotH, 0.0f, 1.0f);
        };

        // 4x4 가이드 그리드
        for (int g = 1; g <= 3; ++g) {
            float f = (float)g * 0.25f;
            float gx = cMin.x + padX + plotW * f;
            float gy = cMin.y + padY + plotH * f;
            draw->AddLine(ImVec2(gx, cMin.y + padY), ImVec2(gx, cMax.y - padY), T.gridMinor, 1.0f);
            draw->AddLine(ImVec2(cMin.x + padX, gy), ImVec2(cMax.x - padX, gy), T.gridMinor, 1.0f);
        }

        // 커브 프리뷰 평가 (비활성 상태에서도 연하게 표시)
        QuickMapAxisCurve previewCurve = curCurve;
        previewCurve.enabled = true;
        const int SAMPLES = 48;
        ImVec2 polyPts[SAMPLES + 1];
        for (int i = 0; i <= SAMPLES; ++i) {
            float t = (float)i / (float)SAMPLES;
            float v = EvaluateQuickMapCurve(previewCurve, t);
            polyPts[i] = tvToScreen(t, v);
        }

        ImU32 lineCol = curCurve.enabled ? T.accent : ((T.textSecondary & 0x00FFFFFF) | 0x90000000);
        ImU32 fillTop = curCurve.enabled ? ((T.accent & 0x00FFFFFF) | 0x38000000) : ((T.textSecondary & 0x00FFFFFF) | 0x18000000);
        ImU32 fillBot = (lineCol & 0x00FFFFFF) | 0x05000000;
        float baseY = cMax.y - padY;
        for (int i = 0; i < SAMPLES; ++i) {
            ImVec2 q[4] = { ImVec2(polyPts[i].x, baseY), polyPts[i], polyPts[i + 1], ImVec2(polyPts[i + 1].x, baseY) };
            draw->AddConvexPolyFilled(q, 4, fillTop);
            (void)fillBot;
        }
        draw->AddPolyline(polyPts, SAMPLES + 1, lineCol, 0, curCurve.enabled ? 2.0f : 1.3f);

        // 상호작용 처리
        ImGui::InvisibleButton("##QMapCurveCanvas", ImVec2(canvasW, canvasH),
            ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        bool hovered = ImGui::IsItemHovered();
        ImVec2 mpos = ImGui::GetMousePos();

        int hoveredPt = -1;
        float bestDist = 10.5f;
        for (int i = 0; i < (int)curCurve.points.size(); ++i) {
            ImVec2 sp = tvToScreen(curCurve.points[i].t, curCurve.points[i].v);
            float d = std::hypot(mpos.x - sp.x, mpos.y - sp.y);
            if (d < bestDist) { bestDist = d; hoveredPt = i; }
        }

        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (hoveredPt >= 0) {
                s_DragCurvePt = hoveredPt;
                s_DragCurveDirty = false;
            }
            else if ((int)curCurve.points.size() < 8) {
                float nt = 0.5f, nv = 0.5f;
                screenToTv(mpos, nt, nv);
                curCurve.points.push_back({ nt, nv });
                std::sort(curCurve.points.begin(), curCurve.points.end(),
                    [](const QuickMapCurvePoint& a, const QuickMapCurvePoint& b) { return a.t < b.t; });
                // 새로 삽입한 점 찾기
                int newIdx = 0;
                float minD = 999.0f;
                for (int i = 0; i < (int)curCurve.points.size(); ++i) {
                    float d = std::abs(curCurve.points[i].t - nt) + std::abs(curCurve.points[i].v - nv);
                    if (d < minD) { minD = d; newIdx = i; }
                }
                curCurve.enabled = true;
                s_DragCurvePt = newIdx;
                s_DragCurveDirty = true;
                g_QuickMap.revision++;
            }
        }
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && hoveredPt >= 0 && curCurve.points.size() > 2) {
            curCurve.points.erase(curCurve.points.begin() + hoveredPt);
            s_DragCurvePt = -1;
            g_QuickMap.revision++;
            RecordUndoHistoryIfChanged();
        }
        if (s_DragCurvePt >= 0) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && s_DragCurvePt < (int)curCurve.points.size()) {
                float nt = 0.0f, nv = 0.0f;
                screenToTv(mpos, nt, nv);
                float minT = (s_DragCurvePt == 0) ? 0.0f : (curCurve.points[s_DragCurvePt - 1].t + 0.01f);
                float maxT = (s_DragCurvePt == (int)curCurve.points.size() - 1) ? 1.0f : (curCurve.points[s_DragCurvePt + 1].t - 0.01f);
                curCurve.points[s_DragCurvePt].t = std::clamp(nt, minT, maxT);
                curCurve.points[s_DragCurvePt].v = nv;
                curCurve.enabled = true;
                s_DragCurveDirty = true;
                g_QuickMap.revision++;
                ImGui::SetTooltip("%s %s: pos=%.2f  val=%.2f",
                    (s_QmMode == 0) ? "Size" : "Opacity", axisLbls[s_QmAxis],
                    curCurve.points[s_DragCurvePt].t, curCurve.points[s_DragCurvePt].v);
            }
            else {
                if (s_DragCurveDirty) RecordUndoHistoryIfChanged();
                s_DragCurvePt = -1;
                s_DragCurveDirty = false;
            }
        }

        // 제어 포인트 원형 노드 그리기
        for (int i = 0; i < (int)curCurve.points.size(); ++i) {
            ImVec2 sp = tvToScreen(curCurve.points[i].t, curCurve.points[i].v);
            bool hi = (i == hoveredPt || i == s_DragCurvePt);
            float rad = hi ? 5.2f : 4.0f;
            draw->AddCircleFilled(sp, rad, hi ? T.playheadColor : T.controlBg);
            draw->AddCircle(sp, rad, lineCol, 16, hi ? 2.0f : 1.5f);
        }

        draw->PopClipRect();
        draw->AddRect(cMin, cMax, T.depth3Border, 5.0f, 0, 1.0f);
        SetHoverHint(Tr("좌클릭: 제어 포인트 추가/드래그 이동 (최대 8개) | 우클릭: 포인트 삭제 (최소 2개).",
            "Left-Click: add or drag control points (up to 8) | Right-Click on point: delete (min 2)."));
    }

    // --- 2) Color Gradient Over Axis (X / Y / Z / Radial) ---
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s",
        Tr("공간 축 컬러 그라데이션 (Color over Axis)", "Color Gradient over Axis"));

    const char* colAxisKo[] = { "사용 안 함 (Off)", "X축 (Left -> Right)", "Y축 (Bottom -> Top)", "Z축 (Back -> Front)", "방사형 (Center -> Edge)" };
    const char* colAxisEn[] = { "Off", "X Axis (Left -> Right)", "Y Axis (Bottom -> Top)", "Z Axis (Back -> Front)", "Radial (Center -> Edge)" };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("##QMapColorAxis", &g_QuickMap.colorAxis, (u_app_language == 0) ? colAxisKo : colAxisEn, 5)) {
        g_QuickMap.revision++;
        RecordUndoHistoryIfChanged();
    }

    if (SliderFloatAuto("Quick Map Color Mix", &u_qmap_color_strength, 0.0f, 1.0f, 1.0f, "%.2f",
        Tr("공간 축 그라데이션 색상을 기본 파티클 색상과 블렌드하는 강도 (0.0 ~ 1.0).",
           "Blend strength of the spatial gradient color over base particle color (0.0 to 1.0)."))) {
        g_QuickMap.colorStrength = u_qmap_color_strength;
    }
    g_QuickMap.colorStrength = u_qmap_color_strength;

    if (g_QuickMap.colorStops.size() < 2) {
        g_QuickMap.colorStops = { {0.0f, {0.35f, 0.72f, 1.0f, 1.0f}}, {1.0f, {1.0f, 0.52f, 0.32f, 1.0f}} };
        g_QuickMap.revision++;
    }
    s_SelectedStop = std::clamp(s_SelectedStop, 0, (int)g_QuickMap.colorStops.size() - 1);

    // 인터랙티브 다중 스톱 컬러 그라데이션 바 + 하단 핀 마커
    {
        float barW = std::max(220.0f, ImGui::GetContentRegionAvail().x);
        float barH = 22.0f;
        float pinH = 16.0f;
        ImVec2 bMin = ImGui::GetCursorScreenPos();
        ImVec2 bMax = ImVec2(bMin.x + barW, bMin.y + barH);
        ImDrawList* draw = ImGui::GetWindowDrawList();

        DrawCheckerboardBackground(draw, bMin, bMax);

        auto stopToCol32 = [](const float rgba[4]) -> ImU32 {
            return IM_COL32(
                (int)std::round(std::clamp(rgba[0], 0.0f, 1.0f) * 255.0f),
                (int)std::round(std::clamp(rgba[1], 0.0f, 1.0f) * 255.0f),
                (int)std::round(std::clamp(rgba[2], 0.0f, 1.0f) * 255.0f),
                (int)std::round(std::clamp(rgba[3], 0.0f, 1.0f) * 255.0f));
        };

        const auto& stops = g_QuickMap.colorStops;
        if (stops.front().t > 0.001f) {
            ImU32 c0 = stopToCol32(stops.front().rgba);
            draw->AddRectFilled(bMin, ImVec2(bMin.x + stops.front().t * barW, bMax.y), c0);
        }
        for (size_t i = 0; i + 1 < stops.size(); ++i) {
            float x0 = bMin.x + stops[i].t * barW;
            float x1 = bMin.x + stops[i + 1].t * barW;
            ImU32 c0 = stopToCol32(stops[i].rgba);
            ImU32 c1 = stopToCol32(stops[i + 1].rgba);
            draw->AddRectFilledMultiColor(ImVec2(x0, bMin.y), ImVec2(x1, bMax.y), c0, c1, c1, c0);
        }
        if (stops.back().t < 0.999f) {
            ImU32 cLast = stopToCol32(stops.back().rgba);
            draw->AddRectFilled(ImVec2(bMin.x + stops.back().t * barW, bMin.y), bMax, cLast);
        }
        draw->AddRect(bMin, bMax, T.depth3Border, 3.0f, 0, 1.0f);

        ImGui::InvisibleButton("##QMapGradBar", ImVec2(barW, barH + pinH),
            ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        bool barHovered = ImGui::IsItemHovered();
        ImVec2 mpos = ImGui::GetMousePos();

        int hoveredStop = -1;
        float bestStopDx = 9.0f;
        for (int i = 0; i < (int)g_QuickMap.colorStops.size(); ++i) {
            float sx = bMin.x + g_QuickMap.colorStops[i].t * barW;
            float dx = std::abs(mpos.x - sx);
            if (dx < bestStopDx) { bestStopDx = dx; hoveredStop = i; }
        }

        if (barHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (hoveredStop >= 0) {
                s_SelectedStop = hoveredStop;
                s_DragStopIdx = hoveredStop;
                s_DragStopDirty = false;
            }
            else if ((int)g_QuickMap.colorStops.size() < 8) {
                float nt = std::clamp((mpos.x - bMin.x) / barW, 0.0f, 1.0f);
                QuickMapColorStop ns;
                ns.t = nt;
                EvaluateQuickMapColor(g_QuickMap, nt, ns.rgba);
                g_QuickMap.colorStops.push_back(ns);
                std::sort(g_QuickMap.colorStops.begin(), g_QuickMap.colorStops.end(),
                    [](const QuickMapColorStop& a, const QuickMapColorStop& b) { return a.t < b.t; });
                int newIdx = 0;
                float minD = 999.0f;
                for (int i = 0; i < (int)g_QuickMap.colorStops.size(); ++i) {
                    float d = std::abs(g_QuickMap.colorStops[i].t - nt);
                    if (d < minD) { minD = d; newIdx = i; }
                }
                s_SelectedStop = newIdx;
                s_DragStopIdx = newIdx;
                s_DragStopDirty = true;
                if (g_QuickMap.colorAxis == QMAP_COL_OFF) g_QuickMap.colorAxis = QMAP_COL_X;
                g_QuickMap.revision++;
            }
        }
        if (barHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && hoveredStop >= 0 && g_QuickMap.colorStops.size() > 2) {
            g_QuickMap.colorStops.erase(g_QuickMap.colorStops.begin() + hoveredStop);
            s_SelectedStop = std::clamp(s_SelectedStop, 0, (int)g_QuickMap.colorStops.size() - 1);
            s_DragStopIdx = -1;
            g_QuickMap.revision++;
            RecordUndoHistoryIfChanged();
        }
        if (s_DragStopIdx >= 0) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && s_DragStopIdx < (int)g_QuickMap.colorStops.size()) {
                float nt = std::clamp((mpos.x - bMin.x) / barW, 0.0f, 1.0f);
                float minT = (s_DragStopIdx == 0) ? 0.0f : (g_QuickMap.colorStops[s_DragStopIdx - 1].t + 0.01f);
                float maxT = (s_DragStopIdx == (int)g_QuickMap.colorStops.size() - 1) ? 1.0f : (g_QuickMap.colorStops[s_DragStopIdx + 1].t - 0.01f);
                g_QuickMap.colorStops[s_DragStopIdx].t = std::clamp(nt, minT, maxT);
                s_DragStopDirty = true;
                g_QuickMap.revision++;
            }
            else {
                if (s_DragStopDirty) RecordUndoHistoryIfChanged();
                s_DragStopIdx = -1;
                s_DragStopDirty = false;
            }
        }

        // 하단 스톱 핀 마커 렌더링
        for (int i = 0; i < (int)g_QuickMap.colorStops.size(); ++i) {
            float sx = bMin.x + g_QuickMap.colorStops[i].t * barW;
            float tipY = bMax.y + 1.0f;
            float basePinY = bMax.y + pinH - 2.0f;
            bool isSel = (i == s_SelectedStop);
            ImU32 fillC = stopToCol32(g_QuickMap.colorStops[i].rgba) | 0xFF000000;
            ImU32 rimC = isSel ? T.playheadColor : T.textPrimary;
            ImVec2 tri[3] = { ImVec2(sx, tipY), ImVec2(sx - 5.5f, basePinY), ImVec2(sx + 5.5f, basePinY) };
            draw->AddTriangleFilled(tri[0], tri[1], tri[2], fillC);
            draw->AddTriangle(tri[0], tri[1], tri[2], rimC, isSel ? 2.0f : 1.1f);
        }
        SetHoverHint(Tr("그라데이션 바 빈 곳 좌클릭: 색상 스톱 추가 (최대 8개) | 스톱 드래그: 위치 이동 | 우클릭: 삭제 (최소 2개).",
            "Left-Click empty bar: add color stop (up to 8) | Drag marker: reposition | Right-Click marker: delete (min 2)."));
    }

    if (s_SelectedStop >= 0 && s_SelectedStop < (int)g_QuickMap.colorStops.size()) {
        auto& selStop = g_QuickMap.colorStops[s_SelectedStop];
        char stopLbl[64];
        snprintf(stopLbl, sizeof(stopLbl), "%s #%d (%.0f%%)##QMapStopCol",
            Tr("선택 스톱", "Stop"), s_SelectedStop + 1, selStop.t * 100.0f);
        if (ImGui::ColorEdit4(stopLbl, selStop.rgba, ImGuiColorEditFlags_DisplayHSV | ImGuiColorEditFlags_AlphaBar)) {
            if (g_QuickMap.colorAxis == QMAP_COL_OFF) g_QuickMap.colorAxis = QMAP_COL_X;
            g_QuickMap.revision++;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
        ImGui::SameLine();
        if (DrawStudioButton("Pick##QMapStopPick", false, ImVec2(48.0f, 22.0f), BTN_ACTION,
            Tr("글로벌 화면 스포이드로 선택한 그라데이션 스톱 색상을 추출합니다.",
               "Pick the selected gradient stop color from anywhere on screen."))) {
            for (int k = 0; k < 4; ++k) s_QMapPickBuf[k] = selStop.rgba[k];
            s_QMapPickPending = true;
            s_QMapPickStopIdx = s_SelectedStop;
            StartGlobalEyedropper(s_QMapPickBuf);
        }
    }

    EndInspectorDepthSection(sec);
}

// ====================================================================================
// --- 10. 4단계 Inspector 섹션 (Disperse & Twist / Kaleidospace / Multi-Spherical / 1D FFT Audio React) ---
// ====================================================================================
inline void DrawInspectorDisperseTwistSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("분산 & 비틀림 (Disperse & Twist)###DisperseTwistHeader",
                               "Disperse & Twist###DisperseTwistHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("입자 분산 (Disperse · 가루 날리기)", "Disperse (3D Particle Scattering)"));
    SliderFloatAuto("Disperse Amount", &u_disperse_amount, 0.0f, 500.0f, 0.0f, "%.1f",
        Tr("입자별 3D 균일 구면 난수 방향으로 흩뿌리는 분산 거리 (0 ~ 500).", "3D uniform spherical random dispersion distance (0 to 500)."));
    SliderFloatAuto("Disperse Seed", &u_disperse_seed, 0.0f, 1000.0f, 1.0f, "%.1f",
        Tr("입자 분산 난수 시드 값.", "Random seed for 3D particle dispersion directions."));
    SliderFloatAuto("Disperse Layer Map Mask", &u_disperse_lmap_strength, 0.0f, 1.0f, 0.0f, "%.2f",
        Tr("Layer Map이 활성화된 경우 텍스처 밝기가 높은 영역부터 순차적으로 분산되도록 마스킹 (0=전체, 1=맵 밝기 비례).",
           "Masks dispersion by Layer Map luminance so bright regions disintegrate first (0 = uniform, 1 = full Layer Map mask)."));

    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("축 기준 비틀림 (Twist Torsion)", "Twist (Axis Torsion)"));
    const char* twistAxes[] = { "X Axis", "Y Axis", "Z Axis" };
    if (ImGui::Combo(Tr("비틀림 축 (Twist Axis)##TwistAxis", "Twist Axis##TwistAxis"), &u_twist_axis, twistAxes, 3)) {
        RecordUndoHistoryIfChanged();
    }
    SliderFloatAuto("Twist Amount", &u_twist_amount, -360.0f, 360.0f, 0.0f, "%.1f deg",
        Tr("선택한 축 좌표를 따라 나머지 두 축을 회전 비틀림 (-360 ~ 360 deg).", "Twists the perpendicular plane proportionally along the selected axis (-360 to 360 deg)."));
    EndInspectorDepthSection(sec);
}

inline void DrawInspectorKaleidoSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("칼레이도스페이스 (Kaleidospace · 3D 대칭/만화경)###KaleidoHeader",
                               "Kaleidospace (3D Mirror & Radial Symmetry)###KaleidoHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    const char* kaleidoModes[] = {
        "Off",
        "Mirror X",
        "Mirror XY",
        "Mirror XYZ",
        "Radial 6 (6-Fold Kaleidoscope)",
        "Radial 8 (8-Fold Kaleidoscope)"
    };
    if (ImGui::Combo(Tr("대칭 모드 (Mode)##KaleidoMode", "Symmetry Mode##KaleidoMode"), &u_kaleido_mode, kaleidoModes, IM_ARRAYSIZE(kaleidoModes))) {
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("3D 공간 미러링 또는 극좌표 각도 폴딩으로 만화경 대칭 구조를 생성합니다.",
        "Applies 3D axis mirroring or polar radial folding for symmetrical kaleidoscope geometry."));

    if (u_kaleido_mode != KALEIDO_OFF) {
        SliderFloatAuto("Kaleido Offset X", &u_kaleido_offset_x, -500.0f, 500.0f, 0.0f, "%.1f",
            Tr("대칭 기준 중심 X 오프셋.", "Kaleidospace symmetry center X offset."));
        SliderFloatAuto("Kaleido Offset Y", &u_kaleido_offset_y, -500.0f, 500.0f, 0.0f, "%.1f",
            Tr("대칭 기준 중심 Y 오프셋.", "Kaleidospace symmetry center Y offset."));
        SliderFloatAuto("Kaleido Offset Z", &u_kaleido_offset_z, -500.0f, 500.0f, 0.0f, "%.1f",
            Tr("대칭 기준 중심 Z 오프셋.", "Kaleidospace symmetry center Z offset."));
    }
    EndInspectorDepthSection(sec);
}

inline void DrawInspectorSphericalFieldsSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("다중 구형 필드 (Spherical Fields 1~4)###SphFieldsHeader",
                               "Spherical Fields (Multi-Slot 1..4)###SphFieldsHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    static int activeSlot = 0;
    for (int s = 0; s < MAX_SPHERICAL_FIELDS; ++s) {
        if (s > 0) ImGui::SameLine(0, 5.0f);
        char btnLbl[32];
        snprintf(btnLbl, sizeof(btnLbl), "Field %d##SFSlot%d", s + 1, s);
        if (DrawStudioButton(btnLbl, activeSlot == s, ImVec2(76.0f, 24.0f),
            g_SphericalFields[s].enabled ? BTN_TRANSPORT : BTN_TOOL,
            Tr("구형 필드 슬롯을 선택합니다 (활성화된 슬롯은 녹색 LED 표시).", "Select Spherical Field slot (enabled slots show active indicator)."))) {
            activeSlot = s;
        }
    }
    ImGui::SameLine(0, 8.0f);
    if (DrawStudioButton(Tr("초기화##SFResetAll", "Reset All##SFResetAll"), false, ImVec2(74.0f, 24.0f), BTN_ACTION,
        Tr("4개 구형 필드를 모두 기본값으로 초기화합니다.", "Reset all 4 spherical field slots to defaults."))) {
        ResetSphericalFieldsToDefault();
        RecordUndoHistoryIfChanged();
    }

    ImGui::Spacing();
    SphericalFieldSlot& sf = g_SphericalFields[activeSlot];
    ImGui::PushID(9400 + activeSlot);

    char enLbl[96];
    snprintf(enLbl, sizeof(enLbl), "%s %d##SFEn", Tr("구형 필드 활성화 · Field", "Enable Spherical Field"), activeSlot + 1);
    if (ImGui::Checkbox(enLbl, &sf.enabled)) {
        RecordUndoHistoryIfChanged();
    }

    char nameX[48], nameY[48], nameZ[48], nameR[48], nameS[48], nameF[48];
    snprintf(nameX, sizeof(nameX), "Field %d Pos X", activeSlot + 1);
    snprintf(nameY, sizeof(nameY), "Field %d Pos Y", activeSlot + 1);
    snprintf(nameZ, sizeof(nameZ), "Field %d Pos Z", activeSlot + 1);
    snprintf(nameR, sizeof(nameR), (activeSlot == 0) ? "Sphere Radius" : "Field %d Radius", activeSlot + 1);
    snprintf(nameS, sizeof(nameS), "Field %d Strength", activeSlot + 1);
    snprintf(nameF, sizeof(nameF), (activeSlot == 0) ? "Sphere Feather" : "Field %d Feather", activeSlot + 1);

    float defX = (activeSlot == 1) ? -180.0f : ((activeSlot == 2) ? 180.0f : 0.0f);
    float defY = (activeSlot == 3) ? 180.0f : 0.0f;
    float defR = (activeSlot == 0) ? 290.0f : 180.0f;
    float defS = (activeSlot == 3) ? -1.0f : 1.0f;
    float defF = (activeSlot == 0) ? 150.0f : 100.0f;

    SliderFloatAuto(nameX, &sf.posX, -600.0f, 600.0f, defX, "%.1f");
    SliderFloatAuto(nameY, &sf.posY, -600.0f, 600.0f, defY, "%.1f");
    SliderFloatAuto(nameZ, &sf.posZ, -600.0f, 600.0f, 0.0f, "%.1f");
    SliderFloatAuto(nameR, &sf.radius, 0.0f, 600.0f, defR, "%.1f");
    SliderFloatAuto(nameS, &sf.strength, -3.0f, 3.0f, defS, "%+.2f",
        Tr("양수(+): 밖으로 밀어내기(Repel) / 음수(-): 중심으로 끌어당기기(Attract).",
           "Positive (+): push particles outward (Repel). Negative (-): pull particles inward (Attract)."));
    SliderFloatAuto(nameF, &sf.feather, 1.0f, 300.0f, defF, "%.1f");
    if (activeSlot == 0) {
        SliderFloatAuto("React: Sphere", &u_react_sph, 0.0f, 150.0f, 60.0f, "%.1f",
            Tr("오디오 신호 강도에 따라 Field 1 구형 변위 반경이 실시간으로 팽창하는 감도.",
               "Audio-reactive radius expansion applied to Spherical Field 1."));
    }

    ImGui::PopID();
    EndInspectorDepthSection(sec);
}

inline void DrawInspectorAudioSpectrumSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("오디오 스펙트럼 반응 (Audio React · 1D FFT Spectrum)###AudioSpecHeader",
                               "Audio React (1D FFT Spectrum)###AudioSpecHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    // 실시간 256-bin 1D FFT 텍스처 + 선택 대역 [Freq Min .. Freq Max] 미니 프리뷰 바
    ImVec2 specMin = ImGui::GetCursorScreenPos();
    float specW = std::max(180.0f, ImGui::GetContentRegionAvail().x);
    float specH = 42.0f;
    ImVec2 specMax(specMin.x + specW, specMin.y + specH);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    DrawGlassPanelSurface(draw, specMin, specMax, T.canvasBg, T.border, 4.0f, T.sheenAlpha);
    draw->PushClipRect(ImVec2(specMin.x + 1.0f, specMin.y + 1.0f), ImVec2(specMax.x - 1.0f, specMax.y - 1.0f), true);

    float fMin = std::clamp(u_audio_freq_min, 0.0f, 0.99f);
    float fMax = std::clamp(std::max(u_audio_freq_max, fMin + 0.01f), 0.01f, 1.0f);
    float selX0 = specMin.x + fMin * specW;
    float selX1 = specMin.x + fMax * specW;
    draw->AddRectFilled(ImVec2(selX0, specMin.y + 1.0f), ImVec2(selX1, specMax.y - 1.0f), (T.accent & 0x00FFFFFF) | 0x26000000);

    const int barCount = 64;
    float bw = specW / (float)barCount;
    for (int i = 0; i < barCount; ++i) {
        int bIdx = std::clamp((i * AUDIO_FFT_TEX_BINS) / barCount, 0, AUDIO_FFT_TEX_BINS - 1);
        float amp = std::clamp(g_AudioFftGpuData[bIdx], 0.0f, 1.0f);
        float x0 = specMin.x + i * bw;
        float x1 = x0 + std::max(1.0f, bw - 1.0f);
        float frac = (float)i / (float)(barCount - 1);
        bool inRange = (frac >= fMin && frac <= fMax);
        ImU32 col = inRange ? T.accent : ((T.textSecondary & 0x00FFFFFF) | 0x70000000);
        float bh = amp * (specH - 6.0f);
        if (bh > 0.5f) {
            draw->AddRectFilled(ImVec2(x0, specMax.y - 2.0f - bh), ImVec2(x1, specMax.y - 2.0f), col);
        }
    }
    draw->AddLine(ImVec2(selX0, specMin.y + 1.0f), ImVec2(selX0, specMax.y - 1.0f), T.accent, 1.2f);
    draw->AddLine(ImVec2(selX1, specMin.y + 1.0f), ImVec2(selX1, specMax.y - 1.0f), T.accent, 1.2f);
    draw->PopClipRect();
    ImGui::Dummy(ImVec2(specW, specH + 4.0f));

    const char* mapAxes[] = { "X Axis (Left=Bass -> Right=Treble)", "Y Axis (Bottom=Bass -> Top=Treble)", "Z Axis (Back=Bass -> Front=Treble)", "Radial (Center=Bass -> Rim=Treble)" };
    if (ImGui::Combo(Tr("매핑 축 (Map Axis)##AudMapAxis", "Spectrum Map Axis##AudMapAxis"), &u_audio_map_axis, mapAxes, 4)) {
        RecordUndoHistoryIfChanged();
    }

    SliderFloatAuto("Spectrum Freq Min", &u_audio_freq_min, 0.0f, 0.99f, 0.0f, "%.2f",
        Tr("반응할 주파수 대역 시작점 (0.0 = 20Hz 저음).", "Lower bound of mapped FFT frequency range (0.0 = 20Hz sub-bass)."));
    SliderFloatAuto("Spectrum Freq Max", &u_audio_freq_max, 0.01f, 1.0f, 1.0f, "%.2f",
        Tr("반응할 주파수 대역 끝점 (1.0 = 20kHz 고음).", "Upper bound of mapped FFT frequency range (1.0 = 20kHz treble)."));
    if (u_audio_freq_max < u_audio_freq_min + 0.01f) u_audio_freq_max = std::min(1.0f, u_audio_freq_min + 0.01f);

    ImGui::Separator();
    SliderFloatAuto("Spec -> Displace", &u_audio_target_displace, 0.0f, 300.0f, 0.0f, "%.1f",
        Tr("위치별 주파수 진폭에 비례한 파티클 변위량.", "Per-particle spatial displacement driven by mapped FFT frequency bin."));
    SliderFloatAuto("Spec -> Size", &u_audio_target_size, 0.0f, 300.0f, 0.0f, "%.0f%%",
        Tr("위치별 주파수 진폭에 비례한 파티클 크기 확장 비율.", "Per-particle point size boost driven by mapped FFT frequency bin."));
    SliderFloatAuto("Spec -> Opacity", &u_audio_target_opacity, 0.0f, 100.0f, 0.0f, "%.0f%%",
        Tr("위치별 주파수 진폭에 따라 해당 영역의 입자가 밝게 드러나는 투명도 게이트 강도.", "Per-particle opacity modulation driven by mapped FFT frequency bin."));
    SliderFloatAuto("Spec -> Disperse", &u_audio_target_disperse, 0.0f, 300.0f, 0.0f, "%.1f",
        Tr("위치별 주파수 피크에서 입자를 3D 가루처럼 분산시키는 강도.", "Per-particle 3D dispersion burst driven by mapped FFT frequency bin."));
    EndInspectorDepthSection(sec);
}

// ====================================================================================
// --- 11. 9단계 범용 3D 씬 레이어 스택 UI (Form / Solid / Null / Adjustment + Parent-Child 계층) ---
// ====================================================================================
inline void DrawInspectorFormLayersBar() {
    EnsureActiveFormLayerValid();
    EnsureSceneLayerIdsValid();
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("3D 씬 레이어 스택 (Scene Layers · Parent-Child 계층)###FormLayersHeader",
                               "Scene Layer Stack (Form / Solid / Null / Adjustment)###FormLayersHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    bool canAdd = ((int)g_FormLayers.size() < MAX_FORM_LAYERS);
    bool canDel = ((int)g_FormLayers.size() > 1);
    bool canMoveUp = (active_form_layer_idx + 1 < (int)g_FormLayers.size());
    bool canMoveDown = (active_form_layer_idx > 0);

    // 1행: 레이어 타입별 생성 버튼 (+ Form / + Media / + Solid / + Null / + Adj / + PreC) — 폭에 따라 1줄 또는 균등 2줄(3+3) 자동 배치
    float flAvailW = std::max(180.0f, ImGui::GetContentRegionAvail().x);
    const float createGap = 5.0f;
    bool createSingleRow = (flAvailW >= 425.0f);
    float cBtnW = createSingleRow
        ? std::floor((flAvailW - 36.0f - createGap * 6.0f) / 6.0f)
        : std::floor((flAvailW - createGap * 2.0f) / 3.0f);
    cBtnW = std::max(52.0f, cBtnW);

    if (DrawStudioButton("+ Form##AddFormL", false, ImVec2(cBtnW, 24.0f), BTN_TRANSPORT,
        Tr("새 3D 파티클 Form 레이어를 스택 상단에 추가합니다.", "Add a new 3D particle Form Layer to the stack."), canAdd)) {
        AddNewSceneLayer(LAYER_FORM);
    }
    ImGui::SameLine(0, createGap);
    if (DrawStudioButton("+ Media##AddMediaL", false, ImVec2(cBtnW, 24.0f), BTN_TRANSPORT,
        Tr("새 독립 3D 이미지/비디오 미디어 레이어(LAYER_MEDIA)를 추가하고 타임라인에 배치합니다.", "Import an image or video as an independent 3D Media Layer synced to the Timeline."), canAdd && !isDialogOpen)) {
        g_TargetTrackForNewMedia = -1;
        RequestOpenFileAsync(14, "Visual Media (*.png;*.jpg;*.bmp;*.webp;*.mp4;*.mov;*.avi;*.mkv;*.webm)\0*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.mp4;*.avi;*.mov;*.mkv;*.webm\0All Files (*.*)\0*.*\0");
    }
    ImGui::SameLine(0, createGap);
    if (DrawStudioButton("+ Solid##AddSolidL", false, ImVec2(createSingleRow ? cBtnW : std::max(cBtnW, flAvailW - (cBtnW + createGap) * 2.0f), 24.0f), BTN_ACTION,
        Tr("새 3D 단색/그라데이션 평면(Solid) 레이어를 추가합니다.", "Add a new 3D Solid / Gradient plane layer."), canAdd)) {
        AddNewSceneLayer(LAYER_SOLID);
    }
    if (createSingleRow) ImGui::SameLine(0, createGap);
    if (DrawStudioButton("+ Null##AddNullL", false, ImVec2(cBtnW, 24.0f), BTN_STATE,
        Tr("여러 레이어나 3D 카메라를 묶어 제어하는 비렌더링 3D Null Object를 추가합니다.", "Add a non-rendered 3D Null Object controller for parenting layers or camera."), canAdd)) {
        AddNewSceneLayer(LAYER_NULL);
    }
    ImGui::SameLine(0, createGap);
    if (DrawStudioButton("+ Adj##AddAdjL", false, ImVec2(cBtnW, 24.0f), BTN_TOOL,
        Tr("아래쪽 모든 레이어에 색상·노출·글로우 후처리를 일괄 적용하는 Adjustment Layer를 추가합니다.", "Add an Adjustment Layer that applies post-processing to all layers below it."), canAdd)) {
        AddNewSceneLayer(LAYER_ADJUSTMENT);
    }
    ImGui::SameLine(0, createGap);
    if (DrawStudioButton("+ PreC##AddPreCompL", false, ImVec2(createSingleRow ? cBtnW : std::max(cBtnW, flAvailW - (cBtnW + createGap) * 2.0f), 24.0f), BTN_ACTION,
        Tr("중첩 Pre-Composition을 3D 평면 레이어로 배치합니다 (없으면 Pre-Comp 자동 생성).", "Insert a nested Pre-Composition as a 3D compositing layer."), canAdd)) {
        AddNewSceneLayer(LAYER_PRECOMP);
    }
    if (createSingleRow) {
        ImGui::SameLine(0, 6.0f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ColU32ToVec4(T.textSecondary), "%d/%d", (int)g_FormLayers.size(), MAX_FORM_LAYERS);
    }

    ImGui::Dummy(ImVec2(0.0f, 2.0f));
    // 2행: 순서 이동(Up/Down) / 복제 / 삭제 고정 크기 버튼 + (2줄 배치 시 레이어 카운트 우측 정렬)
    if (DrawStudioButton(Tr("위로##MoveUpL", "Up##MoveUpL"), false, ImVec2(58.0f, 23.0f), BTN_ACTION,
        Tr("선택 레이어를 합성 스택 위쪽(나중에 렌더링)으로 이동합니다.", "Move selected layer higher in the compositing stack."), canMoveUp)) {
        MoveActiveFormLayer(+1);
    }
    ImGui::SameLine(0, 5.0f);
    if (DrawStudioButton(Tr("아래로##MoveDnL", "Down##MoveDnL"), false, ImVec2(64.0f, 23.0f), BTN_ACTION,
        Tr("선택 레이어를 합성 스택 아래쪽(먼저 렌더링)으로 이동합니다.", "Move selected layer lower in the compositing stack."), canMoveDown)) {
        MoveActiveFormLayer(-1);
    }
    ImGui::SameLine(0, 5.0f);
    if (DrawStudioButton(Tr("복제##DupFormLayer", "Dup##DupFormLayer"), false, ImVec2(58.0f, 23.0f), BTN_ACTION,
        Tr("현재 선택된 레이어의 모든 설정을 복제해 새 레이어로 생성합니다.", "Duplicate the currently selected layer."), canAdd)) {
        DuplicateActiveFormLayer();
    }
    ImGui::SameLine(0, 5.0f);
    if (DrawStudioButton(Tr("삭제##DelFormLayer", "Delete##DelFormLayer"), false, ImVec2(62.0f, 23.0f), BTN_DANGER,
        Tr("현재 선택된 레이어를 삭제합니다 (자식 레이어의 Parent 연결은 자동 해제, 최소 1개 유지).", "Delete the selected layer (unparents children safely; minimum 1 layer kept)."), canDel)) {
        DeleteActiveFormLayer();
    }
    if (!createSingleRow) {
        char cntBuf[24];
        snprintf(cntBuf, sizeof(cntBuf), "%d/%d", (int)g_FormLayers.size(), MAX_FORM_LAYERS);
        float cntW = ImGui::CalcTextSize(cntBuf).x;
        float rightAvail = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x - ImGui::GetItemRectMax().x;
        if (rightAvail >= cntW + 8.0f) {
            ImGui::SameLine(0, std::max(8.0f, rightAvail - cntW - 2.0f));
        }
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ColU32ToVec4(T.textSecondary), "%s", cntBuf);
    }

    ImGui::Spacing();

    // 레이어 스택 목록 (위 -> 아래 순서: 인덱스가 높을수록 나중에 합성되는 상위 레이어)
    const char* typeShort[6] = { "FORM", "SOLID", "NULL", "ADJ", "PCMP", "MEDIA" };
    const char* blendShort[4] = { "ADD", "NRM", "SCR", "MUL" };
    for (int i = (int)g_FormLayers.size() - 1; i >= 0; --i) {
        ImGui::PushID(9700 + i);
        FormLayer& L = g_FormLayers[i];
        bool isActive = (i == active_form_layer_idx);
        int lType = std::clamp(L.layerType, 0, 5);
        float rowAvailW = std::max(180.0f, ImGui::GetContentRegionAvail().x);
        float rowTopY = ImGui::GetCursorScreenPos().y;

        // 눈(Visible) 토글 버튼 (고정 크기)
        if (DrawStudioButton(L.visible ? "O##VisEye" : "-##VisEye", L.visible, ImVec2(26.0f, 24.0f),
            L.visible ? BTN_TRANSPORT : BTN_TOOL,
            Tr("레이어 표시/숨김(눈) 토글.", "Toggle layer visibility (eye)."))) {
            L.visible = !L.visible;
            RecordUndoHistoryIfChanged();
        }
        ImGui::SameLine(0, 4.0f);

        ImU32 typeCol = (lType == LAYER_FORM) ? T.accent
            : ((lType == LAYER_SOLID) ? T.clipMediaBorder
            : ((lType == LAYER_NULL) ? T.semState
            : ((lType == LAYER_PRECOMP) ? T.clipAutoCurve
            : ((lType == LAYER_MEDIA) ? T.modOverlay : T.semPlay))));
        float typeBadgeW = ImGui::CalcTextSize(typeShort[lType]).x + 22.0f;
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, rowTopY + 2.0f));
        DrawGlassStatusBadge(typeShort[lType], typeCol, T.controlBg, T.border);
        ImGui::SameLine(0, 4.0f);

        const char* rightBadgeTxt = (lType == LAYER_NULL) ? "3D"
            : ((lType == LAYER_ADJUSTMENT) ? "FX" : blendShort[std::clamp(L.blendMode, 0, 3)]);
        float rightBadgeW = ImGui::CalcTextSize(rightBadgeTxt).x + 22.0f;

        int pIdx = FindSceneLayerIndexById(L.parentLayerId);
        std::string dispName = std::to_string(i + 1) + ". " + L.name;
        if (pIdx >= 0) {
            dispName += " [-> " + g_FormLayers[pIdx].name + "]";
        }
        if (L.maskEnabled) dispName += " [M]";
        if (L.trackMatteMode != MATTE_NONE) dispName += " [TM]";
        bool hasTlClip = false;
        int curCompId = g_Compositions[g_ActiveCompIdx].compId;
        if (lType != LAYER_NULL) {
            for (const auto& tc : g_PlaylistClips) {
                if ((tc.clipType == CLIP_LAYER || tc.clipType == CLIP_IMAGE || tc.clipType == CLIP_VIDEO)
                    && tc.linkedLayerId == L.layerId && tc.linkedCompId == curCompId) {
                    hasTlClip = true; break;
                }
            }
        }
        float extraBtnW = (lType != LAYER_NULL && !hasTlClip) ? (3.0f + 31.0f) : 0.0f;
        bool hasDimToggle = (lType != LAYER_ADJUSTMENT && lType != LAYER_NULL);
        float dimToggleW = hasDimToggle ? (3.0f + 28.0f) : 0.0f;
        // 우측 2D/3D 스위치 및 배지가 스크롤바/카드 경계에 절대 잘리지 않도록 실제 폭 합계를 정확히 차감
        float fixedUsedW = 26.0f + 4.0f + typeBadgeW + 4.0f + extraBtnW + dimToggleW + 4.0f + rightBadgeW + 2.0f;
        float nameBtnW = std::max(52.0f, rowAvailW - fixedUsedW);
        char lblBuf[240];
        snprintf(lblBuf, sizeof(lblBuf), "%s##SelFL", dispName.c_str());
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, rowTopY));
        if (DrawStudioButton(lblBuf, isActive, ImVec2(nameBtnW, 24.0f), isActive ? BTN_ACTION : BTN_TOOL,
            Tr("클릭해 이 씬 레이어를 편집 대상으로 선택합니다.", "Click to select this scene layer for editing."))) {
            if (!isActive) SelectFormLayer(i);
        }
        if (lType != LAYER_NULL && !hasTlClip) {
            ImGui::SameLine(0, 3.0f);
            ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, rowTopY));
            if (DrawStudioButton("+TL##AddLayerTlClip", false, ImVec2(31.0f, 24.0f), BTN_TRANSPORT,
                Tr("이 씬 레이어의 등장 구간 클립(1칸)을 타임라인에 배치합니다.", "Place a 1-cell timeline timing clip for this scene layer."))) {
                CreateLayerClipOnTimeline(L, curCompId, -1, false);
                SyncActiveCompFromGlobals();
                RecordUndoHistoryIfChanged();
            }
        }
        if (hasDimToggle) {
            ImGui::SameLine(0, 3.0f);
            ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, rowTopY));
            if (DrawStudioButton(L.is3DLayer ? "3D##DimSw" : "2D##DimSw", L.is3DLayer, ImVec2(28.0f, 24.0f),
                L.is3DLayer ? BTN_ACTION : BTN_TOOL,
                L.is3DLayer
                    ? Tr("3D 레이어 활성: 3D 카메라(Persp/Ortho, Orbit, FOV)와 3D 회전·조명의 영향을 받습니다. 클릭해 2D 화면 고정으로 전환.",
                         "3D Layer ON: Responds to 3D Camera (Persp/Ortho, Orbit, FOV), 3D rotation, and lights. Click to switch to screen-locked 2D.")
                    : Tr("2D 레이어 고정: 3D 카메라의 영향을 받지 않고 정면 화면에 고정됩니다(2D 위치/회전Z/스케일·마스크·이펙트 지원). 클릭해 3D로 전환.",
                         "2D Layer Locked: Unaffected by 3D Camera; stays fixed to the screen (supports 2D Pos/RotZ/Scale, Masks, and FX). Click to switch to 3D."))) {
                L.is3DLayer = !L.is3DLayer;
                SyncActiveCompFromGlobals();
                RecordUndoHistoryIfChanged();
            }
        }
        ImGui::SameLine(0, 4.0f);
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, rowTopY + 2.0f));
        if (lType == LAYER_NULL) {
            DrawGlassStatusBadge("3D", T.textSecondary, T.controlBg, T.border);
        }
        else if (lType == LAYER_ADJUSTMENT) {
            DrawGlassStatusBadge("FX", T.semPlay, T.controlBg, T.border);
        }
        else {
            DrawGlassStatusBadge(rightBadgeTxt,
                isActive ? T.accent : T.textSecondary, T.controlBg, T.border);
        }
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetWindowPos().x + ImGui::GetCursorPosX(), rowTopY + 24.0f));
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
        ImGui::PopID();
    }

    ImGui::Spacing();
    FormLayer& activeL = g_FormLayers[active_form_layer_idx];
    int activeType = std::clamp(activeL.layerType, 0, 5);

    // 활성 레이어 이름 & 블렌드 모드
    static char layerNameBuf[96] = { 0 };
    if (activeL.name != layerNameBuf) {
        std::strncpy(layerNameBuf, activeL.name.c_str(), sizeof(layerNameBuf) - 1);
        layerNameBuf[sizeof(layerNameBuf) - 1] = '\0';
    }
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::InputText(Tr("이름##ActiveLayerName", "Name##ActiveLayerName"), layerNameBuf, sizeof(layerNameBuf))) {
        activeL.name = layerNameBuf;
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

    if (activeType == LAYER_FORM || activeType == LAYER_SOLID || activeType == LAYER_PRECOMP || activeType == LAYER_MEDIA) {
        ImGui::SameLine(0, 8.0f);
        const char* blendNames[] = { "Additive", "Normal (Alpha)", "Screen", "Multiply" };
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##ActiveLayerBlend", &activeL.blendMode, blendNames, 4)) {
            RecordUndoHistoryIfChanged();
        }
        SetHoverHint(Tr("이 레이어의 3D 씬 합성 블렌드 모드 (Additive / Normal / Screen / Multiply).",
            "OpenGL blending mode for this layer in the 3D scene (Additive / Normal / Screen / Multiply)."));
    }

    // Parent-Child 계층 링크 선택 (자기 자신 및 자식 순환 참조 자동 차단)
    if (activeType != LAYER_ADJUSTMENT) {
        int curParentIdx = FindSceneLayerIndexById(activeL.parentLayerId);
        std::string parentPreview = (curParentIdx >= 0)
            ? (std::string("[") + typeShort[std::clamp(g_FormLayers[curParentIdx].layerType, 0, 5)] + "] " + g_FormLayers[curParentIdx].name)
            : std::string(Tr("없음 (월드 독립)", "None (World Root)"));
        if (ImGui::BeginCombo(Tr("부모 레이어 (Parent)##LayerParentCombo", "Parent Layer##LayerParentCombo"), parentPreview.c_str())) {
            bool isNone = (curParentIdx < 0);
            if (ImGui::Selectable(Tr("없음 (월드 독립)##ParentNone", "None (World Root)##ParentNone"), isNone)) {
                activeL.parentLayerId = -1;
                RecordUndoHistoryIfChanged();
            }
            for (int pi = 0; pi < (int)g_FormLayers.size(); ++pi) {
                const FormLayer& cand = g_FormLayers[pi];
                if (cand.layerId == activeL.layerId) continue;
                if (cand.layerType == LAYER_ADJUSTMENT) continue;
                if (WouldCreateParentCycle(activeL.layerId, cand.layerId)) continue;
                bool sel = (activeL.parentLayerId == cand.layerId);
                char optBuf[160];
                snprintf(optBuf, sizeof(optBuf), "[%s] %s##ParOpt%d", typeShort[std::clamp(cand.layerType, 0, 5)], cand.name.c_str(), cand.layerId);
                if (ImGui::Selectable(optBuf, sel)) {
                    activeL.parentLayerId = cand.layerId;
                    RecordUndoHistoryIfChanged();
                }
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        SetHoverHint(Tr("부모 레이어(예: Null Object)에 연결하면 부모의 이동·회전·크기 변환이 실시간으로 상속됩니다.",
            "Parent this layer to another layer (e.g. Null Object) to inherit its 3D world transform hierarchy."));
        if (curParentIdx >= 0) {
            Mat4f curW = ComputeLayerWorldMatrix(active_form_layer_idx);
            Vec3f wp = TransformPoint3(curW, { 0.0f, 0.0f, 0.0f });
            ImGui::TextColored(ColU32ToVec4(T.semState), "%s %s  |  World (%.0f, %.0f, %.0f)",
                Tr("상속 중:", "Inheriting:"), g_FormLayers[curParentIdx].name.c_str(), wp.x, wp.y, wp.z);
        }
    }

    // 공통 3D Transform & Opacity (Null Object는 3D Transform이 핵심이므로 자동 펼침, Adjustment는 Opacity만 표시)
    if (activeType != LAYER_ADJUSTMENT) {
        ImGuiTreeNodeFlags xformFlags = (activeType == LAYER_NULL) ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None;
        const char* xformHdr = (!activeL.is3DLayer && activeType != LAYER_NULL)
            ? Tr("레이어 2D 트랜스폼 (Pos X/Y · Rot Z · Scale · Opacity)###LayerXformNode",
                 "Layer 2D Transform (Pos X/Y / Rot Z / Scale / Opacity)###LayerXformNode")
            : Tr("레이어 3D 트랜스폼 (Anchor · Pos · Rot · Scale · Opacity)###LayerXformNode",
                 "Layer 3D Transform (Anchor / Pos / Rot / Scale / Opacity)###LayerXformNode");
        if (ImGui::TreeNodeEx(xformHdr, xformFlags)) {
            if (DrawStudioButton(Tr("트랜스폼 초기화##ResetLXform", "Reset Transform##ResetLXform"), false, ImVec2(138.0f, 22.0f), BTN_ACTION,
                Tr("현재 레이어의 Anchor, Position, Rotation, Scale, Opacity를 기본값으로 되돌립니다.",
                   "Reset Anchor, Position, Rotation, Scale, and Opacity of the active layer to defaults."))) {
                u_layer_anchor_x = u_layer_anchor_y = u_layer_anchor_z = 0.0f;
                u_layer_pos_x = u_layer_pos_y = u_layer_pos_z = 0.0f;
                u_layer_rot_x = u_layer_rot_y = u_layer_rot_z = 0.0f;
                u_layer_scale = 1.0f;
                u_layer_scale_x = u_layer_scale_y = u_layer_scale_z = 100.0f;
                u_layer_opacity = 100.0f;
                u_layer_glow_weight = (activeType == LAYER_MEDIA || activeType == LAYER_SOLID) ? 0.0f : 1.0f;
                SyncGlobalsToFormLayer(activeL);
                RecordUndoHistoryIfChanged();
            }
            ImGui::Spacing();
            SliderFloatAuto("Layer Pos X", &u_layer_pos_x, -1200.0f, 1200.0f, 0.0f, "%.1f");
            SliderFloatAuto("Layer Pos Y", &u_layer_pos_y, -1200.0f, 1200.0f, 0.0f, "%.1f");
            SliderFloatAuto("Layer Pos Z", &u_layer_pos_z, -1200.0f, 1200.0f, 0.0f, "%.1f");
            ImGui::Separator();
            SliderFloatAuto("Layer Rot X", &u_layer_rot_x, -180.0f, 180.0f, 0.0f, "%.1f deg");
            SliderFloatAuto("Layer Rot Y", &u_layer_rot_y, -180.0f, 180.0f, 0.0f, "%.1f deg");
            SliderFloatAuto("Layer Rot Z", &u_layer_rot_z, -180.0f, 180.0f, 0.0f, "%.1f deg");
            ImGui::Separator();
            SliderFloatAuto("Layer Scale X", &u_layer_scale_x, 5.0f, 500.0f, 100.0f, "%.1f%%");
            SliderFloatAuto("Layer Scale Y", &u_layer_scale_y, 5.0f, 500.0f, 100.0f, "%.1f%%");
            SliderFloatAuto("Layer Scale Z", &u_layer_scale_z, 5.0f, 500.0f, 100.0f, "%.1f%%");
            ImGui::Separator();
            SliderFloatAuto("Layer Anchor X", &u_layer_anchor_x, -1200.0f, 1200.0f, 0.0f, "%.1f");
            SliderFloatAuto("Layer Anchor Y", &u_layer_anchor_y, -1200.0f, 1200.0f, 0.0f, "%.1f");
            SliderFloatAuto("Layer Anchor Z", &u_layer_anchor_z, -1200.0f, 1200.0f, 0.0f, "%.1f");
            if (activeType != LAYER_NULL) {
                ImGui::Separator();
                SliderFloatAuto("Layer Opacity", &u_layer_opacity, 0.0f, 100.0f, 100.0f, "%.1f%%");
                float defGlowW = (activeType == LAYER_MEDIA || activeType == LAYER_SOLID) ? 0.0f : 1.0f;
                SliderFloatAuto("Layer Glow Weight", &u_layer_glow_weight, 0.0f, 2.5f, defGlowW, "%.2f x",
                    Tr("이 레이어가 Optical Glow 버퍼에 기여하는 광량 가중치 (일반 미디어·솔리드 기본 0.0).", "Glow emission weight contributed by this layer (0.0 default for Media/Solid)."));
            }
            ImGui::TreePop();
        }
    }

    // 타입별 전용 속성 UI (Solid / Null / Adjustment)
    if (activeType == LAYER_SOLID) {
        ImGui::Separator();
        ImGui::TextColored(ColU32ToVec4(T.clipMediaBorder), "%s", Tr("3D 솔리드 / 그라데이션 평면 속성 (Solid Layer)", "3D Solid / Gradient Plane Properties"));
        SliderFloatAuto("Solid Width", &u_solid_w, 20.0f, 2400.0f, 600.0f, "%.1f");
        SliderFloatAuto("Solid Height", &u_solid_h, 20.0f, 2400.0f, 400.0f, "%.1f");
        if (ImGui::ColorEdit4(Tr("기본 색상##SolidCol1", "Primary Color##SolidCol1"), u_solid_color, ImGuiColorEditFlags_AlphaBar)) {}
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
        ImGui::SameLine();
        if (DrawStudioButton("Pick##SolidPick1", false, ImVec2(48.0f, 22.0f), BTN_ACTION)) {
            StartGlobalEyedropper(u_solid_color);
        }
        if (ImGui::Checkbox(Tr("수직 그라데이션 사용 (Vertical Gradient)##SolidGradChk", "Enable Vertical Gradient##SolidGradChk"), &u_solid_grad_en)) {
            RecordUndoHistoryIfChanged();
        }
        if (u_solid_grad_en) {
            if (ImGui::ColorEdit4(Tr("하단 색상##SolidCol2", "Bottom Color##SolidCol2"), u_solid_color2, ImGuiColorEditFlags_AlphaBar)) {}
            if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
            ImGui::SameLine();
            if (DrawStudioButton("Pick##SolidPick2", false, ImVec2(48.0f, 22.0f), BTN_ACTION)) {
                StartGlobalEyedropper(u_solid_color2);
            }
        }
    }
    else if (activeType == LAYER_NULL) {
        ImGui::Separator();
        int childCnt = 0;
        for (const auto& L : g_FormLayers) {
            if (L.parentLayerId == activeL.layerId) ++childCnt;
        }
        bool camAttached = (u_cam_parent_layer_id == activeL.layerId);
        ImGui::TextColored(ColU32ToVec4(T.semState), "%s (%d %s%s)",
            Tr("3D Null 컨트롤러 — 연결된 자식:", "3D Null Controller — Attached children:"),
            childCnt, Tr("개 레이어", "layer(s)"),
            camAttached ? Tr(" + 3D 카메라", " + 3D Camera") : "");
        DrawWrappedHintText(T.textSecondary,
            Tr("화면에 렌더링되지 않으며, 뷰포트 기즈모 [W/E/R] 또는 Layer Transform으로 모든 자식·카메라를 함께 제어합니다.",
               "Not rendered directly. Move/Rotate/Scale this Null via Viewport Gizmo [W/E/R] or Layer Transform to drive children & Camera."));
    }
    else if (activeType == LAYER_ADJUSTMENT) {
        ImGui::Separator();
        ImGui::TextColored(ColU32ToVec4(T.semPlay), "%s", Tr("보정 레이어 후처리 (Adjustment Layer · 하위 스택 전체 적용)", "Adjustment Layer Grading (Applies to All Layers Below)"));
        if (DrawStudioButton(Tr("보정값 초기화##ResetAdjBtn", "Reset Grade##ResetAdjBtn"), false, ImVec2(124.0f, 22.0f), BTN_ACTION)) {
            u_adj_brightness = 0.0f; u_adj_contrast = 1.0f; u_adj_hue_shift = 0.0f;
            u_adj_saturation = 1.0f; u_adj_exposure = 0.0f; u_adj_glow_boost = 0.0f; u_layer_opacity = 100.0f;
            SyncGlobalsToFormLayer(activeL);
            RecordUndoHistoryIfChanged();
        }
        ImGui::Spacing();
        SliderFloatAuto("Layer Opacity", &u_layer_opacity, 0.0f, 100.0f, 100.0f, "%.1f%%",
            Tr("보정 레이어의 혼합 강도 (0% = 원본, 100% = 전체 적용).", "Effect blend opacity (0% = bypass, 100% = full grade)."));
        SliderFloatAuto("Adj Exposure", &u_adj_exposure, -3.0f, 3.0f, 0.0f, "%+.2f EV");
        SliderFloatAuto("Adj Brightness", &u_adj_brightness, -1.0f, 1.0f, 0.0f, "%+.2f");
        SliderFloatAuto("Adj Contrast", &u_adj_contrast, 0.0f, 3.0f, 1.0f, "%.2f");
        SliderFloatAuto("Adj Hue Shift", &u_adj_hue_shift, -180.0f, 180.0f, 0.0f, "%+.1f deg");
        SliderFloatAuto("Adj Saturation", &u_adj_saturation, 0.0f, 3.0f, 1.0f, "%.2f");
        SliderFloatAuto("Adj Glow Boost", &u_adj_glow_boost, -1.0f, 3.0f, 0.0f, "%+.2f",
            Tr("하위 레이어들의 Optical Glow 방출 에너지를 증폭(+)하거나 억제(-)합니다.",
               "Boosts (+) or suppresses (-) Optical Glow emission from all layers below."));
    }
    else if (activeType == LAYER_PRECOMP) {
        EnsureCompositionsInitialized();
        ImGui::Separator();
        ImGui::TextColored(ColU32ToVec4(T.clipAutoCurve), "%s", Tr("중첩 프리컴프 레이어 (Pre-Composition Layer)", "Nested Pre-Composition Layer"));
        int curCompId = g_Compositions[g_ActiveCompIdx].compId;
        int selIdx = FindCompositionIndexById(u_precomp_source_id);
        std::string preview = (selIdx >= 0 && !WouldCreateCompCycle(curCompId, u_precomp_source_id))
            ? g_Compositions[selIdx].name
            : std::string(Tr("소스 없음", "No Source Pre-Comp"));
        ImGui::SetNextItemWidth(std::max(100.0f, ImGui::GetContentRegionAvail().x - 166.0f));
        if (ImGui::BeginCombo(Tr("소스 컴프##PreCompLayerSrc", "Source Comp##PreCompLayerSrc"), preview.c_str())) {
            for (int ci = 0; ci < (int)g_Compositions.size(); ++ci) {
                const auto& cand = g_Compositions[ci];
                if (WouldCreateCompCycle(curCompId, cand.compId)) continue;
                bool sel = (u_precomp_source_id == cand.compId);
                char opt[128];
                snprintf(opt, sizeof(opt), "%s##PCLS%d", cand.name.c_str(), cand.compId);
                if (ImGui::Selectable(opt, sel)) {
                    u_precomp_source_id = cand.compId;
                    RecordUndoHistoryIfChanged();
                }
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        SameLineIfFits(86.0f, 6.0f);
        if (DrawStudioButton(Tr("열기##OpenPreCompBtn", "Open##OpenPreCompBtn"), false, ImVec2(86.0f, 22.0f), BTN_TRANSPORT,
            Tr("선택한 Pre-Comp 편집 탭으로 바로 이동합니다.", "Switch directly to editing the referenced Pre-Comp."), selIdx >= 0)) {
            SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
            SwitchActiveComposition(selIdx);
            EndInspectorDepthSection(sec);
            return;
        }
        SliderFloatAuto("Solid Width", &u_solid_w, 20.0f, 2400.0f, 960.0f, "%.1f",
            Tr("3D 공간에 배치되는 Pre-Comp 평면 가로 크기.", "3D plane width of this nested Pre-Comp."));
        SliderFloatAuto("Solid Height", &u_solid_h, 20.0f, 2400.0f, 540.0f, "%.1f",
            Tr("3D 공간에 배치되는 Pre-Comp 평면 세로 크기.", "3D plane height of this nested Pre-Comp."));
    }
    else if (activeType == LAYER_MEDIA) {
        ImGui::Separator();
        ImGui::TextColored(ColU32ToVec4(T.modOverlay), "%s (%s)",
            Tr("독립 3D 미디어 레이어 (Image / Video Layer)", "Independent 3D Media Layer"),
            u_media_is_video ? "Video" : "Image");
        if (!u_media_path.empty()) {
            std::string shortMed = GetShortFileName(u_media_path);
            char medBuf[256];
            snprintf(medBuf, sizeof(medBuf), "%s: %s", Tr("파일", "File"), shortMed.c_str());
            DrawClippedTextWithTooltip(T.textSecondary, medBuf, u_media_path.c_str());
        }
        else {
            DrawWrappedHintText(T.semState, Tr("미디어 파일이 지정되지 않았습니다.", "No media file assigned."));
        }
        if (DrawStudioButton(Tr("미디어 교체...##ReplaceMediaL", "Replace Media...##ReplaceMediaL"), false, ImVec2(142.0f, 24.0f), BTN_ACTION,
            Tr("이 3D 미디어 레이어의 이미지 또는 비디오 파일을 교체합니다.", "Replace the image or video file for this 3D Media Layer."), !isDialogOpen)) {
            RequestOpenFileAsync(15, "Visual Media (*.png;*.jpg;*.bmp;*.webp;*.mp4;*.mov;*.avi;*.mkv;*.webm)\0*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.mp4;*.avi;*.mov;*.mkv;*.webm\0All Files (*.*)\0*.*\0");
        }
        SameLineIfFits(128.0f, 6.0f);
        if (DrawStudioButton(Tr("개별 크롭 편집##CropMediaL", "Crop Media...##CropMediaL"), show_crop_window, ImVec2(128.0f, 24.0f), BTN_TOOL,
            Tr("이 미디어 레이어의 개별 크롭 영역(mediaUvMin/Max)을 편집합니다.", "Edit per-layer crop UV region for this Media Layer."), !u_media_path.empty())) {
            show_crop_window = !show_crop_window;
        }
        ImGui::Spacing();
        const char* fitModesKo[] = {
            "꽉 채우기 / 커버 (Cover)",
            "비율 유지 맞춤 (Contain)",
            "화면 늘리기 (Stretch)",
            "원본 픽셀 크기 (Native Size)"
        };
        const char* fitModesEn[] = {
            "Cover (Fill Viewport)",
            "Contain (Fit Inside)",
            "Stretch (Fill Frame)",
            "Native Size (1:1 Pixels)"
        };
        if (ImGui::Combo(Tr("비율 맞춤##MediaFitCmb", "Fit Mode##MediaFitCmb"), &u_media_fit_mode,
            (u_app_language == 0) ? fitModesKo : fitModesEn, 4)) {
            RecordUndoHistoryIfChanged();
        }
        if (u_media_is_video) {
            const float spdPresets[6] = { 0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 4.0f };
            const char* spdLbls[6] = { "0.25x", "0.5x", "1x", "1.5x", "2x", "4x" };
            ImGui::TextColored(ColU32ToVec4(T.textSecondary), "%s", Tr("배속 프리셋:", "Speed Presets:"));
            for (int pi = 0; pi < 6; ++pi) {
                if (pi > 0) SameLineIfFits(44.0f, 4.0f);
                bool isCur = (std::abs(u_media_playback_speed - spdPresets[pi]) < 0.01f);
                char pId[32]; snprintf(pId, sizeof(pId), "%s##MedSpdP%d", spdLbls[pi], pi);
                if (DrawStudioButton(pId, isCur, ImVec2(44.0f, 22.0f), isCur ? BTN_TRANSPORT : BTN_TOOL)) {
                    u_media_playback_speed = spdPresets[pi];
                    activeL.mediaPlaybackSpeed = u_media_playback_speed;
                    SyncVideoClipDurationsForLayer(activeL.layerId, u_media_playback_speed);
                    SyncActiveCompFromGlobals();
                    RecordUndoHistoryIfChanged();
                }
            }
            if (SliderFloatAuto("Media Playback Speed", &u_media_playback_speed, 0.1f, 8.0f, 1.0f, "%.2fx",
                Tr("이 비디오 레이어의 재생 배속 (0.1x ~ 8.0x). 변경 시 타임라인 클립 길이가 원본 길이/배속으로 자동 동기화됩니다.",
                   "Playback speed multiplier (0.1x to 8.0x). Automatically updates timeline video clip length to origDuration / speed."))) {
                u_media_playback_speed = u_advanced_mode ? std::max(0.05f, u_media_playback_speed) : std::clamp(u_media_playback_speed, 0.1f, 8.0f);
                activeL.mediaPlaybackSpeed = u_media_playback_speed;
                SyncVideoClipDurationsForLayer(activeL.layerId, u_media_playback_speed);
            }
            if (ImGui::Checkbox(Tr("역재생 (Reverse Playback)##MediaRevChk", "Reverse Playback##MediaRevChk"), &u_media_reverse)) {
                activeL.mediaReverse = u_media_reverse;
                SyncActiveCompFromGlobals();
                RecordUndoHistoryIfChanged();
            }
            SetHoverHint(Tr("비디오를 끝 프레임에서 시작 프레임 방향으로 역재생합니다 (실시간 프리뷰 & 오프라인 Export 동일 지원).",
                "Plays video frames backward from end to start (identical in real-time preview and offline Export)."));
            SliderFloatAuto("Media Time Offset", &u_media_time_offset, -120.0f, 120.0f, 0.0f, "%.2f s",
                Tr("타임라인 클립 시작점 대비 비디오 내부 시간 오프셋 (초).", "Additional internal video timestamp offset in seconds."));
            if (ImGui::Checkbox(Tr("비디오 반복 재생 (Loop Video)##MediaLoopChk", "Loop Video##MediaLoopChk"), &u_media_loop)) {
                RecordUndoHistoryIfChanged();
            }
        }
    }

    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    SyncActiveCompFromGlobals();
    EndInspectorDepthSection(sec);
}

// ====================================================================================
// --- 10단계: Layer Mask (Shape & Bezier Path) & Track Matte (Alpha / Luma) 섹션 ---
// ====================================================================================
inline void DrawInspectorMaskAndTrackMatteSections() {
    EnsureActiveFormLayerValid();
    FormLayer& activeL = g_FormLayers[active_form_layer_idx];
    if (activeL.layerType == LAYER_NULL) return;
    const StudioThemePalette& T = GetTheme();

    // 1) Layer Mask 섹션 (기본 접힘)
    {
        const char* hdr = Tr("레이어 마스크 (Layer Mask · Shape / Bezier)###LayerMaskHeader",
                             "Layer Mask (Shape & Bezier Path)###LayerMaskHeader");
        auto sec = BeginInspectorDepthSection(hdr);
        if (sec.open) {
            if (ImGui::Checkbox(Tr("마스크 활성화 (Enable Mask)##MaskEnChk", "Enable Layer Mask##MaskEnChk"), &u_mask_enabled)) {
                if (!u_mask_enabled) u_mask_edit_mode = false;
                RecordUndoHistoryIfChanged();
            }
            ImGui::SameLine(0, 10.0f);
            if (DrawStudioButton(u_mask_edit_mode ? Tr("편집 중 (Viewport)##MaskEd", "Editing Path##MaskEd") : Tr("뷰포트 편집##MaskEd", "Edit Path##MaskEd"),
                u_mask_edit_mode, ImVec2(126.0f, 22.0f), u_mask_edit_mode ? BTN_TRANSPORT : BTN_ACTION,
                Tr("활성화 시 Composition View 위에서 마스크 윤곽과 베지어/폴리곤 제어점을 직접 드래그·추가·삭제할 수 있습니다.",
                   "When active, edit mask outline and Polygon/Bezier control points directly in Composition View."), u_mask_enabled)) {
                u_mask_edit_mode = !u_mask_edit_mode;
            }

            if (u_mask_enabled) {
                const char* shapeKo[] = { "사각형 (Rectangle)", "타원 / 원 (Ellipse)", "다각형 / 베지어 경로 (Polygon / Bezier)" };
                const char* shapeEn[] = { "Rectangle", "Ellipse / Circle", "Polygon / Bezier Path" };
                if (ImGui::Combo(Tr("모양##MaskShapeCmb", "Shape##MaskShapeCmb"), &u_mask_shape, (u_app_language == 0) ? shapeKo : shapeEn, 3)) {
                    RecordUndoHistoryIfChanged();
                }

                const char* modeKo[] = { "더하기 (Add · 내부 표시)", "빼기 (Subtract · 내부 투명)" };
                const char* modeEn[] = { "Add (Reveal Inside)", "Subtract (Cut Out Inside)" };
                if (ImGui::Combo(Tr("모드##MaskModeCmb", "Mode##MaskModeCmb"), &u_mask_mode, (u_app_language == 0) ? modeKo : modeEn, 2)) {
                    RecordUndoHistoryIfChanged();
                }

                if (u_mask_shape == MASK_POLYGON) {
                    if (ImGui::Checkbox(Tr("부드러운 베지어 곡선 보간 (Smooth Bezier)##MaskBezChk", "Smooth Bezier Curve##MaskBezChk"), &u_mask_smooth_bezier)) {
                        RecordUndoHistoryIfChanged();
                    }
                    SameLineIfFits(98.0f, 8.0f);
                    if (DrawStudioButton(Tr("경로 초기화##ResetMaskPts", "Reset Path##ResetMaskPts"), false, ImVec2(98.0f, 22.0f), BTN_ACTION)) {
                        activeL.maskPoints = DefaultMaskPolygonPoints();
                        RecordUndoHistoryIfChanged();
                    }
                    char maskHintBuf[220];
                    snprintf(maskHintBuf, sizeof(maskHintBuf), "%s (%d/%d)",
                        Tr("* 뷰포트 편집 ON: 좌클릭 드래그 이동 · 빈곳 좌클릭 점 추가 · 우클릭 점 삭제",
                           "* Edit Path ON: Left-drag point, Left-click canvas to add, Right-click point to delete"),
                        (int)activeL.maskPoints.size(), MAX_MASK_POINTS);
                    DrawWrappedHintText(T.textSecondary, maskHintBuf);
                }

                ImGui::Separator();
                SliderFloatAuto("Mask Feather", &u_mask_feather, 0.0f, 200.0f, 12.0f, "%.1f px");
                SliderFloatAuto("Mask Expansion", &u_mask_expansion, -100.0f, 100.0f, 0.0f, "%+.1f px");
                SliderFloatAuto("Mask Opacity", &u_mask_opacity, 0.0f, 100.0f, 100.0f, "%.1f%%");
                ImGui::Separator();
                SliderFloatAuto("Mask Pos X", &u_mask_pos_x, -1.0f, 1.0f, 0.0f, "%+.3f");
                SliderFloatAuto("Mask Pos Y", &u_mask_pos_y, -1.0f, 1.0f, 0.0f, "%+.3f");
                if (u_mask_shape != MASK_POLYGON) {
                    SliderFloatAuto("Mask Scale X", &u_mask_scale_x, 5.0f, 250.0f, 60.0f, "%.1f%%");
                    SliderFloatAuto("Mask Scale Y", &u_mask_scale_y, 5.0f, 250.0f, 60.0f, "%.1f%%");
                }
                SliderFloatAuto("Mask Rotation", &u_mask_rotation, -180.0f, 180.0f, 0.0f, "%.1f deg");
            }

            SyncGlobalsToFormLayer(activeL);
            SyncActiveCompFromGlobals();
            EndInspectorDepthSection(sec);
        }
    }

    // 2) Track Matte 섹션 (기본 접힘)
    {
        const char* hdr = Tr("트랙 매트 (Track Matte · Alpha / Luma)###TrackMatteHeader",
                             "Track Matte (Alpha / Luma Matte)###TrackMatteHeader");
        auto sec = BeginInspectorDepthSection(hdr);
        if (sec.open) {
            const char* matteKo[] = {
                "사용 안 함 (None)",
                "알파 매트 (Alpha Matte)",
                "알파 반전 매트 (Alpha Inverted)",
                "루마 매트 (Luma Matte)",
                "루마 반전 매트 (Luma Inverted)"
            };
            const char* matteEn[] = {
                "None",
                "Alpha Matte",
                "Alpha Inverted Matte",
                "Luma Matte",
                "Luma Inverted Matte"
            };
            if (ImGui::Combo(Tr("매트 모드##TrackMatteMode", "Matte Mode##TrackMatteMode"), &u_track_matte_mode, (u_app_language == 0) ? matteKo : matteEn, 5)) {
                RecordUndoHistoryIfChanged();
            }
            SetHoverHint(Tr("지정된 소스 레이어의 투명도(Alpha) 또는 밝기(Luma)로 현재 레이어를 실시간 마스킹합니다.",
                "Mask this layer using the Alpha or Luminance of a source layer."));

            if (u_track_matte_mode != MATTE_NONE) {
                const char* typeShort[6] = { "FORM", "SOLID", "NULL", "ADJ", "PCMP", "MEDIA" };
                int srcIdx = FindSceneLayerIndexById(u_track_matte_source_id);
                std::string srcPreview = (srcIdx >= 0)
                    ? (std::string("[") + typeShort[std::clamp(g_FormLayers[srcIdx].layerType, 0, 5)] + "] " + g_FormLayers[srcIdx].name)
                    : std::string(Tr("자동: 바로 위 레이어 (Layer Above)", "Auto: Layer Directly Above"));
                if (ImGui::BeginCombo(Tr("매트 소스##TrackMatteSrc", "Matte Source##TrackMatteSrc"), srcPreview.c_str())) {
                    if (ImGui::Selectable(Tr("자동: 바로 위 레이어##MatteAutoAbove", "Auto: Layer Directly Above##MatteAutoAbove"), u_track_matte_source_id < 0)) {
                        u_track_matte_source_id = -1;
                        RecordUndoHistoryIfChanged();
                    }
                    for (int si = 0; si < (int)g_FormLayers.size(); ++si) {
                        const auto& cand = g_FormLayers[si];
                        if (cand.layerId == activeL.layerId) continue;
                        if (cand.layerType == LAYER_NULL || cand.layerType == LAYER_ADJUSTMENT) continue;
                        bool sel = (u_track_matte_source_id == cand.layerId);
                        char opt[160];
                        snprintf(opt, sizeof(opt), "[%s] %s##TMSrc%d", typeShort[std::clamp(cand.layerType, 0, 5)], cand.name.c_str(), cand.layerId);
                        if (ImGui::Selectable(opt, sel)) {
                            u_track_matte_source_id = cand.layerId;
                            RecordUndoHistoryIfChanged();
                        }
                        if (sel) ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }

                if (ImGui::Checkbox(Tr("매트 소스 레이어 화면 출력 자동 숨김##MatteAutoHide", "Auto-Hide Matte Source Layer##MatteAutoHide"), &u_track_matte_hide_source)) {
                    RecordUndoHistoryIfChanged();
                }
                SetHoverHint(Tr("체크 시 매트 소스로 사용 중인 레이어는 최종 캔버스에 직접 그려지지 않고 매트 계산 전용으로만 렌더링됩니다.",
                    "When checked, the matte source layer is hidden from direct canvas output and rendered strictly into the matte buffer."));
            }

            SyncGlobalsToFormLayer(activeL);
            SyncActiveCompFromGlobals();
            EndInspectorDepthSection(sec);
        }
    }
}

inline void DrawInspectorLightsAndShadowletsSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("3D 조명 & 섀도우렛 (3D Lights & Shadowlets)###3DLightsHeader",
                               "3D Lights & Shadowlets###3DLightsHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    int activeCount = 0;
    for (int l = 0; l < MAX_SCENE_LIGHTS; ++l) {
        if (g_SceneLights[l].enabled) ++activeCount;
    }
    char statusBuf[64];
    if (activeCount == 0) {
        snprintf(statusBuf, sizeof(statusBuf), "%s", Tr("비조명 Unlit (0/4 · 기존 색감 유지)", "Unlit Mode (0/4 · Original Look)"));
    }
    else {
        snprintf(statusBuf, sizeof(statusBuf), "%s (%d/4)", Tr("3D 라이팅 활성", "3D Lighting Active"), activeCount);
    }
    DrawGlassStatusBadge(statusBuf, activeCount > 0 ? T.semPlay : T.textSecondary,
        activeCount > 0 ? T.tintPlayBg : T.controlBg, T.border);
    ImGui::Spacing();

    static int selLight = 0;
    for (int l = 0; l < MAX_SCENE_LIGHTS; ++l) {
        if (l > 0) ImGui::SameLine(0, 5.0f);
        char btnLbl[32];
        snprintf(btnLbl, sizeof(btnLbl), "Light %d##LSlot%d", l + 1, l);
        if (DrawStudioButton(btnLbl, selLight == l, ImVec2(72.0f, 24.0f),
            g_SceneLights[l].enabled ? BTN_TRANSPORT : BTN_TOOL,
            Tr("3D 조명 슬롯을 선택합니다 (활성화된 조명은 녹색 LED 표시).", "Select 3D Light slot (enabled lights show active indicator)."))) {
            selLight = l;
        }
    }
    ImGui::SameLine(0, 6.0f);
    if (DrawStudioButton(Tr("초기화##LResetAll", "Reset##LResetAll"), false, ImVec2(64.0f, 24.0f), BTN_ACTION,
        Tr("모든 조명과 Shadowlets를 기본값(Unlit)으로 초기화합니다.", "Reset all lights and Shadowlets to defaults (Unlit)."))) {
        ResetSceneLightsToDefault();
        RecordUndoHistoryIfChanged();
    }

    ImGui::Spacing();
    SceneLight& lt = g_SceneLights[selLight];
    ImGui::PushID(9800 + selLight);

    char enLbl[96];
    snprintf(enLbl, sizeof(enLbl), "%s %d##LightEn", Tr("조명 활성화 · Light", "Enable Light"), selLight + 1);
    if (ImGui::Checkbox(enLbl, &lt.enabled)) {
        RecordUndoHistoryIfChanged();
    }

    const char* lightTypes[] = { "Point Light (Omni)", "Spot Light (Directional Cone)" };
    if (ImGui::Combo(Tr("조명 타입##LType", "Light Type##LType"), &lt.type, lightTypes, 2)) {
        RecordUndoHistoryIfChanged();
    }
    if (ImGui::ColorEdit3(Tr("조명 색상##LCol", "Light Color##LCol"), lt.color)) {}
    if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

    char nmInt[36], nmFall[36], nmX[36], nmY[36], nmZ[36], nmTx[36], nmTy[36], nmTz[36], nmCone[36], nmFea[36];
    snprintf(nmInt, sizeof(nmInt), "Light %d Intensity", selLight + 1);
    snprintf(nmFall, sizeof(nmFall), "Light %d Falloff", selLight + 1);
    snprintf(nmX, sizeof(nmX), "Light %d Pos X", selLight + 1);
    snprintf(nmY, sizeof(nmY), "Light %d Pos Y", selLight + 1);
    snprintf(nmZ, sizeof(nmZ), "Light %d Pos Z", selLight + 1);
    snprintf(nmTx, sizeof(nmTx), "Light %d Target X", selLight + 1);
    snprintf(nmTy, sizeof(nmTy), "Light %d Target Y", selLight + 1);
    snprintf(nmTz, sizeof(nmTz), "Light %d Target Z", selLight + 1);
    snprintf(nmCone, sizeof(nmCone), "Light %d Cone Angle", selLight + 1);
    snprintf(nmFea, sizeof(nmFea), "Light %d Spot Feather", selLight + 1);

    SliderFloatAuto(nmInt, &lt.intensity, 0.0f, 5.0f, 1.6f, "%.2f");
    SliderFloatAuto(nmFall, &lt.falloffDist, 50.0f, 4000.0f, 1000.0f, "%.0f");
    SliderFloatAuto(nmX, &lt.posX, -2000.0f, 2000.0f, (selLight == 0 ? -260.0f : (selLight == 1 ? 320.0f : 0.0f)), "%.1f");
    SliderFloatAuto(nmY, &lt.posY, -2000.0f, 2000.0f, (selLight == 0 ? 260.0f : (selLight == 1 ? 140.0f : (selLight == 2 ? 420.0f : -280.0f))), "%.1f");
    SliderFloatAuto(nmZ, &lt.posZ, -2000.0f, 2500.0f, (selLight == 0 ? 480.0f : 300.0f), "%.1f");

    if (lt.type == LIGHT_SPOT) {
        SliderFloatAuto(nmTx, &lt.targetX, -1500.0f, 1500.0f, 0.0f, "%.1f");
        SliderFloatAuto(nmTy, &lt.targetY, -1500.0f, 1500.0f, 0.0f, "%.1f");
        SliderFloatAuto(nmTz, &lt.targetZ, -1500.0f, 1500.0f, 0.0f, "%.1f");
        SliderFloatAuto(nmCone, &lt.spotConeAngle, 5.0f, 120.0f, 42.0f, "%.1f deg");
        SliderFloatAuto(nmFea, &lt.spotFeather, 0.01f, 1.0f, 0.35f, "%.2f");
    }
    ImGui::PopID();

    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("전역 환경광 (Global Ambient)", "Global Ambient Light"));
    SliderFloatAuto("Ambient Intensity", &u_ambient_intensity, 0.0f, 2.0f, 0.18f, "%.2f");
    if (ImGui::ColorEdit3(Tr("환경광 색상##AmbCol", "Ambient Color##AmbCol"), u_ambient_color)) {}
    if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("섀도우렛 (Shadow Map 3x3 PCF)", "Shadowlets (Shadow Map 3x3 PCF)"));
    if (ImGui::Checkbox(Tr("Shadowlets 활성화##ShadEn", "Enable Shadowlets##ShadEn"), &u_shadowlets_enabled)) {
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("첫 번째 활성 3D 광원 시점의 512x512 오프스크린 Shadow Map과 3x3 PCF 필터링으로 앞선 파티클 층에 가려진 입체 그림자를 실시간 렌더링합니다 (OFF 시 GPU 부하 0).",
        "Renders an offscreen 512x512 Shadow Map from the primary active 3D light and applies 3x3 PCF filtering for real volumetric particle shadowing (zero GPU cost when OFF)."));
    if (u_shadowlets_enabled) {
        SliderFloatAuto("Shadowlets Opacity", &u_shadowlets_opacity, 0.0f, 1.0f, 0.65f, "%.2f");
        SliderFloatAuto("Shadowlets Radius", &u_shadowlets_radius, 20.0f, 1500.0f, 240.0f, "%.0f");
        if (ImGui::ColorEdit3(Tr("그림자 틴트##ShadCol", "Shadow Tint##ShadCol"), u_shadowlets_color)) {}
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
    }
    EndInspectorDepthSection(sec);
}

inline void DrawInspectorFluidWindSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("유체 & 바람 물리 (Fluid & Wind Physics)###FluidWindHeader",
                               "Fluid & Wind Physics###FluidWindHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("방향성 바람 (Directional Wind)", "Directional Wind"));
    SliderFloatAuto("Wind X", &u_wind_x, -500.0f, 500.0f, 0.0f, "%.1f /s",
        Tr("X축 방향 바람 벡터 (Disperse와 함께 올리면 가루가 바람 방향으로 날아감).",
           "X-axis wind velocity (combines with Disperse to blow disintegrating particles)."));
    SliderFloatAuto("Wind Y", &u_wind_y, -500.0f, 500.0f, 0.0f, "%.1f /s",
        Tr("Y축 방향 바람 벡터.", "Y-axis wind velocity."));
    SliderFloatAuto("Wind Z", &u_wind_z, -500.0f, 500.0f, 0.0f, "%.1f /s",
        Tr("Z축 깊이 방향 바람 벡터.", "Z-axis wind velocity."));
    SliderFloatAuto("Wind Affect Disperse", &u_wind_affect_disperse, 0.0f, 1.0f, 0.70f, "%.2f",
        Tr("Disperse된 입자에 바람을 얼마나 집중 적용할지 조절 (1.0 = 분산된 가루만 바람에 날림, 0.0 = 전체 바람 드리프트).",
           "Controls how strongly wind pushes dispersed particles (1.0 = dispersed particles only, 0.0 = global wind drift)."));

    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("유체 소용돌이 (Fluid Turbulence · 3D Curl Noise)", "Fluid Turbulence (3D Curl Noise)"));
    if (ImGui::Checkbox(Tr("유체 소용돌이 활성화##FluidEn", "Enable Fluid Turbulence##FluidEn"), &u_fluid_enabled)) {
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("발산 없는 3D Curl Noise 회전 벡터 필드로 연기·유체 소용돌이 흐름을 생성합니다.",
        "Divergence-free 3D Curl Noise vortex field for smooth smoke and fluid swirling motion."));

    if (u_fluid_enabled) {
        SliderFloatAuto("Fluid Strength", &u_fluid_strength, 0.0f, 400.0f, 60.0f, "%.1f");
        SliderFloatAuto("Fluid Scale", &u_fluid_scale, 0.0005f, 0.03f, 0.006f, "%.4f");
        SliderFloatAuto("Fluid Speed", &u_fluid_speed, 0.0f, 10.0f, 1.2f, "%.2f");
        SliderFloatAuto("Fluid Swirl", &u_fluid_swirl, 0.0f, 3.0f, 1.0f, "%.2f",
            Tr("소용돌이 회전성/2단 어드벡션 강도.", "Vortex swirl curl advection intensity."));
    }
    EndInspectorDepthSection(sec);
}

inline void DrawInspectorCameraSection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("3D 카메라 & 피사계 심도 (3D Camera & Depth of Field)###3DCamDofHeader",
                               "3D Camera & Depth of Field###3DCamDofHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    if (DrawStudioButton(Tr("카메라 초기화##ResetCamBtn", "Reset Camera##ResetCamBtn"), false, ImVec2(142.0f, 26.0f), BTN_ACTION,
        Tr("카메라 위치·타겟·FOV·Roll·초점 거리를 기본 구도로 되돌립니다.", "Reset camera position, target, FOV, roll, and focus distance to default framing."))) {
        Reset3DCameraToDefault();
        RecordUndoHistoryIfChanged();
    }
    ImGui::SameLine(0, 8.0f);
    if (DrawStudioButton(Tr("중심 초점 맞춤##FocusCenterBtn", "Focus on Center##FocusCenterBtn"), false, ImVec2(150.0f, 26.0f), BTN_STATE,
        Tr("타겟을 원점(0, 0, 0)으로 맞추고 DOF 초점 거리를 현재 카메라-원점 거리로 자동 설정합니다.",
           "Center Target at (0, 0, 0) and set DOF Focus Distance to the exact distance from the camera to origin."))) {
        u_cam_target_x = 0.0f;
        u_cam_target_y = 0.0f;
        u_cam_target_z = 0.0f;
        Vec3f eye = { u_cam_pos_x, u_cam_pos_y, u_cam_pos_z };
        u_cam_focus_dist = std::clamp(Vec3Length(eye), 10.0f, 4000.0f);
        RecordUndoHistoryIfChanged();
    }

    ImGui::Spacing();
    {
        EnsureSceneLayerIdsValid();
        const char* typeTag[6] = { "FORM", "SOLID", "NULL", "ADJ", "PCMP", "MEDIA" };
        int cpIdx = FindSceneLayerIndexById(u_cam_parent_layer_id);
        std::string camParLbl = (cpIdx >= 0)
            ? (std::string("[") + typeTag[std::clamp(g_FormLayers[cpIdx].layerType, 0, 5)] + "] " + g_FormLayers[cpIdx].name)
            : std::string(Tr("없음 (독립 카메라)", "None (Free Camera)"));
        if (ImGui::BeginCombo(Tr("카메라 부모 (Parent Layer)##CamParentCombo", "Camera Parent Layer##CamParentCombo"), camParLbl.c_str())) {
            if (ImGui::Selectable(Tr("없음 (독립 카메라)##CamParNone", "None (Free Camera)##CamParNone"), cpIdx < 0)) {
                u_cam_parent_layer_id = -1;
                RecordUndoHistoryIfChanged();
            }
            for (int pi = 0; pi < (int)g_FormLayers.size(); ++pi) {
                const auto& cand = g_FormLayers[pi];
                if (cand.layerType == LAYER_ADJUSTMENT) continue;
                bool sel = (u_cam_parent_layer_id == cand.layerId);
                char opt[160];
                snprintf(opt, sizeof(opt), "[%s] %s##CamParOpt%d", typeTag[std::clamp(cand.layerType, 0, 5)], cand.name.c_str(), cand.layerId);
                if (ImGui::Selectable(opt, sel)) {
                    u_cam_parent_layer_id = cand.layerId;
                    RecordUndoHistoryIfChanged();
                }
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        SetHoverHint(Tr("3D 카메라를 Null Object 등에 연결(Parent)하면 Null 회전·이동만으로 시네마틱 궤도 카메라 워크를 제어할 수 있습니다.",
            "Parent the 3D Camera to a Null Object (or any 3D layer) to drive smooth orbital/dolly camera rigs."));
    }
    ImGui::Spacing();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("카메라 위치 (Camera Position)", "Camera Position"));
    SliderFloatAuto("Camera Pos X", &u_cam_pos_x, -3000.0f, 3000.0f, 0.0f, "%.1f",
        Tr("3D 카메라 X 좌표 (우클릭으로 오토메이션 클립 생성)", "3D Camera X coordinate (Right-click to create Automation Clip)."));
    SliderFloatAuto("Camera Pos Y", &u_cam_pos_y, -3000.0f, 3000.0f, 0.0f, "%.1f",
        Tr("3D 카메라 Y 좌표 (우클릭으로 오토메이션 클립 생성)", "3D Camera Y coordinate (Right-click to create Automation Clip)."));
    SliderFloatAuto("Camera Pos Z", &u_cam_pos_z, -3000.0f, 3000.0f, DEFAULT_CAM_POS_Z, "%.1f",
        Tr("3D 카메라 Z 좌표 (우클릭으로 오토메이션 클립 생성)", "3D Camera Z coordinate (Right-click to create Automation Clip)."));

    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("주시 지점 (Target / Point of Interest)", "Target (Point of Interest)"));
    SliderFloatAuto("Camera Target X", &u_cam_target_x, -2000.0f, 2000.0f, 0.0f, "%.1f",
        Tr("카메라 타겟 X 좌표 (우클릭으로 오토메이션 클립 생성)", "Camera LookAt target X coordinate (Right-click to create Automation Clip)."));
    SliderFloatAuto("Camera Target Y", &u_cam_target_y, -2000.0f, 2000.0f, 0.0f, "%.1f",
        Tr("카메라 타겟 Y 좌표 (우클릭으로 오토메이션 클립 생성)", "Camera LookAt target Y coordinate (Right-click to create Automation Clip)."));
    SliderFloatAuto("Camera Target Z", &u_cam_target_z, -2000.0f, 2000.0f, 0.0f, "%.1f",
        Tr("카메라 타겟 Z 좌표 (우클릭으로 오토메이션 클립 생성)", "Camera LookAt target Z coordinate (Right-click to create Automation Clip)."));

    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("렌즈 · 투영 및 클리핑 (Lens, Projection & Clipping)", "Lens, Projection & Clipping"));
    SliderFloatAuto("Persp <-> Ortho", &u_ortho_blend, 0.0f, 1.0f, 0.0f, "%.2f",
        Tr("3D 원근 투영(0.0)과 평면 직교 투영(1.0) 사이를 부드럽게 전환합니다.",
           "Blend smoothly between 3D Perspective (0.0) and flat Orthographic projection (1.0)."));
    SliderFloatAuto("Camera FOV", &u_cam_fov, 10.0f, 120.0f, 45.0f, "%.1f deg",
        Tr("수직 화각 (10 ~ 120 deg). 낮을수록 망원, 높을수록 광각 효과.", "Vertical Field of View (10 to 120 deg). Lower = telephoto, higher = wide angle."));
    SliderFloatAuto("Camera Roll", &u_cam_roll, -180.0f, 180.0f, 0.0f, "%.1f deg",
        Tr("시선 축 기준 카메라 기울기 회전 (-180 ~ 180 deg).", "Camera roll rotation around the view axis (-180 to 180 deg)."));
    SliderFloatAuto("Camera Near Clip", &u_cam_near, 0.5f, 500.0f, 1.0f, "%.1f",
        Tr("근거리 클리핑 평면 거리.", "Near clipping plane distance."));
    SliderFloatAuto("Camera Far Clip", &u_cam_far, 500.0f, 20000.0f, 5000.0f, "%.0f",
        Tr("원거리 클리핑 평면 거리.", "Far clipping plane distance."));
    u_cam_far = std::max(u_cam_far, u_cam_near + 10.0f);

    ImGui::Separator();
    ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("피사계 심도 (Depth of Field / Bokeh)", "Depth of Field (DOF / Bokeh)"));
    if (ImGui::Checkbox(Tr("피사계 심도 활성화 (Enable DOF)##CamDofEnable", "Enable Depth of Field (DOF)##CamDofEnable"), &u_cam_dof_enabled)) {
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("초점 거리에서 멀어진 파티클을 부드럽게 확장·보케 처리하고 에너지를 보존합니다.",
        "Expands out-of-focus particles into soft energy-conserving bokeh discs based on distance from the focal plane."));

    SliderFloatAuto("DOF Focus Distance", &u_cam_focus_dist, 10.0f, 4000.0f, DEFAULT_CAM_POS_Z, "%.1f",
        Tr("선명하게 초점이 맞는 카메라로부터의 거리.", "Distance from the camera where particles remain tack sharp."));
    SliderFloatAuto("DOF Aperture", &u_cam_aperture, 0.0f, 100.0f, 15.0f, "%.1f",
        Tr("조리개 개방 강도 (0 ~ 100). 클수록 아웃포커싱 보케가 강해집니다.", "Lens aperture intensity (0 to 100). Higher values produce stronger out-of-focus bokeh."));
    SliderFloatAuto("DOF Blur Scale", &u_cam_dof_blur_scale, 0.1f, 4.0f, 1.0f, "%.2f x",
        Tr("CoC 보케 확산 배율 조절.", "Circle of Confusion bokeh expansion scale multiplier."));

    DrawWrappedHintText(T.textSecondary,
        Tr("뷰포트 조작: Alt+좌드래그 Orbit · Alt+중간/Shift+좌 Pan · Alt+우/휠 Dolly",
           "Viewport: Alt+LMB Orbit · Alt+MMB/Shift+LMB Pan · Alt+RMB/Wheel Dolly"));
    EndInspectorDepthSection(sec);
}

// ====================================================================================
// --- 7단계-D: Visibility (Near / Far Fade, Vanish & Far Color Fog) ---
// ====================================================================================
inline void DrawInspectorVisibilitySection() {
    const StudioThemePalette& T = GetTheme();
    const char* headerLbl = Tr("가시성 & 원거리 안개 (Visibility · Near / Far Fade)###VisibilityHeader",
                               "Visibility (Near / Far Fade & Depth Fog)###VisibilityHeader");
    auto sec = BeginInspectorDepthSection(headerLbl);
    if (!sec.open) return;

    if (ImGui::Checkbox(Tr("근/원거리 가시성 페이드 활성화##VisEnable", "Enable Near / Far Visibility##VisEnable"), &u_vis_enabled)) {
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("카메라로부터의 뷰 깊이(Depth)에 따라 근거리/원거리 파티클을 부드럽게 페이드아웃하고 소멸 구간 입자를 GPU에서 조기 클리핑합니다.",
        "Smoothly fades particles by camera view depth and early-culls vanished particles on GPU to reduce overdraw."));

    SliderFloatAuto("Vis Near Vanish", &u_vis_near_vanish, 0.0f, 2000.0f, 20.0f, "%.1f",
        Tr("이 거리보다 카메라에 가까운 입자는 완전히 투명(소멸) 처리됩니다.",
           "Particles closer than this distance completely vanish."));
    SliderFloatAuto("Vis Near Fade", &u_vis_near_fade, 0.0f, 3000.0f, 100.0f, "%.1f",
        Tr("Near Vanish ~ Near Fade 구간에서 0% -> 100%로 부드럽게 나타납니다.",
           "Smoothly fades particles in from Near Vanish to Near Fade."));
    if (u_vis_near_fade < u_vis_near_vanish + 1.0f) u_vis_near_fade = u_vis_near_vanish + 1.0f;

    SliderFloatAuto("Vis Far Fade", &u_vis_far_fade, 50.0f, 8000.0f, 1500.0f, "%.1f",
        Tr("이 거리보다 멀어지면 파티클이 서서히 페이드아웃(및 안개 혼합)되기 시작합니다.",
           "Distance where far fade-out (and optional Far Color Fog) begins."));
    if (u_vis_far_fade < u_vis_near_fade) u_vis_far_fade = u_vis_near_fade;

    SliderFloatAuto("Vis Far Vanish", &u_vis_far_vanish, 100.0f, 10000.0f, 3000.0f, "%.1f",
        Tr("이 거리보다 먼 입자는 완전히 소멸되어 GPU 오버드로우를 절약합니다.",
           "Particles beyond this distance vanish completely and are culled before rasterization."));
    if (u_vis_far_vanish < u_vis_far_fade + 1.0f) u_vis_far_vanish = u_vis_far_fade + 1.0f;

    ImGui::Separator();
    if (ImGui::Checkbox(Tr("원거리 대기 안개 (Far Color Fog)##VisFogEn", "Far Color Fog (Atmospheric Depth)##VisFogEn"), &u_vis_far_color_fog)) {
        RecordUndoHistoryIfChanged();
    }
    SetHoverHint(Tr("원거리 페이드 구간(Far Fade ~ Far Vanish)의 파티클 색상을 지정한 안개 색상으로 서서히 혼합해 공간 깊이감을 높입니다.",
        "Blends particle color toward the Fog Color across Far Fade to Far Vanish for atmospheric depth."));

    if (u_vis_far_color_fog) {
        if (ImGui::ColorEdit3(Tr("안개 색상 (Fog Color)##VisFogCol", "Fog Color##VisFogCol"), u_vis_fog_color)) {}
        if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
        ImGui::SameLine();
        if (DrawStudioButton("Pick##VisFogPick", false, ImVec2(48.0f, 22.0f), BTN_ACTION,
            Tr("글로벌 화면 스포이드로 원거리 안개 색상을 추출합니다.",
               "Pick Far Fog Color from anywhere on screen."))) {
            StartGlobalEyedropper(u_vis_fog_color);
        }
    }

    EndInspectorDepthSection(sec);
}

inline void HandleCompositionCameraInteraction(ImVec2 previewMin, ImVec2 previewMax, bool previewHovered) {
    static int camDragMode = 0; // 0: None, 1: Orbit, 2: Pan, 3: Dolly
    static bool camDragChanged = false;
    static ImVec2 camLastMouse = ImVec2(0.0f, 0.0f);

    // Color Pick, 렌더링 중, 팝업 열림 상태에서는 간섭 차단
    if (isRendering || isColorPicking || g_GlobalEyedropper.active || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        camDragMode = 0;
        camDragChanged = false;
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    float viewH = std::max(64.0f, previewMax.y - previewMin.y);

    if (previewHovered && io.KeyAlt) {
        g_HoverHintText = Tr("3D 카메라: Alt+좌드래그(Orbit) | Alt+중간 또는 Alt+Shift+좌드래그(Pan) | Alt+우드래그 또는 Alt+휠(Dolly)",
                             "3D Camera: Alt+LMB Drag (Orbit) | Alt+MMB or Alt+Shift+LMB Drag (Pan) | Alt+RMB Drag or Alt+Wheel (Dolly)");

        // Alt + 마우스 휠: Target 방향 Dolly
        if (io.MouseWheel != 0.0f && camDragMode == 0) {
            Vec3f eye = { u_cam_pos_x, u_cam_pos_y, u_cam_pos_z };
            Vec3f tgt = { u_cam_target_x, u_cam_target_y, u_cam_target_z };
            Vec3f off = eye - tgt;
            float dist = Vec3Length(off);
            Vec3f dir = (dist > 1e-4f) ? (off * (1.0f / dist)) : Vec3f{ 0.0f, 0.0f, 1.0f };
            float newDist = std::clamp(std::max(20.0f, dist) * std::pow(0.88f, io.MouseWheel), 20.0f, 4500.0f);
            Vec3f newEye = tgt + dir * newDist;
            u_cam_pos_x = newEye.x;
            u_cam_pos_y = newEye.y;
            u_cam_pos_z = newEye.z;
            RecordUndoHistoryIfChanged();
        }

        if (camDragMode == 0) {
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle) || (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && io.KeyShift)) {
                camDragMode = 2; // Pan
                camDragChanged = false;
                camLastMouse = io.MousePos;
            }
            else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                camDragMode = 1; // Orbit
                camDragChanged = false;
                camLastMouse = io.MousePos;
            }
            else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                camDragMode = 3; // Dolly
                camDragChanged = false;
                camLastMouse = io.MousePos;
            }
        }
    }

    if (camDragMode != 0) {
        bool stillHeld = (camDragMode == 1 && ImGui::IsMouseDown(ImGuiMouseButton_Left))
            || (camDragMode == 2 && (ImGui::IsMouseDown(ImGuiMouseButton_Middle) || ImGui::IsMouseDown(ImGuiMouseButton_Left)))
            || (camDragMode == 3 && ImGui::IsMouseDown(ImGuiMouseButton_Right));

        if (stillHeld) {
            float dx = io.MousePos.x - camLastMouse.x;
            float dy = io.MousePos.y - camLastMouse.y;
            camLastMouse = io.MousePos;

            if (camDragMode == 1) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            else if (camDragMode == 2) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
            else if (camDragMode == 3) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);

            if (std::abs(dx) > 0.01f || std::abs(dy) > 0.01f) {
                camDragChanged = true;
                Vec3f eye = { u_cam_pos_x, u_cam_pos_y, u_cam_pos_z };
                Vec3f tgt = { u_cam_target_x, u_cam_target_y, u_cam_target_z };
                Vec3f off = eye - tgt;
                float dist = std::max(20.0f, Vec3Length(off));

                if (camDragMode == 1) { // Orbit around Target
                    Vec3f dir = Vec3Normalize(off, { 0.0f, 0.0f, 1.0f });
                    float yaw = std::atan2(dir.x, dir.z) - dx * 0.0065f;
                    float pitch = std::asin(std::clamp(dir.y, -0.998f, 0.998f)) + dy * 0.0065f;
                    pitch = std::clamp(pitch, -1.52f, 1.52f);
                    float cp = std::cos(pitch);
                    Vec3f newOff = { dist * cp * std::sin(yaw), dist * std::sin(pitch), dist * cp * std::cos(yaw) };
                    Vec3f newEye = tgt + newOff;
                    u_cam_pos_x = newEye.x;
                    u_cam_pos_y = newEye.y;
                    u_cam_pos_z = newEye.z;
                }
                else if (camDragMode == 2) { // Pan Camera & Target together
                    Vec3f r, u, f;
                    ComputeCameraBasis(r, u, f);
                    float tanHf = std::tan(std::clamp(u_cam_fov, 10.0f, 120.0f) * 0.5f * (PI_F / 180.0f));
                    float panScale = (2.0f * dist * tanHf) / viewH;
                    Vec3f shift = r * (-dx * panScale) + u * (dy * panScale);
                    u_cam_pos_x += shift.x;    u_cam_pos_y += shift.y;    u_cam_pos_z += shift.z;
                    u_cam_target_x += shift.x; u_cam_target_y += shift.y; u_cam_target_z += shift.z;
                }
                else if (camDragMode == 3) { // Dolly along view axis
                    Vec3f dir = Vec3Normalize(off, { 0.0f, 0.0f, 1.0f });
                    float delta = (dx - dy) * 0.0055f;
                    float newDist = std::clamp(dist * std::exp(-delta), 20.0f, 4500.0f);
                    Vec3f newEye = tgt + dir * newDist;
                    u_cam_pos_x = newEye.x;
                    u_cam_pos_y = newEye.y;
                    u_cam_pos_z = newEye.z;
                }
            }
        }
        else {
            if (camDragChanged) {
                RecordUndoHistoryIfChanged();
            }
            camDragMode = 0;
            camDragChanged = false;
        }
    }
}

// ====================================================================================
// --- 11B. 9단계 뷰포트 3D 인터랙티브 기즈모 (Move [W] / Rotate [E] / Scale [R]) ---
// ====================================================================================
inline bool ProjectWorldToViewport(Vec3f worldP, ImVec2 imgMin, ImVec2 imgMax, ImVec2& outScreen, float& outViewDepth) {
    float vx = g_LastFrameCamViewMat.m[0] * worldP.x + g_LastFrameCamViewMat.m[4] * worldP.y + g_LastFrameCamViewMat.m[8]  * worldP.z + g_LastFrameCamViewMat.m[12];
    float vy = g_LastFrameCamViewMat.m[1] * worldP.x + g_LastFrameCamViewMat.m[5] * worldP.y + g_LastFrameCamViewMat.m[9]  * worldP.z + g_LastFrameCamViewMat.m[13];
    float vz = g_LastFrameCamViewMat.m[2] * worldP.x + g_LastFrameCamViewMat.m[6] * worldP.y + g_LastFrameCamViewMat.m[10] * worldP.z + g_LastFrameCamViewMat.m[14];
    outViewDepth = -vz;
    if (outViewDepth <= 0.25f) return false;

    float cx = g_LastFrameCamProjMat.m[0] * vx + g_LastFrameCamProjMat.m[4] * vy + g_LastFrameCamProjMat.m[8]  * vz + g_LastFrameCamProjMat.m[12];
    float cy = g_LastFrameCamProjMat.m[1] * vx + g_LastFrameCamProjMat.m[5] * vy + g_LastFrameCamProjMat.m[9]  * vz + g_LastFrameCamProjMat.m[13];
    float cw = g_LastFrameCamProjMat.m[3] * vx + g_LastFrameCamProjMat.m[7] * vy + g_LastFrameCamProjMat.m[11] * vz + g_LastFrameCamProjMat.m[15];
    if (std::abs(cw) < 1e-5f) return false;

    float ndcX = cx / cw;
    float ndcY = cy / cw;
    float w = std::max(1.0f, imgMax.x - imgMin.x);
    float h = std::max(1.0f, imgMax.y - imgMin.y);
    outScreen.x = imgMin.x + (ndcX * 0.5f + 0.5f) * w;
    outScreen.y = imgMin.y + (0.5f - ndcY * 0.5f) * h;
    return true;
}

inline float PointToSegmentDist(ImVec2 p, ImVec2 a, ImVec2 b) {
    float abx = b.x - a.x, aby = b.y - a.y;
    float lenSq = abx * abx + aby * aby;
    if (lenSq < 1e-4f) return std::hypot(p.x - a.x, p.y - a.y);
    float t = std::clamp(((p.x - a.x) * abx + (p.y - a.y) * aby) / lenSq, 0.0f, 1.0f);
    float px = a.x + abx * t, py = a.y + aby * t;
    return std::hypot(p.x - px, p.y - py);
}

inline void DrawAndHandleViewport3DGizmo(ImDrawList* draw, ImVec2 imgMin, ImVec2 imgMax, bool viewportHovered) {
    static int s_DragAxis = -1; // 0:X, 1:Y, 2:Z
    static int s_DragMode = GIZMO_NONE;
    static ImVec2 s_StartMouse = ImVec2(0, 0);
    static ImVec2 s_AxisScreenDir = ImVec2(1, 0);
    static ImVec2 s_OriginScreen = ImVec2(0, 0);
    static float s_UnitsPerPx = 1.0f;
    static float s_StartVal = 0.0f;
    static bool s_DragChanged = false;

    if (isRendering || isColorPicking || g_GlobalEyedropper.active || !g_HasLastFrameCameraMats || g_FormLayers.empty()) {
        s_DragAxis = -1;
        return;
    }

    EnsureActiveFormLayerValid();
    FormLayer& activeL = g_FormLayers[active_form_layer_idx];
    if (activeL.layerType == LAYER_ADJUSTMENT) {
        s_DragAxis = -1;
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    const StudioThemePalette& T = GetTheme();

    Mat4f modelM = Mat4Mul(g_LastFrameSceneBaseMat, ComputeLayerWorldMatrix(active_form_layer_idx));
    Mat4f parentM = Mat4Mul(g_LastFrameSceneBaseMat, ComputeLayerParentWorldMatrix(active_form_layer_idx));
    Vec3f originW = TransformPoint3(modelM, { 0.0f, 0.0f, 0.0f });

    ImVec2 originSc;
    float originDepth = 100.0f;
    if (!ProjectWorldToViewport(originW, imgMin, imgMax, originSc, originDepth)) {
        if (!ImGui::IsMouseDown(0)) s_DragAxis = -1;
        return;
    }

    // Null Object는 기즈모가 꺼져 있어도 선택 상태면 은은한 3D 로케이터 다이아몬드 표시
    draw->PushClipRect(imgMin, imgMax, true);
    if (activeL.layerType == LAYER_NULL) {
        float r = 9.0f;
        ImVec2 pts[4] = {
            ImVec2(originSc.x, originSc.y - r),
            ImVec2(originSc.x + r, originSc.y),
            ImVec2(originSc.x, originSc.y + r),
            ImVec2(originSc.x - r, originSc.y)
        };
        draw->AddPolyline(pts, 4, T.semState, ImDrawFlags_Closed, 1.6f);
        draw->AddText(ImVec2(originSc.x + 12.0f, originSc.y - 16.0f), T.semState, activeL.name.c_str());
    }

    if (u_gizmo_mode == GIZMO_NONE || !u_show_gizmo || u_mask_edit_mode) {
        draw->PopClipRect();
        s_DragAxis = -1;
        return;
    }

    // 화면 거리 비례 월드 핸들 길이 (어느 줌·거리에서도 항상 ~80px 크기 유지)
    float tanHf = std::tan(std::clamp(u_cam_fov, 10.0f, 120.0f) * 0.5f * (PI_F / 180.0f));
    float worldLen = std::max(18.0f, originDepth * tanHf * 0.24f);

    const Mat4f& basisM = (u_gizmo_mode == GIZMO_SCALE) ? modelM : parentM;
    Vec3f axesW[3] = {
        Vec3Normalize(TransformDir3(basisM, { 1.0f, 0.0f, 0.0f }), { 1.0f, 0.0f, 0.0f }),
        Vec3Normalize(TransformDir3(basisM, { 0.0f, 1.0f, 0.0f }), { 0.0f, 1.0f, 0.0f }),
        Vec3Normalize(TransformDir3(basisM, { 0.0f, 0.0f, 1.0f }), { 0.0f, 0.0f, 1.0f })
    };

    const ImU32 axisCols[3] = {
        IM_COL32(240, 92, 108, 245),  // X Red
        IM_COL32(56, 211, 159, 245),  // Y Green
        IM_COL32(82, 168, 255, 245)   // Z Blue
    };
    const ImU32 axisHighlight = IM_COL32(255, 214, 102, 255);
    const char* axisLbl[3] = { "X", "Y", "Z" };

    ImVec2 axisEndSc[3];
    bool axisValid[3] = { false, false, false };
    float axisScreenLen[3] = { 1.0f, 1.0f, 1.0f };
    ImVec2 ringPts[3][49];
    bool ringValid[3] = { false, false, false };

    if (u_gizmo_mode == GIZMO_ROTATE) {
        float ringR = worldLen * 0.82f;
        for (int a = 0; a < 3; ++a) {
            Vec3f uVec = axesW[(a + 1) % 3];
            Vec3f vVec = axesW[(a + 2) % 3];
            int okCnt = 0;
            for (int s = 0; s <= 48; ++s) {
                float ang = (float)s * (2.0f * PI_F / 48.0f);
                Vec3f wp = originW + (uVec * std::cos(ang) + vVec * std::sin(ang)) * ringR;
                float d = 0.0f;
                if (ProjectWorldToViewport(wp, imgMin, imgMax, ringPts[a][s], d)) ++okCnt;
            }
            ringValid[a] = (okCnt >= 40);
        }
    }
    else {
        for (int a = 0; a < 3; ++a) {
            float d = 0.0f;
            if (ProjectWorldToViewport(originW + axesW[a] * worldLen, imgMin, imgMax, axisEndSc[a], d)) {
                axisValid[a] = true;
                axisScreenLen[a] = std::max(8.0f, std::hypot(axisEndSc[a].x - originSc.x, axisEndSc[a].y - originSc.y));
            }
        }
    }

    // 히트 테스트 (Alt 키 누름 = 3D 카메라 조작 우선이므로 기즈모 무시)
    int hoveredAxis = -1;
    if (viewportHovered && !io.KeyAlt && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        float bestDist = 11.0f;
        if (u_gizmo_mode == GIZMO_ROTATE) {
            for (int a = 0; a < 3; ++a) {
                if (!ringValid[a]) continue;
                for (int s = 0; s < 48; ++s) {
                    float dist = PointToSegmentDist(io.MousePos, ringPts[a][s], ringPts[a][s + 1]);
                    if (dist < bestDist) { bestDist = dist; hoveredAxis = a; }
                }
            }
        }
        else {
            for (int a = 0; a < 3; ++a) {
                if (!axisValid[a]) continue;
                float dist = PointToSegmentDist(io.MousePos, originSc, axisEndSc[a]);
                if (dist < bestDist) { bestDist = dist; hoveredAxis = a; }
            }
        }
    }

    // 드래그 시작
    if (s_DragAxis < 0 && hoveredAxis >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !io.KeyAlt) {
        s_DragAxis = hoveredAxis;
        s_DragMode = u_gizmo_mode;
        s_StartMouse = io.MousePos;
        s_OriginScreen = originSc;
        s_DragChanged = false;
        if (u_gizmo_mode == GIZMO_MOVE) {
            ImVec2 diff(axisEndSc[hoveredAxis].x - originSc.x, axisEndSc[hoveredAxis].y - originSc.y);
            float len = std::max(1.0f, std::hypot(diff.x, diff.y));
            s_AxisScreenDir = ImVec2(diff.x / len, diff.y / len);
            s_UnitsPerPx = worldLen / len;
            s_StartVal = (hoveredAxis == 0) ? u_layer_pos_x : ((hoveredAxis == 1) ? u_layer_pos_y : u_layer_pos_z);
        }
        else if (u_gizmo_mode == GIZMO_SCALE) {
            ImVec2 diff(axisEndSc[hoveredAxis].x - originSc.x, axisEndSc[hoveredAxis].y - originSc.y);
            float len = std::max(1.0f, std::hypot(diff.x, diff.y));
            s_AxisScreenDir = ImVec2(diff.x / len, diff.y / len);
            s_UnitsPerPx = 100.0f / std::max(40.0f, len);
            s_StartVal = (hoveredAxis == 0) ? u_layer_scale_x : ((hoveredAxis == 1) ? u_layer_scale_y : u_layer_scale_z);
        }
        else if (u_gizmo_mode == GIZMO_ROTATE) {
            s_StartVal = (hoveredAxis == 0) ? u_layer_rot_x : ((hoveredAxis == 1) ? u_layer_rot_y : u_layer_rot_z);
        }
    }

    // 드래그 업데이트
    if (s_DragAxis >= 0) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
            float dx = io.MousePos.x - s_StartMouse.x;
            float dy = io.MousePos.y - s_StartMouse.y;
            if (std::abs(dx) > 0.25f || std::abs(dy) > 0.25f) {
                s_DragChanged = true;
                if (s_DragMode == GIZMO_MOVE) {
                    float projPx = dx * s_AxisScreenDir.x + dy * s_AxisScreenDir.y;
                    float nv = std::clamp(s_StartVal + projPx * s_UnitsPerPx, -2500.0f, 2500.0f);
                    if (s_DragAxis == 0) u_layer_pos_x = nv;
                    else if (s_DragAxis == 1) u_layer_pos_y = nv;
                    else u_layer_pos_z = nv;
                }
                else if (s_DragMode == GIZMO_SCALE) {
                    float projPx = dx * s_AxisScreenDir.x + dy * s_AxisScreenDir.y;
                    float nv = std::clamp(s_StartVal + projPx * s_UnitsPerPx, 5.0f, 500.0f);
                    if (s_DragAxis == 0) u_layer_scale_x = nv;
                    else if (s_DragAxis == 1) u_layer_scale_y = nv;
                    else u_layer_scale_z = nv;
                }
                else if (s_DragMode == GIZMO_ROTATE) {
                    float a0 = std::atan2(s_StartMouse.y - s_OriginScreen.y, s_StartMouse.x - s_OriginScreen.x);
                    float a1 = std::atan2(io.MousePos.y - s_OriginScreen.y, io.MousePos.x - s_OriginScreen.x);
                    float dAng = (a1 - a0) * (180.0f / PI_F);
                    while (dAng > 180.0f) dAng -= 360.0f;
                    while (dAng < -180.0f) dAng += 360.0f;
                    float nv = std::clamp(s_StartVal + dAng, -180.0f, 180.0f);
                    if (s_DragAxis == 0) u_layer_rot_x = nv;
                    else if (s_DragAxis == 1) u_layer_rot_y = nv;
                    else u_layer_rot_z = nv;
                }
                SyncGlobalsToFormLayer(activeL);
            }
        }
        else {
            if (s_DragChanged) RecordUndoHistoryIfChanged();
            s_DragAxis = -1;
            s_DragChanged = false;
        }
    }

    // 기즈모 렌더링
    int activeHighlightAxis = (s_DragAxis >= 0) ? s_DragAxis : hoveredAxis;
    if (u_gizmo_mode == GIZMO_ROTATE) {
        for (int a = 0; a < 3; ++a) {
            if (!ringValid[a]) continue;
            bool hi = (activeHighlightAxis == a);
            ImU32 col = hi ? axisHighlight : axisCols[a];
            draw->AddPolyline(ringPts[a], 49, col, 0, hi ? 2.8f : 1.7f);
            draw->AddText(ImVec2(ringPts[a][a * 12].x + 5.0f, ringPts[a][a * 12].y - 7.0f), col, axisLbl[a]);
        }
    }
    else {
        for (int a = 0; a < 3; ++a) {
            if (!axisValid[a]) continue;
            bool hi = (activeHighlightAxis == a);
            ImU32 col = hi ? axisHighlight : axisCols[a];
            draw->AddLine(originSc, axisEndSc[a], col, hi ? 3.0f : 2.0f);
            ImVec2 dir(axisEndSc[a].x - originSc.x, axisEndSc[a].y - originSc.y);
            float len = std::max(1.0f, std::hypot(dir.x, dir.y));
            dir.x /= len; dir.y /= len;
            ImVec2 perp(-dir.y, dir.x);

            if (u_gizmo_mode == GIZMO_MOVE) {
                ImVec2 tip(axisEndSc[a].x + dir.x * 8.0f, axisEndSc[a].y + dir.y * 8.0f);
                ImVec2 bL(axisEndSc[a].x - dir.x * 4.0f + perp.x * 4.5f, axisEndSc[a].y - dir.y * 4.0f + perp.y * 4.5f);
                ImVec2 bR(axisEndSc[a].x - dir.x * 4.0f - perp.x * 4.5f, axisEndSc[a].y - dir.y * 4.0f - perp.y * 4.5f);
                draw->AddTriangleFilled(tip, bL, bR, col);
                draw->AddText(ImVec2(tip.x + 4.0f, tip.y - 7.0f), col, axisLbl[a]);
            }
            else { // GIZMO_SCALE
                float hs = hi ? 5.0f : 4.0f;
                draw->AddRectFilled(ImVec2(axisEndSc[a].x - hs, axisEndSc[a].y - hs), ImVec2(axisEndSc[a].x + hs, axisEndSc[a].y + hs), col, 1.5f);
                draw->AddText(ImVec2(axisEndSc[a].x + 7.0f, axisEndSc[a].y - 7.0f), col, axisLbl[a]);
            }
        }
    }
    draw->AddCircleFilled(originSc, 4.0f, IM_COL32(255, 255, 255, 230));
    draw->AddCircle(originSc, 4.5f, IM_COL32(15, 18, 24, 210), 16, 1.3f);

    // 드래그 중 실시간 수치 배지
    if (s_DragAxis >= 0) {
        char valBuf[64];
        if (s_DragMode == GIZMO_MOVE) {
            float v = (s_DragAxis == 0) ? u_layer_pos_x : ((s_DragAxis == 1) ? u_layer_pos_y : u_layer_pos_z);
            snprintf(valBuf, sizeof(valBuf), "Move %s: %.1f", axisLbl[s_DragAxis], v);
        }
        else if (s_DragMode == GIZMO_ROTATE) {
            float v = (s_DragAxis == 0) ? u_layer_rot_x : ((s_DragAxis == 1) ? u_layer_rot_y : u_layer_rot_z);
            snprintf(valBuf, sizeof(valBuf), "Rotate %s: %.1f deg", axisLbl[s_DragAxis], v);
        }
        else {
            float v = (s_DragAxis == 0) ? u_layer_scale_x : ((s_DragAxis == 1) ? u_layer_scale_y : u_layer_scale_z);
            snprintf(valBuf, sizeof(valBuf), "Scale %s: %.1f%%", axisLbl[s_DragAxis], v);
        }
        ImVec2 tSz = ImGui::CalcTextSize(valBuf);
        ImVec2 bMin(io.MousePos.x + 14.0f, io.MousePos.y - 24.0f);
        ImVec2 bMax(bMin.x + tSz.x + 12.0f, bMin.y + tSz.y + 6.0f);
        DrawGlassPanelSurface(draw, bMin, bMax, T.glassPopupBg, axisHighlight, 4.0f, T.sheenAlpha);
        draw->AddText(ImVec2(bMin.x + 6.0f, bMin.y + 3.0f), T.textPrimary, valBuf);
    }
    else if (hoveredAxis >= 0) {
        g_HoverHintText = Tr("3D 기즈모: 축을 좌클릭 드래그해 선택 레이어를 3D 공간에서 직접 조작하세요 ([W] Move · [E] Rotate · [R] Scale).",
                             "3D Gizmo: Left-drag axis handle to transform active layer ([W] Move · [E] Rotate · [R] Scale).");
    }

    draw->PopClipRect();
}

// ====================================================================================
// --- 10단계: Composition View 인터랙티브 Layer Mask (도형 / 베지어·폴리곤) 편집 오버레이 ---
// ====================================================================================
inline void DrawAndHandleViewportMaskOverlay(ImDrawList* draw, ImVec2 imgMin, ImVec2 imgMax, bool viewportHovered) {
    static int s_DragMaskPt = -1;
    static bool s_MaskDragChanged = false;

    EnsureActiveFormLayerValid();
    FormLayer& activeL = g_FormLayers[active_form_layer_idx];
    if (!activeL.maskEnabled || !u_mask_edit_mode || activeL.layerType == LAYER_NULL || g_GlobalEyedropper.active || show_crop_window) {
        s_DragMaskPt = -1;
        s_MaskDragChanged = false;
        return;
    }

    float imgW = std::max(1.0f, imgMax.x - imgMin.x);
    float imgH = std::max(1.0f, imgMax.y - imgMin.y);
    ImGuiIO& io = ImGui::GetIO();
    const StudioThemePalette& T = GetTheme();

    // UV [0..1] (OpenGL bottom-left origin) <-> Screen (top-left origin) 변환
    auto uvToScreen = [&](float u, float v) -> ImVec2 {
        return ImVec2(imgMin.x + u * imgW, imgMin.y + (1.0f - v) * imgH);
    };
    auto screenToUv = [&](ImVec2 p) -> Vec2f {
        return {
            std::clamp((p.x - imgMin.x) / imgW, -0.25f, 1.25f),
            std::clamp(1.0f - (p.y - imgMin.y) / imgH, -0.25f, 1.25f)
        };
    };

    float rotRad = activeL.maskRotation * (PI_F / 180.0f);
    float ca = std::cos(rotRad), sa = std::sin(rotRad);
    ImU32 lineCol = (activeL.maskMode == MASK_SUBTRACT) ? T.semStopMute : T.clipAutoCurve;
    ImU32 handleCol = IM_COL32(255, 224, 118, 255);

    draw->PushClipRect(imgMin, imgMax, true);

    if (activeL.maskShape == MASK_RECT || activeL.maskShape == MASK_ELLIPSE) {
        float cxPx = (0.5f + activeL.maskPosX * 0.5f) * imgW;
        float cyPx = (0.5f + activeL.maskPosY * 0.5f) * imgH;
        float hxPx = 0.5f * std::max(0.01f, activeL.maskScaleX / 100.0f) * imgW;
        float hyPx = 0.5f * std::max(0.01f, activeL.maskScaleY / 100.0f) * imgH;

        auto xformPxToSc = [&](float lx, float ly) -> ImVec2 {
            float rx = lx * ca - ly * sa;
            float ry = lx * sa + ly * ca;
            return ImVec2(imgMin.x + cxPx + rx, imgMax.y - (cyPx + ry));
        };

        if (activeL.maskShape == MASK_RECT) {
            ImVec2 pts[4] = {
                xformPxToSc(-hxPx, -hyPx), xformPxToSc(hxPx, -hyPx),
                xformPxToSc(hxPx,  hyPx),  xformPxToSc(-hxPx, hyPx)
            };
            draw->AddPolyline(pts, 4, lineCol, ImDrawFlags_Closed, 1.8f);
        }
        else {
            ImVec2 pts[64];
            for (int i = 0; i < 64; ++i) {
                float a = (float)i * (2.0f * PI_F / 64.0f);
                pts[i] = xformPxToSc(std::cos(a) * hxPx, std::sin(a) * hyPx);
            }
            draw->AddPolyline(pts, 64, lineCol, ImDrawFlags_Closed, 1.8f);
        }
        ImVec2 ctrSc = xformPxToSc(0.0f, 0.0f);
        draw->AddCircleFilled(ctrSc, 4.5f, handleCol);
        draw->AddCircle(ctrSc, 5.0f, IM_COL32(15, 18, 24, 220), 12, 1.2f);

        if (viewportHovered && !io.KeyAlt && ImGui::IsMouseClicked(ImGuiMouseButton_Left)
            && std::hypot(io.MousePos.x - ctrSc.x, io.MousePos.y - ctrSc.y) <= 14.0f) {
            s_DragMaskPt = 999;
            s_MaskDragChanged = false;
        }
        if (s_DragMaskPt == 999) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                Vec2f uv = screenToUv(io.MousePos);
                u_mask_pos_x = std::clamp((uv.x - 0.5f) * 2.0f, -1.0f, 1.0f);
                u_mask_pos_y = std::clamp((uv.y - 0.5f) * 2.0f, -1.0f, 1.0f);
                SyncGlobalsToFormLayer(activeL);
                SyncActiveCompFromGlobals();
                s_MaskDragChanged = true;
            }
            else {
                if (s_MaskDragChanged) RecordUndoHistoryIfChanged();
                s_DragMaskPt = -1;
                s_MaskDragChanged = false;
            }
        }
    }
    else {
        if (activeL.maskPoints.size() < 3) activeL.maskPoints = DefaultMaskPolygonPoints();

        float gpuPts[MAX_MASK_GPU_VERTS * 2];
        int gpuCnt = 0;
        BuildMaskGpuPolygonVerts(activeL, gpuPts, gpuCnt);
        ImVec2 polySc[MAX_MASK_GPU_VERTS];
        for (int i = 0; i < gpuCnt; ++i) {
            float px = (gpuPts[i * 2 + 0] - 0.5f) * imgW;
            float py = (gpuPts[i * 2 + 1] - 0.5f) * imgH;
            float rx = px * ca - py * sa;
            float ry = px * sa + py * ca;
            float fx = 0.5f + activeL.maskPosX * 0.5f + rx / imgW;
            float fy = 0.5f + activeL.maskPosY * 0.5f + ry / imgH;
            polySc[i] = uvToScreen(fx, fy);
        }
        if (gpuCnt >= 3) {
            draw->AddPolyline(polySc, gpuCnt, lineCol, ImDrawFlags_Closed, 1.8f);
        }

        std::vector<ImVec2> ctrlSc(activeL.maskPoints.size());
        int hoveredPt = -1;
        float bestDist = 11.0f;
        for (size_t i = 0; i < activeL.maskPoints.size(); ++i) {
            float px = (activeL.maskPoints[i].x - 0.5f) * imgW;
            float py = (activeL.maskPoints[i].y - 0.5f) * imgH;
            float rx = px * ca - py * sa;
            float ry = px * sa + py * ca;
            ctrlSc[i] = uvToScreen(0.5f + activeL.maskPosX * 0.5f + rx / imgW, 0.5f + activeL.maskPosY * 0.5f + ry / imgH);
            if (viewportHovered && !io.KeyAlt) {
                float d = std::hypot(io.MousePos.x - ctrlSc[i].x, io.MousePos.y - ctrlSc[i].y);
                if (d < bestDist) { bestDist = d; hoveredPt = (int)i; }
            }
        }

        if (viewportHovered && !io.KeyAlt && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && hoveredPt >= 0 && activeL.maskPoints.size() > 3) {
                activeL.maskPoints.erase(activeL.maskPoints.begin() + hoveredPt);
                SyncActiveCompFromGlobals();
                RecordUndoHistoryIfChanged();
                hoveredPt = -1;
            }
            else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                if (hoveredPt >= 0) {
                    s_DragMaskPt = hoveredPt;
                    s_MaskDragChanged = false;
                }
                else if ((int)activeL.maskPoints.size() < MAX_MASK_POINTS) {
                    Vec2f uv = screenToUv(io.MousePos);
                    float dx = (uv.x - (0.5f + activeL.maskPosX * 0.5f)) * imgW;
                    float dy = (uv.y - (0.5f + activeL.maskPosY * 0.5f)) * imgH;
                    float lx = dx * ca + dy * sa;
                    float ly = -dx * sa + dy * ca;
                    Vec2f newPt = { std::clamp(0.5f + lx / imgW, 0.0f, 1.0f), std::clamp(0.5f + ly / imgH, 0.0f, 1.0f) };
                    size_t bestIns = activeL.maskPoints.size();
                    float bestEdgeD = 1e9f;
                    for (size_t i = 0; i < ctrlSc.size(); ++i) {
                        size_t j = (i + 1) % ctrlSc.size();
                        float ed = PointToSegmentDist(io.MousePos, ctrlSc[i], ctrlSc[j]);
                        if (ed < bestEdgeD) { bestEdgeD = ed; bestIns = i + 1; }
                    }
                    activeL.maskPoints.insert(activeL.maskPoints.begin() + (ptrdiff_t)bestIns, newPt);
                    s_DragMaskPt = (int)bestIns;
                    s_MaskDragChanged = true;
                    SyncActiveCompFromGlobals();
                }
            }
        }

        if (s_DragMaskPt >= 0 && s_DragMaskPt < (int)activeL.maskPoints.size()) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                Vec2f uv = screenToUv(io.MousePos);
                float dx = (uv.x - (0.5f + activeL.maskPosX * 0.5f)) * imgW;
                float dy = (uv.y - (0.5f + activeL.maskPosY * 0.5f)) * imgH;
                float lx = dx * ca + dy * sa;
                float ly = -dx * sa + dy * ca;
                activeL.maskPoints[s_DragMaskPt].x = std::clamp(0.5f + lx / imgW, -0.25f, 1.25f);
                activeL.maskPoints[s_DragMaskPt].y = std::clamp(0.5f + ly / imgH, -0.25f, 1.25f);
                SyncActiveCompFromGlobals();
                s_MaskDragChanged = true;
            }
            else {
                if (s_MaskDragChanged) RecordUndoHistoryIfChanged();
                s_DragMaskPt = -1;
                s_MaskDragChanged = false;
            }
        }

        for (size_t i = 0; i < ctrlSc.size(); ++i) {
            bool hi = ((int)i == hoveredPt || (int)i == s_DragMaskPt);
            float rad = hi ? 6.0f : 4.5f;
            draw->AddCircleFilled(ctrlSc[i], rad, hi ? handleCol : lineCol);
            draw->AddCircle(ctrlSc[i], rad + 0.6f, IM_COL32(14, 17, 22, 230), 12, 1.3f);
        }
        if (viewportHovered) {
            g_HoverHintText = Tr("마스크 경로 편집: 제어점 드래그 · 빈 곳 좌클릭 점 추가 · 제어점 우클릭 삭제 (최소 3점).",
                                 "Mask Path Edit: Drag points, Left-click to add point, Right-click point to delete (min 3).");
        }
    }

    draw->PopClipRect();
}

// ====================================================================================
// --- 12. 오디오 기반 모듈레이션 소스 랙 (Drag & Drop) & Modulation Matrix UI ---
// ====================================================================================
inline void DrawModulatorSourceRack() {
    const StudioThemePalette& T = GetTheme();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    ImVec2 panelMin = ImGui::GetCursorScreenPos();
    float availW = std::max(320.0f, ImGui::GetContentRegionAvail().x);
    float panelH = 54.0f;
    DrawGlassPanelSurface(draw, panelMin, ImVec2(panelMin.x + availW, panelMin.y + panelH),
        T.canvasBg, T.border, 5.0f, T.sheenAlpha);

    char matLbl[48];
    snprintf(matLbl, sizeof(matLbl), "Matrix (%d)##OpenModMat", (int)g_ModulationRoutes.size());
    float matBtnW = 90.0f;
    float matBtnX = panelMin.x + availW - matBtnW - 8.0f;
    ImGui::SetCursorScreenPos(ImVec2(matBtnX, panelMin.y + 4.0f));
    if (DrawStudioButton(matLbl, show_mod_matrix_window, ImVec2(matBtnW, 20.0f),
        g_ModulationRoutes.empty() ? BTN_ACTION : BTN_TRANSPORT,
        Tr("Modulation Matrix 창을 열거나 닫습니다.", "Open or close the floating Modulation Matrix window."))) {
        show_mod_matrix_window = !show_mod_matrix_window;
    }

    // 상단 라벨은 우측 Matrix 버튼과 겹치지 않도록 8px 안전 여백으로 클리핑 렌더링
    const char* rackTitle = Tr("오디오 모듈레이터 (슬라이더로 드래그)", "Audio Modulators (Drag onto slider/knob)");
    float titleMaxX = std::max(panelMin.x + 24.0f, matBtnX - 8.0f);
    draw->PushClipRect(ImVec2(panelMin.x + 8.0f, panelMin.y + 3.0f), ImVec2(titleMaxX, panelMin.y + 24.0f), true);
    draw->AddText(ImVec2(panelMin.x + 9.0f, panelMin.y + 6.0f), T.textSecondary, rackTitle);
    draw->PopClipRect();

    // 6개 오디오 소스 배지 (1행 x 6열, 실시간 레벨 바 + DragDropSource)
    float gap = 5.0f;
    float pillW = std::max(42.0f, std::floor((availW - 18.0f - gap * (MOD_SOURCE_COUNT - 1)) / (float)MOD_SOURCE_COUNT));
    float pillH = 21.0f;
    for (int s = 0; s < MOD_SOURCE_COUNT; ++s) {
        ImVec2 pPos(panelMin.x + 9.0f + s * (pillW + gap), panelMin.y + 28.0f);
        ImVec2 pMax(pPos.x + pillW, pPos.y + pillH);

        ImGui::SetCursorScreenPos(pPos);
        char btnId[32];
        snprintf(btnId, sizeof(btnId), "##ModSrcPill%d", s);
        ImGui::InvisibleButton(btnId, ImVec2(pillW, pillH));
        bool hov = ImGui::IsItemHovered();
        bool act = ImGui::IsItemActive();

        float lvl = std::clamp(g_ModSourceValues[s], 0.0f, 1.0f);
        ImU32 bgCol = T.isLight
            ? (act ? T.sliderGrabActive : (hov ? T.sliderGrabHover : T.controlBg))
            : (act ? T.tintAccentBg : (hov ? T.controlHover : T.controlBg));
        ImU32 bdCol = (hov || act) ? T.accent : T.border;
        DrawGlassPanelSurface(draw, pPos, pMax, bgCol, bdCol, 4.0f, T.sheenAlpha);

        // 실시간 레벨 미터 필 바
        ImU32 meterCol = (T.semPlay & 0x00FFFFFF) | (T.isLight ? 0x52000000 : 0x62000000);
        if (lvl > 0.005f) {
            draw->AddRectFilled(ImVec2(pPos.x + 1.5f, pPos.y + 1.5f),
                ImVec2(pPos.x + 1.5f + (pillW - 3.0f) * lvl, pMax.y - 1.5f), meterCol, 3.0f);
        }

        const char* sName = GetModSourceShortName(s);
        ImVec2 tSz = ImGui::CalcTextSize(sName);
        draw->PushClipRect(ImVec2(pPos.x + 2.0f, pPos.y + 1.0f), ImVec2(pMax.x - 2.0f, pMax.y - 1.0f), true);
        draw->AddText(ImVec2(pPos.x + (pillW - tSz.x) * 0.5f, pPos.y + (pillH - tSz.y) * 0.5f - 0.5f), T.textPrimary, sName);
        draw->PopClipRect();

        if (hov) {
            g_HoverHintText = std::string(GetModSourceFullName(s)) + " — "
                + Tr("원하는 파라미터 슬라이더나 노브 위로 드래그해 연결하세요.", "Drag and drop onto any slider or knob to link.");
        }

        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            int payloadSrc = s;
            ImGui::SetDragDropPayload("MOD_SOURCE", &payloadSrc, sizeof(int));
            ImGui::TextColored(ColU32ToVec4(T.semPlay), "[MOD] %s (%.0f%%)", GetModSourceFullName(s), lvl * 100.0f);
            ImGui::EndDragDropSource();
        }
    }

    ImGui::SetCursorScreenPos(ImVec2(panelMin.x, panelMin.y + panelH + 8.0f));
}

inline void DrawModulationMatrixContents() {
    const StudioThemePalette& T = GetTheme();

    // 1) 빠른 오디오 라우팅 추가 행 (Sub / Bass / Mid / High / RMS / Peak)
    static int addSrcIdx = MOD_AUDIO_BASS;
    static int addParamIdx = 0;
    addSrcIdx = std::clamp(addSrcIdx, 0, MOD_SOURCE_COUNT - 1);
    const char* srcNames[MOD_SOURCE_COUNT] = { "Sub", "Bass", "Mid", "High", "RMS", "Peak" };
    ImGui::SetNextItemWidth(74.0f);
    ImGui::Combo("##QuickModSrc", &addSrcIdx, srcNames, MOD_SOURCE_COUNT);
    ImGui::SameLine(0, 5.0f);
    ImGui::AlignTextToFramePadding();
    ImGui::Text("->");
    ImGui::SameLine(0, 5.0f);
    ImGui::SetNextItemWidth(std::max(100.0f, ImGui::GetContentRegionAvail().x - 84.0f));
    if (g_AutomatableParams.empty()) {
        ImGui::TextDisabled("%s", Tr("(파라미터 없음)", "(No params)"));
    }
    else {
        addParamIdx = std::clamp(addParamIdx, 0, (int)g_AutomatableParams.size() - 1);
        if (ImGui::BeginCombo("##QuickModTgt", g_AutomatableParams[addParamIdx].name.c_str())) {
            for (int p = 0; p < (int)g_AutomatableParams.size(); ++p) {
                bool sel = (p == addParamIdx);
                if (ImGui::Selectable(g_AutomatableParams[p].name.c_str(), sel)) addParamIdx = p;
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine(0, 6.0f);
        if (DrawStudioButton(Tr("+ 연결##AddModRoute", "+ Route##AddModRoute"), false, ImVec2(76.0f, 22.0f), BTN_TRANSPORT)) {
            AddModulationRoute(addSrcIdx, g_AutomatableParams[addParamIdx].name, 0.25f);
        }
    }

    ImGui::Spacing();

    // 2) Modulation Matrix 활성 라우팅 테이블
    if (g_ModulationRoutes.empty()) {
        DrawWrappedHintText(T.textSecondary,
            Tr("활성 라우팅이 없습니다. 상단 오디오 모듈레이터 배지를 슬라이더 위로 드래그하거나 슬라이더 우클릭 -> Link Modulator로 연결하세요.",
               "No active routes. Drag an Audio Modulator pill onto any slider/knob, or right-click a parameter -> Link Modulator."));
        return;
    }

    int deleteIdx = -1;
    if (ImGui::BeginTable("##ModMatrixTable", 7, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY, ImVec2(0.0f, 195.0f))) {
        ImGui::TableSetupColumn("Source", ImGuiTableColumnFlags_WidthFixed, 68.0f);
        ImGui::TableSetupColumn("Target", ImGuiTableColumnFlags_WidthStretch, 110.0f);
        ImGui::TableSetupColumn("Amount", ImGuiTableColumnFlags_WidthFixed, 94.0f);
        ImGui::TableSetupColumn("Bip", ImGuiTableColumnFlags_WidthFixed, 28.0f);
        ImGui::TableSetupColumn("Smooth", ImGuiTableColumnFlags_WidthFixed, 66.0f);
        ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed, 26.0f);
        ImGui::TableSetupColumn("Del", ImGuiTableColumnFlags_WidthFixed, 26.0f);
        ImGui::TableHeadersRow();

        for (int r = 0; r < (int)g_ModulationRoutes.size(); ++r) {
            ImGui::PushID(9950 + r);
            ModulationRoute& mr = g_ModulationRoutes[r];
            mr.source = std::clamp(mr.source, 0, MOD_SOURCE_COUNT - 1);
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::Combo("##MSrc", &mr.source, srcNames, MOD_SOURCE_COUNT)) {
                RecordUndoHistoryIfChanged();
            }

            ImGui::TableSetColumnIndex(1);
            ImGui::AlignTextToFramePadding();
            std::string mrDisp = FormatScopedParamDisplayName(mr.targetParamId);
            ImGui::TextUnformatted(mrDisp.c_str());

            ImGui::TableSetColumnIndex(2);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::SliderFloat("##MAmt", &mr.amount, -1.0f, 1.0f, "%+.2f", GetParamSliderFlags()) && !u_advanced_mode) {
                mr.amount = std::clamp(mr.amount, -1.0f, 1.0f);
            }
            DrawGlossySliderGrabFloat("##MAmt", mr.amount, -1.0f, 1.0f, "%+.2f");
            if (HandleAltClickResetFloat(&mr.amount, 0.25f, true)) {}
            if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

            ImGui::TableSetColumnIndex(3);
            if (ImGui::Checkbox("##MBip", &mr.bipolar)) RecordUndoHistoryIfChanged();
            SetHoverHint(Tr("양극성(Bipolar): -1 ~ +1 양방향 변조", "Bipolar: modulate both below and above the base value (-1 to +1)."));

            ImGui::TableSetColumnIndex(4);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::SliderFloat("##MSm", &mr.smoothing, 0.0f, 0.95f, "%.2f", GetParamSliderFlags())) {
                mr.smoothing = u_advanced_mode ? std::clamp(mr.smoothing, 0.0f, 0.999f) : std::clamp(mr.smoothing, 0.0f, 0.95f);
            }
            DrawGlossySliderGrabFloat("##MSm", mr.smoothing, 0.0f, 0.95f, "%.2f");
            if (HandleAltClickResetFloat(&mr.smoothing, 0.18f, true)) {}
            if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();

            ImGui::TableSetColumnIndex(5);
            if (ImGui::Checkbox("##MEn", &mr.enabled)) RecordUndoHistoryIfChanged();

            ImGui::TableSetColumnIndex(6);
            if (DrawStudioButton("X##MDel", false, ImVec2(22.0f, 20.0f), BTN_DANGER)) {
                deleteIdx = r;
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    if (deleteIdx >= 0 && deleteIdx < (int)g_ModulationRoutes.size()) {
        g_ModulationRoutes.erase(g_ModulationRoutes.begin() + deleteIdx);
        RecordUndoHistoryIfChanged();
    }
}

inline void DrawModulationMatrixWindow(int window_width, int window_height) {
    if (!show_mod_matrix_window) return;
    ImGui::SetNextWindowSize(ImVec2(640, 390), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(520, 300), ImVec2(2400, 1600));
    ImGui::Begin(Tr("모듈레이션 매트릭스 (Modulation Matrix)###ModMatrixWin", "Modulation Matrix###ModMatrixWin"),
        &show_mod_matrix_window, ImGuiWindowFlags_NoCollapse);
    ApplyMagneticSnap(window_width, window_height, 520.0f, 300.0f);
    HandleFloatingWindowEscClose(&show_mod_matrix_window);
    DrawModulatorSourceRack();
    DrawModulationMatrixContents();
    ImGui::End();
}

// ====================================================================================
// --- 13. 11단계: 레이어별 모듈형 이펙트 스택 (Effect Controls UI) ---
// ====================================================================================
inline const char* GetLayerEffectDisplayName(int fxType) {
    switch (fxType) {
    case FX_COLOR_CORRECTION:     return Tr("색상 보정 (Color Correction)", "Color Correction");
    case FX_GAUSSIAN_BLUR:        return Tr("가우시안 블러 (Gaussian Blur)", "Gaussian Blur");
    case FX_DIR_RADIAL_BLUR:      return Tr("방향/방사형 블러 (Dir / Radial Blur)", "Directional / Radial Blur");
    case FX_GLOW:                 return Tr("광학 글로우 (Optical Glow · Modes 1~5)", "Optical Glow (Modes 1~5)");
    case FX_CHROMATIC_ABERRATION: return Tr("색수차 (Chromatic Aberration)", "Chromatic Aberration");
    case FX_TURBULENT_DISPLACE:   return Tr("터뷸런트 왜곡 / 글리치 (Turbulent / Glitch)", "Turbulent Displace / Glitch");
    case FX_DISPLACEMENT_MAP:     return Tr("디스플레이스먼트 맵 (Displacement Map)", "Displacement Map");
    default:                      return "Effect";
    }
}

inline void DrawInspectorEffectControlsSection() {
    EnsureActiveFormLayerValid();
    const StudioThemePalette& T = GetTheme();
    FormLayer& activeL = g_FormLayers[active_form_layer_idx];

    int enabledCnt = 0;
    for (const auto& fx : activeL.effects) if (fx.enabled) enabledCnt++;

    char hdrBuf[128];
    if (activeL.effects.empty()) {
        snprintf(hdrBuf, sizeof(hdrBuf), "%s###EffectControlsHeader",
            Tr("이펙트 컨트롤 (Effect Controls)", "Effect Controls"));
    }
    else {
        snprintf(hdrBuf, sizeof(hdrBuf), "%s (%d/%d)###EffectControlsHeader",
            Tr("이펙트 컨트롤 (Effect Controls)", "Effect Controls"),
            enabledCnt, (int)activeL.effects.size());
    }

    auto sec = BeginInspectorDepthSection(hdrBuf); // 기본 접힘 상태(Collapsed) 유지
    if (!sec.open) return;

    if (activeL.layerType == LAYER_NULL) {
        DrawWrappedHintText(T.textSecondary,
            Tr("Null Object는 3D 변환 컨트롤러이므로 픽셀 이펙트 스택을 적용하지 않습니다.",
               "Null Object is a 3D transform controller and does not render pixel effects."));
        EndInspectorDepthSection(sec);
        return;
    }

    // 상단 고정 크기 컨트롤 바: + Add Effect / Clear All
    bool canAddMore = ((int)activeL.effects.size() < MAX_LAYER_EFFECTS);
    if (DrawStudioButton(Tr("+ 이펙트 추가##AddLayerFxBtn", "+ Add Effect##AddLayerFxBtn"), false, ImVec2(124.0f, 22.0f), BTN_ACTION,
        Tr("현재 레이어에 4대 카테고리(색상 보정/블러/글로우/왜곡) 이펙트를 추가합니다.",
           "Add a GPU effect (Color Correction, Blur, Glow, or Distortion) to the active layer."), canAddMore)) {
        ImGui::OpenPopup("AddLayerEffectPopup");
    }
    ImGui::SameLine(0, 6.0f);
    if (DrawStudioButton(Tr("모두 삭제##ClearLayerFxBtn", "Clear All##ClearLayerFxBtn"), false, ImVec2(82.0f, 22.0f), BTN_DANGER,
        Tr("현재 레이어의 모든 이펙트를 제거합니다.", "Remove all effects from the active layer."), !activeL.effects.empty())) {
        activeL.effects.clear();
        activeL.selectedEffectIdx = -1;
        SyncActiveCompFromGlobals();
        RecordUndoHistoryIfChanged();
    }

    auto addEffectOfType = [&](int fxType) {
        if ((int)activeL.effects.size() >= MAX_LAYER_EFFECTS) return;
        LayerEffect nf;
        nf.effectId = g_NextEffectId++;
        nf.type = fxType;
        nf.enabled = true;
        nf.expanded = false; // 새로 추가된 이펙트 카드도 기본 접힘 유지
        ResetLayerEffectParams(nf);
        activeL.effects.push_back(nf);
        activeL.selectedEffectIdx = (int)activeL.effects.size() - 1;
        SyncActiveEffectMirrorsFromLayer(activeL);
        SyncActiveCompFromGlobals();
        RecordUndoHistoryIfChanged();
    };

    if (ImGui::BeginPopup("AddLayerEffectPopup")) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        if (ImGui::BeginMenu(Tr("색상 보정 (Color Correction)", "Color Correction"))) {
            if (ImGui::MenuItem(Tr("색상 보정 (노출/레벨/색조/색온도)", "Color Correction (Exposure / Levels / Hue / Temp)"))) {
                addEffectOfType(FX_COLOR_CORRECTION);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(Tr("블러 (Blur)", "Blur"))) {
            if (ImGui::MenuItem(Tr("가우시안 블러 (Gaussian Blur)", "Gaussian Blur (2-Pass Separable)"))) {
                addEffectOfType(FX_GAUSSIAN_BLUR);
            }
            if (ImGui::MenuItem(Tr("방향 / 방사형 블러 (Directional / Radial Blur)", "Directional / Radial Zoom Blur"))) {
                addEffectOfType(FX_DIR_RADIAL_BLUR);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(Tr("글로우 (Glow)", "Glow"))) {
            if (ImGui::MenuItem(Tr("글로우 (Threshold & Bloom)", "Glow (Threshold & Bloom)"))) {
                addEffectOfType(FX_GLOW);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(Tr("왜곡 (Distortion)", "Distortion"))) {
            if (ImGui::MenuItem(Tr("색수차 (Chromatic Aberration)", "Chromatic Aberration"))) {
                addEffectOfType(FX_CHROMATIC_ABERRATION);
            }
            if (ImGui::MenuItem(Tr("터뷸런트 왜곡 / 글리치 (Turbulent Displace / Glitch)", "Turbulent Displace / Glitch"))) {
                addEffectOfType(FX_TURBULENT_DISPLACE);
            }
            if (ImGui::MenuItem(Tr("디스플레이스먼트 맵 (Displacement Map)", "Displacement Map"))) {
                addEffectOfType(FX_DISPLACEMENT_MAP);
            }
            ImGui::EndMenu();
        }
        ImGui::EndPopup();
    }

    if (activeL.effects.empty()) {
        DrawWrappedHintText(T.textSecondary,
            Tr("적용된 이펙트가 없습니다 (Zero-Overhead 패스스루). '+ 이펙트 추가'로 스택을 구성하세요.",
               "No effects added (zero-overhead passthrough). Click '+ Add Effect' to build a stack."));
        EndInspectorDepthSection(sec);
        return;
    }

    if (activeL.selectedEffectIdx < 0 || activeL.selectedEffectIdx >= (int)activeL.effects.size()) {
        activeL.selectedEffectIdx = 0;
        SyncActiveEffectMirrorsFromLayer(activeL);
    }

    ImGui::Spacing();
    int moveFrom = -1, moveTo = -1, deleteIdx = -1;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();

    for (int ei = 0; ei < (int)activeL.effects.size(); ++ei) {
        ImGui::PushID(44000 + ei);
        LayerEffect& fx = activeL.effects[ei];
        bool isTargetFx = (ei == activeL.selectedEffectIdx);

        // 이펙트 카드 헤더 바 (고정 크기 버튼 + 드래그 앤 드롭 순서 변경)
        ImVec2 rowMin = ImGui::GetCursorScreenPos();
        float availW = std::max(260.0f, ImGui::GetContentRegionAvail().x);
        float hdrH = 26.0f;
        ImU32 cardBg = isTargetFx ? T.controlHover : T.controlBg;
        ImU32 cardBd = isTargetFx ? T.accent : T.border;
        DrawGlassPanelSurface(draw, rowMin, ImVec2(rowMin.x + availW, rowMin.y + hdrH), cardBg, cardBd, 4.0f, T.sheenAlpha);

        ImGui::SetCursorScreenPos(ImVec2(rowMin.x + 5.0f, rowMin.y + 3.0f));
        if (DrawStudioButton(fx.enabled ? "ON##FxEn" : "OFF##FxEn", fx.enabled, ImVec2(36.0f, 20.0f),
            fx.enabled ? BTN_TRANSPORT : BTN_ACTION,
            Tr("이펙트 활성화/우회(Bypass) 전환.", "Toggle effect Enable / Bypass."))) {
            fx.enabled = !fx.enabled;
            SyncActiveCompFromGlobals();
            RecordUndoHistoryIfChanged();
        }

        ImGui::SameLine(0, 6.0f);
        float rightBtnsW = 98.0f;
        float titleBtnW = std::max(72.0f, availW - 52.0f - rightBtnsW);
        char titleLbl[160];
        snprintf(titleLbl, sizeof(titleLbl), "%s %d. %s%s##FxTitle",
            fx.expanded ? "v" : ">", ei + 1, GetLayerEffectDisplayName(fx.type),
            isTargetFx ? " [AUTO]" : "");
        ImVec2 titleMin = ImGui::GetCursorScreenPos();
        draw->PushClipRect(titleMin, ImVec2(titleMin.x + titleBtnW, titleMin.y + 20.0f), true);
        if (ImGui::Selectable(titleLbl, isTargetFx, ImGuiSelectableFlags_AllowOverlap, ImVec2(titleBtnW, 20.0f))) {
            fx.expanded = !fx.expanded;
            activeL.selectedEffectIdx = ei;
            SyncActiveEffectMirrorsFromLayer(activeL);
        }
        draw->PopClipRect();
        SetHoverHint(Tr("클릭해 접기/펼치기 및 오토메이션 대상 지정 · 드래그해 이펙트 순서 변경.",
            "Click to expand/collapse & target for Automation/Modulation. Drag to reorder stack."));

        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            ImGui::SetDragDropPayload("LAYER_FX_REORDER", &ei, sizeof(int));
            ImGui::Text("%d. %s", ei + 1, GetLayerEffectDisplayName(fx.type));
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("LAYER_FX_REORDER")) {
                int srcIdx = *(const int*)payload->Data;
                if (srcIdx >= 0 && srcIdx < (int)activeL.effects.size() && srcIdx != ei) {
                    moveFrom = srcIdx;
                    moveTo = ei;
                }
            }
            ImGui::EndDragDropTarget();
        }

        float fxRightStartX = rowMin.x + availW - rightBtnsW + 4.0f;
        ImGui::SetCursorScreenPos(ImVec2(fxRightStartX, rowMin.y + 3.0f));
        if (DrawStudioButton("^##FxUp", false, ImVec2(21.0f, 20.0f), BTN_ACTION, Tr("위로 이동", "Move Up"), ei > 0)) {
            moveFrom = ei; moveTo = ei - 1;
        }
        ImGui::SameLine(0, 3.0f);
        if (DrawStudioButton("v##FxDn", false, ImVec2(21.0f, 20.0f), BTN_ACTION, Tr("아래로 이동", "Move Down"), ei + 1 < (int)activeL.effects.size())) {
            moveFrom = ei; moveTo = ei + 1;
        }
        ImGui::SameLine(0, 3.0f);
        if (DrawStudioButton("R##FxRst", false, ImVec2(21.0f, 20.0f), BTN_ACTION, Tr("파라미터 초기화", "Reset Parameters"))) {
            ResetLayerEffectParams(fx);
            if (ei == activeL.selectedEffectIdx) SyncActiveEffectMirrorsFromLayer(activeL);
            SyncActiveCompFromGlobals();
            RecordUndoHistoryIfChanged();
        }
        ImGui::SameLine(0, 3.0f);
        if (DrawStudioButton("X##FxDel", false, ImVec2(21.0f, 20.0f), BTN_DANGER, Tr("이펙트 삭제", "Delete Effect"))) {
            deleteIdx = ei;
        }

        ImGui::SetCursorScreenPos(ImVec2(rowMin.x, rowMin.y + hdrH + 5.0f));

        if (fx.expanded) {
            ImGui::Indent(8.0f);

            // 오토메이션/모듈레이션 타겟 슬라이더 헬퍼:
            // 현재 활성 이펙트(isTargetFx)는 전역 u_fx_* 미러에 직접 연결해 우클릭 오토메이션 & 모듈레이션 드롭을 100% 지원
            auto fxSlider = [&](const char* autoName, float* globalMirrorPtr, float* fieldPtr, float mn, float mx, float defV, const char* fmt, const char* hint) {
                if (isTargetFx && globalMirrorPtr != nullptr) {
                    *globalMirrorPtr = *fieldPtr;
                    SliderFloatAuto(autoName, globalMirrorPtr, mn, mx, defV, fmt, hint);
                    if (*fieldPtr != *globalMirrorPtr) {
                        *fieldPtr = *globalMirrorPtr;
                        SyncActiveCompFromGlobals();
                    }
                }
                else {
                    char sid[96];
                    snprintf(sid, sizeof(sid), "%s##FxD%d", autoName, ei);
                    if (ImGui::SliderFloat(sid, fieldPtr, mn, mx, fmt, GetParamSliderFlags())) {
                        if (!u_advanced_mode) *fieldPtr = std::clamp(*fieldPtr, mn, mx);
                        activeL.selectedEffectIdx = ei;
                        SyncActiveEffectMirrorsFromLayer(activeL);
                        SyncActiveCompFromGlobals();
                    }
                    DrawGlossySliderGrabFloat(sid, *fieldPtr, mn, mx, fmt);
                    if (HandleAltClickResetFloat(fieldPtr, defV, true)) {
                        SyncActiveCompFromGlobals();
                    }
                    if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
                    SetHoverHint(hint);
                }
            };

            if (fx.type == FX_COLOR_CORRECTION) {
                fxSlider("FX CC Exposure", &u_fx_cc_exposure, &fx.ccExposure, -4.0f, 4.0f, 0.0f, "%+.2f EV", Tr("노출(EV) 조절.", "Adjust exposure in EV stops."));
                fxSlider("FX CC Brightness", &u_fx_cc_brightness, &fx.ccBrightness, -1.0f, 1.0f, 0.0f, "%+.2f", Tr("밝기 오프셋 조절.", "Adjust brightness offset."));
                fxSlider("FX CC Contrast", &u_fx_cc_contrast, &fx.ccContrast, 0.0f, 3.0f, 1.0f, "%.2f", Tr("명암 대비 조절.", "Adjust contrast multiplier."));
                fxSlider("FX CC Saturation", &u_fx_cc_saturation, &fx.ccSaturation, 0.0f, 3.0f, 1.0f, "%.2f", Tr("채도 조절 (0=흑백, 1=원본).", "Adjust saturation (0=grayscale, 1=original)."));
                fxSlider("FX CC Hue", &u_fx_cc_hue, &fx.ccHueShift, -180.0f, 180.0f, 0.0f, "%+.1f deg", Tr("색조(Hue) 회전.", "Rotate color hue in degrees."));
                fxSlider("Temperature", nullptr, &fx.ccTemperature, -1.0f, 1.0f, 0.0f, "%+.2f", Tr("색온도(차가움 <-> 따뜻함).", "Adjust color temperature (Cool <-> Warm)."));
                fxSlider("Tint", nullptr, &fx.ccTint, -1.0f, 1.0f, 0.0f, "%+.2f", Tr("틴트(그린 <-> 마젠타).", "Adjust green/magenta tint balance."));
                ImGui::Separator();
                fxSlider("Levels Black", nullptr, &fx.ccBlackPoint, 0.0f, 0.90f, 0.0f, "%.3f", Tr("레벨 블랙 포인트.", "Levels black input point."));
                fxSlider("Levels White", nullptr, &fx.ccWhitePoint, 0.10f, 1.50f, 1.0f, "%.3f", Tr("레벨 화이트 포인트.", "Levels white input point."));
                if (fx.ccWhitePoint < fx.ccBlackPoint + 0.02f) fx.ccWhitePoint = fx.ccBlackPoint + 0.02f;
                fxSlider("Levels Gamma", nullptr, &fx.ccGamma, 0.15f, 4.0f, 1.0f, "%.2f", Tr("레벨 감마 보정.", "Levels midtone gamma."));
            }
            else if (fx.type == FX_GAUSSIAN_BLUR) {
                fxSlider("FX Blur Radius", &u_fx_blur_radius, &fx.blurRadius, 0.0f, 120.0f, 12.0f, "%.1f px",
                    Tr("2-Pass 분리형 가우시안 블러 반경(px).", "2-Pass separable Gaussian blur radius in pixels."));
                bool edgeRep = (fx.blurEdgeMode != 0);
                if (ImGui::Checkbox(Tr("경계 픽셀 반복 (Repeat Edge)##FxEdgeRep", "Repeat Edge Pixels##FxEdgeRep"), &edgeRep)) {
                    fx.blurEdgeMode = edgeRep ? 1 : 0;
                    SyncActiveCompFromGlobals();
                    RecordUndoHistoryIfChanged();
                }
            }
            else if (fx.type == FX_DIR_RADIAL_BLUR) {
                const char* blurModesKo[] = { "방향성 모션 블러 (Directional)", "방사형 줌 블러 (Radial Zoom)" };
                const char* blurModesEn[] = { "Directional Motion Blur", "Radial Zoom Blur" };
                if (ImGui::Combo(Tr("블러 모드##FxDirMode", "Blur Mode##FxDirMode"), &fx.dirBlurMode, (u_app_language == 0) ? blurModesKo : blurModesEn, 2)) {
                    SyncActiveCompFromGlobals();
                    RecordUndoHistoryIfChanged();
                }
                fxSlider("FX DirBlur Amount", &u_fx_dirblur_amount, &fx.dirBlurAmount, 0.0f, 150.0f, 18.0f, "%.1f px",
                    Tr("블러 강도/길이.", "Motion/Zoom blur strength."));
                if (fx.dirBlurMode == 0) {
                    fxSlider("FX DirBlur Angle", &u_fx_dirblur_angle, &fx.dirBlurAngle, -360.0f, 360.0f, 0.0f, "%.1f deg",
                        Tr("방향성 블러 각도(도).", "Directional blur angle in degrees."));
                }
                else {
                    fxSlider("Center X", nullptr, &fx.dirBlurCenterX, 0.0f, 1.0f, 0.5f, "%.2f", Tr("방사형 줌 중심 X (0~1).", "Radial zoom center X (0..1)."));
                    fxSlider("Center Y", nullptr, &fx.dirBlurCenterY, 0.0f, 1.0f, 0.5f, "%.2f", Tr("방사형 줌 중심 Y (0~1).", "Radial zoom center Y (0..1)."));
                }
                if (ImGui::SliderInt(Tr("샘플 수 (Samples)##FxDirSamp", "Samples##FxDirSamp"), &fx.dirBlurSamples, 4, 32, "%d", GetParamSliderFlags())) {
                    fx.dirBlurSamples = std::clamp(fx.dirBlurSamples, 2, 64);
                    if (!u_advanced_mode) fx.dirBlurSamples = std::clamp(fx.dirBlurSamples, 4, 32);
                    SyncActiveCompFromGlobals();
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
            }
            else if (fx.type == FX_GLOW) {
                const char* optModesKo[] = {
                    "1: Additive (선형 광학 발광)",
                    "2: Screen (소프트 네온)",
                    "3: Dark Shadow Aura (다크 그림자 오라)",
                    "4: Classic White-Hot Rim (과노출 코어)",
                    "5: 3D Translucent Silk (반투명 실크 광학)"
                };
                const char* optModesEn[] = {
                    "1: Additive (Pure Linear Glow)",
                    "2: Screen (Soft Neon)",
                    "3: Dark Shadow Aura (Alpha Matte)",
                    "4: Classic White-Hot Rim (Overexposed Core)",
                    "5: 3D Translucent Silk (Chromatic Optical)"
                };
                int modeIdx = std::clamp(fx.glowOpticalMode - 1, 0, 4);
                if (ImGui::Combo(Tr("광학 모드##FxOptGlowMode", "Glow Mode##FxOptGlowMode"), &modeIdx,
                    (u_app_language == 0) ? optModesKo : optModesEn, 5)) {
                    fx.glowOpticalMode = modeIdx + 1;
                    fx.glowBlendMode = (fx.glowOpticalMode == 2) ? 1 : 0;
                    SyncActiveCompFromGlobals();
                    RecordUndoHistoryIfChanged();
                }
                fxSlider("FX Glow Radius", &u_fx_glow_radius, &fx.glowRadius, 0.0f, 120.0f, 40.0f, "%.1f px",
                    Tr("광학 글로우 확산 반경 (기본 40px, Alt+클릭 시 40px 리셋).", "Optical glow blur spread radius in pixels (default 40px)."));
                fxSlider("FX Glow Intensity", &u_fx_glow_intensity, &fx.glowIntensity, 0.0f, 10.0f, 1.5f, "%.2f",
                    Tr("광학 글로우 발광 세기.", "Optical glow emission intensity."));
                fxSlider("FX Glow Threshold", &u_fx_glow_threshold, &fx.glowThreshold, 0.0f, 2.0f, 0.0f, "%.2f",
                    Tr("발광 추출 휘도 임계값 (0.0 = 레이어 전체 발광, 높일수록 밝은 하이라이트만 발광).",
                       "Luminance extraction threshold (0.0 = full layer emission, higher = highlights only)."));
                fxSlider("FX Glow Shadow Opacity", &u_fx_glow_shadow_op, &fx.glowShadowOpacity, 0.0f, 2.0f, 0.0f, "%.2f",
                    Tr("레이어 뒤편에 깔리는 다크 섀도우 오라 불투명도.", "Dark shadow aura opacity behind the glowing layer."));
                if (fx.glowOpticalMode == 4) {
                    fxSlider("FX Glow White-Hot", &u_fx_glow_white_hot, &fx.glowWhiteHotMix, 0.1f, 2.5f, 1.0f, "%.2f",
                        Tr("밀집 영역의 과노출 화이트-핫 코어 점화 세기.", "White-Hot Core overexposure ignition strength."));
                }
                if (fx.glowOpticalMode == 4 || fx.glowOpticalMode == 5) {
                    fxSlider("FX Glow Chromatic Shift", &u_fx_glow_chroma, &fx.glowChromaShift, 1.0f, 20.0f, 5.5f, "%.2f",
                        Tr("외곽 블룸 색채 심화 편이 (1.0 = 원본 색 유지 ~ 20.0 = 깊은 원색).", "Outer bloom chromatic hue shift (1.0 = none to 20.0 = deep primary)."));
                }
                if (ImGui::ColorEdit3(Tr("글로우 틴트##FxGlowTint", "Glow Tint##FxGlowTint"), fx.glowTint)) {
                    SyncActiveCompFromGlobals();
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) RecordUndoHistoryIfChanged();
                ImGui::SameLine();
                if (DrawStudioButton("Pick##FxGlowPick", false, ImVec2(48.0f, 22.0f), BTN_ACTION)) {
                    StartGlobalEyedropper(fx.glowTint);
                }
            }
            else if (fx.type == FX_CHROMATIC_ABERRATION) {
                const char* caModesKo[] = { "방향성 분리 (Directional)", "방사형 렌즈 분리 (Radial)" };
                const char* caModesEn[] = { "Directional Shift", "Radial Lens Fringing" };
                if (ImGui::Combo(Tr("분리 모드##FxCaMode", "Mode##FxCaMode"), &fx.chromaMode, (u_app_language == 0) ? caModesKo : caModesEn, 2)) {
                    SyncActiveCompFromGlobals();
                    RecordUndoHistoryIfChanged();
                }
                fxSlider("FX Chroma Amount", &u_fx_chroma_amount, &fx.chromaAmount, 0.0f, 80.0f, 8.0f, "%.1f px",
                    Tr("RGB 채널 색수차 분리 강도(px).", "RGB chromatic aberration separation strength in pixels."));
                if (fx.chromaMode == 0) {
                    fxSlider("Shift Angle", nullptr, &fx.chromaAngle, -360.0f, 360.0f, 0.0f, "%.1f deg",
                        Tr("방향성 색수차 각도.", "Directional RGB separation angle."));
                }
            }
            else if (fx.type == FX_TURBULENT_DISPLACE) {
                fxSlider("FX Turb Amount", &u_fx_turb_amount, &fx.turbAmount, 0.0f, 200.0f, 24.0f, "%.1f px",
                    Tr("노이즈 기반 UV 왜곡 강도(px).", "Noise-based UV displacement strength in pixels."));
                fxSlider("Turb Size", nullptr, &fx.turbSize, 8.0f, 400.0f, 90.0f, "%.1f px",
                    Tr("왜곡 노이즈 패턴 크기.", "Turbulence noise scale in pixels."));
                fxSlider("FX Turb Evolution", &u_fx_turb_evolution, &fx.turbEvolution, 0.0f, 100.0f, 0.0f, "%.2f",
                    Tr("노이즈 위상(Evolution) 진행.", "Turbulence phase evolution."));
                ImGui::Separator();
                fxSlider("FX Glitch Amount", &u_fx_glitch_amount, &fx.glitchAmount, 0.0f, 1.0f, 0.0f, "%.2f",
                    Tr("디지털 글리치 수평 블록 찢김 및 RGB 시프트 강도.", "Digital glitch horizontal block displacement & RGB split."));
                fxSlider("Scanline Bands", nullptr, &fx.glitchScanlines, 4.0f, 240.0f, 28.0f, "%.0f",
                    Tr("글리치 스캔라인 분할 대역 수.", "Number of horizontal glitch scanline bands."));
            }
            else if (fx.type == FX_DISPLACEMENT_MAP) {
                const char* dmapSrcKo[] = { "타임라인 미디어 (Timeline Media)", "프리컴포지션 (Pre-Composition)" };
                const char* dmapSrcEn[] = { "Timeline Media", "Pre-Composition" };
                if (ImGui::Combo(Tr("맵 소스##FxDmapSrc", "Map Source##FxDmapSrc"), &fx.dmapSourceMode, (u_app_language == 0) ? dmapSrcKo : dmapSrcEn, 2)) {
                    SyncActiveCompFromGlobals();
                    RecordUndoHistoryIfChanged();
                }
                if (fx.dmapSourceMode == 1) {
                    int activeCompId = (g_ActiveCompIdx >= 0 && g_ActiveCompIdx < (int)g_Compositions.size()) ? g_Compositions[g_ActiveCompIdx].compId : -1;
                    const char* curPcName = Tr("(프리컴프 선택...)", "(Select Pre-Comp...)");
                    for (const auto& pc : g_Compositions) {
                        if (pc.compId == fx.dmapPrecompId) { curPcName = pc.name.c_str(); break; }
                    }
                    if (ImGui::BeginCombo(Tr("소스 컴프##FxDmapPc", "Source Comp##FxDmapPc"), curPcName)) {
                        for (const auto& pc : g_Compositions) {
                            if (pc.compId == activeCompId) continue;
                            bool sel = (pc.compId == fx.dmapPrecompId);
                            if (ImGui::Selectable(pc.name.c_str(), sel)) {
                                fx.dmapPrecompId = pc.compId;
                                SyncActiveCompFromGlobals();
                                RecordUndoHistoryIfChanged();
                            }
                        }
                        ImGui::EndCombo();
                    }
                }
                const char* dmapChKo[] = { "휘도 (Luminance)", "R / G 채널 (Red & Green)" };
                const char* dmapChEn[] = { "Luminance", "R / G Channels" };
                if (ImGui::Combo(Tr("샘플 채널##FxDmapCh", "Channel##FxDmapCh"), &fx.dmapChannelMode, (u_app_language == 0) ? dmapChKo : dmapChEn, 2)) {
                    SyncActiveCompFromGlobals();
                    RecordUndoHistoryIfChanged();
                }
                fxSlider("FX DMap Horiz", &u_fx_dmap_h, &fx.dmapMaxH, -250.0f, 250.0f, 25.0f, "%.1f px",
                    Tr("맵 밝기에 따른 최대 가로 변위(px).", "Max horizontal displacement in pixels."));
                fxSlider("FX DMap Vert", &u_fx_dmap_v, &fx.dmapMaxV, -250.0f, 250.0f, 25.0f, "%.1f px",
                    Tr("맵 밝기에 따른 최대 세로 변위(px).", "Max vertical displacement in pixels."));
            }

            ImGui::Unindent(8.0f);
            ImGui::Spacing();
        }
        ImGui::PopID();
    }

    if (deleteIdx >= 0 && deleteIdx < (int)activeL.effects.size()) {
        activeL.effects.erase(activeL.effects.begin() + deleteIdx);
        if (activeL.effects.empty()) activeL.selectedEffectIdx = -1;
        else activeL.selectedEffectIdx = std::clamp(activeL.selectedEffectIdx, 0, (int)activeL.effects.size() - 1);
        SyncActiveEffectMirrorsFromLayer(activeL);
        SyncActiveCompFromGlobals();
        RecordUndoHistoryIfChanged();
    }
    else if (moveFrom >= 0 && moveTo >= 0 && moveFrom != moveTo &&
             moveFrom < (int)activeL.effects.size() && moveTo < (int)activeL.effects.size()) {
        LayerEffect moved = activeL.effects[moveFrom];
        activeL.effects.erase(activeL.effects.begin() + moveFrom);
        activeL.effects.insert(activeL.effects.begin() + moveTo, moved);
        activeL.selectedEffectIdx = moveTo;
        SyncActiveEffectMirrorsFromLayer(activeL);
        SyncActiveCompFromGlobals();
        RecordUndoHistoryIfChanged();
    }

    EndInspectorDepthSection(sec);
}

// ====================================================================================
// --- 14. 12단계-B1: 실시간 수식 표현식 편집기 (Inspector 섹션 + 플로팅 Expression Editor) ---
// ====================================================================================
inline void DrawInspectorExpressionsSection() {
    const StudioThemePalette& T = GetTheme();
    int activeCnt = 0;
    for (const auto& ex : g_ParamExpressions) if (ex.enabled) activeCnt++;

    char hdrBuf[128];
    if (g_ParamExpressions.empty()) {
        snprintf(hdrBuf, sizeof(hdrBuf), "%s###ExpressionsSecHeader",
            Tr("수식 표현식 엔진 (Expressions · fx)", "Expressions Engine (fx)"));
    }
    else {
        snprintf(hdrBuf, sizeof(hdrBuf), "%s (%d/%d)###ExpressionsSecHeader",
            Tr("수식 표현식 엔진 (Expressions · fx)", "Expressions Engine (fx)"),
            activeCnt, (int)g_ParamExpressions.size());
    }

    auto sec = BeginInspectorDepthSection(hdrBuf); // 기본 접힘 상태(Collapsed) 유지
    if (!sec.open) return;

    static int addExprParamIdx = 0;
    if (!g_AutomatableParams.empty()) {
        addExprParamIdx = std::clamp(addExprParamIdx, 0, (int)g_AutomatableParams.size() - 1);
        ImGui::SetNextItemWidth(std::max(120.0f, ImGui::GetContentRegionAvail().x - 102.0f));
        if (ImGui::BeginCombo("##AddExprParamCombo", g_AutomatableParams[addExprParamIdx].name.c_str())) {
            for (int i = 0; i < (int)g_AutomatableParams.size(); ++i) {
                bool sel = (i == addExprParamIdx);
                if (ImGui::Selectable(g_AutomatableParams[i].name.c_str(), sel)) addExprParamIdx = i;
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine(0, 6.0f);
        if (DrawStudioButton("+ Edit fx##OpenExprAdd", false, ImVec2(92.0f, 22.0f), BTN_ACTION,
            Tr("선택한 파라미터에 수식 표현식을 추가하거나 편집기를 엽니다.", "Add or edit a procedural Expression for the selected parameter."))) {
            OpenExpressionEditorForParam(g_AutomatableParams[addExprParamIdx].name);
        }
    }

    if (g_ParamExpressions.empty()) {
        DrawWrappedHintText(T.textSecondary,
            Tr("활성 표현식이 없습니다. 아무 슬라이더에서 우클릭 -> Edit Expression으로 연결하세요.",
               "No expressions yet. Right-click any slider/knob -> Edit Expression (fx) to bind one."));
        EndInspectorDepthSection(sec);
        return;
    }

    ImGui::Spacing();
    std::string pendingDelete;
    for (int i = 0; i < (int)g_ParamExpressions.size(); ++i) {
        ImGui::PushID(52000 + i);
        ParamExpression& ex = g_ParamExpressions[i];
        if (DrawStudioButton(ex.enabled ? "ON##ExEn" : "OFF##ExEn", ex.enabled, ImVec2(36.0f, 20.0f),
            ex.enabled ? (ex.valid ? BTN_TRANSPORT : BTN_DANGER) : BTN_ACTION)) {
            ex.enabled = !ex.enabled;
            RecordUndoHistoryIfChanged();
        }
        ImGui::SameLine(0, 4.0f);
        if (DrawStudioButton("fx##ExEdit", (show_expression_editor && g_ActiveExprParamName == ex.paramName), ImVec2(28.0f, 20.0f), BTN_ACTION,
            Tr("표현식 편집기 열기", "Open Expression Editor"))) {
            OpenExpressionEditorForParam(ex.paramName);
        }
        ImGui::SameLine(0, 5.0f);
        std::string exDisp = FormatScopedParamDisplayName(ex.paramName);
        if (!ex.valid) {
            ImGui::TextColored(ColU32ToVec4(T.semStopMute), "[ERR] %s", exDisp.c_str());
        }
        else {
            ImGui::TextColored(ColU32ToVec4(T.textPrimary), "%s", exDisp.c_str());
        }
        ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 6.0f, ImGui::GetContentRegionMax().x - 24.0f));
        if (DrawStudioButton("X##ExDel", false, ImVec2(22.0f, 20.0f), BTN_DANGER)) {
            pendingDelete = ex.paramName;
        }
        ImGui::TextColored(ColU32ToVec4(T.textSecondary), "  %s  (= %.2f)", ex.code.c_str(), ex.lastEvalVal);
        ImGui::PopID();
    }
    if (!pendingDelete.empty()) {
        RemoveParamExpressionByName(pendingDelete);
    }

    EndInspectorDepthSection(sec);
}

inline void DrawExpressionEditorWindow(int window_width, int window_height) {
    if (!show_expression_editor) return;
    const StudioThemePalette& T = GetTheme();

    ImGui::SetNextWindowSize(ImVec2(560.0f, 360.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(440.0f, 300.0f), ImVec2(1400.0f, 900.0f));
    ImGui::Begin(Tr("수식 표현식 편집기 (Expression Editor · fx)###ExprEditorWin",
                    "Expression Editor (fx)###ExprEditorWin"),
        &show_expression_editor, ImGuiWindowFlags_NoCollapse);
    ApplyMagneticSnap(window_width, window_height, 440.0f, 300.0f);
    HandleFloatingWindowEscClose(&show_expression_editor);

    if (g_ActiveExprParamName.empty() && !g_ParamExpressions.empty()) {
        g_ActiveExprParamName = g_ParamExpressions.front().paramName;
        snprintf(g_ExprEditorBuf, sizeof(g_ExprEditorBuf), "%s", g_ParamExpressions.front().code.c_str());
    }

    // 상단 대상 파라미터 선택 & 상태 표시
    ImGui::AlignTextToFramePadding();
    ImGui::Text("%s", Tr("대상 파라미터:", "Target Parameter:"));
    ImGui::SameLine(0, 6.0f);
    ImGui::SetNextItemWidth(std::max(140.0f, std::min(240.0f, ImGui::GetContentRegionAvail().x - 156.0f)));
    std::string activeExprDisp = g_ActiveExprParamName.empty() ? "(Select...)" : FormatScopedParamDisplayName(g_ActiveExprParamName);
    if (ImGui::BeginCombo("##ExprTargetCombo", activeExprDisp.c_str())) {
        for (const auto& p : g_AutomatableParams) {
            std::string candKey = MakeScopedParamKey(p.name, GetActiveLayerIdSafe());
            std::string candDisp = FormatScopedParamDisplayName(candKey);
            bool sel = (candKey == g_ActiveExprParamName || p.name == g_ActiveExprParamName);
            if (ImGui::Selectable(candDisp.c_str(), sel)) {
                OpenExpressionEditorForParam(candKey);
            }
            if (sel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }

    ParamExpression* curEx = g_ActiveExprParamName.empty() ? nullptr : FindParamExpressionByName(g_ActiveExprParamName);
    if (curEx) {
        ImGui::SameLine(0, 8.0f);
        if (DrawStudioButton(curEx->enabled ? "FX: ON##ExprWinEn" : "FX: OFF##ExprWinEn", curEx->enabled, ImVec2(72.0f, 22.0f),
            curEx->enabled ? BTN_TRANSPORT : BTN_ACTION)) {
            curEx->enabled = !curEx->enabled;
            RecordUndoHistoryIfChanged();
        }
        ImGui::SameLine(0, 6.0f);
        if (DrawStudioButton(Tr("삭제##ExprWinDel", "Delete##ExprWinDel"), false, ImVec2(66.0f, 22.0f), BTN_DANGER)) {
            RemoveParamExpressionByName(curEx->paramName);
            curEx = nullptr;
        }
    }

    ImGui::Separator();

    if (curEx) {
        // 실시간 평가 결과 & 컴파일 상태 배지
        if (curEx->valid) {
            ImGui::TextColored(ColU32ToVec4(T.semPlay), "[OK]");
            ImGui::SameLine(0, 8.0f);
            ImGui::TextColored(ColU32ToVec4(T.textPrimary), "%s: %.3f  ->  %.3f",
                Tr("실시간 평가 (Base -> Expr)", "Live Eval (Base -> Expr)"), curEx->lastBaseVal, curEx->lastEvalVal);
        }
        else {
            ImGui::TextColored(ColU32ToVec4(T.semStopMute), "[!] %s: %s",
                Tr("구문 오류 (기존 값으로 안전 폴백)", "Syntax Error (safe fallback to value)"),
                curEx->errorMsg.c_str());
        }

        ImGui::Spacing();
        ImVec2 editSz(std::max(260.0f, ImGui::GetContentRegionAvail().x), 84.0f);
        if (ImGui::InputTextMultiline("##ExprCodeInput", g_ExprEditorBuf, sizeof(g_ExprEditorBuf), editSz)) {
            curEx->code = g_ExprEditorBuf;
            CompileParamExpression(*curEx);
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            RecordUndoHistoryIfChanged();
        }

        ImGui::Spacing();
        ImGui::TextColored(ColU32ToVec4(T.textSecondary), "%s", Tr("빠른 프리셋 삽입:", "Quick Presets:"));
        auto presetChip = [&](const char* lbl, const char* exprStr) {
            if (DrawStudioButton(lbl, false, ImVec2(0.0f, 21.0f), BTN_TOOL)) {
                snprintf(g_ExprEditorBuf, sizeof(g_ExprEditorBuf), "%s", exprStr);
                curEx->code = exprStr;
                curEx->enabled = true;
                CompileParamExpression(*curEx);
                RecordUndoHistoryIfChanged();
            }
        };
        presetChip("Wiggle##ExP1", "wiggle(3.0, 15.0)");
        ImGui::SameLine(0, 4.0f);
        presetChip("Sine Wave##ExP2", "value + sin(time * 4.0) * 20.0");
        ImGui::SameLine(0, 4.0f);
        presetChip("Bass Kick##ExP3", "value + bass * 45.0");
        ImGui::SameLine(0, 4.0f);
        presetChip("Beat Pulse##ExP4", "value + (1.0 - fract(beat)) * 25.0");
        ImGui::SameLine(0, 4.0f);
        presetChip("Smooth Noise##ExP5", "value + noise(time * 2.5) * 30.0");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("내장 변수 (Variables):", "Built-in Variables:"));
        ImGui::TextWrapped("time, frame, bpm, beat, value, audioLevel, bass, mid, high, pi");
        ImGui::TextColored(ColU32ToVec4(T.accent), "%s", Tr("내장 함수 (Functions):", "Built-in Functions:"));
        ImGui::TextWrapped("sin(x), cos(x), tan(x), abs(x), min(a,b), max(a,b), clamp(x,lo,hi), lerp(a,b,t), smoothstep(e0,e1,x), pow(a,b), floor(x), fract(x), sqrt(x), noise(x), wiggle(freq, amp)");
    }
    else {
        DrawWrappedHintText(T.textSecondary,
            Tr("편집할 파라미터를 선택하거나 슬라이더 우클릭 -> Edit Expression을 선택하세요.",
               "Select a target parameter above or right-click any slider -> Edit Expression."));
    }

    ImGui::End();
}

// ====================================================================================
// --- 15. 12단계-B2: 멀티 카메라 3D 분할 뷰포트 계산, 독립 조작 & 3D 가이드 와이어프레임 ---
// ====================================================================================
inline const char* GetViewportCameraDisplayName(int camType) {
    switch (camType) {
    case VCAM_ACTIVE:    return "Active Camera";
    case VCAM_FRONT:     return "Front";
    case VCAM_TOP:       return "Top";
    case VCAM_LEFT:      return "Left";
    case VCAM_RIGHT:     return "Right";
    case VCAM_CUSTOM_3D: return "Custom 3D View";
    default:             return "Active Camera";
    }
}

inline CameraRenderOverride ComputeAuxiliaryCameraOverride(const ViewportPaneState& pane, float paneAspect) {
    CameraRenderOverride ov;
    if (pane.camType == VCAM_ACTIVE) {
        ov.enabled = false;
        return ov;
    }
    ov.enabled = true;
    float safeAsp = std::max(0.1f, paneAspect);
    ov.camNear = 1.0f;
    ov.camFar = 16000.0f;

    if (pane.camType == VCAM_CUSTOM_3D) {
        ov.isOrtho = false;
        float yawRad = pane.customYawDeg * (PI_F / 180.0f);
        float pitchRad = std::clamp(pane.customPitchDeg, -86.0f, 86.0f) * (PI_F / 180.0f);
        float dist = std::clamp(pane.customDist, 60.0f, 9000.0f);
        Vec3f tgt = { pane.customTargetX, pane.customTargetY, pane.customTargetZ };
        Vec3f eye = {
            tgt.x + dist * std::cos(pitchRad) * std::sin(yawRad),
            tgt.y + dist * std::sin(pitchRad),
            tgt.z + dist * std::cos(pitchRad) * std::cos(yawRad)
        };
        ov.eyePos = eye;
        ov.camDist = dist;
        ov.tanHalfFov = std::tan(45.0f * 0.5f * (PI_F / 180.0f));
        ov.viewMat = MakeCameraViewMatrixFromVectors(eye, tgt, { 0.0f, 1.0f, 0.0f }, 0.0f, ov.camRight, ov.camUp, ov.camFwd);
        ov.projMat = MakePerspectiveMatrix(45.0f, safeAsp, ov.camNear, ov.camFar);
        float oh = dist * ov.tanHalfFov;
        ov.orthoMat = MakeOrthoMatrix(oh * safeAsp, oh, ov.camNear, ov.camFar);
    }
    else {
        // 직교 투영 뷰 (Front / Top / Left / Right)
        ov.isOrtho = true;
        float zoom = std::clamp(pane.orthoZoom, 0.08f, 16.0f);
        float halfH = 420.0f / zoom;
        float halfW = halfH * safeAsp;
        float orthoDist = 2600.0f;
        Vec3f tgt = { 0.0f, 0.0f, 0.0f };
        Vec3f eye = { 0.0f, 0.0f, orthoDist };
        Vec3f up = { 0.0f, 1.0f, 0.0f };

        if (pane.camType == VCAM_FRONT) {
            tgt = { pane.orthoPanX, pane.orthoPanY, 0.0f };
            eye = { tgt.x, tgt.y, orthoDist };
            up  = { 0.0f, 1.0f, 0.0f };
        }
        else if (pane.camType == VCAM_TOP) {
            tgt = { pane.orthoPanX, 0.0f, pane.orthoPanY };
            eye = { tgt.x, orthoDist, tgt.z };
            up  = { 0.0f, 0.0f, -1.0f };
        }
        else if (pane.camType == VCAM_LEFT) {
            tgt = { 0.0f, pane.orthoPanY, pane.orthoPanX };
            eye = { -orthoDist, tgt.y, tgt.z };
            up  = { 0.0f, 1.0f, 0.0f };
        }
        else { // VCAM_RIGHT
            tgt = { 0.0f, pane.orthoPanY, -pane.orthoPanX };
            eye = { orthoDist, tgt.y, tgt.z };
            up  = { 0.0f, 1.0f, 0.0f };
        }

        ov.eyePos = eye;
        ov.camDist = std::max(80.0f, halfH / 0.41421356f);
        ov.tanHalfFov = 0.41421356f;
        ov.viewMat = MakeCameraViewMatrixFromVectors(eye, tgt, up, 0.0f, ov.camRight, ov.camUp, ov.camFwd);
        ov.orthoMat = MakeOrthoMatrix(halfW, halfH, 1.0f, 12000.0f);
        ov.projMat = ov.orthoMat;
    }
    return ov;
}

inline void HandleAuxiliaryViewportCameraInteraction(ViewportPaneState& pane, int paneIdx, ImVec2 pMin, ImVec2 pMax, bool hovered) {
    if (pane.camType == VCAM_ACTIVE) return;
    if (isRendering || isColorPicking || g_GlobalEyedropper.active || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) return;

    static int s_AuxDragPane = -1;
    static int s_AuxDragMode = 0; // 1: Orbit, 2: Pan, 3: Zoom
    static ImVec2 s_AuxLastMouse = ImVec2(0.0f, 0.0f);

    ImGuiIO& io = ImGui::GetIO();
    float viewH = std::max(64.0f, pMax.y - pMin.y);

    if (hovered) {
        if (pane.camType == VCAM_CUSTOM_3D) {
            g_HoverHintText = Tr("Custom 3D 뷰: Alt+좌드래그(오빗) · 중간버튼(팬) · 휠(줌) — Active Camera에 영향 없음",
                                 "Custom 3D View: Alt+LMB (Orbit) · MMB (Pan) · Wheel (Zoom) — independent of Active Camera.");
        }
        else {
            g_HoverHintText = Tr("직교 뷰: 중간버튼 또는 Alt+좌드래그(팬) · 휠(줌) — Active Camera에 영향 없음",
                                 "Ortho View: MMB or Alt+LMB Drag (Pan) · Wheel (Zoom) — independent of Active Camera.");
        }

        if (io.MouseWheel != 0.0f) {
            if (pane.camType == VCAM_CUSTOM_3D) {
                pane.customDist = std::clamp(pane.customDist * std::pow(0.88f, io.MouseWheel), 60.0f, 9000.0f);
            }
            else {
                pane.orthoZoom = std::clamp(pane.orthoZoom * std::pow(1.14f, io.MouseWheel), 0.08f, 16.0f);
            }
        }

        if (s_AuxDragPane == -1) {
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle) || (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && io.KeyAlt && io.KeyShift)) {
                s_AuxDragPane = paneIdx;
                s_AuxDragMode = 2; // Pan
                s_AuxLastMouse = io.MousePos;
            }
            else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && (io.KeyAlt || u_gizmo_mode == GIZMO_NONE)) {
                s_AuxDragPane = paneIdx;
                s_AuxDragMode = (pane.camType == VCAM_CUSTOM_3D) ? 1 : 2; // Custom3D=Orbit, Ortho=Pan
                s_AuxLastMouse = io.MousePos;
            }
            else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && io.KeyAlt) {
                s_AuxDragPane = paneIdx;
                s_AuxDragMode = 3; // Zoom
                s_AuxLastMouse = io.MousePos;
            }
        }
    }

    if (s_AuxDragPane == paneIdx) {
        bool down = (s_AuxDragMode == 2)
            ? (ImGui::IsMouseDown(ImGuiMouseButton_Middle) || ImGui::IsMouseDown(ImGuiMouseButton_Left))
            : ((s_AuxDragMode == 1) ? ImGui::IsMouseDown(ImGuiMouseButton_Left) : ImGui::IsMouseDown(ImGuiMouseButton_Right));

        if (down) {
            float dx = io.MousePos.x - s_AuxLastMouse.x;
            float dy = io.MousePos.y - s_AuxLastMouse.y;
            s_AuxLastMouse = io.MousePos;

            if (pane.camType == VCAM_CUSTOM_3D) {
                if (s_AuxDragMode == 1) {
                    pane.customYawDeg -= dx * 0.45f;
                    pane.customPitchDeg = std::clamp(pane.customPitchDeg + dy * 0.42f, -86.0f, 86.0f);
                }
                else if (s_AuxDragMode == 2) {
                    CameraRenderOverride ov = ComputeAuxiliaryCameraOverride(pane, std::max(0.1f, (pMax.x - pMin.x) / viewH));
                    float panScale = (pane.customDist * 0.9f) / viewH;
                    pane.customTargetX += (-ov.camRight.x * dx + ov.camUp.x * dy) * panScale;
                    pane.customTargetY += (-ov.camRight.y * dx + ov.camUp.y * dy) * panScale;
                    pane.customTargetZ += (-ov.camRight.z * dx + ov.camUp.z * dy) * panScale;
                }
                else if (s_AuxDragMode == 3) {
                    pane.customDist = std::clamp(pane.customDist * std::pow(1.006f, dy - dx * 0.35f), 60.0f, 9000.0f);
                }
            }
            else {
                if (s_AuxDragMode == 2) {
                    float unitsPerPx = (840.0f / std::max(0.08f, pane.orthoZoom)) / viewH;
                    pane.orthoPanX -= dx * unitsPerPx;
                    pane.orthoPanY += dy * unitsPerPx;
                }
                else if (s_AuxDragMode == 3) {
                    pane.orthoZoom = std::clamp(pane.orthoZoom * std::pow(0.994f, dy), 0.08f, 16.0f);
                }
            }
        }
        else {
            s_AuxDragPane = -1;
            s_AuxDragMode = 0;
        }
    }
}

inline void DrawAuxiliaryViewport3DGuides(ImDrawList* draw, const ViewportPaneState& pane, ImVec2 pMin, ImVec2 pMax, const Mat4f& sceneBaseMat, float mainAspect) {
    if (!g_ShowViewportGuides || pane.camType == VCAM_ACTIVE || !pane.hasLastMats) return;

    const StudioThemePalette& T = GetTheme();
    float vw = std::max(1.0f, pMax.x - pMin.x);
    float vh = std::max(1.0f, pMax.y - pMin.y);
    Mat4f vp = Mat4Mul(pane.lastProjMat, pane.lastViewMat);

    auto mulMat4Pt = [](const Mat4f& M, Vec3f v, float& ox, float& oy, float& oz, float& ow) {
        ox = M.m[0] * v.x + M.m[4] * v.y + M.m[8]  * v.z + M.m[12];
        oy = M.m[1] * v.x + M.m[5] * v.y + M.m[9]  * v.z + M.m[13];
        oz = M.m[2] * v.x + M.m[6] * v.y + M.m[10] * v.z + M.m[14];
        ow = M.m[3] * v.x + M.m[7] * v.y + M.m[11] * v.z + M.m[15];
    };

    auto projectPt = [&](Vec3f worldPos, ImVec2& outSc) -> bool {
        float cx, cy, cz, cw;
        mulMat4Pt(vp, worldPos, cx, cy, cz, cw);
        if (cw <= 0.001f) return false;
        float ndcX = cx / cw;
        float ndcY = cy / cw;
        outSc = ImVec2(pMin.x + (ndcX * 0.5f + 0.5f) * vw, pMin.y + (0.5f - ndcY * 0.5f) * vh);
        return true;
    };

    auto drawLine3D = [&](Vec3f a, Vec3f b, ImU32 col, float thk = 1.0f) {
        float ax, ay, az, aw, bx, by, bz, bw;
        mulMat4Pt(vp, a, ax, ay, az, aw);
        mulMat4Pt(vp, b, bx, by, bz, bw);
        const float epsW = 0.05f;
        if (aw <= epsW && bw <= epsW) return;
        if (aw <= epsW) {
            float t = (epsW - aw) / std::max(1e-5f, bw - aw);
            ax += (bx - ax) * t; ay += (by - ay) * t; az += (bz - az) * t; aw = epsW;
        }
        else if (bw <= epsW) {
            float t = (epsW - bw) / std::max(1e-5f, aw - bw);
            bx += (ax - bx) * t; by += (ay - by) * t; bz += (az - bz) * t; bw = epsW;
        }
        ImVec2 sa(pMin.x + ((ax / aw) * 0.5f + 0.5f) * vw, pMin.y + (0.5f - (ay / aw) * 0.5f) * vh);
        ImVec2 sb(pMin.x + ((bx / bw) * 0.5f + 0.5f) * vw, pMin.y + (0.5f - (by / bw) * 0.5f) * vh);
        draw->AddLine(sa, sb, col, thk);
    };

    draw->PushClipRect(pMin, pMax, true);
    ImDrawListFlags prevFlags = draw->Flags;
    draw->Flags |= ImDrawListFlags_AntiAliasedLines;

    // 1) 3D 기준 평면 그리드 + 원점 축 (보조 뷰 공간 지각용)
    ImU32 gridCol = T.isLight ? IM_COL32(60, 72, 92, 46) : IM_COL32(160, 178, 210, 34);
    const float gStep = 100.0f;
    const int gHalf = 6;
    const float gSpan = gStep * gHalf;
    for (int i = -gHalf; i <= gHalf; ++i) {
        float c = i * gStep;
        if (pane.camType == VCAM_FRONT) {
            drawLine3D({ c, -gSpan, 0.0f }, { c, gSpan, 0.0f }, gridCol, 1.0f);
            drawLine3D({ -gSpan, c, 0.0f }, { gSpan, c, 0.0f }, gridCol, 1.0f);
        }
        else if (pane.camType == VCAM_LEFT || pane.camType == VCAM_RIGHT) {
            drawLine3D({ 0.0f, -gSpan, c }, { 0.0f, gSpan, c }, gridCol, 1.0f);
            drawLine3D({ 0.0f, c, -gSpan }, { 0.0f, c, gSpan }, gridCol, 1.0f);
        }
        else { // TOP & CUSTOM_3D -> XZ floor grid
            drawLine3D({ c, 0.0f, -gSpan }, { c, 0.0f, gSpan }, gridCol, 1.0f);
            drawLine3D({ -gSpan, 0.0f, c }, { gSpan, 0.0f, c }, gridCol, 1.0f);
        }
    }
    drawLine3D({ 0, 0, 0 }, { 90, 0, 0 }, IM_COL32(235, 86, 86, 175), 1.2f);
    drawLine3D({ 0, 0, 0 }, { 0, 90, 0 }, IM_COL32(82, 212, 128, 175), 1.2f);
    drawLine3D({ 0, 0, 0 }, { 0, 0, 90 }, IM_COL32(82, 152, 248, 175), 1.2f);

    // 2) Active Camera 절두체(Frustum) 와이어프레임 & Target 라인
    {
        Vec3f camEye, camTgt, camBaseUp, cR, cU, cF;
        ComputeEffectiveCameraVectorsForList(g_FormLayers, camEye, camTgt, camBaseUp);
        MakeCameraViewMatrixFromVectors(camEye, camTgt, camBaseUp, u_cam_roll, cR, cU, cF);
        float safeFov = std::clamp(u_cam_fov, 10.0f, 120.0f);
        float tanHf = std::tan(safeFov * 0.5f * (PI_F / 180.0f));
        float asp = std::max(0.1f, mainAspect);
        float camDist = std::max(40.0f, Vec3Length(camTgt - camEye));
        float nearD = std::clamp(camDist * 0.08f, 18.0f, 80.0f);
        float farD  = std::clamp(camDist * 1.15f, 220.0f, 1800.0f);

        auto frustumCorners = [&](float d, Vec3f outC[4]) {
            float hh = d * tanHf;
            float hw = hh * asp;
            Vec3f cen = camEye + cF * d;
            outC[0] = cen - cR * hw + cU * hh; // TL
            outC[1] = cen + cR * hw + cU * hh; // TR
            outC[2] = cen + cR * hw - cU * hh; // BR
            outC[3] = cen - cR * hw - cU * hh; // BL
        };
        Vec3f nC[4], fC[4];
        frustumCorners(nearD, nC);
        frustumCorners(farD, fC);

        ImU32 camCol = T.isLight ? IM_COL32(214, 126, 18, 225) : IM_COL32(255, 184, 76, 220);
        ImU32 camSoft = T.isLight ? IM_COL32(214, 126, 18, 120) : IM_COL32(255, 184, 76, 115);

        for (int i = 0; i < 4; ++i) {
            drawLine3D(camEye, nC[i], camCol, 1.1f);
            drawLine3D(nC[i], fC[i], camSoft, 1.0f);
            drawLine3D(nC[i], nC[(i + 1) % 4], camCol, 1.1f);
            drawLine3D(fC[i], fC[(i + 1) % 4], camSoft, 1.0f);
        }
        if (u_cam_dof_enabled) {
            Vec3f dofC[4];
            frustumCorners(std::clamp(u_cam_focus_dist, nearD, farD), dofC);
            ImU32 dofCol = IM_COL32(94, 226, 184, 180);
            for (int i = 0; i < 4; ++i) drawLine3D(dofC[i], dofC[(i + 1) % 4], dofCol, 1.1f);
        }
        drawLine3D(camEye, camTgt, camSoft, 1.0f);

        ImVec2 eyeSc, tgtSc;
        if (projectPt(camEye, eyeSc)) {
            draw->AddCircleFilled(eyeSc, 4.0f, camCol, 12);
            draw->AddText(ImVec2(eyeSc.x + 6.0f, eyeSc.y - 7.0f), camCol, "Active Cam");
        }
        if (projectPt(camTgt, tgtSc)) {
            draw->AddLine(ImVec2(tgtSc.x - 4.0f, tgtSc.y), ImVec2(tgtSc.x + 4.0f, tgtSc.y), camCol, 1.1f);
            draw->AddLine(ImVec2(tgtSc.x, tgtSc.y - 4.0f), ImVec2(tgtSc.x, tgtSc.y + 4.0f), camCol, 1.1f);
        }
    }

    // 3) 3D 레이어 바운딩 와이어프레임 & Null Object 3축 표시
    auto mulMat4V3 = [](const Mat4f& M, Vec3f v) -> Vec3f {
        return {
            M.m[0] * v.x + M.m[4] * v.y + M.m[8]  * v.z + M.m[12],
            M.m[1] * v.x + M.m[5] * v.y + M.m[9]  * v.z + M.m[13],
            M.m[2] * v.x + M.m[6] * v.y + M.m[10] * v.z + M.m[14]
        };
    };

    for (int li = 0; li < (int)g_FormLayers.size(); ++li) {
        const FormLayer& L = g_FormLayers[li];
        if (!L.visible || L.layerType == LAYER_ADJUSTMENT) continue;
        bool isAct = (li == active_form_layer_idx);
        Mat4f wMat = Mat4Mul(sceneBaseMat, ComputeLayerWorldMatrixForList(g_FormLayers, li));
        Vec3f originW = mulMat4V3(wMat, { 0.0f, 0.0f, 0.0f });

        if (L.layerType == LAYER_NULL) {
            float axLen = 48.0f;
            drawLine3D(originW, mulMat4V3(wMat, { axLen, 0, 0 }), IM_COL32(242, 92, 92, 230), isAct ? 1.6f : 1.1f);
            drawLine3D(originW, mulMat4V3(wMat, { 0, axLen, 0 }), IM_COL32(92, 224, 138, 230), isAct ? 1.6f : 1.1f);
            drawLine3D(originW, mulMat4V3(wMat, { 0, 0, axLen }), IM_COL32(92, 166, 250, 230), isAct ? 1.6f : 1.1f);
            ImVec2 oSc;
            if (projectPt(originW, oSc)) {
                ImU32 nCol = isAct ? T.accent : IM_COL32(216, 178, 92, 210);
                ImVec2 dia[4] = { ImVec2(oSc.x, oSc.y - 5.5f), ImVec2(oSc.x + 5.5f, oSc.y), ImVec2(oSc.x, oSc.y + 5.5f), ImVec2(oSc.x - 5.5f, oSc.y) };
                draw->AddPolyline(dia, 4, nCol, ImDrawFlags_Closed, isAct ? 1.6f : 1.1f);
                draw->AddText(ImVec2(oSc.x + 7.0f, oSc.y - 7.0f), nCol, L.name.c_str());
            }
        }
        else {
            float hx = 100.0f, hy = 100.0f, hz = 100.0f;
            if (L.layerType == LAYER_FORM) {
                if (L.baseFormType == FORM_SPHERE) {
                    hx = hy = hz = std::max(10.0f, L.formSphereRadius);
                }
                else if (L.baseFormType == FORM_OBJ_MODEL) {
                    hx = hy = hz = std::max(10.0f, L.objScale * 0.5f);
                }
                else {
                    hx = std::max(8.0f, L.formSizeX * 0.5f);
                    hy = std::max(8.0f, L.formSizeY * 0.5f);
                    hz = std::max(4.0f, L.formSizeZ * 0.5f);
                }
            }
            else if (L.layerType == LAYER_MEDIA) {
                float screenH3D = 2.0f * DEFAULT_CAM_POS_Z * std::tan(45.0f * 0.5f * (PI_F / 180.0f));
                float screenW3D = screenH3D * std::max(0.1f, mainAspect);
                hx = screenW3D * 0.5f;
                hy = screenH3D * 0.5f;
                hz = 1.0f;
            }
            else { // LAYER_SOLID / LAYER_PRECOMP
                hx = std::max(10.0f, L.solidWidth * 0.5f);
                hy = std::max(10.0f, L.solidHeight * 0.5f);
                hz = 1.0f;
            }
            Vec3f c[8] = {
                mulMat4V3(wMat, { -hx, -hy, -hz }), mulMat4V3(wMat, {  hx, -hy, -hz }),
                mulMat4V3(wMat, {  hx,  hy, -hz }), mulMat4V3(wMat, { -hx,  hy, -hz }),
                mulMat4V3(wMat, { -hx, -hy,  hz }), mulMat4V3(wMat, {  hx, -hy,  hz }),
                mulMat4V3(wMat, {  hx,  hy,  hz }), mulMat4V3(wMat, { -hx,  hy,  hz })
            };
            ImU32 boxCol = isAct
                ? ((T.accent & 0x00FFFFFF) | 0xC8000000)
                : (T.isLight ? IM_COL32(72, 82, 102, 115) : IM_COL32(170, 184, 208, 92));
            float thk = isAct ? 1.2f : 1.0f;
            for (int e = 0; e < 4; ++e) {
                drawLine3D(c[e], c[(e + 1) % 4], boxCol, thk);
                drawLine3D(c[4 + e], c[4 + (e + 1) % 4], boxCol, thk);
                drawLine3D(c[e], c[4 + e], boxCol, thk);
            }
        }
    }

    draw->Flags = prevFlags;
    draw->PopClipRect();
}