# AetherVision Studio — Project Specification

## 1. 프로젝트 개요 및 기술 스택
- **목적:** 실시간 오디오 반응형 3D 파티클 비주얼라이저 및 멀티트랙 타임라인·오토메이션 워크스테이션
- **환경:** Windows (x64), C++17 이상, Visual Studio (MSVC)
- **주요 라이브러리 및 API:**
  - OpenGL 4.3 (Compute Shader, SSBO, Multi-pass HDR/Bloom FBO), GLFW, GLAD
  - Dear ImGui (UI 및 커스텀 DrawList 위젯)
  - miniaudio (루프백 및 미디어 재생/디코딩)
  - stb_image (배경 이미지 로드)
  - Windows Media Foundation (`IMFSinkWriter`, `mfplat.lib`/`mfreadwrite.lib`/`mfuuid.lib`, 외부 프로그램 없는 네이티브 H.264 + AAC BT.709 MP4 내보내기)
  - FFmpeg / ffprobe (배경 비디오 디코딩 및 BT.709 색공간 일치 MP4 `yuv420p`/`yuv444p` · 투명 MOV · 투명 WebM 알파 영상 렌더링)
  - 자체 구현 64-bit VST3 호스트 (`VstHost.h`, 4슬롯 멀티버스 및 네이티브 HWND GUI)

## 2. 파일 구조 및 역할
- `AppState.h`: 전역 파라미터, 타임라인 트랙/클립/오토메이션 구조체, HSVA↔RGB 동기화 함수, 고해상도 파형 피크 구조체(`WaveformPeak`)
- `Shaders.h`: Compute Shader(그리드 생성, 실시간 오디오 반응형 Jitter, 2-Octave/1-Octave 프랙탈 노이즈, 스피어 변위), 파티클 Vertex/Fragment 셰이더, 5모드 Blur/Composite 셰이더
- `VstHost.h`: 외부 64-bit `.vst3` 플러그인 로드, Windows COM 규격 IID/단일 상속 `IHostApplication`·슬롯별 `IPlugFrame`, `getBusInfo`/`getBusArrangement` 기반 멀티버스(모노/스테레오/보조 사이드체인) 처리, 고정 크기 락프리 파라미터 변경 큐, 네이티브 에디터 창 및 슬롯별 실시간 진단 관리
- `AudioEngine.h`: 오디오 스레드, 4096-pt FFT + Catmull-Rom 스펙트럼 분석, Core 12/24dB 필터, Dynamics Limiter/Compressor/Gate, 오토메이션 곡선 평가 엔진(`EvaluateCurveSegment`), 전역 Undo/Redo 히스토리(`UndoStateSnapshot`), 프로젝트/프리셋 직렬화(`.avproj`, `.avpreset`), 드래그 앤 드롭 처리, Windows Native Media Foundation(`NativeMp4RenderState`) 및 BT.709 색공간 정합 FFmpeg 렌더링 파이프라인
- `GuiPanels.h`: 역할별 버튼 시스템(`DrawStudioButton`), 스튜디오 로터리 노브(`DrawStudioKnob`), 우클릭 오토메이션 컨텍스트 메뉴, 창 자석 스냅(`ApplyMagneticSnap`), 멀티트랙 타임라인 & 오토메이션 워크스테이션 UI(`DrawTimelineWindow`)
- `main.cpp`: 진입점, 3분할 워크스테이션 초기 배치, 단축키 처리, H/S/V/A/Gamma 오디오 반응 모듈레이션, OpenGL 멀티패스 렌더링, 상단 메뉴바 및 모달 창

---

## 3. 핵심 요구사항 및 구현 명세

### A. 레이아웃 및 UI 체계
1. **3분할 워크스테이션 레이아웃:** 좌측 상단 `Inspector`, 우측 상단 `Composition`, 하단 전체 `Timeline`으로 화면 분할 (메뉴에서 레이아웃 초기화 가능).
2. **고정 크기 3버튼 트랜스포트 & Spacebar 동작 설정:** `[> Play]`, `[|| Pause]`, `[[] Stop]` 3개의 고정 크기 버튼을 분리 배치하고, 상단 `Settings` 메뉴에서 Spacebar 동작(`Play / Pause` 또는 `Play / Stop`)을 선택·유지.
3. **전문 스튜디오 컬러 시스템 (`StudioThemePalette`, Dark Mode / Light Mode) & 다국어 (`한국어` / `English`):**
   - `StudioThemePalette` 기반 저채도 뉴트럴 3단계 깊이 + 단일 포인트 컬러로 Dark Mode(`#141518` / `#1B1D22` / `#24272E` / `#4C8DFF`, 기본)와 Light Mode(`#E8EAEF` / `#F4F5F8` / `#FFFFFF` / `#2563EB`) 지원.
   - 상단 `Settings` 메뉴에서 `Theme (Dark/Light)`, `Language (한국어/English)`, `Spacebar Behavior (Play/Pause, Play/Stop)` 즉시 전환 가능하며, 변경 시 ImGui 전역 스타일 및 모든 커스텀 DrawList 위젯(타임라인, 노브, 버튼, 필터/리미터 그래프)이 즉시 반영되고 `aethervision_settings.ini` 및 `.avproj`에 저장됨.
   - 버튼, 패널 헤더, 트랙 헤더, 클립 타이틀 바에 `AddRectFilledMultiColor` 미세 유리 광택 그라데이션, 1px 상단 안쪽 하이라이트, 외곽 테두리 적용 및 역할별 저채도 틴티드 글래스 + 미니 LED 인디케이터 구분.
   - **인터랙티브 DSP 시그널 체인 바:** Inspector 상단에 실제 처리 순서(`IN › [1. VST3 ●] › [2. Filter ●] › [3. Limiter ●] › VIZ`)를 고정 크기 모듈 버튼 + 활성화 LED 도트로 시각화하고, 하단 모니터링 체크박스에 Dry / VST3 / DSP Chain 상태 배지 표시.
4. **정교한 창 자석 스냅 (`ApplyMagneticSnap`):**
   - 창 이동(Move)뿐 아니라 모든 테두리·모서리·우하단 그립 크기 조절(Resize) 시에도 화면 작업 영역 경계(상단 메뉴바 아래, 좌/우/하단 끝) 및 다른 모든 창의 4변·모서리(자기 자신 `ImGuiID` 제외)에 자석처럼 부착.
   - 드래그 중에는 부착될 변/모서리에 시안 가이드 선과 스냅 예정 외곽선을 표시하고, 크기 조절 시에는 움직이는 변만 스냅하여 반대편 고정 변과 최소 창 크기 제한을 유지하며 내부 위젯 조작에는 간섭하지 않음.
5. **Zoom 영역 가려짐 방지:** 타임라인 좌측 상단 코너의 줌 정보/컨트롤이 하단 영역에 가려지지 않도록 레이아웃 확보.

### B. 멀티트랙 타임라인 & 미디어
1. **범용 트랙 구조, 트랙 관리 메뉴 & 실시간 L/R 스테레오 미터:**
   - `Track 1`, `Track 2` 등 각 트랙은 용도가 고정되어 있지 않음. 범용 `+ Clip` 버튼 또는 빈 트랙 우클릭 메뉴를 통해 오디오, 비디오, 이미지, 오토메이션 클립을 자유롭게 배치 및 트랙 간 이동 가능.
   - 트랙 헤더 우클릭 시 컨텍스트 메뉴(`Disable/Enable Track`, `Insert Track Below`, `Delete Track`) 제공. 비활성화 시 헤더와 레인·클립이 딤 처리되며 오디오·비주얼·오토메이션 평가에서 완전 제외되고, 트랙 삭제 시 최소 1개 트랙을 보호하며 하위 `clip.trackIdx`를 안전하게 재정렬(Undo/Redo 지원).
   - 오디오 클립(`CLIP_AUDIO`)이 배치된 트랙 헤더 우측에 락프리 atomic 피크 기반 실시간 **L/R 스테레오 레벨 미터** 렌더링:
     - 텍스트 라벨("L"/"R")을 완전히 배제하고 확보된 세로 영역에 2채널 막대(2px 간격)를 테마 연동 홈(trough)·테두리 안에 정갈하게 배치.
     - `-60 dB ~ 0 dB` 전체 미터 높이에 고정된 4구간 연속 그라데이션(`#1FA36B` → `#3ED178` → `#D9D448` → `#F08A24` → `#E54545`, `AddRectFilledMultiColor`)을 현재 레벨 범위만큼 3인자 `PushClipRect`로 클리핑하여 소리가 커질수록 상단 경고 구간이 자연스럽게 드러나도록 표현.
     - 채널별 **피크 홀드(Peak Hold) 바**(`g_TrackMeterPeakHoldDbL/R`, `g_TrackMeterPeakTimerL/R`): 0.6초 유지 후 초당 32 dB 속도로 부드럽게 하강하며, dB 구간별 색상(안전: 민트/그린, `-6 ~ 0 dB`: 앰버/옐로우, `>= 0 dB` 클리핑: 선명한 레드)으로 2px 가로 막대 표시. Mute/Disabled 또는 `-60 dB` 이하 정지 바닥 시 자동 소멸.
2. **`+ Add Track` 동작:** 클릭 시 새 범용 트랙을 즉시 추가하고, 화면 아래에 생길 경우 수직 스크롤이 자동으로 이동해 즉시 보이도록 처리.
3. **고해상도 다단계 LOD 오디오 파형:** 오디오 로드 시 `64 / 512 / 4096` 샘플 단위 다단계 LOD 피크 캐시(`g_WaveformLods`)를 생성해 축소 뷰를 부드럽게 렌더링하고, 확대 시(픽셀당 1024샘플 미만) `fullAudioPCM` 원본에서 픽셀 열(px) 단위로 직접 Min/Max/RMS를 계산하며, 극단 확대(픽셀당 1샘플 이하)에서는 연속 안티앨리어싱 폴리라인으로 연결해 계단 현상을 제거. 바깥 Peak와 안쪽 RMS의 2톤 프로스티드 아이스 블루 대비 적용.
4. **시간 기준, 적응형 눈금자/그리드 및 Snap:**
   - 그리드 기준을 `BPM (Bars/Beats/Steps)`와 `Time & FPS` 중 선택 가능하며, 눈금자와 트랙 세로 그리드가 현재 줌 배율에 맞춰 자동 확장/세분화됨 (`BPM`: 1~128마디 자동 간격 및 확대 시 박·스텝·세부 스텝 단계 표시 / `Time & FPS`: 1프레임·0.1s~600s 표준 간격 및 보조 눈금 자동 선택).
   - `Snap ON/OFF` (`Backspace`, 드래그 중 `Alt`로 임시 해제) 및 세분화된 간격(`Line`, `Cell`, `1/4 Step` ~ `Bar`, `1 Frame`, `0.1 Sec`, `1.0 Sec`) 지원.
   - 클립 이동, 트림, 오토메이션 포인트 이동, **Slice(분할)** 시 선택한 세부 Snap 간격이 정확히 적용됨.
   - **재생 헤드 탐색(Seek):** `Snap ON`(`Alt` 미입력) 상태에서 눈금자 또는 빈 트랙 클릭 시 `BPM` 모드는 `double` 정밀도로 가장 가까운 마디(Bar) 경계에, `Time & FPS` 모드는 적응형 주 눈금(Major Tick)에 스냅됨(`Alt`로 임시 해제). 최초 클릭(`IsItemActivated`) 시 1회만 이동하며 마우스를 누르고 있어도 재생 위치가 반복 리셋되지 않고, 눈금자를 가로 6px 이상 드래그해 목표 프레임이 바뀔 때만 스크러빙 갱신.
5. **타임라인 내비게이션 & 단축키:**
   - `마우스 휠`: 트랙 상/하 스크롤.
   - `Ctrl + 휠`: 커서 기준 가로 줌 / `Shift + 휠`: 좌/우 스크롤.
   - `마우스 휠 버튼(중간 버튼) 클릭 드래그`: 상/하/좌/우 자유 패닝(Pan).
   - **상단 투명 네비게이터 바(27px) & 고시인성 슬림 재생 헤드 (`DrawStudioPlayhead`):** 타임라인 눈금자 위에 27px 높이의 반투명 오버뷰 바를 배치하고 좌측 코너 정보 박스 높이(`top_bars_h`)와 정렬하며 `maxScrollX = max(0, totalProjectSec - visibleDurSec)` 기준으로 썸 폭을 줌 비율에 고정. 중앙 드래그는 수평 스크롤 우선(축 잠금 및 18px 수직 데드존 초과 시에만 수직 줌 전환), 양 끝 5px 그립 핸들 드래그로 줌 제어(`4 ~ 64000 px/s`). 메인 타임라인과 상단 네비게이터 바 모두 테마 전용 고시인성 시그니처 컬러(`playheadColor`, Dark `#FFB84D` / Light `#E66A00`) 기반 5각형 실드 캡, `1.0px` 슬림 중심선, 그리고 중심선 왼쪽으로만 자연스럽게 페이드되는 방향성 그라데이션 글로우(메인 `16px`, 네비게이터 바 `9px`, `AddRectFilledMultiColor`)로 통일 렌더링.
   - 단축키: `Draw(P)`, `Paint(B)`, `Slice(C 또는 오른쪽 Shift + 좌클릭 드래그)`, `Delete(D)`, `Mute(T)`, `Slip(S)`, `Play/Pause 또는 Play/Stop(Space)`, `Stop(Home)`, `Mode 전환(L)`.

### C. 오토메이션 시스템
1. **생성 및 조작:** 모든 슬라이더와 노브(Inspector, 3D Camera, Core Filter, Dynamics Limiter, VST3 Mix, Color H/S/V/A 포함) 위에서 `Alt + 좌클릭` 시 `ClearActiveID()`로 드래그 진입을 차단하며 즉시 기본값으로 리셋(HSVA↔RGB 동기화 및 Undo 기록)되고, 우클릭 시 `Create automation clip`, `Reset (Alt+Click)`, `Copy value`, `Paste value` 메뉴 표시. 모든 우클릭 컨텍스트 메뉴 및 팝업은 `ESC` 키로 즉시 닫히며 팝업이 열려 있을 때는 전역 `ESC` 동작을 소비하지 않음.
2. **실제 단위 값 입력:** 오토메이션 포인트 우클릭 → `Type in value` 선택 시 해당 파라미터의 실제 슬라이더 단위(`deg`, `%`, `px`, `Hz`, `dB` 등)로 숫자를 직접 입력 가능.
3. **왼쪽 선 커브 반영:** 포인트 우클릭 시 커브 모양(`Smooth`, `Single curve`, `Double curve`, `Hold`, `Stairs`) 및 텐션 초기화는 해당 포인트의 **왼쪽 선(이전 포인트 → 현재 포인트 구간)**에 반영되어야 함.
4. **매끄러운 곡선, 투명 그리드 가시성, 테마 연동 핸들 및 실시간 즉시 반영:**
   - 유리함수 기반 C1 연속 텐션 보간(`ApplySmoothRationalTension`)과 2px 단위 고밀도 폴리라인 샘플링으로 각짐 없는 곡선 렌더링.
   - 오토메이션 클립 내부 바디를 저알파 반투명(`alpha ≈ 0.10~0.14`)으로 렌더링해 클립 뒤쪽의 타임라인 세로 그리드(마디/박/스텝 선)가 Dark/Light 모드 모두 선명히 비치도록 유지.
   - 커브 텐션 핸들은 `StudioThemePalette` 기반 중립 반투명 글래스 링 → 호버/드래그 시 `Primary Accent` 하이라이트로 표현하며, 마우스 커서를 위/아래 화살표(`ImGuiMouseCursor_ResizeNS`)로 변경하고 상승/하강 구간과 무관하게 위로 드래그하면 위로 볼록·아래로 드래그하면 아래로 휘어지도록 부호 정합.
   - 오토메이션 포인트 및 텐션 핸들 판정(반경 `8.5px`)을 클립 경계 Trim 판정보다 최우선 수행해 클립 가장 왼쪽/오른쪽 끝점에서도 `ResizeEW`로 바뀌지 않고 좌클릭 이동 및 우클릭 컨텍스트 메뉴가 정상 동작함.
   - 재생 중 포인트 드래그·텐션 조작·값 입력·커브 변경·추가/삭제 시 즉시 `EvaluateTimelineAutomationsLiveNow()`를 호출해 프레임 지연 없이 GPU 유니폼·HSVA↔RGB·오디오 DSP에 실시간 반영.

### D. 비주얼 엔진, 컬러 및 오디오 반응
1. **Organic Grid 오디오 반응형 Jitter:** `Grid Generation Mode`, `Base Jitter (Static)`, `React: Jitter (Audio)`를 `Audio React & Sphere` 메뉴에 배치. 무음 시 `0`(정적 지터가 0일 때), 소리가 날 때만 GPU Compute Shader에서 실시간 반응.
2. **H, S, V, A 개별 제어 및 오디오 반응:**
   - 파티클 컬러의 `H`, `S`, `V`, `A`를 개별 슬라이더로 분리(RGB ColorEdit4와 양방향 동기화)하여 각각 오토메이션 가능.
   - `H`, `S`, `V`, `A`, `Gamma` 각각에 대해 `0% ~ 100%` 범위의 `React to Audio` 슬라이더 제공.
3. **Glow Architecture 5종 유지:**
   - `White-Hot Core` 조절 시 글로우 범위가 급격히 과장되는 문제를 방지하기 위해 5개 모드 분리 유지 (`1: Additive`, `2: Screen`, `3: Dark Shadow Aura`, `4: Classic White-Hot Rim`, `5: Modern 3D Translucent Silk`).
4. **Custom Aspect Ratio:** `16:9`, `4:3`, `1:1`, `User (Free)` 외에 `Custom (Pixels)` 추가. 최소 `64px` ~ 최대 `7680px` 범위로 클램핑 제한.

### E. Undo/Redo 및 프로젝트 관리
- `Ctrl+Z` (Undo), `Ctrl+Y` (Redo) 단축키 및 상단 메뉴바/타임라인 툴바 고정 크기 버튼 제공 (파라미터 + 타임라인 트랙/클립/오토메이션 상태 모두 복원).

### F. 색공간 일치 비디오 렌더링 (Native Media Foundation & FFmpeg)
- **Composition View 1:1 색상 일치:** FFmpeg 출력에 `-vf "vflip,scale=in_range=full:out_color_matrix=bt709:out_range=tv"`와 `-colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv` 메타데이터를 명시하고, MP4에서 `yuv420p`(표준 호환) 및 `yuv444p`(고화질 색 보존) 선택 제공. 투명 MOV(`qtrle`/`argb`, BT.709 Full) 및 투명 WebM(`libvpx-vp9`/`yuva420p`, BT.709 TV)에도 일관된 색공간 메타데이터 적용.
- **Windows Native MP4 백엔드:** 외부 `ffmpeg.exe` 없이 Windows 기본 Media Foundation(`IMFSinkWriter`)으로 표준 MP4(H.264 NV12 + AAC)를 네이티브 내보내기 지원. 고정소수점 ITU-R BT.709 TV Range RGBA→NV12 변환 및 입출력 미디어 타입의 `MF_MT_YUV_MATRIX`/`MF_MT_VIDEO_NOMINAL_RANGE`/`MF_MT_VIDEO_PRIMARIES`/`MF_MT_TRANSFER_FUNCTION` 명시로 Composition View와 색상 일치 보장(하드웨어 MFT 우선, 실패 시 소프트웨어 MFT 자동 폴백).
- **Render Settings:** `Encoder Backend` 선택 시 `Windows Native (Built-in, MP4)`에서는 포맷 드롭다운을 `Standard MP4 (H.264)` 단일 항목으로 자동 제한하고, `FFmpeg` 선택 시 MP4 / Transparent MOV / Transparent WebM을 모두 표시. 또한 Composition 비율과 독립적인 `Render Aspect Ratio` (`Match Composition`, `16:9`, `4:3`, `1:1`, `Custom (Pixels)`) 및 짝수 보정 최종 출력 해상도 실시간 미리보기(`ComputeRenderResolution`) 제공.

### G. 프리뷰 성능 최적화 및 CPU/GPU 자원 활용률 관리
1. **Composition 프리뷰 해상도 스케일 & 적응형 해상도 (최종 렌더링 무영향):**
   - Composition 하단 바(Aspect Ratio 옆 고정 크기 콤보박스) 및 `Settings -> Performance & Resources...`에서 프리뷰 FBO 해상도(`u_preview_res_scale`: `Full 100%`, `Half 50%`, `Third 33%`, `Quarter 25%`) 선택 가능.
   - **적응형 해상도 (`u_adaptive_res`):** 재생 중이거나 UI 조작(드래그/휠) 중 이동 평균 프레임 시간이 예산(60fps 기준 `18ms`)을 초과하면 프리뷰 해상도를 자동 축소(`Full -> Half -> Quarter`)하고, 조작 종료·일시정지 후 `0.3s` 경과 시 사용자 지정 해상도로 즉시 복구. `isRendering == true` 시에는 무조건 `100%` 원본 해상도로 고정.
2. **GPU Glow 블러 다운샘플 파이프라인 & 프리뷰 파티클 밀도:**
   - **Glow 블러 프리뷰 품질 (`u_preview_glow_scale`):** `Full (100%)`, `Half (50%, 기본 권장)`, `Quarter (25%)` 선택에 따라 `pingpongFBO`/`pingpongColorbuffers`를 독립 크기로 할당(`ResizeFBO(target_w, target_h, blur_w, blur_h)`)하고 `u_glow_rad`와 `u_blur_tex_size`를 비례 스케일링해 시각적 블러 범위를 유지하면서 GPU 픽셀 연산을 4~16배 절감(`isRendering == true` 시 항상 `Full 100%`).
   - **프리뷰 파티클 밀도 (`u_preview_particle_density`):** `100%`, `50% (1/2 Stride)`, `25% (1/4 Stride)`에 따라 Compute Shader 및 Vertex Shader에 `u_particle_stride`를 적용해 프리뷰 연산/드로우 부하를 절감(`isRendering == true` 시 항상 `100%` 전체 출력).
3. **CPU/GPU 자원 활용률 설정 (`Performance & Resources` 모달 & `Settings` 메뉴):**
   - **GPU 프로필 프리셋 (`u_gpu_perf_profile`):** `Eco (Low GPU)`, `Balanced (Default)`, `Maximum (Full Quality)` 일괄 적용 및 개별 옵션 변경 시 `Custom` 자동 전환.
   - **프레임 페이싱 & VSync:** `30 / 60 / 120 FPS / Unlimited` 목표 프레임 제한(`std::chrono::steady_clock` 기반 정밀 sleep+yield 페이싱) 및 `VSync (glfwSwapInterval)` On/Off.
   - **유휴/비활성 절전 스로틀링 (`u_idle_throttle`):** 일시정지 유휴 상태 또는 창 비활성(`GLFW_FOCUSED == 0`) 시 20 FPS로 자동 하향(렌더링 중에는 절대 스로틀링하지 않음).
   - **CPU 코어 제한 & 프로세스 우선순위:** `25% / 50% / 75% / 100%` 선택 시 `GetSystemInfo` + `GetProcessAffinityMask` + `SetProcessAffinityMask`로 어피니티 적용(실시간 오디오 콜백 안정성을 위해 최소 2개 논리 코어 항상 유지), `Below Normal / Normal / Above Normal` (`SetPriorityClass`) 지원. 모든 성능 설정은 `aethervision_settings.ini` 및 `.avproj`에 저장·복원됨.
4. **실시간 성능 HUD (`DrawPerformanceHudOverlay`):**
   - Composition 하단 `HUD` 고정 버튼 또는 `Settings -> Show Performance HUD`로 켜고 끌 수 있으며, Composition View(및 전체화면 프리뷰) 우측 상단에 반투명 테마 글래스 오버레이로 `FPS`, `Frame Time (ms)`, `Preview FBO 해상도`, `Active Scale`, `CPU 코어 할당 수`, `Glow/Particle 밀도`를 Dark/Light 테마 및 한국어/English 언어 설정에 맞춰 표시.

### H. 3D 공간 카메라 시스템, 뷰포트 마우스 조작 & 실시간 피사계 심도(DOF)
1. **3D 카메라 파라미터 & 영속성 (`AppState.h`, `AudioEngine.h`):**
   - Position (`u_cam_pos_x/y/z`, 기본 `0, 0, 1490` — FOV `45°` 기준 기존 기본 구도 `halfH=617.14`와 동일 프레임 정합), Target (`u_cam_target_x/y/z`, 기본 `0, 0, 0`), Lens & Roll (`u_cam_fov` `10~120°`, `u_cam_roll` `-180~180°`), Clipping (`u_cam_near` `1.0`, `u_cam_far` `5000.0`), Depth of Field (`u_cam_dof_enabled`, `u_cam_focus_dist`, `u_cam_aperture` `0~100`, `u_cam_dof_blur_scale`).
   - 모든 카메라/DOF 파라미터는 `.avproj` 저장/불러오기, Undo/Redo 스냅샷, 타임라인 우클릭 오토메이션 클립(`SliderFloatAuto`)을 100% 지원.
2. **자체 4x4 View / Projection 행렬 및 실시간 DOF 보케 셰이더 (`Shaders.h`, `main.cpp`):**
   - 외부 수학 라이브러리 없이 자체 `Mat4f` (`MakeCameraViewMatrix` LookAt+Roll, `MakePerspectiveMatrix`, `MakeOrthoMatrix`)로 `u_view`, `u_proj`, `u_ortho_proj`를 계산해 Aspect Ratio / Custom Pixels 비율에 맞춰 프리뷰와 최종 렌더링에 동일 적용.
   - Vertex Shader에서 뷰 공간 깊이(`-viewPos.z`)와 `u_cam_focus_dist` 차이로 Circle of Confusion(`CoC`)을 산출해 파티클 크기(`gl_PointSize`, 과도한 오버드로우 방지 상한 클램핑)를 부드럽게 확장하고, 면적 비율에 반비례하는 에너지 보존 알파 감쇠를 적용. Fragment Shader에서 `vCoc`에 비례한 소프트 보케(Soft Bokeh) 외곽 감쇠 적용.
3. **Inspector UI & Composition 뷰포트 마우스 조작 (`GuiPanels.h`, `main.cpp`):**
   - Inspector에 테마/언어 연동 `3D Camera & Depth of Field` 섹션(`DrawInspectorCameraSection`), 고정 크기 `Reset Camera` / `Focus on Center` 버튼, 전체 오토메이션 지원 슬라이더 제공.
   - Composition View(및 전체화면 프리뷰) 위에서 Color Pick/Crop/팝업과 간섭하지 않는 3D 마우스 조작(`HandleCompositionCameraInteraction`): `Alt + 좌클릭 드래그` Orbit, `Alt + 중간 버튼 드래그`(또는 `Alt + Shift + 좌클릭 드래그`) Pan, `Alt + 우클릭 드래그` 또는 `Alt + 마우스 휠` Dolly. 드래그 종료 시 Undo 히스토리 1회 기록.
   - F11 전체화면 진입 시 현재 모니터 작업 영역(`GetMonitorInfoA`)에 맞춰 Win32 `WS_BORDER`/`WS_THICKFRAME`/`WS_CAPTION` 및 확장 프레임 스타일을 완전 제거하고 `DisplaySafeAreaPadding = (0,0)`·`WindowBorderSize = 0`을 적용해 Dark/Light 모드 모두 4변 가장자리 1~2px 띠를 제거.

### I. Base Form 3D 지오메트리 확장 및 Wavefront `.OBJ` 모델 로드
1. **4종 Base Form (`u_base_form_type`):**
   - `FORM_BOX_GRID` (기본값, 2D/3D 격자 `u_form_size_x/y/z`, `u_form_particles_x/y/z`, 안전 상한 `250,000` 자동 비례 클램핑)
   - `FORM_BOX_STRINGS` (`u_form_strings_axis` X/Z 축 선택 및 `u_form_strings_density`가 높을수록 가닥 수가 증가해 촘촘해지고 낮을수록 성기게 배치되는 연속 스트링/리본 분포)
   - `FORM_SPHERE` (황금각 피보나치 3D 구체 분포, `u_form_sphere_radius`, `u_form_sphere_hollow` `0.0` 볼륨 ~ `1.0` 표면 껍질)
   - `FORM_OBJ_MODEL` (순수 C++ Wavefront `.obj` `v x y z` 파서 `LoadObjModelFromPath`, 중심 `(0,0,0)` 정규화 및 `250,000` 균등 샘플링 후 SSBO binding 1 `objVertexSSBO` 업로드, `u_obj_scale` 지원)
2. **통합 파이프라인 및 UI (`Shaders.h`, `GuiPanels.h`, `AudioEngine.h`):**
   - Compute Shader에서 4가지 Base Form 초기 위치를 실시간 생성하고, 모든 형태에 Organic Grid Jitter, 2-Octave/1-Octave 프랙탈 노이즈, 스피어 변위, 3D 카메라/DOF, 5모드 Glow가 동일하게 적용됨.
   - Inspector `Base Form` 섹션(`DrawInspectorBaseFormSection`)에서 형태 전환·파라미터 오토메이션·`Alt+좌클릭` 리셋·고정 크기 `Load .OBJ Model...` 버튼 및 창 드래그 앤 드롭(`.obj`) 로드 지원. 모든 Base Form 파라미터와 `.obj` 경로는 `.avproj` 저장/불러오기 및 Undo/Redo에 포함됨.

### J. Layer Maps (이미지·비디오·내장 텍스트 기반 파티클 제어)
1. **소스·투영 축 및 4채널 제어 (`AppState.h`, `AudioEngine.h`):**
   - `u_lmap_source_mode` (`None`, `Timeline Media` 이미지/비디오 클립 연동, `Custom Image` 전용 이미지 로드 `LoadLayerMapImage`, `Built-in Text` Windows GDI 고해상도 오프스크린 텍스트 텍스처) 및 `u_lmap_axis` (`XY`, `XZ`, `YZ`), `Invert Luminance`, `UV Scale`, `UV Offset X/Y` 지원.
   - 개별 활성화 및 강도 제어: `Color & Alpha Map` (`u_lmap_color_strength`), `Size Map` (`u_lmap_size_strength`), `Displace Map` (`u_lmap_disp_bipolar` ±양방향/단방향, `u_lmap_disp_x/y/z`), `Fractal Strength Map` (`u_lmap_fractal_strength`). 모든 설정과 커스텀 이미지 경로는 `.avproj` 저장/불러오기, Undo/Redo, 우클릭 오토메이션을 지원.
2. **GPU Compute/Vertex 통합 파이프라인 & UI (`Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - 활성 텍스처를 `GL_TEXTURE1` (`u_layer_map_tex`)에 바인딩하고, Compute Shader에서 4종 Base Form 각각의 정규화 좌표(`normCoord`)를 투영 축에 맞춰 `textureLod` 샘플링해 위치 변위·프랙탈 마스크·입자별 크기(`pos.w`)·입자별 컬러(`colorMod`)를 SSBO에 기록, Vertex Shader에서 최종 색상·알파·크기에 반영.
   - Inspector `Layer Maps` 섹션(`DrawInspectorLayerMapsSection`)에 고정 크기 `Load Map Image...` 버튼과 테마/언어 연동 컨트롤 제공.

### K. 4단계 고급 변형 필드 & 1D FFT 스펙트럼 기반 Audio React
1. **Disperse & Twist (`DrawInspectorDisperseTwistSection`):**
   - **Disperse:** `u_disperse_amount` (`0~500`), `u_disperse_seed`, `u_disperse_lmap_strength` (`0~1`). Compute Shader에서 입자 ID 기반 3D 균일 구면 난수 벡터(`hashSphereDir3D`)로 가루 날리기 분산을 수행하며 Layer Map 밝기 마스킹 및 1D FFT 분산 연동을 지원.
   - **Twist:** `u_twist_amount` (`-360~360°`), `u_twist_axis` (`X/Y/Z`). 선택한 축 좌표에 비례해 수직 평면의 두 축을 회전 행렬로 비틀림 변형.
2. **Kaleidospace (`DrawInspectorKaleidoSection`):**
   - `u_kaleido_mode` (`Off`, `Mirror X`, `Mirror XY`, `Mirror XYZ`, `Radial 6`, `Radial 8`) 및 중심 오프셋 `u_kaleido_offset_x/y/z`. 파티클 인덱스 기반 대칭 복제 미러링과 극좌표 각도 폴딩으로 360° 대칭 만화경 구조 생성.
3. **다중 Spherical Field 4슬롯 (`DrawInspectorSphericalFieldsSection`):**
   - 최대 4개 슬롯(`g_SphericalFields[4]`, 각 슬롯 독립 `enabled`, `posX/Y/Z`, `radius`, `strength` 양수 밀어내기/음수 끌어당기기, `feather`) 지원. 기존 단일 필드 파라미터(`u_sph_radius`, `u_sph_feather`, `u_react_sph`) 및 구버전 `.avproj`는 0번 슬롯과 100% 하위 호환 매핑.
4. **1D FFT 스펙트럼 텍스처 Audio React (`DrawInspectorAudioSpectrumSection`):**
   - `UpdateAudioFft1DTexture`가 실시간 4096-pt 로그 스펙트럼을 256-bin `GL_R32F` 1D 텍스처(`audioFftTex1D`, `GL_TEXTURE2` `u_audio_fft_tex`)로 매 프레임 스무딩 업로드(일시정지 시 부드러운 감쇠, 오프라인 렌더링에서도 즉시 갱신).
   - `u_audio_map_axis` (`X`, `Y`, `Z`, `Radial`), 대역 필터(`u_audio_freq_min/max`), 4개 독립 타겟(`u_audio_target_displace`, `u_audio_target_size`, `u_audio_target_opacity`, `u_audio_target_disperse`) 및 Inspector 내 실시간 64-bar 미니 스펙트럼·선택 대역 프리뷰 제공. 모든 4단계 파라미터는 `Alt+좌클릭` 리셋, 우클릭 오토메이션, `.avproj` 저장/불러오기, Undo/Redo, Dark/Light 테마 및 한국어/English 언어를 지원.

### L. 5단계 Particle Type 확장 및 내장 Text 생성기 (Built-in Text-to-Particles)
1. **6종 Particle Type 및 입자별 무작위 편차 (`AppState.h`, `Shaders.h`, `GuiPanels.h`):**
   - `u_particle_type`: `PARTICLE_SPHERE` (기본값, Feather 제어 원형 구체), `PARTICLE_GLOW_SPHERE` (밝은 중심 코어 + 지수 감쇠 발광 광원), `PARTICLE_STAR` (4각 주 광선 + 45° 보조 광선 별빛 플레어), `PARTICLE_CLOUDLET` (2-옥타브 절차적 노이즈 연기/구름 입자), `PARTICLE_POLYGON` (6각형 각진 광학 보케), `PARTICLE_CUSTOM_SPRITE` (외부 PNG/JPG 스프라이트 텍스처 `GL_TEXTURE3` `u_sprite_tex`, 미로드 시 Sphere 폴백).
   - `u_particle_feather` (`0~1`), `u_particle_size_random` (`0~1`), `u_particle_opacity_random` (`0~1`), `u_particle_rotation` (`-360~360°`), `u_particle_rot_random` (`0~1`), `u_sprite_file_path` 추가.
   - Vertex Shader에서 파티클 ID 기반 해시로 크기·투명도·회전·노이즈 시드를 산출하고, Fragment Shader에서 `gl_PointCoord`를 `(0.5, 0.5)` 중심으로 회전 변환한 뒤 DOF 소프트 보케 및 5모드 Optical Glow와 자연스럽게 결합.
   - Inspector `Particle` 섹션(`DrawInspectorParticleSection`)에 타입 드롭다운, 고정 크기 `Load Custom Sprite...` 버튼, 전 파라미터 `Alt+좌클릭` 리셋 및 우클릭 오토메이션 지원.
2. **Windows GDI 내장 Text 생성기 및 Layer Maps 연동 (`AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - 외부 폰트 파서 라이브러리 없이 Windows GDI (`CreateFontW`, `CreateDIBSection`, `DrawTextW`, `SetTextCharacterExtra`)로 멀티라인 UTF-8 한글/영문/기호를 `2048x1024` Bottom-Up RGBA 텍스처(`textMapTex`)로 렌더링. Dirty Flag + 파라미터 diff 캐싱으로 변경 시에만 재생성해 프레임 드롭 제거.
   - `Layer Maps` 소스 `Built-in Text` 선택 시 멀티라인 입력창, 시스템 폰트 프리셋/직접 입력, `Bold`, 정렬(`Left/Center/Right`), `Font Size`, `Letter Spacing`, `Line Spacing` 슬라이더 및 실시간 텍스처 썸네일 제공.
   - 고정 크기 원클릭 헬퍼 버튼 `Apply Text Disintegration Setup`으로 `Built-in Text` + `Color & Alpha Map 100%` + `Disperse/Fractal Layer Map 마스킹` 및 2:1 텍스트 폼 비율을 일괄 구성. 모든 5단계 설정과 멀티라인 텍스트(이스케이프 인코딩)는 `.avproj` 저장/불러오기, Undo/Redo, Dark/Light 테마 및 한국어/English 언어를 지원.

### M. 6단계 3D 조명 & Shadowlets 근사, 유체/바람 물리, 멀티 Form 레이어
1. **3D 조명 (`SceneLight[4]`) & Shadowlets 자가 음영 근사 (`AppState.h`, `Shaders.h`, `GuiPanels.h`):**
   - 최대 4개의 독립 3D 조명 슬롯(`LIGHT_POINT` / `LIGHT_SPOT`, 위치, 타겟, RGB 색상, 강도 `0~5`, 거리 감쇠 반경 `falloffDist`, Spot 원뿔 각도·페더)과 전역 환경광(`u_ambient_intensity`, `u_ambient_color`) 지원.
   - 4개 조명이 모두 비활성화(`0/4`)된 경우 기존과 100% 동일한 비조명(Unlit) 밝기로 렌더링해 기존 프리셋·프로젝트 색감을 보존.
   - **Shadowlets 근사:** 광원-파티클 방향(`lightToP`) 깊이 투영, 레이어 중심 반경 밀도 감쇠, 3D 공간 노이즈(`shadowletNoise3D`)를 결합한 실시간 자가 차폐 음영 및 그림자 틴트(`u_shadowlets_color`) 적용.
2. **유체/바람 물리 (`Fluid & Wind Physics`):**
   - **Directional Wind:** `u_wind_x/y/z` 벡터 및 `u_wind_affect_disperse` (`0~1`). `Disperse`와 결합 시 텍스트/오브젝트가 가루가 되면서 지정한 바람 방향으로 입자별 속도 편차를 두고 자연스럽게 비산.
   - **Fluid Turbulence:** Compute Shader 내 발산 없는 3D Curl Noise(`curlNoise3D`, 2단 Swirl 어드벡션 지원, `u_fluid_enabled`, `u_fluid_strength`, `u_fluid_scale`, `u_fluid_speed`, `u_fluid_swirl`)로 연기·유체 소용돌이 흐름 생성.
3. **멀티 Form 레이어 (`FormLayer`, 최대 4개 독립 3D 인스턴스):**
   - Base Form, Particle Type, Layer Maps/Built-in Text, Fractal/Disperse/Twist/Kaleido/Spherical Fields, 1D FFT Audio React, Fluid/Wind, Color/Glow 가중치를 `FormLayer` 구조체로 캡슐화하고, 레이어별 메타 속성(`name`, 눈 `visible` 토글, 블렌드 모드 `Additive / Alpha Blend / Screen`, `layerPos/Rot/Scale`, `glowWeight`) 제공.
   - Inspector 최상단 `Form Layers` 관리 바(`DrawInspectorFormLayersBar`)에서 고정 크기 `+ Add Layer` / `Duplicate` / `Delete` 버튼과 레이어 전환을 제공하며, 모든 표시 레이어가 동일한 3D 카메라(`u_view`, `u_proj`)와 3D 조명(`SceneLight[4]`)을 공유하는 단일 HDR 씬 안에서 독립 GPU 캐시(`FormLayerGpuCache[4]`)로 순차 `Compute -> Draw` 렌더링됨.
   - 기존 단일 Form `.avproj` 파일은 0번 레이어로 무손실 하위 호환 로드되며, 모든 6단계 파라미터와 멀티 레이어 상태는 `.avproj`, Undo/Redo, 우클릭 오토메이션, `Alt+좌클릭` 리셋, Dark/Light 테마 및 한국어/English 언어를 지원.

### N. 오디오 모듈레이션 매트릭스, 통합 미디어 워크플로우, 중복 정리, Light Mode 개선 & CPU/GPU 최적화
1. **오디오 전용 모듈레이션 소스 & 비파괴 Modulation Matrix (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`):**
   - 6종 실시간 정규화(`0.0~1.0`) 오디오 모듈레이션 소스(`UpdateModulationSources`, `MOD_SOURCE_COUNT = 6`): `MOD_AUDIO_SUB` (`20~60Hz`), `MOD_AUDIO_BASS` (`60~250Hz`), `MOD_AUDIO_MID` (`250~2000Hz`), `MOD_AUDIO_HIGH` (`2000~16000Hz`), `MOD_AUDIO_RMS`, `MOD_AUDIO_PEAK`(어택/트랜지언트). 소스별 Attack/Release 스무딩 적용 (구형 LFO는 완전 제거되었으며 구버전 `.avproj`의 `Mod_LFO_*` 키 및 범위 초과 라우팅은 크래시 없이 안전 무시됨).
   - `ModulationRoute` (`source`, `targetParamId`, `amount -1~+1`, `bipolar`, `smoothing`, `enabled`)는 `.avproj` 및 Undo/Redo에 영구 저장되며, 렌더 패스 직전 `BeginNonDestructiveModulationFrame()` ~ `EndNonDestructiveModulationFrame()` 스코프 평가로 원본 `baseValue`와 오토메이션 값을 덮어쓰지 않고 실시간 변조 적용.
   - Inspector 상단 `DrawModulatorSourceRack`에서 1행 6열 오디오 소스 배지(실시간 레벨 미터)를 `ImGui::BeginDragDropSource("MOD_SOURCE")`로 드래그해 모든 슬라이더·노브에 드롭 연결(기본 `amount = 0.25f`) 가능하며, 파라미터 우클릭 `Link Modulator >` 서브메뉴, 슬라이더 위 실시간 변조 범위·최종값 오버레이 바, 독립 플로팅 및 탭 내장 `Modulation Matrix` 테이블 제공.
2. **통합 미디어 클립 워크플로우, Inspector 최소 크기·탭 넘침 방지 & 중복 컨트롤 전수 통합 (`GuiPanels.h`, `main.cpp`):**
   - 구형 별도 `Background Image / Video` 로드 섹션을 제거하고 `File -> Import Media...`, 타임라인 `+ Add Clip` 버튼, 드래그 앤 드롭을 통해 오디오·이미지·비디오를 타임라인 일반 미디어 클립으로 일원화. 타임라인 활성 비주얼 클립은 Opacity, Fit Mode, Blend Mode(`Normal/Additive/Screen/Multiply`), Crop 편집 및 `Layer Maps` 참조를 모두 지원하며 구버전 `.avproj` 배경 경로는 로드 시 자동으로 타임라인 클립으로 변환됨.
   - 상단 메뉴바를 `File / Edit / View / Composition / Timeline / Window / Settings`로 중복 없이 정돈하고, 타임라인 클립 선택(`g_SelectedTimelineClipId`), `Delete`/`Backspace` 삭제, `Ctrl+D` 복제, 우클릭 클립 컨텍스트 메뉴를 통일.
   - Inspector 창 최소 크기를 `410 x 300 px` 이상으로 `SetNextWindowSizeConstraints`, 레이아웃 클램핑 및 `ApplyMagneticSnap`에 엄격히 강제하고, 상단 5개 카테고리 탭(`Form & Particles | Fields & Physics | Camera & Lights | Audio & Mod | Render`)은 `ImGui::CalcTextSize` + 패딩을 측정해 여유 폭에서는 비례 1행, 좁은 폭에서는 균등 2행(3 + 2)으로 자동 배치하며 `DrawStudioButton` 내부 3인자 `PushClipRect`로 텍스트 넘침을 원천 차단.
   - 프로젝트 전체의 중복 컨트롤·메뉴를 단일 정본 컨트롤로 통합(하위 `.avproj` 호환 및 자동 마이그레이션 유지):
     - `Particle Size` / `Core Sharpness` → `Form & Particles -> Particle` 단일 통합 (`Dynamics & Noise` 중복 제거).
     - `Space Size X/Y/Z` / `Particles X/Y` / `Apply Particles Grid` → `Form & Particles -> Base Form` 단일 통합 (`Transform & Space` 중복 제거).
     - 구형 `Audio React & Sphere` 섹션 해체 → `Sphere Radius / Sphere Feather / React: Sphere`는 `Spherical Fields (Field 1)`로, `Base Displace / React: Fractal / Grid Generation & Jitter`는 `Dynamics & Noise`로, 마스터 `Audio Sense`는 `Audio & Mod`로 단일 배치.
     - 구형 `React: Hue/Sat/Val/Alpha/Gamma` 슬라이더 제거 → `Modulation Matrix`로 일원화(구버전 `.avproj` 로드 시 `MOD_AUDIO_BASS` 라우팅으로 자동 변환).
     - `Render` 탭 중복 `Export & Performance` 버튼 및 `External VST3 Effects Rack` 중복 `Monitor VST3` 체크박스 제거(상단 메뉴바 및 `Audio & Mod` 시그널 체인 단일 컨트롤 유지).
   - 상단 메뉴바 `Undo` / `Redo` 버튼에 `barTopY + (barHeight - btnHeight) * 0.5f` 수직 중앙 정렬을 적용.
3. **Light Mode 고대비 밝은 연회색 스튜디오 팔레트 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`):**
   - Light Mode에서 어두운 텍스트(`#1B1E26`)가 선명하게 읽히도록 슬라이더 핸들(`SliderGrab` / `SliderGrabActive`), 활성 탭, 버튼, 체크박스 배경을 밝은 연회색 톤(기본 `#D8DCE3`, 호버 `#C5CBD4`, 활성 `#B2B9C4`, 선명한 1px 테두리 `#A3AAB5`)으로 교체 (Dark Mode 팔레트는 기존 톤 유지).
4. **기능 축소 없는 CPU / GPU 핫패스 최적화 (`Shaders.h`, `main.cpp`, `GuiPanels.h`):**
   - `CacheAllShaderUniformLocations()`로 Compute / Particle / Blur / Composite 4개 셰이더 프로그램의 모든 `GLint` 유니폼 로케이션을 시작 시 1회 캐싱해 프레임당 `glGetUniformLocation` 문자열 탐색을 완전 제거.
   - `visible == false` 또는 실효 Opacity `<= 0.0005f` 레이어의 Compute/Draw 패스를 조기 스킵하고, Optical Glow 강도와 그림자 오라가 모두 0이거나 그려진 레이어가 없으면 2패스 가우시안 블러 FBO 패스를 스킵해 GPU 필레이트 절감.
   - `AttachControlContextMenu`의 프레임당 `std::string` 힙 할당을 고정 스택 버퍼(`snprintf`)와 포인터 조기 조회로 제거하고, Compute Shader 내 비활성 1D FFT / Disperse / Wind / Fluid / Twist / Spherical Field 분기를 초입에서 즉시 스킵.

### O. 메이저 오디오 코덱 3단 디코더, 통합 글래스모피즘/DWM, Playhead 연속화, Slice 가이드 바 & Peak/RMS 감지 모드
1. **메이저 오디오 코덱 전체 지원 (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a`) (`AudioEngine.h`, `GuiPanels.h`):**
   - `ResolveWindowsWidePath`로 UTF-8(드래그 앤 드롭)과 Windows CP949/ANSI(파일 열기 다이얼로그) 경로를 모두 안전하게 UTF-16 Wide 경로로 해석.
   - 3단 자동 디코딩 파이프라인:
     1) **1차 `miniaudio` Wide 디코더 (`DecodeAudioWithMiniaudioW`):** `ma_decoder_init_file_w`로 WAV/MP3/FLAC 직접 디코딩.
     2) **2차 Windows 내장 Media Foundation (`DecodeAudioWithMediaFoundationW`, `IMFSourceReader`):** 24/32-bit 및 특수 메타데이터 `.flac`, `.m4a`(AAC/ALAC), `.ogg` 등을 32-bit Float 스테레오 PCM으로 디코딩하고 장치 샘플레이트 불일치 시 `ma_resampler`로 자동 리샘플링.
     3) **3차 FFmpeg 파이프 폴백 (`DecodeAudioWithFFmpegW`):** `CreateProcessW` + `CREATE_NO_WINDOW` 파이프로 OGG Vorbis/Opus 등 확장 코덱까지 32-bit Float 스테레오 PCM 디코딩 지원.
   - 파일이 존재하지 않거나 3단 디코더가 모두 실패한 실제 손상 파일에 대해서만 단계별 구체적 오류 원인을 오류 모달에 표시.
2. **통합 글래스모피즘(Frosted / Translucent Glass) & Windows DWM 창 프레임 동기화 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `ApplyWindowDwmTheme`가 `DwmSetWindowAttribute` (`DWMWA_USE_IMMERSIVE_DARK_MODE`, `DWMWA_WINDOW_CORNER_PREFERENCE`, 캡션/테두리 컬러)를 호출해 Dark/Light 테마 전환 및 F11 전체화면 전환 시 OS 창 프레임을 즉시 동기화.
   - `ApplyStudioTheme`에서 통일된 둥근 모서리(`WindowRounding=8`, `PopupRounding=8`, `ChildRounding=7`, `FrameRounding=6`, `GrabRounding=5`, `TabRounding=6`)와 반투명 글래스 배경을 적용하고(Light Mode 밝은 연회색 슬라이더 핸들 가독성 유지), 매 프레임 렌더 직전 `ApplyGlassChromeToAllWindows()`가 모든 활성 창·패널·팝업·컨텍스트 메뉴·모달·툴팁에 1px 상단/안쪽 스펙큘러 하이라이트 테두리와 외곽 전용 드롭 섀도우를 일관되게 렌더링.
3. **Playhead 상단 연속 렌더링 & Slice 가이드 바 리디자인 (`AppState.h`, `GuiPanels.h`):**
   - `DrawStudioPlayhead`의 그리기 순서를 **왼쪽 방향 글로우 → 최상단(`yTop`)~최하단(`yBot`) 연속 1.0px 세로선 → 상단 5각형 캡**으로 통일해, 타임라인 본체와 상단 네비게이터 바 모두에서 세로선과 왼쪽 글로우가 오각형 헤드 뒤쪽~최상단 끝까지 끊김 없이 이어지도록 개선.
   - `DrawStudioSliceGuideBar`로 클립 자르기 가이드를 `1.25px` 슬림 정밀선 + 양방향 은은한 `AddRectFilledMultiColor` 글로우 + 다이아몬드 마커 + 글래스 시간 배지로 리디자인하고, Playhead(앰버/오렌지)와 명확히 대비되는 전용 아이스 시안/딥 시안(`sliceCore` / `sliceGlow`) 컬러를 테마 팔레트에 등록.
4. **Audio React 감지 모드 (`Detection Mode: Peak / RMS`) (`AppState.h`, `AudioEngine.h`, `main.cpp`):**
   - `u_audio_detect_mode` (`0: Peak`, `1: RMS`)를 추가해 `ProcessAudioChunk`에서 순간 피크(트랜지언트/어택)와 실효 평균 에너지(Root-Mean-Square) 중 선택 적용할 수 있도록 구현.
   - `Inspector -> Audio & Mod` 단일 위치에 고정 크기 `[Peak]` / `[RMS]` 선택 버튼과 활성 상태 배지를 제공하고 `.avproj` 저장/불러오기 및 Undo/Redo를 지원.

### P. Delete Clip / `[D] Del` 도구 수정, 6탭 Inspector 재편, 4단계 깊이 기본 접힘 & 전면 통합 컬러 시스템
1. **Delete Clip 및 `[D] Del` 도구 완전 수정 (`GuiPanels.h`, `AudioEngine.h`):**
   - `AutoSyncMediaToTimeline()`이 삭제된 오디오/이미지/비디오 클립을 매 프레임 자동 재생성하던 버그를 제거하고, `MapTimelineToAudioFrameExact()` 및 `IsBackgroundClipActiveAtTime()`가 클립 0개 상태에서 폴백 재생·표시하지 않도록 수정.
   - `TimelineClipCtxPopup` / `AutoPointCtxPopup`를 취약한 벡터 인덱스 대신 고유 클립 ID(`ctxClipId`) 기반으로 전면 전환하고, 재생 중이든 정지 상태이든 `Delete Clip` 메뉴·`[D] Del` 좌클릭·키보드 `Delete`(전역)/`Backspace`(Timeline 포커스)로 즉시 삭제되며 뮤텍스 동기화(`SyncAudioPlaybackSpans`) 및 트랙 미터 초기화·Undo(`Ctrl+Z`) 복구까지 완벽 연동.
   - `[D] Del` 도구 활성 시 호버 중인 클립(또는 오토메이션 포인트)을 경고 강조색(`clipDeleteWarn`: Dark `#F06478` / Light `#D6455D`) 테두리와 틴트로 즉시 표시하고, 오토메이션 포인트 위 좌클릭 시 해당 포인트만 삭제·클립 본체 좌클릭 시 클립을 즉시 삭제.
2. **6탭 Inspector 워크스테이션 재편 & 중복 컨트롤 완전 단일화 (`main.cpp`, `GuiPanels.h`):**
   - `Render`에서 `Glow`를 분리해 6개 카테고리 탭(`Form & Particle | Fields & Physics | Post FX & Glow | Camera & Lights | Audio & Mod | Export & Perf`, 좁은 폭에서는 대칭 3+3 2줄 배치)으로 전면 재편:
     1) **Form & Particle:** Form Layers, Base Form(Grid/Strings + String Taper/Sphere/OBJ), Particle(Type 7종 포함 3D Textured Polygon/Size/Core/Feather/Random/3D Rotation + Color & Automatable HSVA), Layer Maps & Built-in Text, Quick Maps(Over X/Y/Z), Scene Transform
     2) **Fields & Physics:** Fractal Field(Dynamics/Noise/Seamless Flow Loop/Affect Size·Opacity/XYZ·Spherical Radial/Jitter), Disperse & Twist, Kaleidospace, Spherical Fields(1~4), Fluid & Wind Physics
     3) **Post FX & Glow:** Optical Glow Engine(Modes 1~5), Motion Blur(Velocity Streaklet), Post Gamma & Canvas, Timeline Media Compositing
     4) **Camera & Lights:** 3D Camera & DOF, Visibility(Near/Far Fade & Depth Fog), 3D Lights & Shadowlets
     5) **Audio & Mod:** Audio DSP Signal Chain & Detection Mode(Peak/RMS), Modulation Matrix, 1D FFT Spectrum
     6) **Export & Perf:** Video Render & Export(Native/FFmpeg/Aspect/Res/FPS + Start Render), Preview Quality & Performance/HUD
3. **모든 세부 섹션 기본 접힘(Collapsed) & 4단계 계층 깊이(Depth 0~3) (`GuiPanels.h`, `main.cpp`):**
   - 모든 Inspector `CollapsingHeader`에서 `ImGuiTreeNodeFlags_DefaultOpen`을 제거해 앱 시작 시 전 세부 메뉴가 접힌 상태로 정리됨.
   - `BeginInspectorDepthSection` / `EndInspectorDepthSection` 래퍼로 **Depth 0 (패널 바탕) → Depth 1 (섹션 헤더) → Depth 2 (서브섹션 카드 + 왼쪽 2px 악센트 인덴트 바) → Depth 3 (컨트롤/슬라이더 트랙)** 4단계 명도 계층을 일관되게 적용.
4. **전면 통합 컬러 시스템 (`StudioThemePalette`, Dark Mode & Light Mode) (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - **Dark Mode ("Obsidian Slate & Warm Amber / Coral"):** Base `#131519`, Depth 0 `#1A1D23`, Depth 1 `#22262F`, Depth 2 `#2A2F3A`, Depth 3 `#15181E` (Border `#363D4B`), Text `#EAECEF`/`#A7B0BE`/`#6F7887`, Accent Soft Pastel Sky Blue `#82B6EE` (Hover `#9AC6F4`, Active `#6DA6E4`), Slider Grab `#566070`/`#6C788C`/`#82B6EE`, Playhead `#F4B042`, Slice `#F06478`, Modulation `#38D39F`, Audio Clip `#2E4A62`(Wave `#7FB6E8`), Media Clip `#4B3D63`(Border `#8B75B5`), Auto Clip `#254D49`(Curve `#5AD2C5`, Handle `#C2E8E4`), Glass Highlight `rgba(255,255,255,0.08)`.
   - **Light Mode ("Alabaster Mist & Graphite / Deep Amber / Crimson"):** Base `#E2E6EC`, Depth 0 `#EFF2F6`, Depth 1 `#E4E8EE`, Depth 2 `#D9DFE7`, Depth 3 `#F7F9FB` (Border `#BCC4D0`), Text `#1D222B`/`#4E5766`/`#7C8594`, Accent `#4A5568`, Slider Grab `#D3D9E2`/`#C3CBD6`/`#B2BCC9` (1px Border `#9BA5B4`), Playhead `#D97706`, Slice `#D6455D`, Modulation `#0F9480`, Audio Clip `#CBD9E8`(Wave `#2F5D8A`), Media Clip `#DBD3E8`(Border `#6B5494`), Auto Clip `#CBE3DD`(Curve `#147A6C`, Handle `#2E5E57`), Glass Highlight `rgba(255,255,255,0.70)`.
   - Core Filter, Dynamics Limiter, VST3 Rack, Timeline 팝업/클립/오토메이션 곡선·핸들의 하드코딩된 구형 색상을 모두 제거하고 `StudioThemePalette` 단일 참조로 통일.

### Q. 7단계: 진짜 3D 회전 Textured Polygon 인스턴싱, Quick Maps, String Taper & Near/Far Visibility
1. **진짜 3D 회전 Textured Polygon (Instanced Unit Quad 파이프라인) (`AppState.h`, `Shaders.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `ParticleType`에 `PARTICLE_TEXTURED_POLYGON_3D` (`6`) 추가. 기존 6종(`Sphere`, `Glow Sphere`, `Star`, `Cloudlet`, `Polygon`, `Custom Sprite`)은 기존 고속 `GL_POINTS` 경로를 100% 유지하며, `PARTICLE_TEXTURED_POLYGON_3D` 레이어는 4정점 Unit Quad VAO/VBO(`unitQuadVAO`/`unitQuadVBO`)와 전용 셰이더 프로그램(`particleQuadProgram`: `quadVertexShaderSrc`/`quadFragmentShaderSrc`, `g_QuadLoc` 캐싱)을 통해 `glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, layerActiveCount)`로 렌더링.
   - `FormLayer`별 3D 회전 파라미터(`u_pt_rot_x/y/z`, `u_pt_rot_random_x/y/z`, `u_pt_rot_speed_x/y/z`, `u_polygon_orient_to_camera`, `u_polygon_double_sided_lighting`) 지원 및 `.avproj`·Undo/Redo·오토메이션·Modulation Matrix 완전 연동.
   - Vertex Shader에서 3축 오일러 회전(`Base + Random + Speed * Time`, 또는 `Orient to Camera` 빌보드+Z스핀)과 3D 월드 법선(`vWorldNormal`)을 계산하고, Fragment Shader에서 `SceneLight[4]`와 법선 내적(`abs(dot(N, L))` 양면 라이팅 / `max(dot(N, L), 0.0)` 단면 라이팅) + Blinn-Phong 스펙큘러 반사 + Shadowlets + DOF 소프트 보케 + Custom Sprite(`u_sprite_tex`, 미로드 시 베벨 3D 폴리곤 카드 폴백)를 결합해 입체적인 3D 회전 반사감을 구현.
2. **Quick Maps (Size / Opacity / Color over X, Y, Z 인터랙티브 에디터 & 256×4 GPU LUT) (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - `FormLayer`별 `QuickMapState` 구조(`sizeCurves[3]`, `opacityCurves[3]`, `colorAxis` [`Off`/`X`/`Y`/`Z`/`Radial`], `colorStops` 2~8개 RGBA, `colorStrength`, `revision` Dirty Counter) 추가.
   - 수정 시에만(`cache.lastQuickMapRev != L.quickMap.revision`) `UploadQuickMapLutTexture()`가 256×4 `GL_RGBA16F` 텍스처(`GL_TEXTURE4`, `u_qmap_lut_tex`)에 Row 0(`Size X/Y/Z`), Row 1(`Opacity X/Y/Z`), Row 2(`Color RGBA`)를 1회 베이크해 GPU에 업로드하며, Compute Shader에서 `normCoord` 기반으로 고속 샘플링 적용.
   - `Form & Particle` 탭 내 `Quick Maps (Over X / Y / Z)` 섹션(기본 접힘, 4단계 깊이 스타일)에 `ImDrawList` 인터랙티브 커브 에디터(좌클릭 추가/드래그 최대 8점, 우클릭 삭제 최소 2점, 5종 프리셋 `Linear`/`Bell Curve`/`Fade Ends`/`Ramp Up`/`Ramp Down`) 및 인터랙티브 다중 스톱 컬러 그라데이션 바(체커보드 알파 미리보기, 핀 마커 드래그/추가/삭제, `ColorEdit4` + 글로벌 스포이드 `Pick`) 구현.
3. **String Taper (Box Strings 끝단 감쇠) (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - `FormLayer`별 `u_string_taper_size` (`0~1`), `u_string_taper_opacity` (`0~1`), `u_string_taper_curve` (`0.5~4.0`, 기본 `1.5`) 추가 및 오토메이션/Modulation Matrix/`.avproj`/Undo 연동.
   - Compute Shader에서 `FORM_BOX_STRINGS`의 정규화 위치 `stringU` (`0..1`)에 `pow(sin(stringU * PI), curve)` 감쇠 프로파일을 적용해 스트링 양 끝단이 부드럽게 가늘어지고 페이드아웃되도록 구현 (`Base Form` 섹션에서 `Box Strings` 선택 시 노출).
4. **Visibility (Near / Far Fade, Vanish & Far Color Fog) (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - 씬 카메라 깊이 기반 가시성 파라미터(`u_vis_enabled`, `u_vis_near_vanish`, `u_vis_near_fade`, `u_vis_far_fade`, `u_vis_far_vanish`, `u_vis_far_color_fog`, `u_vis_fog_color[3]`) 추가 및 `.avproj`/Undo/오토메이션/Modulation Matrix 연동.
   - `GL_POINTS` Vertex Shader와 Instanced Quad Vertex/Fragment Shader 모두에서 뷰 공간 깊이(`viewDepth = -viewPos.z`)로 `smoothstep` 근·원거리 가시성과 원거리 안개 색상을 적용하고, 소멸(`finalAlpha <= 0.001`) 입자를 화면 밖으로 조기 클리핑해 GPU 오버드로우를 절감 (`Camera & Lights` 탭 내 `Visibility (Near / Far Fade & Depth Fog)` 섹션, 기본 접힘).

### R. 8단계: Fractal Field 고도화, Layer Maps 채널·투영 확장, 속도 모션 블러, Shadow Map Shadowlets & 클래식 글래스 UI 개편
1. **Fractal Field 고도화 (`AppState.h`, `Shaders.h`, `AudioEngine.h`, `main.cpp`):**
   - `FormLayer`별 `u_fractal_flow_loop`, `u_fractal_loop_seconds` (`2~30s`), `u_fractal_affect_size` (`0~2`), `u_fractal_affect_opacity` (`0~1`), `u_fractal_disp_mode` (`XYZ` 직교 / `Spherical Radial` 원점 기준 방사형) 추가.
   - 심리스 루프 활성 시 2-위상 코사인 크로스페이드(`phase`, `fract(phase + 0.5)`)로 지정 주기마다 끊김 없는 무한 반복 노이즈 필드를 생성하며, 변위 강도가 0일 때도 크기/투명도 변조가 독립 평가됨.
2. **Layer Maps 전체 채널 및 투영·시간 샘플링 확장 (`AppState.h`, `Shaders.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - 기존 4채널(Color/Alpha, Size, Displace, Fractal)에 더해 `Rotation Map` (`u_lmap_rot_strength`, SSBO `velRot.w`로 2D/3D 입자 회전 제어), `Twist Map` (`u_lmap_twist_strength`), `Audio Strength Map` (`u_lmap_audio_strength`, 스펙트럼/지터/프랙탈/스피어 오디오 반응 마스킹) 추가.
   - 투영 방식을 `XY`, `XZ`, `YZ`, **`Spherical` (구면 UV)**, **`Cylindrical` (원통형 UV)** 5종으로 확장하고, 비디오/미디어 클립 소스용 시간 샘플링 모드(`Current Time`, `Loop`, `Freeze Frame` + `u_lmap_freeze_time` 오프스크린 단일 프레임 추출 캐싱) 지원.
3. **속도 벡터 기반 실시간 모션 블러 (`AppState.h`, `Shaders.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `Particle` SSBO를 48바이트(`pos`, `colorMod`, `velRot`)로 확장해 Compute Shader가 이전·현재 프레임 3D 위치 차이로 각 입자의 3D 속도 벡터를 기록(초기 프레임·폼 변경·타임라인 점프 시 `u_reset_velocity`로 0 초기화).
   - `FormLayer`별 `u_motion_blur_enabled`, `u_motion_blur_shutter` (`0~2`), `u_motion_blur_samples` (`2~8`) 추가 (`Post FX & Glow` 탭 기본 접힘 섹션). 일반 6종 입자는 전용 `particleMotionBlurProgram` Instanced Stretched Quad로 화면 공간 속도 방향 `N`-탭 에너지 보존 잔상을 렌더링하고, `PARTICLE_TEXTURED_POLYGON_3D`는 `glDrawArraysInstanced(..., activeCount * samples)` 3D 이동+자전 멀티샘플 블러를 수행(비활성 시 기존 초고속 경로 유지).
4. **실제 512×512 Shadow Map 기반 Shadowlets (`AppState.h`, `Shaders.h`, `AudioEngine.h`, `main.cpp`):**
   - `EnsureShadowMapFBO()`로 `512×512` `GL_DEPTH_COMPONENT24` 오프스크린 Shadow Map FBO(`shadowMapFBO`/`shadowMapDepthTex`)와 전용 `shadowMapProgram` 추가.
   - `u_shadowlets_enabled && primaryLightIdx >= 0`일 때 Compute Pass 직후 주 3D 광원 시점의 깊이 맵을 1회 렌더링하고, 메인 셰이더 3종(`GL_POINTS` / `Motion Blur` / `3D Quad`)에서 `u_light_view_proj` 기반 3×3 PCF 필터링으로 앞선 파티클 층에 가려진 입체 그림자를 계산 (`OFF` 또는 활성 조명 부재 시 Shadow Pass 완전 스킵).
5. **UI/UX 및 트랙 관리 개편 5건 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - **트랙 번호 자동 재정렬:** 트랙 삭제·삽입 시 `RenumberDefaultTrackNames()`로 기본 자동 트랙 이름(`Track N` / `트랙 N`)을 1번부터 빈틈없이 연속 갱신하고(커스텀 이름 보존), 클립 `trackIdx` 시프트 및 Undo/Redo 복원을 완벽 동기화.
   - **슬라이더 핸들 2단 입체 유리 광택:** `DrawGlossySliderGrabOverlay`로 Dark/Light 모드 모두 기존 핸들 베이스 컬러를 유지한 채 상단 50% 반사 하이라이트 + 하단 50% 깊이 틴트/바닥 반사광 + 이중 베벨 테두리를 적용하고 중앙 수치 텍스트를 최상단에 선명히 재출력.
   - **모든 미디어 클립 반투명화:** 오디오·비디오·이미지·오토메이션 모든 클립의 본체 바디를 반투명(`alpha ≈ 0.24~0.28`)으로 통일해 뒤쪽 세로 그리드 선이 선명히 비치며, 상단 타이틀 바는 불투명도(`alpha ≈ 0.78~0.82`)를 유지해 경계·이름 가독성 확보.
   - **Dark Mode 파스텔 스카이 블루 악센트:** Primary Accent를 `#82B6EE` (Hover `#9AC6F4`, Active `#6DA6E4`)로 부드럽게 조정.
   - **전역 클래식 2단 유리 광택 버튼:** `DrawClassicGlossyButtonSurface`를 `DrawStudioButton` / `DrawSignalChainModuleButton`에 일괄 적용해 Light Mode(아이시 스카이 블루 호버/눌림 글래스)와 Dark Mode(훈제 유리 + 파스텔 블루 호버/눌림 글래스)의 일관된 입체 버튼 스타일 제공.

### S. 9단계: VST3 호스트 IMessage/SEH 안정화, 범용 3D SceneLayer 스택, Parent-Child 계층 & 뷰포트 3D 기즈모
1. **VST3 호스트 표준 `IMessage`/`IAttributeList`, 초기화 순서 & SEH 격리 (`VstHost.h`):**
   - `HostAttributeListImpl`(`setInt/getInt`, `setFloat/getFloat`, `setString/getString`, `setBinary/getBinary`, atomic 참조 카운팅 및 뮤텍스 보호) 및 `HostMessageImpl`(`getMessageID/setMessageID`, `getAttributes`, atomic 참조 카운팅)를 표준 VST3 COM ABI에 맞춰 구현하고 `HostApplicationImpl::createInstance()`에서 `IID_IMessage` / `IID_IAttributeList`(LE/BE) 요청 시 유효한 인스턴스를 반환하도록 수정.
   - 표준 VST3 초기화 순서(`ctrl->setComponentHandler` → `FUnknown` 동일 객체 비교 후 비동일 인스턴스에만 `IConnectionPoint::connect` → `comp->getState` / `ctrl->setComponentState`)를 엄수하고, 언로드 시 `compCP`/`ctrlCP`를 안전하게 `disconnect()` 후 `release()`.
   - 서드파티 `.vst3` 로드·초기화·연결·활성화·해제 호출을 POD 전용 SEH(`__try / __except`) 래퍼 함수로 격리해 호환되지 않는 플러그인 예외 발생 시에도 앱 강제 종료 없이 슬롯 실패 안내 후 안전 복구.
2. **범용 3D SceneLayer 스택 (`LAYER_FORM` / `LAYER_SOLID` / `LAYER_NULL` / `LAYER_ADJUSTMENT`) (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - 최대 `12`개 레이어(`MAX_SCENE_LAYERS = 12`)의 범용 레이어 스택으로 확장(`using SceneLayer = FormLayer;`, 기존 `.avproj`는 `LAYER_FORM`으로 100% 하위 호환, 2자리 인덱스 `FL_<idx>_` 파싱 지원).
   - **공통 3D 속성:** 고유 `layerId`, `parentLayerId`(순환 참조 자동 차단), `Anchor X/Y/Z`, `Pos X/Y/Z`, `Rot X/Y/Z`, `Scale X/Y/Z (%)`, `Opacity (%)`, `Blend Mode` (`Additive`/`Normal`/`Screen`/`Multiply`) — 모두 오토메이션·Modulation Matrix·Undo/Redo·`.avproj` 완전 지원.
   - **`LAYER_SOLID`:** 전용 `solidPlaneProgram`으로 3D 공간 내 단색/수직 그라데이션 평면을 3D 조명·Near/Far Visibility·블렌드 모드와 함께 렌더링.
   - **`LAYER_NULL`:** 렌더링되지 않는 3D 컨트롤러 오브젝트로, 자식 레이어들과 페어런팅된 3D 카메라를 일괄 제어(뷰포트에 다이아몬드 3D 로케이터 표시).
   - **`LAYER_ADJUSTMENT`:** 전용 `adjustmentProgram`과 2-어태치먼트 HDR 스크래치 FBO(`adjScratchFBO`)를 통해 스택 상 자신보다 아래에 합성된 모든 레이어에 `Exposure`, `Brightness`, `Contrast`, `Hue Shift`, `Saturation`, `Glow Boost`를 `Opacity` 비율로 실시간 후처리 적용(위쪽 레이어에는 미영향).
3. **Parent-Child 3D 계층 행렬 & 카메라 페어런팅 (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `main.cpp`):**
   - 매 프레임 각 레이어의 `localMatrix = T(pos) * Rz * Ry * Rx * S(sx,sy,sz) * T(-anchor)` 및 재귀/반복 `worldMatrix = parentWorld * localMatrix`를 계산해 단일 `u_model_mat`으로 모든 파티클·모션블러·3D 쿼드·Shadow Map·Solid 셰이더에 전달.
   - `3D Camera & Depth of Field` 섹션에 `Camera Parent Layer` (`u_cam_parent_layer_id`)를 추가해 카메라를 `Null Object` 등에 연결하면 부모의 3D 변환이 카메라 `eye`/`target`/`up`에 실시간 반영.
4. **Composition View 인터랙티브 3D 기즈모 (`GuiPanels.h`, `main.cpp`):**
   - Composition View 상단 전용 헤더 바(비디오 캔버스 바깥 배치, 0px 가림 보장) 우측에 고정 크기 모드 전환 툴바(`[Q] Off`, `[W] Move`, `[E] Rot`, `[R] Scale`, `Eye ON/OFF` 표시 토글) 및 단축키(`Q`/`W`/`E`/`R`) 배치(기본값 `GIZMO_NONE` 숨김).
   - 활성 레이어의 3D 원점 및 X(Red)/Y(Green)/Z(Blue) 축을 뷰포트 화면 공간에 투영해 이동 화살표·회전 링·크기 박스 핸들을 렌더링하고, 축 드래그 시 실시간 수치 배지와 함께 레이어 `Pos`/`Rot`/`Scale`을 직접 편집(드래그 종료 시 Undo 1회 기록, `Alt+Drag` 3D 카메라·Color Pick·Crop·Mask Edit와 간섭 차단).

### T. 10단계: VST3 창 닫기 데드락 해결, Parent-Child 행렬 통합, Layer Mask, Track Matte & Pre-Composition
1. **VST3 플러그인 창 닫기 데드락 완전 해결 (`VstHost.h`, `main.cpp`):**
   - 플러그인 에디터 창을 메인 GLFW 창에 종속되지 않는 독립 비모달 탑레벨 창(`WS_EX_APPWINDOW`, `hwndParent = NULL`)으로 생성해 모달 잠금 가능성을 원천 차단.
   - `VstEditorWndProc`의 `WM_CLOSE`에서는 오디오 뮤텍스·COM 해제·`DestroyWindow`를 동기 호출하지 않고 즉시 `ShowWindow(hwnd, SW_HIDE)` + 원자적 지연 닫기 플래그(`pendingCloseGui = true`) 설정 + 메인 창 포커스 복구 후 `return 0;`.
   - 메인 스레드 프레임 경계(`RenderSingleFrame` 진입부, `audioMutex` 미점유 상태)에서 `ServicePendingVstGuiCloses()`가 SEH 보호 래퍼(`SafeVstViewDetachAndRelease`)를 통해 VST3 표준 순서(`view->removed()` → `view->setFrame(nullptr)` → `view->release()` → `DestroyWindow(hwnd)`)로 안전하게 해제.
2. **Parent-Child 3D 변환 행렬 전 경로 통합 (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - 컴포지션별 재귀/반복 계층 월드 행렬(`ComputeLayerWorldMatrixForList`: `worldMatrix = parentWorldMatrix * localMatrix`)을 매 프레임 평가해 `u_layer_world_matrix` 4×4 유니폼으로 Compute Shader, `GL_POINTS`, Instanced 3D Polygon Quad(회전/법선 동기화 포함), Motion Blur Streaklet, Shadow Map, Solid/Pre-Comp 셰이더 전체에 일관 전달.
   - `Null Object` 선택 시 `Layer 3D Transform` 자동 펼침 및 자식 레이어에 실시간 상속 월드 좌표 표시, `3D Camera` 부모 연결 시 카메라 위치·시선·Up 벡터 계층 동기화 유지.
3. **Layer Mask (도형 & 베지어/폴리곤 경로) (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - 레이어별 `maskEnabled`, `maskShape` (`MASK_RECT` / `MASK_ELLIPSE` / `MASK_POLYGON`), `maskMode` (`MASK_ADD` / `MASK_SUBTRACT`), `maskFeather` (`0~200px`), `maskExpansion` (`-100~100px`), `maskOpacity`, `maskPosX/Y`, `maskScaleX/Y`, `maskRotation`, `maskSmoothBezier`, `maskPoints` (`3~16` 제어점, Smooth Bezier 세분화로 최대 32 GPU 정점 생성) 지원 — 오토메이션·Modulation Matrix·Undo/Redo·`.avproj` 완벽 연동.
   - 전용 `maskMatteCompositeProgram`에서 픽셀 공간 등방성 Analytic SDF(Rectangle / Ellipse) 및 정확한 다각형/베지어 변 거리 + 와인딩 테스트를 단일 셰이더 패스로 처리하며, `Edit Path` 활성화 시 Composition View 위에서 제어점 드래그·빈곳 클릭 점 추가·우클릭 점 삭제 인터랙티브 편집 지원(비활성 시 임시 FBO 패스 완전 스킵).
4. **Track Matte (Alpha / Luma Matte) (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - 레이어별 `trackMatteMode` (`None` / `Alpha Matte` / `Alpha Inverted` / `Luma Matte` / `Luma Inverted`), `trackMatteSourceLayerId` (`-1` 자동 바로 위 레이어 또는 지정 레이어), `trackMatteHideSource`(기본 `true`, 소스 레이어 캔버스 직접 출력 자동 숨김) 지원.
   - 활성 시 매트 소스 레이어를 `matteTempFBO`로, 대상 레이어를 `layerTempFBO`로 독립 렌더링한 뒤 `maskMatteCompositeProgram`으로 대상 레이어의 블렌드 모드에 맞춰 합성(비활성 시 제로 오버헤드).
5. **Pre-Composition (중첩 컴프 & Form Layer Map 실시간 연동) (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - 최대 `8`개(`MAX_COMPOSITIONS = 8`)의 `SceneComposition`(`Main Comp` + `Pre-Comp N`)과 컴프·레이어별 독립 GPU 캐시(`g_CompLayerGpu[8][12]`) 및 오프스크린 HDR FBO를 도입하고, Composition View 상단 바에서 탭 전환·`+ Pre-Comp` 생성·우클릭 삭제 지원.
   - **`LAYER_PRECOMP`:** 중첩 Pre-Comp의 실시간 오프스크린 텍스처를 3D 평면(`solidPlaneProgram` `u_use_plane_tex` 확장)으로 배치해 3D Transform·Parenting·Mask·Track Matte·3D Lighting·블렌드 모드 모두 적용.
   - **Form Layer Map `LMAP_PRECOMP`:** `Layer Maps` 소스에 `Pre-Comp Source`를 추가해 선택한 Pre-Comp의 실시간 렌더링 결과를 `GL_TEXTURE1` (`u_layer_map_tex`)으로 직접 공급하여 Color/Alpha·Displace·Size·Disperse·Fractal·Rotation·Twist·Audio Strength를 실시간 제어.
   - `WouldCreateCompCycle()` 및 최대 재귀 깊이(`<= 4`) 가드로 상호 순환 참조를 UI와 렌더 패스 양쪽에서 원천 차단하고, 기존 단일 컴프 `.avproj` 파일과 100% 하위 호환.

### U. 11단계: 다중 오디오 믹싱·Undo 동기화, 타임라인 Snap/마스터 길이/루프 구간/클립 선택 개선 & 레이어별 모듈형 이펙트 파이프라인
1. **다중 오디오 클립 실시간 믹싱 및 Undo/Redo 동기화 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - 단일 글로벌 PCM 덮어쓰기 구조를 제거하고 파일 경로 기반 디코딩 오디오 자산 캐시(`g_AudioAssetCache`: PCM + 다단계 LOD 64/512/4096 + 8192 폴백 피크)를 도입해 여러 오디오 클립을 다중 트랙·시간대에 자유롭게 추가·배치·편집·동시 재생할 수 있도록 리팩토링.
   - 각 오디오 클립은 고유 ID·파일 경로·`sourceOffsetSec`·트림·`gain` (`0~200%`, 클립 우클릭 메뉴 조절 및 파형 진폭 반영)·뮤트를 독립 관리하며, `MixTimelineAudioChunk()`가 실시간 오디오 콜백과 오프라인 비디오 렌더링 모두에서 현재 재생 시점과 겹치는 모든 활성 클립을 실시간 합산(Mixing)해 VST3 → Core Filter → Dynamics Limiter → 스피커 및 FFT 비주얼라이저로 전달.
   - `PerformUndo()` / `PerformRedo()` 및 모든 클립 편집 직후 `SyncAudioPlaybackSpans()`를 즉시 호출해 타임라인 UI와 실제 재생 오디오 엔진 간 상태 불일치를 원천 제거.
2. **타임라인 Snap 단위 적용 수정 (`GuiPanels.h`, `AppState.h`):**
   - `snap_items`를 15개 단위(`None`, `Line`, `Cell`, `1/6 Beat`, `1/4 Beat`, `1/3 Beat`, `1/2 Beat`, `Beat`, `Bar`, `1/4 Step`, `1/2 Step`, `Step`, `1 Frame`, `0.1 Sec`, `1.0 Sec`)로 정비하고, `GetCurrentSnapIntervalSecDouble()` / `SnapTimelineTimeDouble()`에서 `Line`/`Cell`이 현재 적응형 줌 그리드에 동적 연동되며 모든 음악적 박자/프레임/초 단위가 고정밀 `double` BPM 수식으로 계산되도록 수정.
   - 눈금자 클릭/스크럽, 빈 공간 클릭, 클립 이동/양쪽 트림/분할(Slice), 오토메이션 제어점 이동, 루프 구간 생성·조절 전 경로가 선택된 Snap 단위를 일관 적용(`None` 또는 `Alt` 키 입력 시 자유 이동).
3. **전체 트랙 기준 마스터 타임라인 길이 & 무오디오 재생/내보내기 (`AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `ComputeMasterTimelineDurationSec()`가 비활성화되지 않은 모든 트랙의 모든 클립(오디오·비디오·이미지·오토메이션)의 `max(startTimeSec + durationSec)`를 동적 산출.
   - 오디오 클립이 0개이거나 비디오/이미지/오토메이션 클립이 오디오보다 길게 배치된 경우에도 마스터 타임라인 끝까지 재생 및 Windows Native MP4 / FFmpeg 최종 영상 내보내기가 정상 동작(다중 오디오 클립은 임시 WAV 믹스다운으로 무손실 합성).
4. **타임라인 루프 구간(Loop Region) (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`):**
   - 눈금자에서 `Ctrl+좌드래그` 또는 `우드래그`로 스냅 적용 루프 구간(`u_loop_start_sec ~ u_loop_end_sec`) 생성/재설정, 눈금자 양끝 핸들 호버(`ResizeEW`) 드래그로 시작/종료 경계 조절, `Ctrl+좌클릭` 또는 눈금자 더블클릭으로 해제(Undo/Redo 및 `.avproj` 저장 지원).
   - 눈금자 선명한 크림슨 하이라이트 바 + 상단 네비게이터 바 미니 루프 바 + 전체 트랙 레인 반투명 오버레이 및 수직 경계선 표시. 재생 중 `loopEnd` 도달 시 4ms 디클릭 크로스페이드와 함께 `loopStart`로 오디오·비주얼·오토메이션이 심리스 반복.
5. **클립 선택 하이라이트 스타일 개선 (`GuiPanels.h`):**
   - 선택된 클립의 두꺼운 외곽선 대신 클립 타이틀 바·본체 전체에 은은한 반투명 크림슨 틴트 오버레이와 클립 모서리 라운딩(`4.5f`)에 일치하는 선명한 `1.25px` 고대비 테두리를 적용.
6. **11단계: 레이어별 모듈형 이펙트 파이프라인 (`AppState.h`, `Shaders.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - 모든 시각적 `SceneLayer`(`LAYER_FORM`, `LAYER_SOLID`, `LAYER_PRECOMP`, `LAYER_ADJUSTMENT`)에 `std::vector<LayerEffect> effects` (최대 16개, `.avproj` 및 Undo/Redo 완전 지원)를 도입하고, 활성 이펙트가 0개인 레이어는 기존 직행 렌더 경로로 제로 오버헤드 처리.
   - **GPU Ping-Pong FBO 파이프라인:** `fxPingFBO[0/1]` (`GL_RGBA16F` scene + bright 듀얼 어태치먼트) 및 `fxGlowTempFBO[0/1]`을 통해 활성 이펙트를 위에서 아래로 순차 실행한 뒤 Stage 10 Mask/Track Matte/Blend 합성에 연결하며, 프리뷰와 최종 영상 렌더링에서 동일한 파이프라인과 색·알파 보존(Premultiplied Alpha 안전 처리, 검은 외곽선 방지)을 보장.
   - **4대 카테고리 7종 내장 GLSL 이펙트:**
     - **Color Correction:** `FX_COLOR_CORRECTION` (Exposure, Brightness, Contrast, Saturation, Hue Shift, Temperature, Tint, Levels Black/White/Gamma)
     - **Blur:** `FX_GAUSSIAN_BLUR` (2-Pass Separable H+V, Clamp/Repeat Edge), `FX_DIR_RADIAL_BLUR` (Directional Motion Blur / Radial Zoom Blur, Center X/Y, Samples)
     - **Glow:** `FX_GLOW` (Threshold Extract → 2-Pass Separable Blur → Additive/Screen Composite + Tint)
     - **Distortion:** `FX_CHROMATIC_ABERRATION` (Directional/Radial RGB 분리), `FX_TURBULENT_DISPLACE` (2-Octave Noise UV 왜곡 + Glitch/Scanline 블록 찢김), `FX_DISPLACEMENT_MAP` (Timeline Media 또는 실시간 Pre-Comp FBO 텍스처 참조, Luma/R&G 채널)
   - **Effect Controls UI & 오토메이션/모듈레이션 연동:** Inspector Tab 0에 기본 접힘(Collapsed) 상태의 `Effect Controls` 섹션 및 기본 접힘 이펙트 카드를 추가하고, 카테고리별 `+ Add Effect` 팝업, 드래그 앤 드롭 및 위/아래 순서 변경, Bypass/Reset/Delete, 17개 핵심 FX 파라미터(`u_fx_*`) 우클릭 오토메이션 및 Modulation Matrix 드래그 앤 드롭 연결을 완벽 지원.

### V. 12단계: 오토메이션 시인성·타임라인 편집 UX 고도화, 바이트코드 수식 표현식 엔진(Expressions) & 멀티 카메라 3D 분할 뷰포트
1. **오토메이션 클립 곡선 슬림화·상하 명암 대비 & 텐션 핸들 정돈 (`GuiPanels.h`):**
   - 오토메이션 곡선 선 굵기를 안티앨리어싱 `1.35px`로 얇고 정교하게 줄이고, 곡선 아래쪽은 클립 고유 색상 기반 반투명 채움(~26%), 곡선 위쪽은 은은한 어두운 음영(~6~8%)으로 대비시켜 얇은 선에서도 경계가 즉각 읽히도록 개선.
   - 텐션 핸들의 튀는 원색 스타일을 제거하고 현재 `StudioThemePalette` 및 클립 색상에 조화롭게 녹아드는 저채도 반투명 원형 링(`1.0px` 테두리)으로 변경(호버/드래그 시에만 액센트 점등).
2. **신규 클립 기본 길이(1칸) & 오토메이션 경계 밖 값 유지(Boundary Hold) (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`):**
   - `GetDefaultNewClipDurationSec()`를 도입해 신규 오토메이션 클립 및 고정 재생 길이가 없는 이미지 클립은 타임라인 그리드 1칸(BPM 모드=1 Bar, Time 모드=현재 주 그리드 1칸) 길이로 생성(오디오·비디오 미디어는 원본 길이 보존).
   - `EvaluateTimelineAutomations()`에서 플레이헤드가 오토메이션 클립 밖으로 벗어나도 값이 기본값으로 튀지 않고, 동일 파라미터의 직전 클립 끝점(End Point) 또는 첫 클립 이전 구간에서는 시작점(Start Point) 값을 연속 유지(Boundary Hold).
3. **클립 자르기(Cut/Razor) 및 자석 정렬 가이드 (`GuiPanels.h`, `AudioEngine.h`, `main.cpp`):**
   - 타임라인 툴바의 `[C]Cut` 자르기 도구(`C` 토글 / `V` 또는 `P` 선택 모드 복귀) 및 선택 클립 일괄 분할(`Ctrl+Shift+D` / 우클릭 `Split at Playhead`)을 오디오·비디오·이미지·오토메이션 전 클립에 통합 지원(오디오 오프셋 연속 유지, 오토메이션 분할 지점 곡선 값·모드·텐션 정확 보간, Undo/Redo 지원).
   - 클립 이동(단일/다중) 및 양쪽 트림 시 그리드 스냅 외에 다른 클립의 시작점·끝점 및 현재 플레이헤드 위치(`8px` 임계값, `Alt` 임시 해제)에 자석처럼 정렬되며, 정렬 순간 눈금자부터 트랙 최하단까지 관통하는 `1.0px` 수직 정렬 가이드선 표시.
4. **`Ctrl + 드래그` 마키 다중 선택(Marquee Selection) & 일괄 편집 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`):**
   - `g_SelectedTimelineClipIds` 다중 선택 상태와 `Ctrl + 좌클릭 드래그` 직사각형 마키 선택(`Ctrl+Shift+드래그` 기존 선택에 추가, `Ctrl+클릭` 개별 토글)을 구현하고, 마키 박스(`1.2px`)와 선택 클립 테두리(`1.25px`)를 얇고 정교하게 유지.
   - 다중 선택된 클립은 상대 시간·트랙 간격을 유지한 동시 드래그 이동, 일괄 삭제(`Delete`/`Backspace`), 일괄 복제(`Ctrl+D`), 플레이헤드 일괄 분할(`Ctrl+Shift+D`)을 모두 지원.
5. **12단계-B1: 실시간 바이트코드 수식 표현식 엔진 (Expressions · `fx`) (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - 수식 수정 시 1회만 스택 바이트코드(`ExprInstr`)로 컴파일하고 매 프레임 할당 없이 고속 평가하는 경량 엔진을 구현(내장 변수: `time`, `frame`, `bpm`, `beat`, `value`, `audioLevel`, `bass`, `mid`, `high`, `pi` / 내장 함수: `sin`, `cos`, `tan`, `abs`, `min`, `max`, `clamp`, `lerp`, `smoothstep`, `pow`, `floor`, `fract`, `sqrt`, `noise`, `wiggle(freq, amp)`).
   - 문법 오류·0으로 나누기·`NaN`/`Inf` 발생 시 크래시 없이 기존 `value`로 안전 폴백하고 편집기 옆에 오류 상태 배지를 표시하며, `BeginNonDestructiveModulationFrame()` / `EndNonDestructiveModulationFrame()`에 통합해 비파괴 적용(비활성 시 비용 0, `.avproj` 저장/불러오기 및 Undo/Redo 지원).
   - 모든 파라미터 슬라이더/노브 우클릭 메뉴에 `Edit Expression (fx)...` 항목과 활성 시 슬라이더 우측 `fx` 배지 표시, Inspector Tab 3 기본 접힘 `Expressions (fx)` 섹션 및 플로팅 `Expression Editor` 제공.
6. **12단계-B2: 멀티 카메라 뷰 & 3D 분할 뷰포트 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - Composition View 상단 전용 헤더 바(캔버스 바깥쪽, 0px 가림 보장)에 `1 View` / `2 Views` / `4 Views` 전환 드롭다운 및 뷰별 카메라 시점 선택(`Active Camera`, `Front`, `Top`, `Left`, `Right`, `Custom 3D View`) 추가(기본값 `1 View · Active Camera`로 추가 렌더링 비용 0).
   - `Custom 3D View` 및 직교 투영 뷰(`Front`/`Top`/`Left`/`Right`)는 `Active Camera`와 완전히 독립된 오빗·팬·줌 탐색 및 `Rst`/`Grid` 토글을 제공하며, 보조 뷰에서는 메인 카메라 절두체(Frustum) 와이어프레임·3D 기준 그리드·`Null Object` 3축·3D 레이어 바운딩 박스를 `1.0px` 안티앨리어싱 선으로 오버레이 렌더링.
   - 보조 뷰 렌더링 시 기존 Compute Shader 결과 SSBO를 재사용해 파티클 속도/시뮬레이션 왜곡 없이 다각도 투영을 수행하고, 최종 영상 내보내기(Export) 시에는 분할 뷰 상태와 무관하게 항상 `Active Camera` 1개만 전체 해상도로 출력.

### W. 씬 레이어-타임라인 통합(`CLIP_LAYER`), 트랙 이름/그룹화, 상단 HINT 정중앙 정렬 & 용어·UI 단일화
1. **타임라인 편집 마감 및 상단 `[HINT]` 수직 정중앙 정렬 (`GuiPanels.h`, `main.cpp`):**
   - 클립 좌/우 트림 최소 길이를 현재 Snap 단위(`1 Frame` 등 미세 단위 포함)에 맞춰 `std::min(0.05f, max(0.01f, snapInterval))`로 유연화하고, 마키 선택 박스 테두리를 `1.0px`로 정돈.
   - 선택된 클립의 이중 테두리(안쪽 `clipRim` + 바깥쪽 강조선)를 제거해 반투명 크림슨/코랄 틴트 오버레이 + 클립 라운딩(`4.5f`)에 일치하는 **단일 `1.2px` 고대비 외곽선**으로 마감.
   - 상단 메인 메뉴바의 `[HINT]` 및 저장 상태 텍스트를 `ImDrawList::AddText`로 `std::floor(barPos.y + (barHeight - textH) * 0.5f)` 좌표에 직접 렌더링해 픽셀 단위 수직 중앙 정렬 보장.
2. **씬 레이어(`Form`/`Solid`/`Adjustment`/`Pre-Comp`) ↔ 타임라인 `CLIP_LAYER` 실시간 양방향 통합 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `PlaylistClipType::CLIP_LAYER` 및 `linkedLayerId`/`linkedCompId`, `FormLayer::hasTimelineClipBound`를 도입해 신규 시각 레이어 생성·복제 및 기본 1번 Form 레이어에 기본 1칸 길이의 타임라인 클립을 자동 배치(기존 `.avproj` 미바인딩 레이어는 100% 하위 호환 상시 표시).
   - `renderCompStack`이 `IsSceneLayerActiveAtTime()`으로 현재 플레이헤드의 클립 등장 구간·뮤트·비활성화·솔로·부모 트랙 그룹 상태를 실시간 평가해 캔버스 렌더링에 즉시 반영하며, 타임라인에서 `CLIP_LAYER` 클릭 시 Inspector 활성 씬 레이어도 자동 동기화.
3. **트랙 이름 변경(`Rename`) & `Group with above track` 계층화 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`):**
   - `PlaylistTrack`에 `groupedWithAbove`, `groupCollapsed`, `hasCustomName`을 추가(`.avproj` 및 Undo/Redo 지원).
   - 트랙 헤더 더블클릭 또는 우클릭 `Rename Track...`으로 자유로운 이름 변경(`Enter` 확정/`Esc` 취소, `hasCustomName` 보호로 자동 번호 재정렬 시 덮어쓰기 방지).
   - `Group with above track` 활성 시 하위 트랙 좌측 들여쓰기 및 계층 브랜치 연결선 표시, 부모 트랙 접기/펼치기(`v`/`>`) 버튼 제공, 부모 트랙 Mute/Disable 시 하위 그룹 트랙 자동 상속 연동.
4. **범용 모션 그래픽·컴포지팅 용어 전면 통일 & `Render Settings` UI 단일화 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - 메인 창 제목을 `"AetherVision Studio - Motion Graphics & Compositing Workstation"`으로 갱신하고, `Crop Background`/`Background Fit Mode`/`Load Background Image·Video`/`Visualizer Gamma`/`VIZ` 등 협소한 용어를 `Crop Media`/`Media Fit Mode`/`Import Image·Video Clip`/`Master Gamma`(기존 `"Visualizer Gamma"` `.avproj` 별칭 하위 호환 유지)/`MOD`로 전면 정비.
   - `Render Settings` 팝업 모달과 Inspector `Export & Perf` 탭에 중복 작성되어 있던 렌더링 설정 UI를 단일 공통 함수 `DrawRenderExportSettingsContents(bool inModal)`로 통합.

### X. 타임라인 조작성 버그 수정 5건 및 전체 UI 여백·레이아웃 정밀 개선
1. **그룹화된 하위 트랙의 클립 뮤트/비활성 시각 상태 동기화 (`GuiPanels.h`):**
   - 클립 본체 렌더링의 `isMutedClip`을 `(clip.muted || effMuted || effDisabled)`로, 상단 네비게이터 바 미니 클립의 `cDim`을 `IsTrackEffectivelyMuted(c.trackIdx) || IsTrackEffectivelyDisabled(c.trackIdx)`로 통일해 부모 트랙 Mute/Disable 시 하위 그룹 클립도 즉시 비활성 회색 톤으로 동기화.
2. **`Ctrl + 좌클릭 드래그` 마키 다중 선택 깜빡임 완전 해결 (`AppState.h`, `GuiPanels.h`):**
   - `AddClipToSelection()`을 벡터 기반 순수 멱등(Idempotent) 추가로 수정하고 `IsClipSelected()`의 폴백 충돌을 제거했으며, 마키 선택 상태 확정을 클립 렌더링 이전 단계로 앞당기고 `marqueeExceededThreshold` 히스테리시스를 도입해 1프레임 지연·깜빡임·불필요한 선택 초기화를 원천 차단.
3. **재생 헤드 탐색 눈금자 전용화 (`GuiPanels.h`):**
   - 트랙 캔버스 본체(`##TimelineCanvasBody`) 빈 공간 좌클릭에서 `timeline_pos.store(...)` 재생 헤드 이동을 제거해 선택 해제(`ClearClipSelection()`, Paint 도구는 복제)만 수행하고, 재생 헤드 이동·스크럽은 오직 상단 눈금자(Ruler) 클릭/드래그에서만 동작하도록 제한.
4. **반복 재생 영역(Loop Region) 슬림 디자인 & 구간 확장·다중 선택 일관화 (`GuiPanels.h`, `AppState.h`):**
   - 눈금자의 3px 굵은 상단 바/측면 벽을 제거하고 반투명 틴트 채움(`alpha 52~60`) + `1.0px` 단일 선명 외곽선으로 슬림화(하단 트랙 오버레이 `alpha 13~15` + `1.0px` 경계선, 네비게이터 바 미니 루프도 1.0px 라인으로 통일).
   - `Ctrl+좌드래그`(신규 생성), 기존 구간 활성 시 `우클릭/우드래그` 또는 `Shift+좌클릭/드래그`(커서 방향/가장 가까운 경계 즉시 확장·조절, 구간 부재 시 우드래그 신규 생성), 좌/우 경계선 호버 `ResizeEW` + 좌드래그 미세 조절, `Ctrl+단일 클릭`·더블클릭 해제를 지원하며, `Ctrl+드래그`(새 마키)·`Ctrl+Shift+드래그`(누적 추가 마키)·`Ctrl+Shift+클릭`(개별 토글) 다중 선택 메커니즘을 일관화.
5. **클립 끝단 즉시 호버 커서 및 원클릭-프리 드래그 리사이즈 (`GuiPanels.h`):**
   - 클립 좌/우 끝단 히트 존(`±6.0px`, 좁은 클립은 내부 판정을 폭의 25% 이내로 축소해 이동 영역 보호)을 호버 커서/하이라이트(`1.5px` 세로 액센트 선)와 좌클릭 드래그 시작 판정에 100% 공유해 미선택 클립에서도 호버 즉시 리사이즈 가능(오토메이션 클립 헤더 바 및 바깥 끝선 우선 보호).
6. **전역 UI 여백 및 전 패널 레이아웃 정밀 개선 (`AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `ApplyStudioTheme` 전역 `WindowPadding`/`FramePadding`/`ItemSpacing`/`ItemInnerSpacing`과 Inspector 깊이 카드 여백을 균형 있게 보정.
   - 타임라인 상단 툴바 자동 줄바꿈(`+ Add Track`과 시간 표시 겹침 방지), 트랙 헤더 폭 `222px` 확장 및 이름 클리핑, Composition View 상단(Pre-Comp 탭 + 멀티뷰/기즈모)·하단(Aspect/Custom/Preview/HUD/Fullscreen) 1~2줄 자동 전환, `DrawModulatorSourceRack` 라벨 클리핑, `SliderFloatAuto` `fx` 배지 트랙 우측 배치 및 수치 텍스트 영역 분리, `Form Layers`/`Quick Maps`/`Effect Controls`/`Core Filter`/`External VST3 Effects Rack`(동적 폭·긴 플러그인명 클리핑+툴팁)/`Dynamics Limiter` 전 영역의 겹침 제거 및 여백 정돈.

### Y. 다중 독립 3D 미디어 레이어(`LAYER_MEDIA`) 아키텍처 전환 & Form 채널별 독립 Layer Map(Slot A/B/C) · Opacity Map
1. **Part A — 파일 경로 기반 `MediaAssetCache` 및 다중 독립 3D 미디어 레이어(`LAYER_MEDIA`) 아키텍처 (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - **다중 미디어 애셋 매니저 (`MediaAssetCache`):**
     - 정지 이미지는 파일 경로 기반 `std::unordered_map<std::string, CachedImageAsset>` 캐시로 GPU 텍스처(`GLuint`)와 원본 해상도를 공유 관리하고, 종료 시 `ShutdownMediaAssetCache()`로 안전하게 `glDeleteTextures` 해제.
     - 비디오 스트림은 `layerId`별 독립 디코더(`VideoStreamDecoderState`)로 각각의 FFmpeg 파이프·프레임 버퍼·GPU 텍스처·타임스탬프·루프/배속 상태를 분리 관리해 **서로 다른 2개 이상의 비디오 레이어를 동시에 재생·탐색(Scrub)·오프라인 Export** 가능.
   - **씬 레이어 스택 `LAYER_MEDIA` 통합:**
     - `SceneLayerType::LAYER_MEDIA` 및 레이어별 독립 속성(`mediaPath`, `mediaIsVideo`, `mediaFitMode` [Cover/Contain/Stretch/Native Size], `mediaUvMin[2]`/`mediaUvMax[2]`, `mediaTimeOffset`, `mediaLoop`, `mediaPlaybackSpeed`) 추가(`.avproj` 저장/불러오기, Undo/Redo, 기존 `Bg_Image_Path`/`Bg_Video_Path` 레거시 프로젝트 자동 마이그레이션 및 폴백 완벽 지원).
     - `renderCompStack` 내 `solidPlaneProgram` 3D 평면 패스로 렌더링되어 각 미디어 레이어가 독립적인 **3D Transform(Anchor/Pos/Rot/Scale), Parent-Child 계층(Null Object), Opacity, Blend Mode, Mask(Shape/Bezier), Track Matte(Alpha/Luma), 11단계 Per-Layer Effect Stack**을 100% 적용받으며, `Crop Media` 창이 선택된 `LAYER_MEDIA`의 개별 `mediaUvMin/Max`를 직접 편집.
     - 이미지/비디오 가져오기·드래그 앤 드롭·Scene Layer Stack `+ Media` 버튼 실행 시 `LAYER_MEDIA`와 연결된 타임라인 `CLIP_IMAGE`(기본 1칸)/`CLIP_VIDEO`(원본 길이)가 자동 생성되며, 이동·트림·분할·뮤트 및 비디오 타임스탬프(`cur_playhead_sec - clip.startTimeSec + clip.sourceOffsetSec`), 클립 클릭 ↔ Inspector 레이어 선택이 실시간 양방향 동기화.
2. **Part B — Form 채널별 독립 Layer Map 슬롯(Slot A / B / C) 및 Opacity Map (`AppState.h`, `AudioEngine.h`, `Shaders.h`, `GuiPanels.h`, `main.cpp`):**
   - **3개의 독립 `LayerMapSlot` (Slot A / Slot B / Slot C):**
     - 각 슬롯이 독립적인 `sourceMode`(None / Scene Media Layer / Custom Image / Built-in Text / Pre-Comp Source), 대상 미디어 레이어/프리컴프 ID, 이미지 경로, `projectionAxis`(XY/XZ/YZ/Spherical/Cylindrical), `invertLuma`, `uvScale`, `uvOffsetX/Y`, `timeMode`(Current/Loop/Freeze)를 보유(Slot A는 기존 `u_lmap_*` 프로젝트·오토메이션과 100% 하위 호환 동기화).
   - **신규 `Opacity Map` 채널 & 9개 채널별 개별 슬롯 할당:**
     - `lmapOpacityEn`, `lmapOpacityStrength`, `lmapOpacityInvert`, `lmapOpacitySlotIdx`를 신설해 텍스처 휘도로 파티클 투명도(`0.0~1.0`)를 정밀 제어(예: 밝은 그라데이션 와이프가 지나간 뒤 입자가 투명하게 소멸).
     - `Color & Alpha`, `Opacity`, `Size`, `Displace`, `Fractal Strength`, `Disperse Mask`, `Rotation`, `Twist`, `Audio Strength` 전 9개 채널마다 `Slot A / B / C`를 독립 지정 가능.
   - **Compute Shader 다중 텍스처 바인딩 및 최적화:**
     - `GL_TEXTURE1`(Slot A), `GL_TEXTURE6`(Slot B), `GL_TEXTURE7`(Slot C)에 동시 바인딩하며 비활성 슬롯은 `dummyWhiteTex` + 셰이더 분기 스킵으로 GPU 오버헤드 제로 유지.
   - **Inspector UI & 원클릭 텍스트 분해 세팅 업그레이드:**
     - `DrawInspectorLayerMapsSection()`에 활성 LED 표시가 포함된 `Slot A | Slot B | Slot C` 전환 탭과 9개 채널 우측 슬롯 콤보, `Apply Text Disintegration Setup (Slot A + B)` 원클릭 버튼(Slot A: Built-in Text → Color & Alpha, Slot B: 자동 생성/연결되는 `"Wipe Gradient Pre-Comp"` → Disperse + Fractal + Opacity Invert)을 구축.

### Z. 상용 스타일 실시간 창 자석 스냅, UI 전수 정비, 모드별 Snap, 순수 3D 격자 초기 상태 & 2단계 레이어 ID 기반 독립 바인딩/최적화
1. **Part A-1 — 상용 워크스테이션 방식의 실시간 Sticky Magnetic Snap (`GuiPanels.h`):**
   - 기존의 튀는 Cyan 반투명 박스·굵은 테두리·교차점 원형 마커 및 마우스 해제 시 뒤늦게 튀는 스냅 동작을 전면 제거.
   - 드래그 시작 앵커(`dragAnchorMouse`/`dragAnchorPos`/`dragAnchorSize`) 기반 **실시간 Sticky Snap(임계값 `10.0px`, `Alt` 임시 해제)**을 구현해 이동/리사이즈 중 경계 접근 시 부드럽게 밀착되고 임계값 초과 시 즉시 이탈하며, 스냅이 걸린 맞닿은 경계 구간에만 현재 `StudioThemePalette`와 조화되는 **`1.0px` 단일 헤어라인 가이드선**만 은은하게 표시.
2. **Part A-2 — 전체 창·패널·모달 UI 잘림/겹침/수직 정렬/LED 전수 수정 (`GuiPanels.h`, `main.cpp`):**
   - `BeginInspectorDepthSection()` / `EndInspectorDepthSection()`이 내부 `WorkRect.Max.x` 및 카드 우측 테두리에 스크롤바 안전 여백을 확보하고, Inspector 내 모든 안내·경고 문구에 `DrawWrappedHintText()`(`ImGui::TextWrapped`)를 적용해 어떤 창 폭에서도 우측 잘림을 차단.
   - `DrawInspectorFormLayersBar()`의 생성 버튼 1줄/2줄(3+3) 균등 분배 및 실제 배지 폭 합계 기반 `nameBtnW` 동적 계산 + 20px 배지/24px 버튼 수직 중앙 정렬로 우측 배지(`ADD`/`NRM`/`3D`/`FX`) 잘림 완전 제거.
   - `Composition View` 상단 헤더 바(`22.0px`)·멀티뷰 미니 헤더 바(`19.0px`)·하단 바(`24.0px`) 내 모든 콤보박스의 `FramePadding.y`를 폰트 높이에 맞춰 정밀 보정해 버튼과 동일한 높이·수직 중앙선으로 통일하고, `Active Camera` 콤보 폭을 `136px`로 확장.
   - `DrawStudioButton()`이 `size.x == 0` 자동 폭 계산을 지원하고, 좁은 버튼에서는 `1.5px` 하단 미니멀 LED 라인 + 텍스트 `1px` 상향 보정 및 클리핑으로 글자·LED 겹침을 완전 제거했으며, `Audio DSP Chain` 3모듈 스트립 및 상태 배지 줄바꿈·`Modulation Matrix`/`Expression Editor` 정렬도 정비.
3. **Part A-3 — 타임라인 타임베이스별 Snap 필터링 및 `None` ↔ `SNAP ON/OFF` 자동 연동 (`AppState.h`, `GuiPanels.h`, `main.cpp`):**
   - `BPM (Bars)` 모드에서는 박자 단위(`None`, `Line`, `Cell`, `1/4 Step`, `1/2 Step`, `Step`, `1/6 Beat`, `1/4 Beat`, `1/3 Beat`, `1/2 Beat`, `Beat`, `Bar`)만, `Time & FPS` 모드에서는 시간/프레임 단위(`None`, `Line`, `Cell`, `1 Frame`, `0.1 Sec`, `1.0 Sec`)만 콤보박스에 표시.
   - `None` 선택 시 `SNAP: OFF` 자동 전환, `SNAP: OFF` → `SNAP: ON`(버튼/`Backspace`/상단 메뉴) 시 BPM=`Line` / Time=`1.0 Sec` 자동 복원, `SNAP: OFF` 시 콤보=`None` 동기화, 타임베이스 전환 시 비호환 단위 자동 기본값 전환(`SetTimelineSnapEnabled` / `SetTimelineSnapMode` / `OnTimelineGridModeChanged`).
4. **Part A-4 — 순수 3D 파티클 격자 초기 상태 정비 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - 앱 최초 시작 및 신규 `LAYER_FORM` 생성 기본값을 전문 3D 파티클 격자 표준(`FORM_BOX_GRID`, `400×400×200`, `100×100×3`, 순수 흰색 `#FFFFFF` `H/S/V=0/0/100%`, `ptSize=2.0px`, `Core Sharpness=0.5`, Spherical Fields 4슬롯 모두 비활성, `Base Displace`/`React: Fractal`/`React: Sphere`/`React: Jitter`/`Base Jitter`/`Disperse`/`Glow Intensity`/`Shadow Opacity` = `0.0f`)으로 통일(기존 `.avproj`/`.avpreset` 파일 로드 시 저장값 100% 그대로 복원).
5. **Part B-1 — 2단계: 레이어 ID 기반 독립 오토메이션·모듈레이션·표현식 바인딩 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - 레이어 종속 파라미터에 `Layer#<layerId>::<ParamName>` 고유 식별 키와 `targetLayerId`/`targetCompId` 메타데이터를 도입하고, UI에는 레이어 이름 변경에도 실시간 반영되는 `[레이어 이름] 파라미터명`(`FormatScopedParamDisplayName`) 형식으로 표시.
   - `EvaluateTimelineAutomations()`가 레이어 ID별로 독립 평가해 해당 `FormLayer` 필드에 직접 반영하며, `renderCompStack`이 깊이별 재사용 버퍼(`s_EvalLayersByDepth`) 위에서 `EvaluateLayerNonDestructiveBindings()`를 실행해 각 레이어의 모듈레이션 라우트 → 수식 표현식(`fx`)을 비파괴 독립 평가(구버전 `.avproj` 비스코프 키는 첫 번째 레이어/전역으로 자동 폴백).
6. **Part B-2 — 코드 최적화 및 리소스·스레드 안전성 보강 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `AutomatableParamDesc` O(1) 해시 맵 조회(`g_AutomatableParamByNameMap`/`PtrMap`), `ParamExpression::cachedGlobalPtr` 기반 무할당 슬라이더 조회(`GetParamModEval`, `FindParamExpressionByPtr`), `DrawStudioButton`/`DrawStudioKnob`의 `FindRenderedTextEnd` 무할당 렌더링, `ApplyMagneticSnap`/`renderCompStack` 정적 재사용 버퍼로 매 프레임 힙 할당 제거.
   - `DeleteActiveFormLayer()` 및 `DeletePreComp()`에 `CleanupOrphanedBindingsForLayer()`를 통합해 삭제된 레이어/컴프의 오토메이션 클립·모듈레이션 라우트·표현식·비디오 디코더·Pre-Comp 참조가 고아 상태로 남지 않도록 정리.

### AA. 미디어 색정확도 복원, 3D Transform 통일, 비디오 배속/역재생, 파라미터 클램핑 & 고급 모드, 3단계 Form 엔진 완성
1. **Part A-1 — `LAYER_MEDIA` 원본 색정확도 1:1 복원 (`Shaders.h`, `AudioEngine.h`, `main.cpp`):**
   - `LAYER_MEDIA` 및 `LAYER_SOLID` 신규 생성 시 기본 `blendMode = LAYER_BLEND_ALPHA`, `glowWeight = 0.0f`로 설정해 일반 사진·영상이 불필요하게 `Additive` 가산되거나 글로우 버퍼(`colorBuffers[1]`)로 흘러 들어가는 문제 차단.
   - `compositeFragSrc`에 비블러 발광 버퍼(`rawBright`, `GL_TEXTURE3`) 샘플링을 도입해 비발광 픽셀(`pt.a - rb.a`)을 `Chromatic Shift` / `White-Hot Rim` / `3D Translucent Silk` 알파 감쇠 없이 원본 RGB **1:1 무왜곡 패스스루**로 분리 합성하고, 발광 파티클과 광학 블룸은 그 위에 정상 합성.
   - `MediaAssetCache` 이미지/비디오 텍스처 업로드 시 `GL_RGBA8`/`GL_RGB8`, `GL_LINEAR_MIPMAP_LINEAR` + `glGenerateMipmap`(이미지), `GL_LINEAR`, `GL_CLAMP_TO_EDGE`, `GL_UNPACK_ALIGNMENT = 1` 정합 유지.
2. **Part A-2 — 전역 `Scene Transform & Projection` 제거 및 레이어·카메라 중심 표준 3D 구조 통일 (`GuiPanels.h`, `AudioEngine.h`, `main.cpp`):**
   - Inspector Tab 0의 구형 전역 `Scene Transform & Projection` 섹션을 제거하고 `ComputeSceneBaseMatrix()`를 항등 행렬(Identity)로 통일(구버전 `.avproj`에 저장된 전역 오프셋이 있을 경우 로드 시 최상위 레이어 `Layer 3D Transform`으로 안전 이관).
   - 투영 전환(`Persp <-> Ortho`) 슬라이더를 Tab 3 `3D Camera & Depth of Field` 섹션의 `Lens, Projection & Clipping`으로 통합.
3. **Part A-3 — 비디오 클립 임의 길이 조절 잠금 + 배속(Playback Speed) & 역재생(Reverse Playback) (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`):**
   - 타임라인 `findClipEdgeHit()`에서 `CLIP_VIDEO`의 좌/우 리사이즈 핸들을 비활성화해 원본 길이와 배속(`durationSec = origMediaDurationSec / speed`)으로 클립 길이가 정확히 자동 결정되도록 구현(이동·분할·뮤트는 정상 유지).
   - `FormLayer::mediaPlaybackSpeed`(`0.1x ~ 8.0x`), `mediaReverse`, `mediaOrigDurationSec` 및 `PlaylistClip::origMediaDurationSec` 추가(`.avproj` 저장/불러오기 및 Undo/Redo 지원). Inspector `LAYER_MEDIA` 속성과 타임라인 비디오 클립 우클릭 메뉴 양쪽에서 배속 프리셋(`0.25x`/`0.5x`/`1x`/`1.5x`/`2x`/`4x`), 슬라이더, 역재생 토글 제공 및 즉시 클립 길이 동기화(`SyncVideoClipDurationsForLayer`).
   - `UpdateAndGetMediaLayerTexture()`에 역재생 전용 바운디드 GOP 청크 프레임 캐시(최대 64MB / 36프레임)를 구현해 실시간 프리뷰와 오프라인 Export 모두에서 끊김 없고 프레임 정확한 역재생 보장.
4. **Part A-4 — 파라미터 자동 클램핑 & 고급 모드(`Advanced Mode`) + 경고 모달 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - 기본 모드(`u_advanced_mode == false`, `aethervision_settings.ini` 저장)에서 `SliderFloatAuto` 및 모든 슬라이더/드래그/수치 입력에 `ImGuiSliderFlags_AlwaysClamp` + `std::clamp`를 적용해 `Ctrl+클릭` 직접 입력 시 최솟값/최댓값 범위로 자동 보정.
   - 상단 `Settings` 메뉴 및 `Export & Perf` 탭에 `고급 모드 (파라미터 입력 제한 해제)` 토글을 배치하고, `OFF -> ON` 전환 시 한/영 경고 확인 모달(`Advanced Mode Warning`)을 표시하며, 활성 상태에서는 상단 메뉴바에 `[ADV]` 배지 표시(내부 하드웨어 크래시 방지 하한선은 상시 유지).
5. **Part B-1 — 3단계: Animated Sprite (스프라이트 시트 & 비디오 스프라이트) (`AppState.h`, `Shaders.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `PARTICLE_CUSTOM_SPRITE` 및 `PARTICLE_TEXTURED_POLYGON_3D`에 `spriteGridCols`(1~16), `spriteGridRows`(1~16), `spriteAnimFps`(1~60), `spriteTimeMode`(`Loop`/`Play Once`/`Random Still Frame`/`Random Loop Offset`)를 추가하고 `particleProgram`, `particleQuadProgram`, `particleMotionBlurProgram` 3종 셰이더 전체에 파티클별 시트 셀 UV 애니메이션 구현.
   - `Load Sprite / Video...`에서 `.mp4`/`.mov`/`.webm`/`.avi`/`.mkv` 비디오 파일을 직접 로드해 타임라인 시간 동기화 비디오 스프라이트(`UpdateAndGetSpriteVideoTexture`)로 실시간 재생 및 오프라인 Export 지원.
6. **Part B-2 — 3단계: `.OBJ` 표면/모서리 균등 분포 및 `.OBJ` 시퀀스 애니메이션 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `ParseAndSampleObjMesh()`를 `v` + `f`(다각형 팬 삼각화, 음수 인덱스 지원) 파서로 고도화해 `0: Vertices Only`, `1: Edges (길이 가중 균등)`, `2: Surface / Faces (삼각형 면적 CDF + 무게중심 좌표 균등)` 3종 분포 모드와 `u_obj_surface_count`(`1,000 ~ MAX_TOTAL_PARTICLES`) 구현.
   - 번호가 붙은 `.obj` 시퀀스 자동 탐색(`DiscoverObjSequencePaths`), 첫 프레임 기준 통합 정규화 경계(프레임 간 스케일 흔들림 방지), 최대 64프레임 바운디드 RAM 캐시 및 타임라인 동기화 실시간 메쉬 애니메이션(`Load as .OBJ Sequence`, FPS, Loop) 구현.
7. **Part B-3 — 3단계: 다중 광원 Shadowlets 확장 (2x2 Shadow Map Atlas · 최대 4개 3D 조명 동시 그림자) (`AppState.h`, `Shaders.h`, `main.cpp`):**
   - 단일 512x512 Shadow Map을 **2x2 Atlas (`1024x1024`, 사분면당 `512x512` = Light 0..3)**로 확장해 추가 텍스처 유닛 소비 없이(`GL_TEXTURE5` 단일 유지) 활성화된 모든 3D 조명(최대 4개)의 그림자를 `GL_SCISSOR_TEST`로 독립 렌더링(비활성 광원 사분면 완전 스킵).
   - `particleProgram`, `particleQuadProgram`, `particleMotionBlurProgram` 모두에서 `u_light_view_proj[4]`와 `u_shadow_light_mask`를 받아 각 광원 사분면 내부로 엄격히 클램핑된 3x3 PCF Volumetric Shadowlets 감쇠를 동시 평가.

### AB. 0.2초 주기 프레임 끊김(Hitching) 완전 제거, HUD FPS 색상 재정비, 타임라인 Paint 브러시, 레이어별 독립 Optical Glow(40px) & `.OBJ` 고체→가루 하이브리드 렌더링
1. **Part A-1 — 0.2초 주기 프레임 끊김 근본 원인 제거 및 실시간 파이프라인 최적화 (`AppState.h`, `AudioEngine.h`, `main.cpp`):**
   - **비동기 비디오 디코더 워커 스레드:** `VideoStreamDecoderState`에 백그라운드 워커 스레드 + 비차단(`try_lock` + `atomic`) 더블 버퍼를 도입해, 다중 `LAYER_MEDIA` 및 비디오 스프라이트 실시간 프리뷰 시 FFmpeg 파이프 읽기·탐색(Seek)·재시작으로 메인 렌더링 스레드가 블로킹되는 현상 완전 제거(오프라인 Export는 프레임 정확한 동기 디코딩 유지).
   - **4슬롯 GPU FBO 캐시 풀 + 적응형 해상도 히스테리시스:** `ResizeFBO()`를 4슬롯 LRU GPU FBO 캐시 풀(`g_MainFboPool[4]`, `g_BlurFboPool[4]`)로 전환하고 `Adaptive Resolution`에 연속 초과 프레임(8프레임) 및 2.0초 쿨다운/1.8초 복구 히스테리시스를 적용해 `Full ↔ Half ↔ Quarter` 전환 시 `glDeleteTextures`/`glTexImage2D` 재할당 스톨 원천 차단.
   - **Dirty-Flag 기반 오디오 스팬 동기화:** `RenderSingleFrame()`에서 매 프레임 `audioMutex`를 잠그던 무조건 `SyncAudioPlaybackSpans()` 호출을 `SyncAudioPlaybackSpansIfDirty()`로 교체하고 타임라인 변경 시에만 동기화하도록 최적화.
2. **Part A-2 — 성능 HUD FPS 색상 4단계 스펙트럼 재정비 (`GuiPanels.h`):**
   - `DrawPerformanceHudOverlay()`의 FPS/프레임시간 색상을 성능이 좋을수록 파란색, 저하될수록 빨간색이 되도록 4단계 스펙트럼으로 개편: 최적(`<= budget*1.05`: 파랑 `#4DA6FF` / 라이트 블루) → 양호(`<= budget*1.35`: 초록) → 주의(`<= budget*1.85`: 노랑/주황) → 심각(`> budget*1.85`: 빨강), 유휴 절전(`[IDLE]`)은 보조 텍스트 색(`T.textSecondary`)으로 분리.
3. **Part A-3 — 전문 플레이리스트 방식 `Paint [B]` 브러시 도구 완전 재구현 (`AppState.h`, `GuiPanels.h`):**
   - 클립 클릭·선택 시 활성 브러시 템플릿(`g_PaintBrushClipTemplate` / `g_LastFocusedClipId`)을 자동 기억(이력 없을 시 대상 트랙의 마지막 클립 폴백).
   - **좌클릭 + 드래그 연속 페인팅:** Snap 단위(`Alt` 임시 해제)로 시작 배치 후 드래그 거리에 따라 `durationSec` 간격으로 빈틈없이 연속 생성, 반대 방향 드래그 시 끝단 생성 클립 자동 취소, 세로 트랙 이동 추종 및 `Shift` 수평 행 잠금(Row Lock) 지원.
   - **우클릭 + 드래그 연속 삭제(Erase Sweep):** 스쳐 지나가는 모든 클립을 즉시 연속 삭제하며, 드래그 종료 시 단일 Undo 스냅샷 기록 + `SyncAudioPlaybackSpans()` 1회 갱신.
4. **Part B-1 — Optical Glow 레이어별 독립화(기본 반경 40px) 및 Adjustment Layer 전역 적용 (`AppState.h`, `Shaders.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `LayerEffect`의 `FX_GLOW`를 5가지 광학 글로우 엔진(`1: Additive`, `2: Screen`, `3: Dark Shadow Aura`, `4: White-Hot Rim`, `5: 3D Translucent Silk`, 기본 반경 **`40.0f` px**, `Alt+클릭` 리셋 `40.0f` px, Intensity/Threshold/Shadow Opacity/White-Hot/Chromatic Shift/Tint)으로 완전 업그레이드해 각 레이어가 독립적인 Optical Glow를 소유(`FXOG_<i>` `.avproj` 직렬화 + Undo/Redo + 오토메이션/모듈레이션/표현식 완비).
   - 전역 강제 Glow를 비활성화하고, 여러 레이어에 공통 글로우가 필요할 때 상단 `Adjustment Layer`에 `FX_GLOW`를 부착해 하위 스택 전체에 적용하는 표준 컴포지팅 워크플로우로 일원화(Tab 2에 활성 레이어 인라인 빠른 편집 및 `+ Global Adjustment Glow` 원클릭 생성 버튼 제공, 구버전 `.avproj` 전역 Glow 값은 1번 Form 레이어 `FX_GLOW`로 자동 마이그레이션).
5. **Part B-2 — `.OBJ` 저불일치 R2 고밀도 표면 샘플링(최대 300,000) & 고체(Solid)→가루 분해(Disperse) 하이브리드 렌더링 (`AppState.h`, `Shaders.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `.OBJ` Surface 샘플링에 결정론적 2D 저불일치 R2 준난수 시퀀스 기반 무게중심 좌표를 적용하고 `MAX_TOTAL_PARTICLES` 상한을 `300,000`으로 확장해 뭉침·빈틈 없는 초균일 표면 분포 구현.
   - `FORM_OBJ_MODEL`에 `Solid Mesh Base (Pre-Disperse)`(`u_obj_solid_base_enabled`) 및 `OBJ Solid Dissolve Threshold`(`u_obj_solid_dissolve_thresh`) 추가: 면적 가중 스무스 법선 `GL_TRIANGLES` VBO와 `objSolidMeshProgram`을 통해 `Disperse == 0` 영역은 3D 조명·2x2 Shadow Atlas·3슬롯 Layer Map이 적용된 매끈한 고체 3D 모델로 표시(내부 파티클 숨김)하고, `Disperse`나 `Slot B` 그라데이션 맵이 상승하면 3D 노이즈 디졸브와 함께 고밀도 가루 입자로 완벽히 크로스페이드 분해.

### AC. Multiply/Additive Glow 렌더링 버그 수정, 레이어별 2D/3D 스위치, 비디오 원본 길이 한도 내 트림/복원 & Slice 경계 자석 스냅
1. **Part A-1 — `Multiply` 검은색 버그 & `Additive` Optical Glow 과폭발 버그 완전 해결 (`main.cpp`, `Shaders.h`):**
   - 오프스크린 임시 버퍼(`fxPingFBO[0]`, `layerTempFBO`, `matteTempFBO`)에 개별 레이어 또는 매트 소스를 독립 렌더링할 때 항상 `overrideToAlphaBlend = true`(`LAYER_BLEND_ALPHA`)로 정상 렌더링하고, 최종 `destFbo` 합성 단계(3)에서만 `applyLayerBlendMode(L.blendMode)`를 적용하도록 분리.
   - `applyLayerBlendMode(LAYER_BLEND_MULTIPLY)`를 `glBlendFuncSeparatei(0/1, GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE)`로 수정해 빈 배경에서는 투명을 유지하고 하위 레이어 위에서만 배경 알파를 보존하며 정확히 Multiply 합성.
   - `fxGlowExtractFragSrc`에서 `safeA = clamp(sc.a, 0.0, 1.0)` 정규화 및 부드러운 HDR 톤 압축(`rawStraight / (1.0 + rawStraight * 0.25)`)을 적용하고, `fxGlowCompositeFragSrc`에서도 `scA`/`glA`를 `[0.0, 1.0]`으로 클램핑해 `Additive` 모드(및 Adjustment Layer)의 거대 흰 링 폭발 차단.
2. **Part A-2 — 레이어별 `2D / 3D` 스위치 도입 (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`, `main.cpp`):**
   - `FormLayer::is3DLayer` 추가(`.avproj` `Is3D` 직렬화 및 Undo/Redo 지원): `LAYER_FORM` / `LAYER_NULL`은 기본 `true`(3D), 신규 `LAYER_MEDIA` / `LAYER_SOLID` / `LAYER_PRECOMP`는 기본 `false`(2D 화면 정합 고정, 구버전 `.avproj` 호환 기본값 `true`).
   - Scene Layer Stack 각 레이어 행(`LAYER_ADJUSTMENT`·`LAYER_NULL` 제외)에 고정 크기 `3D` / `2D` 토글 버튼 배치.
   - `is3DLayer == false` 레이어는 3D 카메라(`camViewMat`/`camProjMat`/`u_ortho_blend`)·3D 조명·Near/Far 깊이 안개와 깊이 버퍼 클리핑의 영향을 받지 않고 정면 고정 직교 투영(화면 정합 2D 카메라)으로 렌더링하며 2D 위치(`Pos X/Y`), Z회전(`Rot Z`), 스케일(`Scale X/Y`), Opacity, Mask, Track Matte, 이펙트 스택을 완벽히 적용.
3. **Part B-1 — 비디오 클립(`CLIP_VIDEO`) 원본 길이 한도 내 자유 트림 및 복원 (`GuiPanels.h`, `AudioEngine.h`):**
   - `findClipEdgeHit()`에서 `CLIP_VIDEO` 차단을 해제해 좌/우 끝단 `ResizeEW` 호버 및 드래그 트림을 활성화.
   - `GetVideoClipSourceLimits()`로 연결 레이어 배속(`spd`)과 원본 전체 길이(`fullSrcDur`)를 조회해, `Trim Left`는 영상 시작점(`0.0s`, `diff >= -dragOrigOffsetSec / spd`) 이전으로 늘어나지 않도록, `Trim Right`는 남은 원본 끝(`(fullSrcDur - sourceOffsetSec) / spd`)을 초과하지 않도록 정확히 클램핑(줄이기 및 원본 한도 내 복원 자유 허용). `SyncVideoClipDurationsForLayer()`도 배속 변경 시 트림 구간과 오프셋을 한도 내로 안전하게 동기화.
4. **Part B-2 — Slice(`[C]Cut` / `Right-Shift + 드래그`) 클립 시작·끝 경계 자석 스냅 (`GuiPanels.h`):**
   - `g_HasActiveAlignGuide` 초기화 및 `snapWithMagneticGuides`를 Slice 처리보다 앞으로 이동하고, `u_snap_enabled && !io.KeyAlt` 상태에서 Slice 시작점·드래그 중 `sliceSec` 계산 시 모든 클립의 시작점(`startTimeSec`)·끝점(`startTimeSec + durationSec`)·플레이헤드 위치를 임계값(`8.0f / u_timeline_zoom`)으로 우선 자석 스냅 + 수직 정렬 가이드선 표시(근처 경계 없을 시 기존 그리드 `SnapTimelineTime()` 폴백).

### AD. OpenGL 기반 외부 VST3 GUI 종료 후 WGL 컨텍스트 복구 & Optical Glow Mode 4 멀티스케일 광학 확산 복원
1. **외부 VST3 OpenGL GUI 창 종료 후 화면 멈춤·검은 화면 버그 완전 해결 (`AppState.h`, `VstHost.h`, `main.cpp`):**
   - `main()`에서 `glfwMakeContextCurrent(g_Window)` 직후 메인 WGL 핸들(`g_MainWglContext`, `g_MainWglDC`)을 저장하고, `EnsureMainGlContextCurrent(GLFWwindow*)` 헬퍼를 구현(이미 일치 시 포인터 비교 1회로 즉시 리턴하여 오버헤드 0, 이탈 감지 시 `wglMakeCurrent` + `glfwMakeContextCurrent` 재바인딩 및 기본 FBO/Scissor/ColorMask/DepthMask 안전 복구).
   - `RenderSingleFrame()` 진입 직후(`ServicePendingVstGuiCloses()` 직후), `ImGui_ImplOpenGL3_NewFrame()` 직전, `ImGui::Render()` 직전 및 `VstHost.h`의 `OpenVstEditorWindow()` / `CloseVstEditorWindow()` / `ServicePendingVstGuiCloses()` / `UnloadVstSlot()` 전 구간에서 메인 OpenGL 컨텍스트를 즉시 보장.
2. **Per-Layer Optical Glow Mode 4(White-Hot Rim) 3단 멀티스케일 광학 확산 복원 (`Shaders.h`, `main.cpp`):**
   - `fxGaussianBlurFragSrc`에 `u_optical_mode` 유니폼을 추가해 `FX_GLOW` Mode 4(최대 `1.85 * u_radius`) 및 Mode 5(최대 `1.55 * u_radius`) 블러 패스에 **3단 멀티스케일 광학 가중치(Tight Core `0.22r` + Mid Halo `0.55r` + Wide Atmospheric Spread `1.15r`, 최대 44탭)**를 적용(일반 `FX_GAUSSIAN_BLUR` 및 Mode 1~3은 기존 동작 유지).
   - `fxGlowCompositeFragSrc` Mode 4를 정규화 알파(`[0, 1]`) 기준으로 재보정: 저밀도 외곽(`glA 0.02~0.4`)을 살리는 `pow(glA, 0.72)` 기반 넓은 광학 확산(`outerAura` + `midBloom`), `0.20` 이상부터 부드럽게 점화되는 `rimHotHalo`, 소프트 숄더 톤 커브(`rawHalo / (1 + rawHalo * 0.35)`)를 적용해 `Additive`에서도 딱딱한 흰 링 없이 눈부신 White-Hot 코어와 넓은 외곽 빛 퍼짐을 동시 구현.

### AE. VST3 Effect 전용 필터링, Mode 4 초광역 광채 강화, UI 우측 잘림 전수 방지, 공통 ESC 창 닫기 & 공유 패턴 오토메이션 클립 고도화
1. **Part A-1 — VST3 랙 Effect 전용 필터링 (`VstHost.h`):**
   - `Vst3Minimal`에 `PClassInfo2` 구조체 및 `IPluginFactory2` 인터페이스(IID `0007B650-F24B-4C0B-A464-EDB9F00B2ABB` LE/BE 호환) 추가.
   - `LoadVst3PluginToSlot()`에서 `IPluginFactory2::getClassInfo2()`의 `subCategories`를 조회해 `"Instrument"` 또는 `"Generator"`가 포함되고 `"Fx"`가 없는 클래스를 즉시 거부하고 한/영 안내 메시지 출력 후 안전 정리.
   - 추가 방어: `IPluginFactory2` 미제공 또는 `subCategories` 공백 플러그인은 컴포넌트 초기화 직후 메인 오디오 입력 버스 수(`comp->getBusCount(0, 0)`)가 `0`이면 제너레이터로 판별해 동일하게 로드 차단.
2. **Part A-2 — Optical Glow Mode 4(White-Hot Rim) 밝기 및 외곽 빛 퍼짐 대폭 강화 (`Shaders.h`):**
   - `fxGaussianBlurFragSrc` Mode 4의 확산 반경을 `2.45 * u_radius`(최대 52탭), 3단 시그마 `0.24r / 0.68r / 1.55r`, 가중치 `0.36 / 0.34 / 0.30`으로 확장.
   - `fxGlowCompositeFragSrc` Mode 4에서 `softSpread = pow(glA, 0.58)`로 저밀도 외곽 빛 번짐을 대폭 살리고, `outerAura`/`midBloom`/`rimHotHalo` 이득 상향 및 톤 압축 완화(`rawHalo / (1 + rawHalo * 0.16)`)로 `Intensity >= 1.5`에서 눈부시고 넓은 광학 후광 구현.
3. **Part A-3 — 전체 UI 우측 잘림 전수 방지 (`GuiPanels.h`, `main.cpp`):**
   - `BeginInspectorDepthSection()`에서 스크롤바 폭 및 우측 카드 여백(`10px`)을 항상 안전하게 확보하고 `PushItemWidth(max(100, innerW * 0.54f))`를 적용해 라벨·컨트롤 우측 잘림 원천 차단.
   - 라벨이 있는 콤보박스에서 라벨을 밀어내던 불필요한 `SetNextItemWidth(-1.0f)` 10개소 전수 제거, 긴 파일명/레이어명 클리핑+전체 툴팁 헬퍼(`DrawClippedTextWithTooltip`) 및 폭 부족 시 자동 줄바꿈 헬퍼(`SameLineIfFits`) 적용.
4. **Part A-4 — 모든 플로팅 창 공통 `ESC` 닫기 통일 (`GuiPanels.h`, `main.cpp`):**
   - `HandleFloatingWindowEscClose(bool* pOpen)` 공통 헬퍼를 도입(`IsWindowFocused(RootAndChildWindows) && !WantTextInput && !IsPopupOpen && ESC`)해 `Core Filter`, `Dynamics Limiter & Compressor`, `External VST3 Effects Rack`, `Modulation Matrix`, `Expression Editor`, `Crop Media` 전 플로팅 창에 통일 적용.
5. **Part B — 공유 패턴 오토메이션 클립(Linked Pattern · `Make Unique`) & 출력 범위(`Min / Max`) (`AppState.h`, `AudioEngine.h`, `GuiPanels.h`):**
   - `PlaylistClip`에 `autoGroupId`, `autoMinNorm`(기본 `0.0`), `autoMaxNorm`(기본 `1.0`) 추가(`.avproj` `AutoGrp`/`OutMin`/`OutMax` 직렬화 및 Undo/Redo 지원).
   - 오토메이션 클립을 `Ctrl+D` / 우클릭 `Duplicate` / `Paint [B]`로 복제 시 동일 `autoGroupId`를 공유해 포인트 추가·이동·삭제·텐션·커브 모드·직접 입력 수정이 모든 링크 인스턴스에 실시간 동시 반영되며 타이틀에 `[L]` 링크 표식 및 커스텀 범위 `[min-max%]` 표시.
   - 오토메이션 클립 헤더 우클릭 메뉴에 **`Make Unique (독립 클립으로 분리)`**(`MakeAutomationClipUniqueById`)와 **`Output Min / Output Max (0~100%)`**, **`Invert`**(곡선 비파괴 반전), **`Reset 0-100%`** 컨트롤 추가(`Slice` 분할 시에는 좌/우 조각에 각각 독립 `autoGroupId` 자동 부여).

---

## 4. 절대 준수 제약 조건 (Strict Rules)
1. **상용 프로그램 명칭 사용 금지:** UI 텍스트, 툴팁, 주석, 코드 식별자에 특정 상용 DAW나 영상 편집 소프트웨어의 이름이나 약어를 절대 넣지 말 것.
2. **기존 기능 축소 및 삭제 금지:** 다음 기존 기능은 반드시 100% 유지할 것.
   - Core Filter (20Hz–20kHz 4096-FFT Catmull-Rom 스플라인 스펙트럼, 기본 모드 `BYPASS`, 12/24dB, 마우스 드래그/휠 조작)
   - Dynamics Limiter & Compressor (입력/출력/GR 실시간 그래프, 스크롤 속도, Noise Gate)
   - External VST3 Effects Rack (4슬롯, 0~100% Mix, 멀티버스/모노·스테레오·사이드체인 버스, 스테레오 스피커 모니터링 분리·기본값 `OFF`, 네이티브 GUI 창, 슬롯별 실시간 진단 표시)
   - Crop Background (3x3 가이드 격자, 8개 핸들, 비율 잠금, Fill/Contain/Stretch)
   - 글로벌 화면 스포이드 (`GlobalScreenEyedropper`, Per-Monitor V2 DPI 대응 전체 가상 화면 1회 캡처 + 불투명 `WS_EX_TOPMOST | WS_EX_TOOLWINDOW` 오버레이 + 더블 버퍼링 GDI 확대경/RGB/HEX 추출, 활성 중 OpenGL 스왑 일시 중단으로 F11 보더리스 전체화면 Direct Flip 위에서도 100% 선명 표시)
   - 비디오 렌더링 (Windows Native Media Foundation MP4 및 FFmpeg MP4 `yuv420p`/`yuv444p` · 알파 투명 MOV · 알파 투명 WebM, BT.709 색공간 정합, 용량 및 ETA 예측)
   - 프로젝트 저장/불러오기/이전 버전 복원, 종료 시 미저장 변경사항 확인 모달, 드래그 앤 드롭 로드
3. **빌드 안정성:** 헤더 간 `inline` 전역 변수 중복 선언 금지, `ImDrawList::PushClipRect(ImVec2, ImVec2, bool)` 3인자 규격 준수, MSVC UTF-8 문자열 처리 및 CP949 경고 방지를 위한 `/utf-8` 컴파일 옵션과 `#pragma warning(disable: 4819)` 유지.
4. **파일 안전 및 경로 제한:**
   - 현재 프로젝트 폴더(`C:\Users\c\Documents\GitHub\aethervision-studio`, 소스 위치: `AetherVisionStudio\`) 바깥의 파일·폴더는 절대 읽거나 수정하거나 삭제하지 말 것.
   - 사용자의 명시적 승인 없이 파일·폴더 삭제 명령(`del`, `rm`, `rmdir`, `Remove-Item`), 덮어쓰기 초기화(`git reset --hard`, `git clean`)를 실행하지 말 것.
   - `.git` 폴더와 `.gitignore` 파일은 절대 삭제하거나 임의로 변경하지 말 것.