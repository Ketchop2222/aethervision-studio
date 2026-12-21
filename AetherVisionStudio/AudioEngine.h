#pragma once
#pragma warning(disable: 4819)
#include "AppState.h"
#include "VstHost.h"
#include "Shaders.h"

inline std::string g_LastSavedStateSnapshot = "";
inline bool g_ShowExitConfirmModal = false;
inline bool g_ForceCloseConfirmed = false;
inline float g_SaveStatusTimer = 0.0f;
inline std::string g_SaveStatusText = "";
inline std::vector<std::string> g_PendingDroppedFiles;
inline std::mutex g_DropMutex;

struct SimpleBiquadState {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float x1[2][2] = { { 0.0f, 0.0f }, { 0.0f, 0.0f } };
    float x2[2][2] = { { 0.0f, 0.0f }, { 0.0f, 0.0f } };
    float y1[2][2] = { { 0.0f, 0.0f }, { 0.0f, 0.0f } };
    float y2[2][2] = { { 0.0f, 0.0f }, { 0.0f, 0.0f } };
};
inline SimpleBiquadState g_CoreFilter;

inline void ResetCoreFilterState() {
    for (int ch = 0; ch < 2; ++ch) {
        for (int s = 0; s < 2; ++s) {
            g_CoreFilter.x1[ch][s] = g_CoreFilter.x2[ch][s] = 0.0f;
            g_CoreFilter.y1[ch][s] = g_CoreFilter.y2[ch][s] = 0.0f;
        }
    }
}

// ====================================================================================
// --- 락프리 FFT 스펙트럼 링버퍼 & 타임라인 오디오 스팬 스냅샷 (오디오 콜백 분리) ---
// ====================================================================================
struct FftAnalysisRingBuffer {
    static constexpr uint32_t CAPACITY = 32768;
    static constexpr uint32_t MASK = CAPACITY - 1;
    float data[CAPACITY] = { 0.0f };
    std::atomic<uint32_t> writeIdx{ 0 };
    std::atomic<uint32_t> readIdx{ 0 };
    std::atomic<float> sampleRate{ 48000.0f };

    void clear() {
        readIdx.store(writeIdx.load(std::memory_order_acquire), std::memory_order_release);
    }

    void pushBlock(const float* samples, int count, float sr) {
        sampleRate.store(sr, std::memory_order_relaxed);
        uint32_t w = writeIdx.load(std::memory_order_relaxed);
        for (int i = 0; i < count; ++i) {
            data[(w + (uint32_t)i) & MASK] = samples[i];
        }
        writeIdx.store(w + (uint32_t)count, std::memory_order_release);
    }
};
inline FftAnalysisRingBuffer g_FftRing;

struct AudioClipPlaybackSpan {
    ma_uint64 startFrame = 0;
    ma_uint64 durationFrames = 0;
    ma_uint64 sourceOffsetFrames = 0;
    int trackIdx = -1;
    float gain = 1.0f;
    int clipId = -1;
    std::shared_ptr<AudioAssetBuffer> asset;
};
inline std::mutex g_AudioSpanMutex;
inline std::vector<AudioClipPlaybackSpan> g_AudioPlaybackSpans;
inline bool g_HasAnyAudioClipsSnap = false;
inline ma_uint64 g_AudioTimelineEndFrames = 0;

inline std::shared_ptr<AudioAssetBuffer> GetCachedAudioAsset(const std::string& path) {
    if (path.empty()) return nullptr;
    std::lock_guard<std::mutex> lk(g_AudioAssetCacheMutex);
    auto it = g_AudioAssetCache.find(path);
    return (it != g_AudioAssetCache.end()) ? it->second : nullptr;
}

inline std::shared_ptr<AudioAssetBuffer> LoadOrGetAudioAsset(const std::string& path, bool showError = false);

// ====================================================================================
// --- Part 2-2: 타임라인 트랙 그룹화(Group with above track) & 상속 평가 헬퍼 ---
// ====================================================================================
inline void SanitizeTrackGroupFlags() {
    if (g_PlaylistTracks.empty()) return;
    g_PlaylistTracks[0].groupedWithAbove = false;
}

inline int GetTrackGroupParentIdx(int trackIdx) {
    if (trackIdx < 0 || trackIdx >= (int)g_PlaylistTracks.size()) return trackIdx;
    int cur = trackIdx;
    while (cur > 0 && g_PlaylistTracks[cur].groupedWithAbove) {
        cur--;
    }
    return cur;
}

inline bool IsTrackGroupParent(int trackIdx) {
    if (trackIdx < 0 || trackIdx + 1 >= (int)g_PlaylistTracks.size()) return false;
    return g_PlaylistTracks[trackIdx + 1].groupedWithAbove;
}

inline bool IsTrackHiddenByCollapsedGroup(int trackIdx) {
    if (trackIdx <= 0 || trackIdx >= (int)g_PlaylistTracks.size()) return false;
    int cur = trackIdx;
    while (cur > 0 && g_PlaylistTracks[cur].groupedWithAbove) {
        cur--;
        if (g_PlaylistTracks[cur].groupCollapsed) return true;
    }
    return false;
}

inline bool IsTrackEffectivelyDisabled(int trackIdx) {
    if (trackIdx < 0 || trackIdx >= (int)g_PlaylistTracks.size()) return false;
    int cur = trackIdx;
    if (g_PlaylistTracks[cur].disabled) return true;
    while (cur > 0 && g_PlaylistTracks[cur].groupedWithAbove) {
        cur--;
        if (g_PlaylistTracks[cur].disabled) return true;
    }
    return false;
}

inline bool IsTrackEffectivelyMuted(int trackIdx) {
    if (trackIdx < 0 || trackIdx >= (int)g_PlaylistTracks.size()) return false;
    int cur = trackIdx;
    if (g_PlaylistTracks[cur].muted) return true;
    while (cur > 0 && g_PlaylistTracks[cur].groupedWithAbove) {
        cur--;
        if (g_PlaylistTracks[cur].muted) return true;
    }
    return false;
}

// Part A-3: 오디오·비디오·이미지·오토메이션·레이어 등 모든 타임라인 클립 기준 마스터 재생 길이(초) 동적 계산
inline double ComputeMasterTimelineDurationSec() {
    double maxEnd = 0.0;
    for (const auto& c : g_PlaylistClips) {
        if (c.trackIdx >= 0 && c.trackIdx < (int)g_PlaylistTracks.size() && IsTrackEffectivelyDisabled(c.trackIdx)) {
            continue;
        }
        double cEnd = (double)std::max(0.0f, c.startTimeSec) + (double)std::max(0.0f, c.durationSec);
        if (cEnd > maxEnd) maxEnd = cEnd;
    }
    if (maxEnd <= 0.001 && !g_PlaylistClips.empty()) {
        for (const auto& c : g_PlaylistClips) {
            double cEnd = (double)std::max(0.0f, c.startTimeSec) + (double)std::max(0.0f, c.durationSec);
            if (cEnd > maxEnd) maxEnd = cEnd;
        }
    }
    return maxEnd;
}

inline bool HasAnyAudioClipOnTimeline() {
    for (const auto& c : g_PlaylistClips) {
        if (c.clipType == CLIP_AUDIO && !c.mediaPath.empty()) return true;
    }
    return false;
}

inline bool HasRenderableTimelineContent() {
    return ComputeMasterTimelineDurationSec() > 0.05;
}

inline void ResetAllTrackMeters() {
    for (int t = 0; t < MAX_TRACK_METERS; ++t) {
        g_TrackMeters[t].peakL.store(0.0f, std::memory_order_relaxed);
        g_TrackMeters[t].peakR.store(0.0f, std::memory_order_relaxed);
    }
}

struct AudioDeclickState {
    float lastOutL = 0.0f;
    float lastOutR = 0.0f;
    ma_uint64 expectedNextTimelineFrame = UINT64_MAX;
    bool wasAudible = false;
    bool prevMonitorDsp = false;
    bool prevMonitorVst = true;
    float fadeOutStartL = 0.0f;
    float fadeOutStartR = 0.0f;
    int fadeOutRemaining = 0;
    int fadeOutTotal = 0;

    void reset() {
        lastOutL = 0.0f;
        lastOutR = 0.0f;
        expectedNextTimelineFrame = UINT64_MAX;
        wasAudible = false;
        prevMonitorDsp = u_monitor_dsp_audio;
        prevMonitorVst = u_monitor_vst_audio;
        fadeOutStartL = 0.0f;
        fadeOutStartR = 0.0f;
        fadeOutRemaining = 0;
        fadeOutTotal = 0;
    }
};
inline AudioDeclickState g_PlaybackDeclick;

// Part A-1 & A-3 & A-4: 다중 오디오 클립 에셋 동기화 + 전체 클립 마스터 길이 + 루프 구간 스냅샷
inline void SyncAudioPlaybackSpans() {
    double sr = (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed));
    bool anySolo = false;
    for (const auto& tr : g_PlaylistTracks) {
        if (!tr.disabled && tr.solo) { anySolo = true; break; }
    }

    std::vector<AudioClipPlaybackSpan> spans;
    bool hasAudio = false;
    std::string firstAudioPath = "";
    double masterEndSec = ComputeMasterTimelineDurationSec();
    if (masterEndSec > 0.05) {
        mediaDurationSec = (float)masterEndSec;
    }
    ma_uint64 maxEndFrame = (ma_uint64)std::max<long long>(1LL, std::llround(std::max(0.0, masterEndSec) * sr));

    for (const auto& c : g_PlaylistClips) {
        if (c.clipType != CLIP_AUDIO) continue;
        hasAudio = true;
        if (firstAudioPath.empty() && !c.mediaPath.empty()) firstAudioPath = c.mediaPath;

        ma_uint64 startF = (ma_uint64)std::max<long long>(0LL, std::llround((double)c.startTimeSec * sr));
        ma_uint64 durF = (ma_uint64)std::max<long long>(1LL, std::llround((double)c.durationSec * sr));
        ma_uint64 offF = (ma_uint64)std::max<long long>(0LL, std::llround((double)c.sourceOffsetSec * sr));
        if (startF + durF > maxEndFrame) maxEndFrame = startF + durF;

        if (c.muted) continue;
        if (c.trackIdx >= 0 && c.trackIdx < (int)g_PlaylistTracks.size()) {
            const auto& tr = g_PlaylistTracks[c.trackIdx];
            if (IsTrackEffectivelyDisabled(c.trackIdx) || IsTrackEffectivelyMuted(c.trackIdx)) continue;
            if (anySolo && !tr.solo) continue;
        }
        std::shared_ptr<AudioAssetBuffer> asset = LoadOrGetAudioAsset(c.mediaPath, false);
        if (!asset || asset->pcm.empty()) continue;

        AudioClipPlaybackSpan sp;
        sp.startFrame = startF;
        sp.durationFrames = durF;
        sp.sourceOffsetFrames = offF;
        sp.trackIdx = c.trackIdx;
        sp.gain = std::clamp(c.gain, 0.0f, 4.0f);
        sp.clipId = c.id;
        sp.asset = std::move(asset);
        spans.push_back(std::move(sp));
    }

    loadedAudioPath = firstAudioPath;

    // Loop Region 원자적 스냅샷 갱신
    bool loopValid = u_loop_enabled && (u_loop_end_sec > u_loop_start_sec + 0.02f);
    ma_uint64 loopStartF = loopValid ? (ma_uint64)std::max<long long>(0LL, std::llround((double)std::max(0.0f, u_loop_start_sec) * sr)) : 0;
    ma_uint64 loopEndF = loopValid ? (ma_uint64)std::max<long long>((long long)loopStartF + 1LL, std::llround((double)u_loop_end_sec * sr)) : 0;
    g_LoopStartFrameAtomic.store(loopStartF, std::memory_order_relaxed);
    g_LoopEndFrameAtomic.store(loopEndF, std::memory_order_relaxed);
    g_LoopEnabledAtomic.store(loopValid, std::memory_order_release);

    std::lock_guard<std::mutex> lk(g_AudioSpanMutex);
    g_AudioPlaybackSpans.swap(spans);
    g_HasAnyAudioClipsSnap = hasAudio;
    g_AudioTimelineEndFrames = maxEndFrame;
    g_AudioSpansDirty.store(false, std::memory_order_release);
}

inline void SyncAudioPlaybackSpansIfDirty() {
    if (g_AudioSpansDirty.load(std::memory_order_acquire)) {
        SyncAudioPlaybackSpans();
    }
}

// Part A-1: 다중 오디오 클립 실시간 합산(Mixing) 엔진 (실시간 재생 콜백 & 오프라인 영상 내보내기 공용)
inline bool MixTimelineAudioChunk(
    ma_uint64 startTimelineFrame,
    int numFrames,
    int outSampleRate,
    const std::vector<AudioClipPlaybackSpan>& spans,
    float* outStereo,
    float* outTrackPeakL,
    float* outTrackPeakR,
    int declickFrames = 192)
{
    if (!outStereo || numFrames <= 0) return false;
    std::memset(outStereo, 0, sizeof(float) * (size_t)numFrames * 2);
    if (spans.empty()) return false;

    const double outSr = (double)std::max(1, outSampleRate);
    const ma_uint64 chunkEnd = startTimelineFrame + (ma_uint64)numFrames;
    bool anyAudible = false;

    for (const auto& sp : spans) {
        if (!sp.asset || sp.asset->pcm.empty() || sp.durationFrames == 0 || sp.gain <= 0.0001f) continue;
        const ma_uint64 spEnd = sp.startFrame + sp.durationFrames;
        if (spEnd <= startTimelineFrame || sp.startFrame >= chunkEnd) continue;

        const auto& asset = *sp.asset;
        const size_t srcCh = (size_t)std::max(1, asset.channels);
        const size_t srcTotal = asset.pcm.size() / srcCh;
        if (srcTotal == 0) continue;

        const double rateRatio = (double)std::max(1, asset.sampleRate) / outSr;
        const bool sameRate = (asset.sampleRate == outSampleRate);
        const ma_uint64 ovStart = std::max(startTimelineFrame, sp.startFrame);
        const ma_uint64 ovEnd = std::min(chunkEnd, spEnd);
        const int iStart = (int)(ovStart - startTimelineFrame);
        const int iEnd = (int)(ovEnd - startTimelineFrame);
        const float clipGain = sp.gain;
        const ma_uint64 fadeLen = (ma_uint64)std::max(1, std::min<int>(declickFrames, (int)std::min<ma_uint64>(sp.durationFrames / 2, 256)));

        float tPeakL = (outTrackPeakL && sp.trackIdx >= 0 && sp.trackIdx < MAX_TRACK_METERS) ? outTrackPeakL[sp.trackIdx] : 0.0f;
        float tPeakR = (outTrackPeakR && sp.trackIdx >= 0 && sp.trackIdx < MAX_TRACK_METERS) ? outTrackPeakR[sp.trackIdx] : 0.0f;

        for (int i = iStart; i < iEnd; ++i) {
            const ma_uint64 tlFrame = startTimelineFrame + (ma_uint64)i;
            const ma_uint64 localInClip = tlFrame - sp.startFrame;
            const ma_uint64 srcDevFrame = localInClip + sp.sourceOffsetFrames;

            float sL = 0.0f, sR = 0.0f;
            if (sameRate) {
                if (srcDevFrame < (ma_uint64)srcTotal) {
                    size_t idx = (size_t)srcDevFrame * srcCh;
                    sL = asset.pcm[idx];
                    sR = (srcCh > 1) ? asset.pcm[idx + 1] : sL;
                }
                else {
                    continue;
                }
            }
            else {
                double fSrc = (double)srcDevFrame * rateRatio;
                size_t i0 = (size_t)std::floor(fSrc);
                if (i0 >= srcTotal) continue;
                size_t i1 = std::min(i0 + 1, srcTotal - 1);
                float frac = (float)(fSrc - (double)i0);
                float l0 = asset.pcm[i0 * srcCh];
                float r0 = (srcCh > 1) ? asset.pcm[i0 * srcCh + 1] : l0;
                float l1 = asset.pcm[i1 * srcCh];
                float r1 = (srcCh > 1) ? asset.pcm[i1 * srcCh + 1] : l1;
                sL = l0 + (l1 - l0) * frac;
                sR = r0 + (r1 - r0) * frac;
            }

            float env = clipGain;
            if (localInClip < fadeLen) {
                env *= (float)(localInClip + 1) / (float)fadeLen;
            }
            ma_uint64 rem = sp.durationFrames - localInClip;
            if (rem <= fadeLen) {
                env *= (float)(rem > 0 ? rem - 1 : 0) / (float)fadeLen;
            }
            sL *= env;
            sR *= env;

            outStereo[i * 2 + 0] += sL;
            outStereo[i * 2 + 1] += sR;
            anyAudible = true;

            float aL = std::abs(sL);
            float aR = std::abs(sR);
            if (aL > tPeakL) tPeakL = aL;
            if (aR > tPeakR) tPeakR = aR;
        }

        if (outTrackPeakL && outTrackPeakR && sp.trackIdx >= 0 && sp.trackIdx < MAX_TRACK_METERS) {
            outTrackPeakL[sp.trackIdx] = tPeakL;
            outTrackPeakR[sp.trackIdx] = tPeakR;
        }
    }
    return anyAudible;
}

// ====================================================================================
// --- 오토메이션 파라미터 레지스트리 & 연속 텐션(Rational Tension) 곡선 보간 엔진 ---
// ====================================================================================
#ifndef AETHER_AUTOMATION_ENGINE_DEFINED
#define AETHER_AUTOMATION_ENGINE_DEFINED

struct AutomatableParamDesc {
    std::string name;
    float* ptr;
    float minVal;
    float maxVal;
    float defaultVal;
    std::string unitFmt;
    bool isLayerScoped = false;
};

inline std::vector<AutomatableParamDesc> g_AutomatableParams;
inline std::unordered_map<std::string, size_t> g_AutomatableParamByNameMap;
inline std::unordered_map<float*, size_t> g_AutomatableParamByPtrMap;

inline bool InferIsLayerScopedParamPtr(float* ptr) {
    if (!ptr) return false;
    return (ptr == &u_layer_anchor_x || ptr == &u_layer_anchor_y || ptr == &u_layer_anchor_z ||
            ptr == &u_layer_pos_x || ptr == &u_layer_pos_y || ptr == &u_layer_pos_z ||
            ptr == &u_layer_rot_x || ptr == &u_layer_rot_y || ptr == &u_layer_rot_z ||
            ptr == &u_layer_scale || ptr == &u_layer_scale_x || ptr == &u_layer_scale_y || ptr == &u_layer_scale_z ||
            ptr == &u_layer_opacity || ptr == &u_layer_glow_weight ||
            ptr == &u_solid_w || ptr == &u_solid_h ||
            ptr == &u_adj_brightness || ptr == &u_adj_contrast || ptr == &u_adj_hue_shift ||
            ptr == &u_adj_saturation || ptr == &u_adj_exposure || ptr == &u_adj_glow_boost ||
            ptr == &u_mask_feather || ptr == &u_mask_expansion || ptr == &u_mask_opacity ||
            ptr == &u_mask_pos_x || ptr == &u_mask_pos_y || ptr == &u_mask_scale_x || ptr == &u_mask_scale_y || ptr == &u_mask_rotation ||
            ptr == &u_fx_cc_exposure || ptr == &u_fx_cc_brightness || ptr == &u_fx_cc_contrast || ptr == &u_fx_cc_saturation || ptr == &u_fx_cc_hue ||
            ptr == &u_fx_blur_radius || ptr == &u_fx_dirblur_amount || ptr == &u_fx_dirblur_angle ||
            ptr == &u_fx_glow_threshold || ptr == &u_fx_glow_radius || ptr == &u_fx_glow_intensity ||
            ptr == &u_fx_glow_shadow_op || ptr == &u_fx_glow_white_hot || ptr == &u_fx_glow_chroma ||
            ptr == &u_fx_chroma_amount || ptr == &u_fx_turb_amount || ptr == &u_fx_turb_evolution ||
            ptr == &u_fx_glitch_amount || ptr == &u_fx_dmap_h || ptr == &u_fx_dmap_v ||
            ptr == &u_form_size_x || ptr == &u_form_size_y || ptr == &u_form_size_z ||
            ptr == &u_form_sphere_radius || ptr == &u_form_sphere_hollow || ptr == &u_form_strings_density ||
            ptr == &u_string_taper_size || ptr == &u_string_taper_opacity || ptr == &u_string_taper_curve ||
            ptr == &u_obj_scale || ptr == &u_obj_sequence_fps || ptr == &u_obj_solid_dissolve_thresh || ptr == &u_sprite_anim_fps ||
            ptr == &u_pt_size || ptr == &u_core_ratio || ptr == &u_particle_feather ||
            ptr == &u_particle_size_random || ptr == &u_particle_opacity_random || ptr == &u_particle_rotation || ptr == &u_particle_rot_random ||
            ptr == &u_pt_rot_x || ptr == &u_pt_rot_y || ptr == &u_pt_rot_z ||
            ptr == &u_pt_rot_random_x || ptr == &u_pt_rot_random_y || ptr == &u_pt_rot_random_z ||
            ptr == &u_pt_rot_speed_x || ptr == &u_pt_rot_speed_y || ptr == &u_pt_rot_speed_z ||
            ptr == &u_qmap_color_strength ||
            ptr == &u_lmap_color_strength || ptr == &u_lmap_opacity_strength || ptr == &u_lmap_size_strength ||
            ptr == &u_lmap_disp_x || ptr == &u_lmap_disp_y || ptr == &u_lmap_disp_z ||
            ptr == &u_lmap_fractal_strength || ptr == &u_disperse_lmap_strength ||
            ptr == &u_lmap_rot_strength || ptr == &u_lmap_twist_strength || ptr == &u_lmap_audio_strength ||
            ptr == &u_lmap_uv_scale || ptr == &u_lmap_uv_offset_x || ptr == &u_lmap_uv_offset_y || ptr == &u_lmap_freeze_time ||
            ptr == &u_lmap_slots[1].uvScale || ptr == &u_lmap_slots[1].uvOffsetX || ptr == &u_lmap_slots[1].uvOffsetY || ptr == &u_lmap_slots[1].freezeTime ||
            ptr == &u_lmap_slots[2].uvScale || ptr == &u_lmap_slots[2].uvOffsetX || ptr == &u_lmap_slots[2].uvOffsetY || ptr == &u_lmap_slots[2].freezeTime ||
            ptr == &u_media_playback_speed || ptr == &u_media_time_offset ||
            ptr == &u_flow_speed || ptr == &u_flow_x || ptr == &u_flow_y || ptr == &u_flow_z ||
            ptr == &u_fractal_loop_seconds || ptr == &u_fractal_affect_size || ptr == &u_fractal_affect_opacity ||
            ptr == &u_motion_blur_shutter || ptr == &u_noise_scale || ptr == &u_frac_displace || ptr == &u_react_frac ||
            ptr == &u_base_jitter || ptr == &u_react_jitter || ptr == &u_disperse_amount || ptr == &u_twist_amount ||
            ptr == &u_wind_x || ptr == &u_wind_y || ptr == &u_wind_z || ptr == &u_fluid_strength || ptr == &u_fluid_swirl ||
            ptr == &u_sph_radius || ptr == &u_sph_feather || ptr == &u_react_sph ||
            ptr == &u_pt_hue || ptr == &u_pt_sat || ptr == &u_pt_val || ptr == &u_pt_alpha);
}

inline void ParseScopedParamKey(const std::string& key, int& outLayerId, std::string& outBaseName) {
    outLayerId = -1;
    if (key.rfind("Layer#", 0) == 0) {
        size_t sep = key.find("::", 6);
        if (sep != std::string::npos && sep > 6) {
            int parsedId = std::atoi(key.substr(6, sep - 6).c_str());
            if (parsedId > 0) {
                outLayerId = parsedId;
                outBaseName = key.substr(sep + 2);
                if (outBaseName == "Visualizer Gamma") outBaseName = "Master Gamma";
                return;
            }
        }
    }
    outBaseName = (key == "Visualizer Gamma") ? std::string("Master Gamma") : key;
}

inline void RegisterAutomatableParam(const std::string& name, float* ptr, float minVal, float maxVal, float defaultVal, const char* unitFmt = "%.2f") {
    bool scoped = InferIsLayerScopedParamPtr(ptr);
    auto itPtr = g_AutomatableParamByPtrMap.find(ptr);
    if (itPtr != g_AutomatableParamByPtrMap.end() && itPtr->second < g_AutomatableParams.size()) {
        AutomatableParamDesc& p = g_AutomatableParams[itPtr->second];
        if (!name.empty() && p.name != name) {
            g_AutomatableParamByNameMap[name] = itPtr->second;
            p.name = name;
        }
        p.minVal = minVal;
        p.maxVal = maxVal;
        p.defaultVal = defaultVal;
        if (unitFmt) p.unitFmt = unitFmt;
        p.isLayerScoped = scoped;
        return;
    }
    if (name.empty()) return;
    size_t newIdx = g_AutomatableParams.size();
    g_AutomatableParams.push_back({ name, ptr, minVal, maxVal, defaultVal, unitFmt ? unitFmt : "%.2f", scoped });
    g_AutomatableParamByNameMap[name] = newIdx;
    if (ptr) g_AutomatableParamByPtrMap[ptr] = newIdx;
}

inline AutomatableParamDesc* FindAutomatableParamByName(const std::string& name) {
    int parsedLayerId = -1;
    std::string baseName;
    ParseScopedParamKey(name, parsedLayerId, baseName);
    auto it = g_AutomatableParamByNameMap.find(baseName);
    if (it != g_AutomatableParamByNameMap.end() && it->second < g_AutomatableParams.size()) {
        return &g_AutomatableParams[it->second];
    }
    static const std::unordered_map<std::string, std::string> kAliasMap = {
        { "FX CC Exposure", "FX Exposure" },
        { "FX CC Brightness", "FX Brightness" },
        { "FX CC Contrast", "FX Contrast" },
        { "FX CC Saturation", "FX Saturation" },
        { "FX CC Hue", "FX Hue Shift" },
        { "FX DirBlur Amount", "FX Motion/Zoom Blur" },
        { "FX DirBlur Angle", "FX Blur Angle" },
        { "FX Chroma Amount", "FX Chromatic Aberration" },
        { "FX Turb Amount", "FX Turbulent Amount" },
        { "FX Turb Evolution", "FX Turbulent Evolution" },
        { "FX DMap Horiz", "FX DispMap Horiz" },
        { "FX DMap Vert", "FX DispMap Vert" }
    };
    auto ait = kAliasMap.find(baseName);
    if (ait != kAliasMap.end()) {
        auto it2 = g_AutomatableParamByNameMap.find(ait->second);
        if (it2 != g_AutomatableParamByNameMap.end() && it2->second < g_AutomatableParams.size()) {
            return &g_AutomatableParams[it2->second];
        }
    }
    return nullptr;
}

inline AutomatableParamDesc* FindAutomatableParamByPtr(float* ptr) {
    if (!ptr) return nullptr;
    auto it = g_AutomatableParamByPtrMap.find(ptr);
    if (it != g_AutomatableParamByPtrMap.end() && it->second < g_AutomatableParams.size()) {
        return &g_AutomatableParams[it->second];
    }
    return nullptr;
}

inline int GetActiveLayerIdSafe() {
    if (g_FormLayers.empty()) return -1;
    int idx = std::clamp(active_form_layer_idx, 0, (int)g_FormLayers.size() - 1);
    return g_FormLayers[idx].layerId;
}

inline int GetActiveCompIdSafe() {
    if (g_Compositions.empty()) return 1;
    int idx = std::clamp(g_ActiveCompIdx, 0, (int)g_Compositions.size() - 1);
    return g_Compositions[idx].compId;
}

inline std::string MakeScopedParamKey(const std::string& paramNameOrKey, int layerId) {
    int existingId = -1;
    std::string baseName;
    ParseScopedParamKey(paramNameOrKey, existingId, baseName);
    if (existingId > 0) return paramNameOrKey;
    const AutomatableParamDesc* desc = FindAutomatableParamByName(baseName);
    if (desc && desc->isLayerScoped && layerId > 0) {
        return "Layer#" + std::to_string(layerId) + "::" + desc->name;
    }
    return desc ? desc->name : baseName;
}

inline std::string ResolveScopedParamKeyForActiveLayer(float* ptr, const char* fallbackBaseName) {
    if (const AutomatableParamDesc* desc = FindAutomatableParamByPtr(ptr)) {
        if (desc->isLayerScoped) {
            int lid = GetActiveLayerIdSafe();
            if (lid > 0) return "Layer#" + std::to_string(lid) + "::" + desc->name;
        }
        return desc->name;
    }
    if (fallbackBaseName && fallbackBaseName[0] != '\0') {
        return MakeScopedParamKey(fallbackBaseName, GetActiveLayerIdSafe());
    }
    return "";
}

inline std::string FindLayerDisplayNameById(int layerId) {
    if (layerId <= 0) return "";
    for (const auto& L : g_FormLayers) {
        if (L.layerId == layerId) return L.name;
    }
    for (const auto& comp : g_Compositions) {
        for (const auto& L : comp.layers) {
            if (L.layerId == layerId) return L.name;
        }
    }
    return "Layer #" + std::to_string(layerId);
}

inline std::string FormatScopedParamDisplayName(const std::string& scopedKey) {
    int layerId = -1;
    std::string baseName;
    ParseScopedParamKey(scopedKey, layerId, baseName);
    if (layerId > 0) {
        return "[" + FindLayerDisplayNameById(layerId) + "] " + baseName;
    }
    return baseName;
}

inline FormLayer* FindSceneLayerPtrByIdAcrossComps(int layerId, bool* outIsActiveLayer = nullptr) {
    if (outIsActiveLayer) *outIsActiveLayer = false;
    if (layerId <= 0) return nullptr;
    for (int i = 0; i < (int)g_FormLayers.size(); ++i) {
        if (g_FormLayers[i].layerId == layerId) {
            if (outIsActiveLayer) *outIsActiveLayer = (i == active_form_layer_idx);
            return &g_FormLayers[i];
        }
    }
    for (auto& comp : g_Compositions) {
        for (auto& L : comp.layers) {
            if (L.layerId == layerId) return &L;
        }
    }
    return nullptr;
}

inline float* ResolveLayerEffectFieldPtr(FormLayer& L, int fxType, float LayerEffect::*memberPtr) {
    if (L.effects.empty()) return nullptr;
    if (L.selectedEffectIdx >= 0 && L.selectedEffectIdx < (int)L.effects.size() && L.effects[L.selectedEffectIdx].type == fxType) {
        return &(L.effects[L.selectedEffectIdx].*memberPtr);
    }
    for (auto& fx : L.effects) {
        if (fx.enabled && fx.type == fxType) return &(fx.*memberPtr);
    }
    for (auto& fx : L.effects) {
        if (fx.type == fxType) return &(fx.*memberPtr);
    }
    return nullptr;
}

inline float* ResolveLayerFieldPtr(FormLayer& L, const std::string& baseName) {
    if (baseName == "Layer Anchor X") return &L.anchorX;
    if (baseName == "Layer Anchor Y") return &L.anchorY;
    if (baseName == "Layer Anchor Z") return &L.anchorZ;
    if (baseName == "Layer Pos X") return &L.layerPosX;
    if (baseName == "Layer Pos Y") return &L.layerPosY;
    if (baseName == "Layer Pos Z") return &L.layerPosZ;
    if (baseName == "Layer Rot X") return &L.layerRotX;
    if (baseName == "Layer Rot Y") return &L.layerRotY;
    if (baseName == "Layer Rot Z") return &L.layerRotZ;
    if (baseName == "Layer Scale") return &L.layerScale;
    if (baseName == "Layer Scale X") return &L.layerScaleX;
    if (baseName == "Layer Scale Y") return &L.layerScaleY;
    if (baseName == "Layer Scale Z") return &L.layerScaleZ;
    if (baseName == "Layer Opacity") return &L.layerOpacity;
    if (baseName == "Layer Glow Weight") return &L.glowWeight;
    if (baseName == "Solid Width") return &L.solidWidth;
    if (baseName == "Solid Height") return &L.solidHeight;
    if (baseName == "Adj Brightness") return &L.adjBrightness;
    if (baseName == "Adj Contrast") return &L.adjContrast;
    if (baseName == "Adj Hue Shift") return &L.adjHueShift;
    if (baseName == "Adj Saturation") return &L.adjSaturation;
    if (baseName == "Adj Exposure") return &L.adjExposure;
    if (baseName == "Adj Glow Boost") return &L.adjGlowBoost;
    if (baseName == "Mask Feather") return &L.maskFeather;
    if (baseName == "Mask Expansion") return &L.maskExpansion;
    if (baseName == "Mask Opacity") return &L.maskOpacity;
    if (baseName == "Mask Pos X") return &L.maskPosX;
    if (baseName == "Mask Pos Y") return &L.maskPosY;
    if (baseName == "Mask Scale X") return &L.maskScaleX;
    if (baseName == "Mask Scale Y") return &L.maskScaleY;
    if (baseName == "Mask Rotation") return &L.maskRotation;
    if (baseName == "Media Playback Speed") return &L.mediaPlaybackSpeed;
    if (baseName == "Media Time Offset") return &L.mediaTimeOffset;
    if (baseName == "FX Exposure" || baseName == "FX CC Exposure") return ResolveLayerEffectFieldPtr(L, FX_COLOR_CORRECTION, &LayerEffect::ccExposure);
    if (baseName == "FX Brightness" || baseName == "FX CC Brightness") return ResolveLayerEffectFieldPtr(L, FX_COLOR_CORRECTION, &LayerEffect::ccBrightness);
    if (baseName == "FX Contrast" || baseName == "FX CC Contrast") return ResolveLayerEffectFieldPtr(L, FX_COLOR_CORRECTION, &LayerEffect::ccContrast);
    if (baseName == "FX Saturation" || baseName == "FX CC Saturation") return ResolveLayerEffectFieldPtr(L, FX_COLOR_CORRECTION, &LayerEffect::ccSaturation);
    if (baseName == "FX Hue Shift" || baseName == "FX CC Hue") return ResolveLayerEffectFieldPtr(L, FX_COLOR_CORRECTION, &LayerEffect::ccHueShift);
    if (baseName == "FX Blur Radius") return ResolveLayerEffectFieldPtr(L, FX_GAUSSIAN_BLUR, &LayerEffect::blurRadius);
    if (baseName == "FX Motion/Zoom Blur" || baseName == "FX DirBlur Amount") return ResolveLayerEffectFieldPtr(L, FX_DIR_RADIAL_BLUR, &LayerEffect::dirBlurAmount);
    if (baseName == "FX Blur Angle" || baseName == "FX DirBlur Angle") return ResolveLayerEffectFieldPtr(L, FX_DIR_RADIAL_BLUR, &LayerEffect::dirBlurAngle);
    if (baseName == "FX Glow Threshold") return ResolveLayerEffectFieldPtr(L, FX_GLOW, &LayerEffect::glowThreshold);
    if (baseName == "FX Glow Radius") return ResolveLayerEffectFieldPtr(L, FX_GLOW, &LayerEffect::glowRadius);
    if (baseName == "FX Glow Intensity") return ResolveLayerEffectFieldPtr(L, FX_GLOW, &LayerEffect::glowIntensity);
    if (baseName == "FX Glow Shadow Opacity") return ResolveLayerEffectFieldPtr(L, FX_GLOW, &LayerEffect::glowShadowOpacity);
    if (baseName == "FX Glow White-Hot") return ResolveLayerEffectFieldPtr(L, FX_GLOW, &LayerEffect::glowWhiteHotMix);
    if (baseName == "FX Glow Chromatic Shift") return ResolveLayerEffectFieldPtr(L, FX_GLOW, &LayerEffect::glowChromaShift);
    if (baseName == "FX Chromatic Aberration" || baseName == "FX Chroma Amount") return ResolveLayerEffectFieldPtr(L, FX_CHROMATIC_ABERRATION, &LayerEffect::chromaAmount);
    if (baseName == "FX Turbulent Amount" || baseName == "FX Turb Amount") return ResolveLayerEffectFieldPtr(L, FX_TURBULENT_DISPLACE, &LayerEffect::turbAmount);
    if (baseName == "FX Turbulent Evolution" || baseName == "FX Turb Evolution") return ResolveLayerEffectFieldPtr(L, FX_TURBULENT_DISPLACE, &LayerEffect::turbEvolution);
    if (baseName == "FX Glitch Amount") return ResolveLayerEffectFieldPtr(L, FX_TURBULENT_DISPLACE, &LayerEffect::glitchAmount);
    if (baseName == "FX DispMap Horiz" || baseName == "FX DMap Horiz") return ResolveLayerEffectFieldPtr(L, FX_DISPLACEMENT_MAP, &LayerEffect::dmapMaxH);
    if (baseName == "FX DispMap Vert" || baseName == "FX DMap Vert") return ResolveLayerEffectFieldPtr(L, FX_DISPLACEMENT_MAP, &LayerEffect::dmapMaxV);
    if (baseName == "Form Size X") return &L.formSizeX;
    if (baseName == "Form Size Y") return &L.formSizeY;
    if (baseName == "Form Size Z") return &L.formSizeZ;
    if (baseName == "Form Sphere Radius") return &L.formSphereRadius;
    if (baseName == "Sphere Hollow") return &L.formSphereHollow;
    if (baseName == "Strings Density") return &L.formStringsDensity;
    if (baseName == "String Taper Size") return &L.stringTaperSize;
    if (baseName == "String Taper Opacity") return &L.stringTaperOpacity;
    if (baseName == "String Taper Curve") return &L.stringTaperCurve;
    if (baseName == "OBJ Model Scale") return &L.objScale;
    if (baseName == "OBJ Sequence FPS") return &L.objSequenceFps;
    if (baseName == "OBJ Solid Dissolve Threshold") return &L.objSolidDissolveThresh;
    if (baseName == "Sprite Anim FPS") return &L.spriteAnimFps;
    if (baseName == "Particle Size") return &L.ptSize;
    if (baseName == "Core Sharpness") return &L.coreRatio;
    if (baseName == "Particle Feather") return &L.particleFeather;
    if (baseName == "Size Random") return &L.particleSizeRandom;
    if (baseName == "Opacity Random") return &L.particleOpacityRandom;
    if (baseName == "Particle Rotation") return &L.particleRotation;
    if (baseName == "Rotation Random") return &L.particleRotRandom;
    if (baseName == "3D Rot X") return &L.ptRotX;
    if (baseName == "3D Rot Y") return &L.ptRotY;
    if (baseName == "3D Rot Z") return &L.ptRotZ;
    if (baseName == "3D Rot Rand X") return &L.ptRotRandomX;
    if (baseName == "3D Rot Rand Y") return &L.ptRotRandomY;
    if (baseName == "3D Rot Rand Z") return &L.ptRotRandomZ;
    if (baseName == "3D Rot Speed X") return &L.ptRotSpeedX;
    if (baseName == "3D Rot Speed Y") return &L.ptRotSpeedY;
    if (baseName == "3D Rot Speed Z") return &L.ptRotSpeedZ;
    if (baseName == "Color Hue (H)") return &L.ptHue;
    if (baseName == "Color Saturation (S)") return &L.ptSat;
    if (baseName == "Color Brightness (V)") return &L.ptVal;
    if (baseName == "Color Alpha (A)") return &L.ptAlpha;
    if (baseName == "Quick Map Color Mix") return &L.quickMap.colorStrength;
    if (baseName == "Map Color Strength") return &L.lmapColorStrength;
    if (baseName == "Map Opacity Strength") return &L.lmapOpacityStrength;
    if (baseName == "Map Size Strength") return &L.lmapSizeStrength;
    if (baseName == "Map Displace X") return &L.lmapDispX;
    if (baseName == "Map Displace Y") return &L.lmapDispY;
    if (baseName == "Map Displace Z") return &L.lmapDispZ;
    if (baseName == "Map Fractal Strength") return &L.lmapFractalStrength;
    if (baseName == "Disperse Layer Map") return &L.disperseLmapStrength;
    if (baseName == "Map Rotation Strength") return &L.lmapRotStrength;
    if (baseName == "Map Twist Strength") return &L.lmapTwistStrength;
    if (baseName == "Map Audio Strength") return &L.lmapAudioStrength;
    if (baseName == "Layer Map UV Scale") return &L.lmapSlots[0].uvScale;
    if (baseName == "Layer Map UV Offset X") return &L.lmapSlots[0].uvOffsetX;
    if (baseName == "Layer Map UV Offset Y") return &L.lmapSlots[0].uvOffsetY;
    if (baseName == "Map Freeze Time") return &L.lmapSlots[0].freezeTime;
    if (baseName == "Map B UV Scale") return &L.lmapSlots[1].uvScale;
    if (baseName == "Map B UV Offset X") return &L.lmapSlots[1].uvOffsetX;
    if (baseName == "Map B UV Offset Y") return &L.lmapSlots[1].uvOffsetY;
    if (baseName == "Map B Freeze Time") return &L.lmapSlots[1].freezeTime;
    if (baseName == "Map C UV Scale") return &L.lmapSlots[2].uvScale;
    if (baseName == "Map C UV Offset X") return &L.lmapSlots[2].uvOffsetX;
    if (baseName == "Map C UV Offset Y") return &L.lmapSlots[2].uvOffsetY;
    if (baseName == "Map C Freeze Time") return &L.lmapSlots[2].freezeTime;
    if (baseName == "Fractal Flow") return &L.flowSpeed;
    if (baseName == "Flow Dir X") return &L.flowX;
    if (baseName == "Flow Dir Y") return &L.flowY;
    if (baseName == "Flow Dir Z") return &L.flowZ;
    if (baseName == "Fractal Loop Seconds") return &L.fractalLoopSeconds;
    if (baseName == "Fractal Affect Size") return &L.fractalAffectSize;
    if (baseName == "Fractal Affect Opacity") return &L.fractalAffectOpacity;
    if (baseName == "Motion Blur Shutter") return &L.motionBlurShutter;
    if (baseName == "Noise Scale") return &L.noiseScale;
    if (baseName == "Base Displace") return &L.fracDisplace;
    if (baseName == "React: Fractal") return &L.reactFrac;
    if (baseName == "Base Jitter (Static)") return &L.baseJitter;
    if (baseName == "React: Jitter (Audio)") return &L.reactJitter;
    if (baseName == "Disperse Amount") return &L.disperseAmount;
    if (baseName == "Twist Amount") return &L.twistAmount;
    if (baseName == "Wind X") return &L.windX;
    if (baseName == "Wind Y") return &L.windY;
    if (baseName == "Wind Z") return &L.windZ;
    if (baseName == "Fluid Strength") return &L.fluidStrength;
    if (baseName == "Fluid Swirl") return &L.fluidSwirl;
    if (baseName == "Sphere Radius") return &L.sphericalFields[0].radius;
    if (baseName == "Sphere Feather") return &L.sphericalFields[0].feather;
    if (baseName == "React: Sphere") return &L.reactSph;
    return nullptr;
}

inline void CleanupOrphanedBindingsForLayer(int deletedLayerId) {
    if (deletedLayerId <= 0) return;
    g_PlaylistClips.erase(
        std::remove_if(g_PlaylistClips.begin(), g_PlaylistClips.end(),
            [&](const PlaylistClip& c) {
                if (c.clipType != CLIP_AUTOMATION) return false;
                if (c.linkedLayerId == deletedLayerId) return true;
                int lid = -1; std::string bn;
                ParseScopedParamKey(c.targetParamName, lid, bn);
                return (lid == deletedLayerId);
            }),
        g_PlaylistClips.end());
    g_ModulationRoutes.erase(
        std::remove_if(g_ModulationRoutes.begin(), g_ModulationRoutes.end(),
            [&](const ModulationRoute& r) {
                if (r.targetLayerId == deletedLayerId) return true;
                int lid = -1; std::string bn;
                ParseScopedParamKey(r.targetParamId, lid, bn);
                return (lid == deletedLayerId);
            }),
        g_ModulationRoutes.end());
    g_ParamExpressions.erase(
        std::remove_if(g_ParamExpressions.begin(), g_ParamExpressions.end(),
            [&](const ParamExpression& e) {
                if (e.targetLayerId == deletedLayerId) return true;
                int lid = -1; std::string bn;
                ParseScopedParamKey(e.paramName, lid, bn);
                return (lid == deletedLayerId);
            }),
        g_ParamExpressions.end());
    int actLid = -1; std::string actBn;
    ParseScopedParamKey(g_ActiveExprParamName, actLid, actBn);
    if (actLid == deletedLayerId) g_ActiveExprParamName.clear();
}

// 꺾임(Kink) 없이 C1 연속성을 보장하는 유리함수(Rational) 텐션 보간 수식
inline float ApplySmoothRationalTension(float u, float tension) {
    u = std::clamp(u, 0.0f, 1.0f);
    if (std::abs(tension) < 0.001f) return u;
    float k = std::pow(10.0f, -tension * 1.35f);
    return (u * k) / (1.0f + (k - 1.0f) * u);
}

inline float EvaluateCurveSegment(float t, float v0, float v1, float tension, int mode) {
    t = std::clamp(t, 0.0f, 1.0f);
    if (mode == CURVE_HOLD) {
        return v0;
    }
    if (mode == CURVE_STAIRS) {
        float steps = std::max(2.0f, std::round(4.0f + std::abs(tension) * 12.0f));
        float st = std::floor(t * steps) / steps;
        return v0 + (v1 - v0) * st;
    }

    float shaped_t = t;
    if (mode == CURVE_SMOOTH) {
        float s = ApplySmoothRationalTension(t, tension);
        shaped_t = s * s * (3.0f - 2.0f * s);
    }
    else if (mode == CURVE_DOUBLE) {
        if (t < 0.5f) {
            shaped_t = 0.5f * ApplySmoothRationalTension(t * 2.0f, tension);
        }
        else {
            shaped_t = 0.5f + 0.5f * (1.0f - ApplySmoothRationalTension((1.0f - t) * 2.0f, tension));
        }
    }
    else {
        shaped_t = ApplySmoothRationalTension(t, tension);
    }
    return v0 + (v1 - v0) * std::clamp(shaped_t, 0.0f, 1.0f);
}

// 포인트 i (i >= 1)의 mode와 tension이 바로 그 포인트의 왼쪽 선(Point[i-1] -> Point[i]) 모양을 결정
inline float EvaluateAutomationClipNormalized(const PlaylistClip& clip, float localTimeSec) {
    if (clip.points.empty()) return 0.5f;
    if (localTimeSec <= clip.points.front().timeOffsetSec) return clip.points.front().valueNorm;
    if (localTimeSec >= clip.points.back().timeOffsetSec) return clip.points.back().valueNorm;

    for (size_t i = 0; i + 1 < clip.points.size(); ++i) {
        const auto& p0 = clip.points[i];
        const auto& p1 = clip.points[i + 1];
        if (localTimeSec >= p0.timeOffsetSec && localTimeSec <= p1.timeOffsetSec) {
            float span = std::max(0.0001f, p1.timeOffsetSec - p0.timeOffsetSec);
            float t = (localTimeSec - p0.timeOffsetSec) / span;
            return EvaluateCurveSegment(t, p0.valueNorm, p1.valueNorm, p1.tension, p1.mode);
        }
    }
    return clip.points.back().valueNorm;
}

inline float GetDefaultNewClipDurationSec() {
    if (u_timeline_grid_mode == 0) {
        return std::max(0.25f, (60.0f / std::max(20.0f, u_bpm)) * 4.0f); // BPM 모드: 기본 1칸(1 Bar)
    }
    return std::max(0.5f, g_TimelineDefaultCellSec); // Time & FPS 모드: 현재 주 그리드 1칸
}

// Part B: 오토메이션 클립 출력 범위(Min/Max, Min > Max 시 반전) 매핑 및 공유 패턴 인스턴스 헬퍼
inline float MapAutomationClipOutputNorm(const PlaylistClip& clip, float rawNorm) {
    float n = std::clamp(rawNorm, 0.0f, 1.0f);
    return std::clamp(clip.autoMinNorm + n * (clip.autoMaxNorm - clip.autoMinNorm), 0.0f, 1.0f);
}

inline int CountAutomationClipsInGroup(int groupId) {
    if (groupId <= 0) return 0;
    int cnt = 0;
    for (const auto& c : g_PlaylistClips) {
        if (c.clipType == CLIP_AUTOMATION && c.autoGroupId == groupId) ++cnt;
    }
    return cnt;
}

inline void SyncLinkedAutomationGroupFromClip(int sourceClipId) {
    const PlaylistClip* src = nullptr;
    for (const auto& c : g_PlaylistClips) {
        if (c.id == sourceClipId) { src = &c; break; }
    }
    if (!src || src->clipType != CLIP_AUTOMATION || src->autoGroupId <= 0) return;
    int grp = src->autoGroupId;
    std::vector<AutomationPoint> ptsCopy = src->points;
    for (auto& oc : g_PlaylistClips) {
        if (oc.id != sourceClipId && oc.clipType == CLIP_AUTOMATION && oc.autoGroupId == grp) {
            oc.points = ptsCopy;
        }
    }
    if (g_HasPaintBrushTemplate && g_PaintBrushClipTemplate.clipType == CLIP_AUTOMATION && g_PaintBrushClipTemplate.autoGroupId == grp) {
        g_PaintBrushClipTemplate.points = ptsCopy;
    }
}

inline void EvaluateTimelineAutomations(float playheadSec) {
    bool anySolo = false;
    for (const auto& tr : g_PlaylistTracks) {
        if (!tr.disabled && tr.solo) { anySolo = true; break; }
    }

    // 2단계 Part B-1: 레이어 ID 기반 독립 키(Layer#<id>::<ParamName> 또는 전역 <ParamName>)별 평가 + Boundary Hold
    struct ParamAutoEval {
        std::string key;
        int targetLayerId = -1;
        std::string baseName;
        float* globalPtr = nullptr;
        bool hasInside = false;
        float insideStart = -1e9f;
        float insideVal = 0.0f;
        bool hasBefore = false;
        float beforeMaxEnd = -1e9f;
        float beforeEndVal = 0.0f;
        bool hasAfter = false;
        float afterMinStart = 1e9f;
        float afterStartVal = 0.0f;
    };
    static std::vector<ParamAutoEval> evals;
    evals.clear();

    auto getOrAddEval = [&](const std::string& key, int layerId, const std::string& baseName, float* gPtr) -> ParamAutoEval& {
        for (auto& e : evals) {
            if (e.targetLayerId == layerId && e.baseName == baseName) return e;
        }
        evals.push_back(ParamAutoEval{ key, layerId, baseName, gPtr });
        return evals.back();
    };

    for (auto& clip : g_PlaylistClips) {
        if (clip.clipType != CLIP_AUTOMATION || clip.muted || clip.points.empty()) continue;
        if (clip.trackIdx >= 0 && clip.trackIdx < (int)g_PlaylistTracks.size()) {
            const auto& tr = g_PlaylistTracks[clip.trackIdx];
            if (IsTrackEffectivelyDisabled(clip.trackIdx) || IsTrackEffectivelyMuted(clip.trackIdx)) continue;
            if (anySolo && !tr.solo) continue;
        }

        int parsedLid = -1;
        std::string baseName;
        ParseScopedParamKey(clip.targetParamName, parsedLid, baseName);
        if (parsedLid <= 0 && clip.linkedLayerId > 0) parsedLid = clip.linkedLayerId;
        else if (parsedLid > 0 && clip.linkedLayerId <= 0) clip.linkedLayerId = parsedLid;

        AutomatableParamDesc* desc = FindAutomatableParamByName(baseName);
        if (!clip.targetParamPtr && desc) {
            clip.targetParamPtr = desc->ptr;
            clip.paramMin = desc->minVal;
            clip.paramMax = desc->maxVal;
        }
        if (!desc && !clip.targetParamPtr) continue;

        float* gPtr = desc ? desc->ptr : clip.targetParamPtr;
        std::string canonKey = (parsedLid > 0) ? ("Layer#" + std::to_string(parsedLid) + "::" + baseName) : baseName;
        ParamAutoEval& pe = getOrAddEval(canonKey, parsedLid, baseName, gPtr);
        float cStart = clip.startTimeSec;
        float cEnd = clip.startTimeSec + clip.durationSec;

        if (playheadSec >= cStart && playheadSec <= cEnd) {
            float localT = playheadSec - cStart;
            float normVal = MapAutomationClipOutputNorm(clip, EvaluateAutomationClipNormalized(clip, localT));
            float realVal = clip.paramMin + normVal * (clip.paramMax - clip.paramMin);
            if (!pe.hasInside || cStart >= pe.insideStart) {
                pe.hasInside = true;
                pe.insideStart = cStart;
                pe.insideVal = realVal;
            }
        }
        else if (cEnd < playheadSec) {
            if (!pe.hasBefore || cEnd >= pe.beforeMaxEnd) {
                float normEnd = MapAutomationClipOutputNorm(clip, EvaluateAutomationClipNormalized(clip, clip.durationSec));
                pe.hasBefore = true;
                pe.beforeMaxEnd = cEnd;
                pe.beforeEndVal = clip.paramMin + normEnd * (clip.paramMax - clip.paramMin);
            }
        }
        else if (cStart > playheadSec) {
            if (!pe.hasAfter || cStart < pe.afterMinStart) {
                float normStart = MapAutomationClipOutputNorm(clip, EvaluateAutomationClipNormalized(clip, 0.0f));
                pe.hasAfter = true;
                pe.afterMinStart = cStart;
                pe.afterStartVal = clip.paramMin + normStart * (clip.paramMax - clip.paramMin);
            }
        }
    }

    bool hsvaModified = false;
    for (const auto& pe : evals) {
        float finalVal = 0.0f;
        bool apply = false;
        if (pe.hasInside) { finalVal = pe.insideVal; apply = true; }
        else if (pe.hasBefore) { finalVal = pe.beforeEndVal; apply = true; }
        else if (pe.hasAfter) { finalVal = pe.afterStartVal; apply = true; }
        if (!apply) continue;

        if (pe.targetLayerId > 0) {
            bool isActiveL = false;
            if (FormLayer* tL = FindSceneLayerPtrByIdAcrossComps(pe.targetLayerId, &isActiveL)) {
                if (float* fieldPtr = ResolveLayerFieldPtr(*tL, pe.baseName)) {
                    *fieldPtr = finalVal;
                    if (fieldPtr == &tL->ptHue || fieldPtr == &tL->ptSat || fieldPtr == &tL->ptVal || fieldPtr == &tL->ptAlpha) {
                        float h = std::fmod(std::max(0.0f, tL->ptHue), 360.0f) / 360.0f;
                        float s = std::clamp(tL->ptSat / 100.0f, 0.0f, 1.0f);
                        float v = std::clamp(tL->ptVal / 100.0f, 0.0f, 1.0f);
                        ImGui::ColorConvertHSVtoRGB(h, s, v, tL->color[0], tL->color[1], tL->color[2]);
                        tL->color[3] = std::clamp(tL->ptAlpha / 100.0f, 0.0f, 1.0f);
                    }
                    if (fieldPtr == &tL->lmapSlots[0].uvScale) tL->lmapUvScale = finalVal;
                    else if (fieldPtr == &tL->lmapSlots[0].uvOffsetX) tL->lmapUvOffsetX = finalVal;
                    else if (fieldPtr == &tL->lmapSlots[0].uvOffsetY) tL->lmapUvOffsetY = finalVal;
                    else if (fieldPtr == &tL->lmapSlots[0].freezeTime) tL->lmapFreezeTime = finalVal;
                }
                if (isActiveL && pe.globalPtr) {
                    *pe.globalPtr = finalVal;
                    if (pe.globalPtr == &u_pt_hue || pe.globalPtr == &u_pt_sat ||
                        pe.globalPtr == &u_pt_val || pe.globalPtr == &u_pt_alpha) {
                        hsvaModified = true;
                    }
                }
            }
        }
        else if (pe.globalPtr) {
            *pe.globalPtr = finalVal;
            if (pe.globalPtr == &u_pt_hue || pe.globalPtr == &u_pt_sat ||
                pe.globalPtr == &u_pt_val || pe.globalPtr == &u_pt_alpha) {
                hsvaModified = true;
            }
        }
    }
    if (hsvaModified) {
        SyncHSVAToRGB();
    }
}

inline void UpdateCoreFilterCoeffs(float sampleRate);

inline void EvaluateTimelineAutomationsLiveNow() {
    float liveSec = (currentMode == MODE_RENDER)
        ? ((float)render_current_frame / std::max(1, target_render_fps))
        : (float)((double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));
    EvaluateTimelineAutomations(liveSec);
    UpdateCoreFilterCoeffs((float)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));
}

inline void RecordUndoHistoryIfChanged();

inline void CreateAutomationClipOnTimeline(const std::string& paramNameOrKey, float* paramPtr, float minVal, float maxVal, float defaultVal, const char* unitFmt = "%.2f", int preferredTrack = -1, int explicitLayerId = -1) {
    int parsedLid = -1;
    std::string baseName;
    ParseScopedParamKey(paramNameOrKey, parsedLid, baseName);
    RegisterAutomatableParam(baseName, paramPtr, minVal, maxVal, defaultVal, unitFmt);

    const AutomatableParamDesc* desc = FindAutomatableParamByPtr(paramPtr);
    if (!desc) desc = FindAutomatableParamByName(baseName);
    int boundLayerId = (explicitLayerId > 0) ? explicitLayerId : parsedLid;
    if (boundLayerId <= 0 && desc && desc->isLayerScoped) {
        boundLayerId = GetActiveLayerIdSafe();
    }
    std::string canonicalKey = (boundLayerId > 0 && desc && desc->isLayerScoped)
        ? ("Layer#" + std::to_string(boundLayerId) + "::" + desc->name)
        : (desc ? desc->name : baseName);
    std::string friendlyName = FormatScopedParamDisplayName(canonicalKey);

    if (g_PlaylistTracks.empty()) {
        for (int t = 1; t <= 6; ++t) g_PlaylistTracks.push_back({ "Track " + std::to_string(t), 0, false, false, 64.0f });
    }

    int targetTrackIdx = (preferredTrack >= 0 && preferredTrack < (int)g_PlaylistTracks.size()) ? preferredTrack : -1;
    if (targetTrackIdx == -1) {
        for (size_t i = 0; i < g_PlaylistTracks.size(); ++i) {
            bool occupied = false;
            for (const auto& c : g_PlaylistClips) {
                if (c.trackIdx == (int)i) { occupied = true; break; }
            }
            if (!occupied) {
                targetTrackIdx = (int)i;
                break;
            }
        }
    }
    if (targetTrackIdx == -1) {
        targetTrackIdx = (int)g_PlaylistTracks.size();
        g_PlaylistTracks.push_back({ "Track " + std::to_string(targetTrackIdx + 1), 0, false, false, 64.0f });
    }

    float curVal = paramPtr ? *paramPtr : defaultVal;
    float normVal = std::clamp((curVal - minVal) / std::max(0.0001f, maxVal - minVal), 0.0f, 1.0f);
    float clipDur = GetDefaultNewClipDurationSec();
    float startSec = (float)((double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));
    if (startSec < 0.01f) startSec = 0.0f;

    PlaylistClip clip;
    clip.id = g_NextClipId++;
    clip.trackIdx = targetTrackIdx;
    clip.clipType = CLIP_AUTOMATION;
    clip.name = friendlyName + " (Auto)";
    clip.startTimeSec = startSec;
    clip.durationSec = clipDur;
    clip.targetParamName = canonicalKey;
    clip.targetParamPtr = paramPtr;
    clip.linkedLayerId = (boundLayerId > 0 && desc && desc->isLayerScoped) ? boundLayerId : -1;
    clip.linkedCompId = (clip.linkedLayerId > 0) ? GetActiveCompIdSafe() : -1;
    clip.paramMin = minVal;
    clip.paramMax = maxVal;
    clip.autoGroupId = g_NextAutoGroupId++;
    clip.autoMinNorm = 0.0f;
    clip.autoMaxNorm = 1.0f;

    const ImU32 palette[] = {
        IM_COL32(72, 148, 178, 255),
        IM_COL32(126, 108, 184, 255),
        IM_COL32(174, 126, 86, 255),
        IM_COL32(77, 152, 218, 255),
        IM_COL32(168, 96, 134, 255)
    };
    clip.color = palette[targetTrackIdx % 5];

    clip.points.push_back({ 0.0f, normVal, 0.0f, CURVE_SINGLE });
    clip.points.push_back({ clipDur, normVal, 0.0f, CURVE_SINGLE });

    g_PlaylistClips.push_back(clip);
    SelectSingleClip(clip.id);
    RecordUndoHistoryIfChanged();
    g_SaveStatusText = "Created Automation Clip: " + friendlyName;
    g_SaveStatusTimer = 3.0f;
}

inline bool IsBackgroundClipActiveAtTime(float playheadSec) {
    if (!useBgImage) return false;
    bool hasBgClips = false;
    bool anySolo = false;
    for (const auto& tr : g_PlaylistTracks) if (!tr.disabled && tr.solo) anySolo = true;

    for (const auto& c : g_PlaylistClips) {
        if (c.clipType == CLIP_IMAGE || c.clipType == CLIP_VIDEO) {
            hasBgClips = true;
            if (c.muted) continue;
            if (c.trackIdx >= 0 && c.trackIdx < (int)g_PlaylistTracks.size()) {
                const auto& tr = g_PlaylistTracks[c.trackIdx];
                if (IsTrackEffectivelyDisabled(c.trackIdx) || IsTrackEffectivelyMuted(c.trackIdx)) continue;
                if (anySolo && !tr.solo) continue;
            }
            if (playheadSec >= c.startTimeSec && playheadSec <= c.startTimeSec + c.durationSec) {
                return true;
            }
        }
    }
    return false;
}

// Part 2-1 + Part A: 씬 레이어(Form / Solid / Adjustment / Pre-Comp / Media) <-> 타임라인 클립 실시간 연동
inline bool IsSceneLayerActiveAtTime(int compId, const FormLayer& layer, float playheadSec) {
    bool hasAnyClipForLayer = false;
    bool anySolo = false;
    for (size_t ti = 0; ti < g_PlaylistTracks.size(); ++ti) {
        if (!IsTrackEffectivelyDisabled((int)ti) && g_PlaylistTracks[ti].solo) { anySolo = true; break; }
    }

    for (const auto& c : g_PlaylistClips) {
        if (c.clipType != CLIP_LAYER && c.clipType != CLIP_IMAGE && c.clipType != CLIP_VIDEO) continue;
        if (c.linkedLayerId != layer.layerId || c.linkedCompId != compId) continue;
        hasAnyClipForLayer = true;
        if (c.muted) continue;
        if (c.trackIdx >= 0 && c.trackIdx < (int)g_PlaylistTracks.size()) {
            if (IsTrackEffectivelyDisabled(c.trackIdx) || IsTrackEffectivelyMuted(c.trackIdx)) continue;
            if (anySolo && !g_PlaylistTracks[c.trackIdx].solo) continue;
        }
        if (playheadSec >= c.startTimeSec && playheadSec <= c.startTimeSec + c.durationSec) {
            return true;
        }
    }
    if (!hasAnyClipForLayer && !layer.hasTimelineClipBound) {
        return true; // 구버전 .avproj 하위 호환: 타임라인 클립 미바인딩 레이어는 상시 표시
    }
    return false;
}

inline bool ResolveMediaLayerClipTime(int compId, const FormLayer& layer, float playheadSec, float& outMediaSec) {
    bool anySolo = false;
    for (size_t ti = 0; ti < g_PlaylistTracks.size(); ++ti) {
        if (!IsTrackEffectivelyDisabled((int)ti) && g_PlaylistTracks[ti].solo) { anySolo = true; break; }
    }
    bool foundLinkedClip = false;
    for (const auto& c : g_PlaylistClips) {
        if (c.clipType != CLIP_LAYER && c.clipType != CLIP_IMAGE && c.clipType != CLIP_VIDEO) continue;
        if (c.linkedLayerId != layer.layerId || c.linkedCompId != compId) continue;
        foundLinkedClip = true;
        if (c.muted) continue;
        if (c.trackIdx >= 0 && c.trackIdx < (int)g_PlaylistTracks.size()) {
            if (IsTrackEffectivelyDisabled(c.trackIdx) || IsTrackEffectivelyMuted(c.trackIdx)) continue;
            if (anySolo && !g_PlaylistTracks[c.trackIdx].solo) continue;
        }
        if (playheadSec >= c.startTimeSec && playheadSec <= c.startTimeSec + c.durationSec) {
            float spd = std::clamp(layer.mediaPlaybackSpeed, 0.05f, 8.0f);
            float localElapsed = (playheadSec - c.startTimeSec) * spd + c.sourceOffsetSec + layer.mediaTimeOffset;
            if (layer.mediaReverse) {
                float origDur = layer.mediaOrigDurationSec;
                if (origDur <= 0.05f && c.origMediaDurationSec > 0.05f) origDur = c.origMediaDurationSec;
                if (origDur <= 0.05f && !layer.mediaPath.empty()) {
                    auto mit = g_MediaAssetCache.videoMeta.find(layer.mediaPath);
                    if (mit != g_MediaAssetCache.videoMeta.end() && mit->second.valid) origDur = (float)mit->second.durationSec;
                }
                if (origDur > 0.05f) {
                    if (layer.mediaLoop) {
                        localElapsed = std::fmod(localElapsed, origDur);
                        if (localElapsed < 0.0f) localElapsed += origDur;
                    }
                    outMediaSec = std::clamp(origDur - localElapsed, 0.0f, origDur);
                }
                else {
                    outMediaSec = std::max(0.0f, localElapsed);
                }
            }
            else {
                outMediaSec = std::max(0.0f, localElapsed);
            }
            return true;
        }
    }
    if (!foundLinkedClip && !layer.hasTimelineClipBound) {
        float spd = std::clamp(layer.mediaPlaybackSpeed, 0.05f, 8.0f);
        float localElapsed = playheadSec * spd + layer.mediaTimeOffset;
        if (layer.mediaReverse && layer.mediaOrigDurationSec > 0.05f) {
            float origDur = layer.mediaOrigDurationSec;
            if (layer.mediaLoop) {
                localElapsed = std::fmod(localElapsed, origDur);
                if (localElapsed < 0.0f) localElapsed += origDur;
            }
            outMediaSec = std::clamp(origDur - localElapsed, 0.0f, origDur);
        }
        else {
            outMediaSec = std::max(0.0f, localElapsed);
        }
        return true;
    }
    outMediaSec = std::max(0.0f, layer.mediaTimeOffset);
    return false;
}

// 비디오 클립에 연결된 미디어 레이어의 배속과 원본 전체 길이(소스 초) 조회
// (clip.origMediaDurationSec = 이 클립이 덮는 소스 구간 길이, layer.mediaOrigDurationSec = 원본 전체 길이)
inline void GetVideoClipSourceLimits(const PlaylistClip& c, float& outSpeed, float& outFullSrcDur) {
    outSpeed = 1.0f;
    outFullSrcDur = 0.0f;
    const FormLayer* lp = nullptr;
    if (c.linkedLayerId > 0) {
        bool activeCompMatch = (g_ActiveCompIdx >= 0 && g_ActiveCompIdx < (int)g_Compositions.size() &&
                                g_Compositions[g_ActiveCompIdx].compId == c.linkedCompId);
        if (activeCompMatch || c.linkedCompId <= 0) {
            for (const auto& L : g_FormLayers) { if (L.layerId == c.linkedLayerId) { lp = &L; break; } }
        }
        if (!lp) {
            for (int ci = 0; ci < (int)g_Compositions.size() && !lp; ++ci) {
                if (ci == g_ActiveCompIdx) continue;
                if (c.linkedCompId > 0 && g_Compositions[ci].compId != c.linkedCompId) continue;
                for (const auto& L : g_Compositions[ci].layers) { if (L.layerId == c.linkedLayerId) { lp = &L; break; } }
            }
        }
        if (!lp) {
            for (const auto& L : g_FormLayers) { if (L.layerId == c.linkedLayerId) { lp = &L; break; } }
        }
    }
    std::string pathKey = c.mediaPath;
    if (lp) {
        outSpeed = std::clamp(lp->mediaPlaybackSpeed, 0.05f, 8.0f);
        outFullSrcDur = lp->mediaOrigDurationSec;
        if (!lp->mediaPath.empty()) pathKey = lp->mediaPath;
    }
    outFullSrcDur = std::max(outFullSrcDur, c.origMediaDurationSec);
    if (!pathKey.empty()) {
        auto mit = g_MediaAssetCache.videoMeta.find(pathKey);
        if (mit != g_MediaAssetCache.videoMeta.end() && mit->second.valid) {
            outFullSrcDur = std::max(outFullSrcDur, (float)mit->second.durationSec);
        }
    }
}

// 배속 변경 시 각 비디오 클립의 트림 상태(소스 오프셋 + 소스 구간)를 보존하며 원본 길이 한도 이내로 타임라인 길이 재계산
inline void SyncVideoClipDurationsForLayer(int layerId, float newSpeed) {
    if (layerId <= 0) return;
    float spd = std::clamp(newSpeed, 0.05f, 8.0f);
    float layerOrigDur = 0.0f;
    for (const auto& comp : g_Compositions) {
        for (const auto& L : comp.layers) {
            if (L.layerId == layerId) { layerOrigDur = L.mediaOrigDurationSec; break; }
        }
    }
    for (const auto& L : g_FormLayers) {
        if (L.layerId == layerId && L.mediaOrigDurationSec > 0.05f) { layerOrigDur = L.mediaOrigDurationSec; break; }
    }
    for (auto& c : g_PlaylistClips) {
        if (c.clipType != CLIP_VIDEO || c.linkedLayerId != layerId) continue;
        float limSpd = 1.0f, fullDur = 0.0f;
        GetVideoClipSourceLimits(c, limSpd, fullDur);
        fullDur = std::max(fullDur, layerOrigDur);

        float srcSpan = c.origMediaDurationSec;
        if (srcSpan <= 0.05f) {
            srcSpan = (layerOrigDur > 0.05f) ? std::max(0.05f, layerOrigDur - c.sourceOffsetSec) : c.durationSec;
        }
        if (fullDur > 0.05f) {
            c.sourceOffsetSec = std::clamp(c.sourceOffsetSec, 0.0f, std::max(0.0f, fullDur - 0.05f));
            srcSpan = std::clamp(srcSpan, 0.05f, std::max(0.05f, fullDur - c.sourceOffsetSec));
        }
        c.origMediaDurationSec = srcSpan;
        c.durationSec = std::max(0.05f, srcSpan / spd);
    }
}

inline void CreateLayerClipOnTimeline(FormLayer& layer, int compId, int preferredTrack = -1, bool placeAtZero = false, float overrideDurationSec = -1.0f) {
    if (layer.layerType == LAYER_NULL) return;
    if (g_PlaylistTracks.empty()) {
        for (int t = 1; t <= 6; ++t) g_PlaylistTracks.push_back({ "Track " + std::to_string(t), 0, false, false, 64.0f });
    }

    int targetTrack = preferredTrack;
    if (targetTrack < 0 || targetTrack >= (int)g_PlaylistTracks.size()) {
        targetTrack = -1;
        for (size_t i = 0; i < g_PlaylistTracks.size(); ++i) {
            bool occupied = false;
            for (const auto& c : g_PlaylistClips) {
                if (c.trackIdx == (int)i) { occupied = true; break; }
            }
            if (!occupied) { targetTrack = (int)i; break; }
        }
        if (targetTrack == -1) {
            targetTrack = (int)g_PlaylistTracks.size();
            g_PlaylistTracks.push_back({ "Track " + std::to_string(targetTrack + 1), 0, false, false, 64.0f });
        }
    }

    float startSec = 0.0f;
    if (!placeAtZero) {
        startSec = (float)((double)timeline_pos.load(std::memory_order_relaxed) / (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed)));
        if (startSec < 0.01f) startSec = 0.0f;
    }
    float clipDur = (overrideDurationSec > 0.05f) ? overrideDurationSec : GetDefaultNewClipDurationSec();

    PlaylistClip clip;
    clip.id = g_NextClipId++;
    clip.trackIdx = targetTrack;
    if (layer.layerType == LAYER_MEDIA) {
        clip.clipType = layer.mediaIsVideo ? CLIP_VIDEO : CLIP_IMAGE;
        clip.mediaPath = layer.mediaPath;
    }
    else {
        clip.clipType = CLIP_LAYER;
    }
    clip.name = layer.name;
    clip.startTimeSec = startSec;
    clip.durationSec = clipDur;
    if (clip.clipType == CLIP_VIDEO) {
        float baseOrig = (layer.mediaOrigDurationSec > 0.05f) ? layer.mediaOrigDurationSec : clipDur;
        clip.origMediaDurationSec = baseOrig;
        clip.durationSec = std::max(0.05f, baseOrig / std::clamp(layer.mediaPlaybackSpeed, 0.05f, 8.0f));
    }
    clip.linkedLayerId = layer.layerId;
    clip.linkedCompId = compId;
    clip.color = (layer.layerType == LAYER_MEDIA) ? (layer.mediaIsVideo ? IM_COL32(158, 108, 198, 255) : IM_COL32(126, 118, 206, 255))
        : ((layer.layerType == LAYER_SOLID) ? IM_COL32(138, 108, 188, 255)
        : ((layer.layerType == LAYER_ADJUSTMENT) ? IM_COL32(84, 162, 148, 255)
        : ((layer.layerType == LAYER_PRECOMP) ? IM_COL32(174, 126, 86, 255) : IM_COL32(96, 134, 212, 255))));

    layer.hasTimelineClipBound = true;
    g_PlaylistClips.push_back(clip);
    SelectSingleClip(clip.id);
    SyncAudioPlaybackSpans();
}

#endif // AETHER_AUTOMATION_ENGINE_DEFINED

// 오디오, 비디오, 이미지를 로드하면 지정한 트랙(또는 비어 있는 트랙)에 클립으로 즉시 배치
// Part A-1: 오디오 클립(CLIP_AUDIO)은 기존 클립을 덮어쓰지 않고 항상 새 다중 클립으로 추가!
inline void SyncMediaClipToTimeline(int clipType, const std::string& name, const std::string& path, float durationSec, int preferredTrack = -1) {
    if (g_PlaylistTracks.empty()) {
        for (int t = 1; t <= 6; ++t) g_PlaylistTracks.push_back({ "Track " + std::to_string(t), 0, false, false, 64.0f });
    }

    if (preferredTrack < 0 && clipType != CLIP_AUDIO) {
        for (auto& c : g_PlaylistClips) {
            if (c.clipType == clipType) {
                c.name = name;
                c.mediaPath = path;
                c.durationSec = std::max(1.0f, durationSec);
                SyncAudioPlaybackSpans();
                return;
            }
        }
    }

    int targetTrack = preferredTrack;
    if (targetTrack < 0 || targetTrack >= (int)g_PlaylistTracks.size()) {
        targetTrack = -1;
        for (size_t i = 0; i < g_PlaylistTracks.size(); ++i) {
            bool occupied = false;
            for (const auto& c : g_PlaylistClips) {
                if (c.trackIdx == (int)i) { occupied = true; break; }
            }
            if (!occupied) { targetTrack = (int)i; break; }
        }
        if (targetTrack == -1) {
            targetTrack = (int)g_PlaylistTracks.size();
            g_PlaylistTracks.push_back({ "Track " + std::to_string(targetTrack + 1), 0, false, false, 64.0f });
        }
    }

    PlaylistClip clip;
    clip.id = g_NextClipId++;
    clip.trackIdx = targetTrack;
    clip.clipType = clipType;
    clip.name = name;
    clip.mediaPath = path;
    clip.startTimeSec = 0.0f;
    clip.durationSec = std::max(0.25f, durationSec);
    clip.gain = 1.0f;
    clip.color = (clipType == CLIP_AUDIO) ? IM_COL32(64, 132, 196, 255)
        : (clipType == CLIP_VIDEO ? IM_COL32(176, 114, 78, 255) : IM_COL32(82, 152, 132, 255));
    g_PlaylistClips.push_back(clip);
    SelectSingleClip(clip.id);
    SyncAudioPlaybackSpans();
}

inline std::string GetShortFileName(const std::string& path) {
    size_t pos = path.find_last_of("\\/");
    return (pos != std::string::npos) ? path.substr(pos + 1) : path;
}

// 정수 프레임(double + llround 스냅샷) 기반 연속 샘플 매핑: float 반올림 점프(±1 샘플 crackle) 완전 제거
inline bool MapTimelineToAudioFrameExact(
    ma_uint64 timelineFrame,
    const std::vector<AudioClipPlaybackSpan>& spans,
    bool hasAnyAudioClips,
    ma_uint64& outSourceFrame,
    ma_uint64& outSpanRemainingFrames,
    ma_uint64& outNextSpanStartFrame,
    int& outTrackIdx)
{
    outNextSpanStartFrame = UINT64_MAX;
    outTrackIdx = -1;
    for (const auto& s : spans) {
        if (timelineFrame >= s.startFrame && timelineFrame < s.startFrame + s.durationFrames) {
            outSourceFrame = (timelineFrame - s.startFrame) + s.sourceOffsetFrames;
            outSpanRemainingFrames = (s.startFrame + s.durationFrames) - timelineFrame;
            outTrackIdx = s.trackIdx;
            return true;
        }
        if (s.startFrame > timelineFrame && s.startFrame < outNextSpanStartFrame) {
            outNextSpanStartFrame = s.startFrame;
        }
    }
    outSpanRemainingFrames = 0;
    return false;
}

inline std::string OpenFileDialog(const char* filter) {
    OPENFILENAMEA ofn; CHAR szFile[512] = { 0 }; ZeroMemory(&ofn, sizeof(OPENFILENAMEA));
    ofn.lStructSize = sizeof(OPENFILENAMEA); ofn.hwndOwner = NULL; ofn.lpstrFile = szFile; ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = filter; ofn.nFilterIndex = 1; ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameA(&ofn) == TRUE) return szFile;
    return "";
}

inline std::string SaveFileDialog(const char* filter, const char* defExt) {
    OPENFILENAMEA ofn; CHAR szFile[512] = { 0 }; ZeroMemory(&ofn, sizeof(OPENFILENAMEA));
    ofn.lStructSize = sizeof(OPENFILENAMEA); ofn.hwndOwner = NULL; ofn.lpstrFile = szFile; ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = filter; ofn.nFilterIndex = 1; ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
    ofn.lpstrDefExt = defExt;
    if (GetSaveFileNameA(&ofn) == TRUE) return szFile;
    return "";
}

inline void RequestOpenFileAsync(int actionType, const char* filter, int slotArg = 0) {
    if (isDialogOpen) return;
    isDialogOpen = true;
    std::thread([actionType, filter, slotArg]() {
        std::string res = OpenFileDialog(filter);
        if (!res.empty()) {
            std::lock_guard<std::mutex> lock(dialogMutex);
            dialogResultPath = res;
            dialogSlotArg = slotArg;
            dialogAction = actionType;
        }
        isDialogOpen = false;
        }).detach();
}

inline void RequestSaveFileAsync(int actionType, const char* filter, const char* defExt) {
    if (isDialogOpen) return;
    isDialogOpen = true;
    std::thread([actionType, filter, defExt]() {
        std::string res = SaveFileDialog(filter, defExt);
        if (!res.empty()) {
            std::lock_guard<std::mutex> lock(dialogMutex);
            dialogResultPath = res;
            dialogAction = actionType;
        }
        isDialogOpen = false;
        }).detach();
}

// 메인 스레드에서 안전하게 VST3 샘플레이트 변경을 재설정 (실시간 오디오 콜백 내 setActive/setupProcessing 호출 방지)
inline void ServicePendingVstSampleRateChanges() {
    for (int s = 0; s < MAX_VST_SLOTS; ++s) {
        VstRackSlot& slot = g_VstSlots[s];
        double reqRate = slot.pendingSampleRate.load(std::memory_order_acquire);
        if (reqRate <= 0.0) continue;

        std::lock_guard<std::mutex> lock(audioMutex);
        reqRate = slot.pendingSampleRate.exchange(0.0, std::memory_order_acq_rel);
        if (reqRate <= 0.0 || !slot.loaded || !slot.processor || !slot.component) continue;
        if (std::abs(slot.configuredSampleRate - reqRate) <= 1.0) continue;

        slot.processor->setProcessing(0);
        slot.component->setActive(0);
        Vst3Minimal::ProcessSetup setup = { 0, 0, 8192, reqRate };
        int32_t setupRet = slot.processor->setupProcessing(setup);
        int32_t activeRet = slot.component->setActive(1);
        int32_t startRet = slot.processor->setProcessing(1);
        bool startOk = (startRet == Vst3Minimal::kResultOk
            || startRet == Vst3Minimal::kResultFalse
            || startRet == Vst3Minimal::kNotImplemented);

        if (setupRet == Vst3Minimal::kResultOk && activeRet == Vst3Minimal::kResultOk && startOk) {
            slot.configuredSampleRate = reqRate;
            slot.procOk = true;
            slot.diagStatus = "Ready";
        }
        else {
            slot.procOk = false;
            slot.diagStatus = "ERR: Reconfig SR setup=" + std::to_string(setupRet)
                + ", active=" + std::to_string(activeRet)
                + ", start=" + std::to_string(startRet);
        }
    }
}

inline void ProcessVstRackChain(float* bufL, float* bufR, float* outL, float* outR, int frameCount, float sampleRate, ma_uint64 timelinePos) {
    static std::vector<float> vstInL(8192, 0.0f);
    static std::vector<float> vstInR(8192, 0.0f);
    static std::vector<float> vstInMono(8192, 0.0f);
    static std::vector<float> dummySilence(8192, 0.0f);
    static std::vector<float> auxOutScratch(8192, 0.0f);
    if ((int)dummySilence.size() < frameCount) {
        vstInL.resize(frameCount, 0.0f);
        vstInR.resize(frameCount, 0.0f);
        vstInMono.resize(frameCount, 0.0f);
        dummySilence.assign(frameCount, 0.0f);
        auxOutScratch.resize(frameCount, 0.0f);
    }

    for (int s = 0; s < MAX_VST_SLOTS; ++s) {
        VstRackSlot& slot = g_VstSlots[s];
        if (!slot.loaded || !slot.enabled || !slot.processor || !slot.component || !slot.procOk) continue;

        // 샘플레이트 불일치 시 실시간 콜백 스레드에서 직접 재초기화하지 않고 메인 스레드에 지연 요청
        if (std::abs(slot.configuredSampleRate - (double)sampleRate) > 1.0) {
            slot.pendingSampleRate.store((double)sampleRate, std::memory_order_release);
            continue;
        }

        slot.inParamChanges.clear();
        slot.outParamChanges.clear();
        {
            std::lock_guard<std::mutex> lk(slot.paramMutex);
            for (const auto& ev : slot.pendingParams) {
                int32_t qIdx = 0, ptIdx = 0;
                auto* q = slot.inParamChanges.addParameterData(ev.id, qIdx);
                if (q) q->addPoint(0, ev.val, ptIdx);
            }
            slot.pendingParams.clear();
        }

        // 분리된 입력/출력 버퍼 준비 (in-place / out-of-place 모두 안전하게 동작)
        float blockInPeak = 0.0f;
        for (int i = 0; i < frameCount; ++i) {
            float l = bufL[i];
            float r = bufR[i];
            vstInL[i] = l;
            vstInR[i] = r;
            vstInMono[i] = (l + r) * 0.5f;
            outL[i] = 0.0f;
            outR[i] = 0.0f;
            float a = std::max(std::abs(l), std::abs(r));
            if (a > blockInPeak) blockInPeak = a;
        }

        Vst3Minimal::ProcessContext ctx = {};
        uint32_t ctxState = Vst3Minimal::ProcessContext::kSystemTimeValid
            | Vst3Minimal::ProcessContext::kContTimeValid
            | Vst3Minimal::ProcessContext::kProjectTimeMusicValid
            | Vst3Minimal::ProcessContext::kBarPositionValid
            | Vst3Minimal::ProcessContext::kTempoValid
            | Vst3Minimal::ProcessContext::kTimeSigValid;
        if (isMediaPlaying.load(std::memory_order_relaxed) || currentMode == MODE_RENDER || currentMode == MODE_REALTIME) {
            ctxState |= Vst3Minimal::ProcessContext::kPlaying;
        }
        ctx.state = ctxState;
        ctx.sampleRate = (double)sampleRate;
        ctx.projectTimeSamples = (int64_t)timelinePos;
        ctx.continousTimeSamples = (int64_t)timelinePos;
        ctx.systemTime = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        ctx.tempo = std::max(20.0, (double)u_bpm);
        double beats = ((double)timelinePos / std::max(1.0, (double)sampleRate)) * (ctx.tempo / 60.0);
        ctx.projectTimeMusic = beats;
        ctx.barPositionMusic = std::floor(beats / 4.0) * 4.0;
        ctx.timeSigNumerator = 4;
        ctx.timeSigDenominator = 4;

        int32_t nIn = std::clamp(slot.numInBuses, 0, 8);
        int32_t nOut = std::clamp(slot.numOutBuses, 0, 8);
        float* inBusPtrs[8][8] = {};
        float* outBusPtrs[8][8] = {};
        Vst3Minimal::AudioBusBuffers inBuses[8] = {};
        Vst3Minimal::AudioBusBuffers outBuses[8] = {};

        for (int32_t b = 0; b < nIn; ++b) {
            int32_t ch = std::clamp(slot.inBusChannels[b], 1, 8);
            inBuses[b].numChannels = ch;
            if (b == 0) {
                if (ch == 1) {
                    inBusPtrs[b][0] = vstInMono.data();
                }
                else {
                    inBusPtrs[b][0] = vstInL.data();
                    inBusPtrs[b][1] = vstInR.data();
                    for (int32_t c = 2; c < ch; ++c) inBusPtrs[b][c] = dummySilence.data();
                }
                inBuses[b].silenceFlags = (blockInPeak < 1e-7f) ? ((1ULL << ch) - 1ULL) : 0ULL;
            }
            else {
                for (int32_t c = 0; c < ch; ++c) inBusPtrs[b][c] = dummySilence.data();
                inBuses[b].silenceFlags = (1ULL << ch) - 1ULL;
            }
            inBuses[b].channelBuffers32 = inBusPtrs[b];
        }

        for (int32_t b = 0; b < nOut; ++b) {
            int32_t ch = std::clamp(slot.outBusChannels[b], 1, 8);
            outBuses[b].numChannels = ch;
            outBuses[b].silenceFlags = 0ULL;
            if (b == 0) {
                if (ch == 1) {
                    outBusPtrs[b][0] = outL;
                }
                else {
                    outBusPtrs[b][0] = outL;
                    outBusPtrs[b][1] = outR;
                    for (int32_t c = 2; c < ch; ++c) outBusPtrs[b][c] = auxOutScratch.data();
                }
            }
            else {
                for (int32_t c = 0; c < ch; ++c) outBusPtrs[b][c] = auxOutScratch.data();
            }
            outBuses[b].channelBuffers32 = outBusPtrs[b];
        }

        Vst3Minimal::ProcessData pData = {};
        pData.processMode = 0;
        pData.symbolicSampleSize = 0;
        pData.numSamples = frameCount;
        pData.numInputs = nIn;
        pData.numOutputs = nOut;
        pData.inputs = (nIn > 0) ? inBuses : nullptr;
        pData.outputs = (nOut > 0) ? outBuses : nullptr;
        pData.inputParameterChanges = &slot.inParamChanges;
        pData.outputParameterChanges = &slot.outParamChanges;
        pData.processContext = &ctx;

        int32_t ret = slot.processor->process(pData);
        slot.lastProcessRet.store(ret, std::memory_order_relaxed);
        slot.processCallCount.fetch_add(1, std::memory_order_relaxed);

        float blockOutPeak = 0.0f;
        if (ret == Vst3Minimal::kResultOk) {
            bool mainOutMono = (nOut > 0 && slot.outBusChannels[0] == 1);
            float mix = std::clamp(slot.mix, 0.0f, 1.0f);
            float dryGain = 1.0f - mix;
            for (int i = 0; i < frameCount; ++i) {
                float wl = std::isfinite(outL[i]) ? outL[i] : 0.0f;
                float wr = mainOutMono ? wl : (std::isfinite(outR[i]) ? outR[i] : 0.0f);
                float a = std::max(std::abs(wl), std::abs(wr));
                if (a > blockOutPeak) blockOutPeak = a;
                bufL[i] = vstInL[i] * dryGain + wl * mix;
                bufR[i] = vstInR[i] * dryGain + wr * mix;
            }
        }

        float prevIn = slot.diagInPeak.load(std::memory_order_relaxed);
        float prevOut = slot.diagOutPeak.load(std::memory_order_relaxed);
        slot.diagInPeak.store(std::max(blockInPeak, prevIn * 0.86f), std::memory_order_relaxed);
        slot.diagOutPeak.store(std::max(blockOutPeak, prevOut * 0.86f), std::memory_order_relaxed);
    }
}

inline void RenderSingleFrame(GLFWwindow* window);

inline LRESULT CALLBACK CustomWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ENTERSIZEMOVE: SetTimer(hwnd, 1, 10, NULL); break;
    case WM_EXITSIZEMOVE: KillTimer(hwnd, 1); break;
    case WM_TIMER:
        if (wParam == 1 && g_Window) { RenderSingleFrame(g_Window); return 0; }
        break;
    }
    return CallWindowProcA(g_OrigWndProc, hwnd, msg, wParam, lParam);
}

inline void ShowHelpMarker(const char* desc) {
    ImGui::SameLine(); ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::BeginTooltip(); ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
        ImGui::TextUnformatted(desc); ImGui::PopTextWrapPos(); ImGui::EndTooltip();
        g_HoverHintText = desc;
    }
}

inline void UploadObjVertexSSBO() {
    if (objVertexSSBO == 0) {
        glGenBuffers(1, &objVertexSSBO);
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, objVertexSSBO);
    if (!g_ObjNormalizedVerts.empty() && g_ObjVertexCount > 0) {
        glBufferData(GL_SHADER_STORAGE_BUFFER, g_ObjNormalizedVerts.size() * sizeof(float), g_ObjNormalizedVerts.data(), GL_STATIC_DRAW);
    }
    else {
        static const float kDummyVert[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(kDummyVert), kDummyVert, GL_STATIC_DRAW);
    }
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, objVertexSSBO);
}

inline void RebuildParticleBuffer() {
    ComputeSafeParticleGridDims(u_form_particles_x, u_form_particles_y, u_form_particles_z,
        g_SafeGridX, g_SafeGridY, g_SafeGridZ, total_particles);

    if (u_base_form_type == FORM_OBJ_MODEL && g_ObjVertexCount > 0) {
        total_particles = std::clamp(g_ObjVertexCount, 1, MAX_TOTAL_PARTICLES);
    }

    static int allocatedParticleCapacity = 0;
    if (particleSSBO == 0 || total_particles != allocatedParticleCapacity) {
        std::vector<Particle> particles((size_t)total_particles);
        for (int i = 0; i < total_particles; ++i) {
            particles[i] = { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        }
        if (particleSSBO != 0) glDeleteBuffers(1, &particleSSBO);
        glGenBuffers(1, &particleSSBO);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, particleSSBO);
        glBufferData(GL_SHADER_STORAGE_BUFFER, particles.size() * sizeof(Particle), particles.data(), GL_DYNAMIC_DRAW);
        allocatedParticleCapacity = total_particles;
    }
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, particleSSBO);
    UploadObjVertexSSBO();
}

inline std::wstring ConvertPathToWide(const std::string& path);

// 3단계-B2: .OBJ 파싱 + Vertices / Edges(길이 가중 균등) / Surface(면적 가중 무게중심 균등) 샘플러 + 번호 시퀀스 탐색
inline std::vector<std::string> DiscoverObjSequencePaths(const std::string& firstPath) {
    std::vector<std::string> result;
    if (firstPath.empty()) return result;
    size_t slash = firstPath.find_last_of("\\/");
    std::string dir = (slash != std::string::npos) ? firstPath.substr(0, slash + 1) : "";
    std::string fileName = (slash != std::string::npos) ? firstPath.substr(slash + 1) : firstPath;
    size_t dot = fileName.find_last_of('.');
    if (dot == std::string::npos) { result.push_back(firstPath); return result; }
    std::string stem = fileName.substr(0, dot);
    std::string ext = fileName.substr(dot);
    std::string extLow = ext;
    std::transform(extLow.begin(), extLow.end(), extLow.begin(), ::tolower);
    if (extLow != ".obj") { result.push_back(firstPath); return result; }

    size_t numStart = stem.size();
    while (numStart > 0 && std::isdigit((unsigned char)stem[numStart - 1])) --numStart;
    if (numStart == stem.size()) {
        result.push_back(firstPath);
        return result;
    }
    std::string prefix = stem.substr(0, numStart);
    std::string prefixLow = prefix;
    std::transform(prefixLow.begin(), prefixLow.end(), prefixLow.begin(), ::tolower);

    std::string pattern = dir + "*" + ext;
    std::wstring wPattern = ConvertPathToWide(pattern);
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(wPattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        result.push_back(firstPath);
        return result;
    }
    std::vector<std::pair<long long, std::string>> entries;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        int u8Len = WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, nullptr, 0, nullptr, nullptr);
        if (u8Len <= 1) continue;
        std::string fn((size_t)(u8Len - 1), '\0');
        WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, &fn[0], u8Len, nullptr, nullptr);
        size_t fDot = fn.find_last_of('.');
        if (fDot == std::string::npos) continue;
        std::string fStem = fn.substr(0, fDot);
        std::string fExt = fn.substr(fDot);
        std::transform(fExt.begin(), fExt.end(), fExt.begin(), ::tolower);
        if (fExt != ".obj") continue;
        if (fStem.size() <= prefixLow.size()) continue;
        std::string fPref = fStem.substr(0, prefixLow.size());
        std::transform(fPref.begin(), fPref.end(), fPref.begin(), ::tolower);
        if (fPref != prefixLow) continue;
        std::string numStr = fStem.substr(prefixLow.size());
        bool allDig = !numStr.empty();
        for (char ch : numStr) { if (!std::isdigit((unsigned char)ch)) { allDig = false; break; } }
        if (!allDig) continue;
        long long frameNum = std::atoll(numStr.c_str());
        entries.push_back({ frameNum, dir + fn });
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);

    if (entries.empty()) {
        result.push_back(firstPath);
        return result;
    }
    std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first) return a.first < b.first;
        return a.second < b.second;
    });
    result.reserve(entries.size());
    for (auto& e : entries) result.push_back(std::move(e.second));
    return result;
}

inline bool ParseAndSampleObjMesh(const std::string& path, int sampleMode, int targetSurfaceCount,
    bool useExternalNorm, float& ioCx, float& ioCy, float& ioCz, float& ioInvE,
    std::vector<float>& outVerts4, size_t* outRawVertCount = nullptr, size_t* outTriCount = nullptr,
    std::vector<float>* outSolidMesh6 = nullptr)
{
    outVerts4.clear();
    if (outSolidMesh6) outSolidMesh6->clear();
    if (outRawVertCount) *outRawVertCount = 0;
    if (outTriCount) *outTriCount = 0;
    if (path.empty()) return false;

    std::wstring wPath = ConvertPathToWide(path);
    std::ifstream f(wPath);
    if (!f.is_open()) f.open(path);
    if (!f.is_open()) return false;

    std::vector<Vec3f> rawVerts;
    rawVerts.reserve(16384);
    struct ObjTri { uint32_t a, b, c; };
    std::vector<ObjTri> tris;
    bool needFaces = (outSolidMesh6 != nullptr || sampleMode == OBJ_SAMPLE_EDGES || sampleMode == OBJ_SAMPLE_SURFACE);
    if (needFaces) tris.reserve(32768);

    std::vector<uint32_t> faceIdxBuf;
    faceIdxBuf.reserve(16);
    std::string line;
    while (std::getline(f, line)) {
        const char* p = line.c_str();
        while (*p == ' ' || *p == '\t') ++p;
        if (p[0] == 'v' && (p[1] == ' ' || p[1] == '\t')) {
            float vx = 0.0f, vy = 0.0f, vz = 0.0f;
            if (sscanf(p + 2, "%f %f %f", &vx, &vy, &vz) == 3) {
                if (std::isfinite(vx) && std::isfinite(vy) && std::isfinite(vz)) {
                    rawVerts.push_back({ vx, vy, vz });
                }
            }
        }
        else if (needFaces && p[0] == 'f' && (p[1] == ' ' || p[1] == '\t')) {
            faceIdxBuf.clear();
            const char* q = p + 2;
            int nVerts = (int)rawVerts.size();
            while (*q) {
                while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n') ++q;
                if (!*q || *q == '#') break;
                char* endPtr = nullptr;
                long vi = std::strtol(q, &endPtr, 10);
                if (endPtr != q) {
                    int resolved = (vi > 0) ? (int)(vi - 1) : (int)(nVerts + vi);
                    if (resolved >= 0 && resolved < nVerts) {
                        faceIdxBuf.push_back((uint32_t)resolved);
                    }
                }
                while (*q && *q != ' ' && *q != '\t' && *q != '\r' && *q != '\n') ++q;
            }
            if (faceIdxBuf.size() >= 3) {
                uint32_t v0 = faceIdxBuf[0];
                for (size_t k = 1; k + 1 < faceIdxBuf.size(); ++k) {
                    tris.push_back({ v0, faceIdxBuf[k], faceIdxBuf[k + 1] });
                }
            }
        }
    }
    f.close();

    if (rawVerts.empty()) return false;
    if (outRawVertCount) *outRawVertCount = rawVerts.size();
    if (outTriCount) *outTriCount = tris.size();

    if (!useExternalNorm) {
        float minX = rawVerts[0].x, maxX = rawVerts[0].x;
        float minY = rawVerts[0].y, maxY = rawVerts[0].y;
        float minZ = rawVerts[0].z, maxZ = rawVerts[0].z;
        for (const auto& v : rawVerts) {
            if (v.x < minX) minX = v.x; if (v.x > maxX) maxX = v.x;
            if (v.y < minY) minY = v.y; if (v.y > maxY) maxY = v.y;
            if (v.z < minZ) minZ = v.z; if (v.z > maxZ) maxZ = v.z;
        }
        ioCx = (minX + maxX) * 0.5f;
        ioCy = (minY + maxY) * 0.5f;
        ioCz = (minZ + maxZ) * 0.5f;
        float maxExtent = std::max({ maxX - minX, maxY - minY, maxZ - minZ, 1e-5f });
        ioInvE = 1.0f / maxExtent;
    }

    // Part B-2: Solid Mesh Base용 면적 가중 부드러운 법선 + 정규화 삼각형 VBO 데이터 구축 (pos.xyz, norm.xyz)
    if (outSolidMesh6 && !tris.empty()) {
        std::vector<Vec3f> smoothN(rawVerts.size(), { 0.0f, 0.0f, 0.0f });
        for (const auto& t : tris) {
            const Vec3f& a = rawVerts[t.a];
            const Vec3f& b = rawVerts[t.b];
            const Vec3f& c = rawVerts[t.c];
            Vec3f e1 = { b.x - a.x, b.y - a.y, b.z - a.z };
            Vec3f e2 = { c.x - a.x, c.y - a.y, c.z - a.z };
            Vec3f fn = { e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x };
            smoothN[t.a].x += fn.x; smoothN[t.a].y += fn.y; smoothN[t.a].z += fn.z;
            smoothN[t.b].x += fn.x; smoothN[t.b].y += fn.y; smoothN[t.b].z += fn.z;
            smoothN[t.c].x += fn.x; smoothN[t.c].y += fn.y; smoothN[t.c].z += fn.z;
        }
        for (auto& n : smoothN) {
            float l = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
            if (l > 1e-6f) { n.x /= l; n.y /= l; n.z /= l; }
            else { n = { 0.0f, 0.0f, 1.0f }; }
        }
        // 안전 상한: 최대 500,000 삼각형 (초대형 모델에서도 VRAM 보호)
        size_t maxTris = std::min<size_t>(tris.size(), 500000);
        outSolidMesh6->resize(maxTris * 3 * 6);
        float* dst = outSolidMesh6->data();
        for (size_t ti = 0; ti < maxTris; ++ti) {
            uint32_t idx3[3] = { tris[ti].a, tris[ti].b, tris[ti].c };
            for (int k = 0; k < 3; ++k) {
                const Vec3f& v = rawVerts[idx3[k]];
                const Vec3f& n = smoothN[idx3[k]];
                *dst++ = (v.x - ioCx) * ioInvE;
                *dst++ = (v.y - ioCy) * ioInvE;
                *dst++ = (v.z - ioCz) * ioInvE;
                *dst++ = n.x;
                *dst++ = n.y;
                *dst++ = n.z;
            }
        }
    }

    auto xorshiftFloat = [](uint32_t& state) -> float {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float)(state & 0x00FFFFFFu) / 16777216.0f;
    };

    int safeCount = std::clamp(targetSurfaceCount, 1000, MAX_TOTAL_PARTICLES);

    if (sampleMode == OBJ_SAMPLE_SURFACE && !tris.empty()) {
        std::vector<double> areaCdf;
        areaCdf.reserve(tris.size());
        double totalArea = 0.0;
        for (const auto& t : tris) {
            const Vec3f& a = rawVerts[t.a];
            const Vec3f& b = rawVerts[t.b];
            const Vec3f& c = rawVerts[t.c];
            Vec3f e1 = { b.x - a.x, b.y - a.y, b.z - a.z };
            Vec3f e2 = { c.x - a.x, c.y - a.y, c.z - a.z };
            Vec3f cr = { e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x };
            double area = 0.5 * std::sqrt((double)cr.x * cr.x + (double)cr.y * cr.y + (double)cr.z * cr.z);
            totalArea += std::max(0.0, area);
            areaCdf.push_back(totalArea);
        }
        if (totalArea > 1e-12) {
            outVerts4.resize((size_t)safeCount * 4);
            // Part B-2: 결정론적 저불일치 시퀀스(R2 Quasirandom 2D) + 면적 계층(Stratified) 무게중심 샘플링
            // 뭉침/빈틈 없이 삼각형 표면 전체를 극도로 균일하게 채움
            constexpr double kR2A1 = 0.75487766624669276005;
            constexpr double kR2A2 = 0.56984029099805326591;
            constexpr double kGolden = 0.61803398874989484820;
            std::vector<int> triSampleCounter(tris.size(), 0);
            for (int i = 0; i < safeCount; ++i) {
                double uStrat = ((double)i + std::fmod(0.5 + (double)(i + 1) * kGolden, 1.0)) / (double)safeCount;
                double uArea = std::clamp(uStrat, 0.0, 0.999999999) * totalArea;
                auto it = std::lower_bound(areaCdf.begin(), areaCdf.end(), uArea);
                size_t ti = (it == areaCdf.end()) ? (tris.size() - 1) : (size_t)(it - areaCdf.begin());
                int localIdx = ++triSampleCounter[ti];
                double r1 = std::fmod(0.5 + (double)localIdx * kR2A1, 1.0);
                double r2 = std::fmod(0.5 + (double)localIdx * kR2A2, 1.0);
                if (r1 + r2 > 1.0) {
                    r1 = 1.0 - r1;
                    r2 = 1.0 - r2;
                }
                float w1 = (float)r1;
                float w2 = (float)r2;
                float w0 = 1.0f - w1 - w2;
                const Vec3f& v0 = rawVerts[tris[ti].a];
                const Vec3f& v1 = rawVerts[tris[ti].b];
                const Vec3f& v2 = rawVerts[tris[ti].c];
                float px = v0.x * w0 + v1.x * w1 + v2.x * w2;
                float py = v0.y * w0 + v1.y * w1 + v2.y * w2;
                float pz = v0.z * w0 + v1.z * w1 + v2.z * w2;
                outVerts4[(size_t)i * 4 + 0] = (px - ioCx) * ioInvE;
                outVerts4[(size_t)i * 4 + 1] = (py - ioCy) * ioInvE;
                outVerts4[(size_t)i * 4 + 2] = (pz - ioCz) * ioInvE;
                outVerts4[(size_t)i * 4 + 3] = 1.0f;
            }
            return true;
        }
    }
    else if (sampleMode == OBJ_SAMPLE_EDGES && !tris.empty()) {
        std::vector<uint64_t> edgeKeys;
        edgeKeys.reserve(tris.size() * 3);
        auto pushEdge = [&](uint32_t a, uint32_t b) {
            if (a == b) return;
            if (a > b) std::swap(a, b);
            edgeKeys.push_back(((uint64_t)a << 32) | (uint64_t)b);
        };
        for (const auto& t : tris) {
            pushEdge(t.a, t.b);
            pushEdge(t.b, t.c);
            pushEdge(t.c, t.a);
        }
        std::sort(edgeKeys.begin(), edgeKeys.end());
        edgeKeys.erase(std::unique(edgeKeys.begin(), edgeKeys.end()), edgeKeys.end());

        std::vector<double> lenCdf;
        lenCdf.reserve(edgeKeys.size());
        double totalLen = 0.0;
        for (uint64_t ek : edgeKeys) {
            const Vec3f& a = rawVerts[(uint32_t)(ek >> 32)];
            const Vec3f& b = rawVerts[(uint32_t)(ek & 0xFFFFFFFFu)];
            double dx = (double)b.x - a.x, dy = (double)b.y - a.y, dz = (double)b.z - a.z;
            totalLen += std::sqrt(dx * dx + dy * dy + dz * dz);
            lenCdf.push_back(totalLen);
        }
        if (totalLen > 1e-12 && !edgeKeys.empty()) {
            outVerts4.resize((size_t)safeCount * 4);
            uint32_t rng = 0x85EBCA6Bu;
            for (int i = 0; i < safeCount; ++i) {
                double u = ((double)i + (double)xorshiftFloat(rng)) / (double)safeCount * totalLen;
                auto it = std::lower_bound(lenCdf.begin(), lenCdf.end(), u);
                size_t ei = (it == lenCdf.end()) ? (edgeKeys.size() - 1) : (size_t)(it - lenCdf.begin());
                const Vec3f& a = rawVerts[(uint32_t)(edgeKeys[ei] >> 32)];
                const Vec3f& b = rawVerts[(uint32_t)(edgeKeys[ei] & 0xFFFFFFFFu)];
                float t = xorshiftFloat(rng);
                float px = a.x + (b.x - a.x) * t;
                float py = a.y + (b.y - a.y) * t;
                float pz = a.z + (b.z - a.z) * t;
                outVerts4[(size_t)i * 4 + 0] = (px - ioCx) * ioInvE;
                outVerts4[(size_t)i * 4 + 1] = (py - ioCy) * ioInvE;
                outVerts4[(size_t)i * 4 + 2] = (pz - ioCz) * ioInvE;
                outVerts4[(size_t)i * 4 + 3] = 1.0f;
            }
            return true;
        }
    }

    // OBJ_SAMPLE_VERTICES (또는 면 정보가 없는 .obj 폴백)
    size_t rawCount = rawVerts.size();
    size_t targetCount = std::min<size_t>(rawCount, (size_t)MAX_TOTAL_PARTICLES);
    outVerts4.resize(targetCount * 4);
    for (size_t i = 0; i < targetCount; ++i) {
        size_t srcIdx = (targetCount == rawCount)
            ? i
            : std::min<size_t>(rawCount - 1, (size_t)((double)i * (double)rawCount / (double)targetCount));
        const Vec3f& v = rawVerts[srcIdx];
        outVerts4[i * 4 + 0] = (v.x - ioCx) * ioInvE;
        outVerts4[i * 4 + 1] = (v.y - ioCy) * ioInvE;
        outVerts4[i * 4 + 2] = (v.z - ioCz) * ioInvE;
        outVerts4[i * 4 + 3] = 1.0f;
    }
    return true;
}

inline bool LoadObjModelFromPath(const std::string& path, bool switchForm = true) {
    if (path.empty()) return false;

    float cx = 0.0f, cy = 0.0f, cz = 0.0f, invE = 1.0f;
    size_t rawCount = 0, triCount = 0;
    std::vector<float> sampledVerts;
    if (!ParseAndSampleObjMesh(path, u_obj_sample_mode, u_obj_surface_count, false, cx, cy, cz, invE, sampledVerts, &rawCount, &triCount)) {
        g_ErrorMessage = std::string(Tr("3D OBJ 파일을 열 수 없거나 유효한 정점이 없습니다:\n",
            "Failed to open 3D OBJ file or no valid vertices found:\n")) + path;
        g_ShowError = true;
        return false;
    }

    g_ObjNormalizedVerts = std::move(sampledVerts);
    g_ObjVertexCount = (int)(g_ObjNormalizedVerts.size() / 4);
    u_obj_file_path = path;
    if (switchForm) {
        u_base_form_type = FORM_OBJ_MODEL;
    }
    auto seqPaths = DiscoverObjSequencePaths(path);
    g_ObjSequenceCount = (int)seqPaths.size();
    g_ObjSequenceCurFrame = 0;
    if (!g_FormLayers.empty() && active_form_layer_idx >= 0 && active_form_layer_idx < (int)g_FormLayers.size()) {
        auto& activeL = g_FormLayers[active_form_layer_idx];
        activeL.objFilePath = path;
        if (switchForm) activeL.baseFormType = FORM_OBJ_MODEL;
        activeL.objSampleMode = u_obj_sample_mode;
        activeL.objSurfaceCount = u_obj_surface_count;
        activeL.objSequenceEnabled = u_obj_sequence_enabled;
        activeL.objSequenceFps = u_obj_sequence_fps;
        activeL.objSequenceLoop = u_obj_sequence_loop;
        // 해당 레이어 GPU OBJ 캐시 강제 갱신
        if (g_ActiveCompIdx >= 0 && g_ActiveCompIdx < MAX_COMPOSITIONS && active_form_layer_idx < MAX_FORM_LAYERS) {
            auto& gc = g_CompLayerGpu[g_ActiveCompIdx][active_form_layer_idx];
            gc.loadedObjPath.clear();
            gc.objSeqFrameCache.clear();
            gc.objSeqCacheOrder.clear();
            gc.objSeqCurFrame = -1;
        }
    }
    RebuildParticleBuffer();

    char msgBuf[224];
    if (g_ObjSequenceCount > 1) {
        snprintf(msgBuf, sizeof(msgBuf), "%s %d pts (%d seq frames)",
            Tr("OBJ 모델 로드 완료:", "Loaded OBJ Model:"), g_ObjVertexCount, g_ObjSequenceCount);
    }
    else {
        snprintf(msgBuf, sizeof(msgBuf), "%s %d pts (raw %zu v / %zu f)",
            Tr("OBJ 모델 로드 완료:", "Loaded OBJ Model:"), g_ObjVertexCount, rawCount, triCount);
    }
    g_SaveStatusText = msgBuf;
    g_SaveStatusTimer = 3.0f;
    return true;
}

inline void ApplyVsyncSetting() {
    if (g_Window) {
        glfwSwapInterval(u_vsync_enabled ? 1 : 0);
    }
}

inline void CleanupFboPool() {
    for (int i = 0; i < FBO_POOL_CAPACITY; ++i) {
        FboPoolSlot& s = g_MainFboPool[i];
        if (s.hdrFBO) glDeleteFramebuffers(1, &s.hdrFBO);
        if (s.colorBuffers[0]) glDeleteTextures(2, s.colorBuffers);
        if (s.depthRBO) glDeleteRenderbuffers(1, &s.depthRBO);
        if (s.exportFBO) glDeleteFramebuffers(1, &s.exportFBO);
        if (s.exportTex) glDeleteTextures(1, &s.exportTex);
        s = FboPoolSlot{};
        BlurPoolSlot& b = g_BlurFboPool[i];
        if (b.pingpongFBO[0]) glDeleteFramebuffers(2, b.pingpongFBO);
        if (b.pingpongColorbuffers[0]) glDeleteTextures(2, b.pingpongColorbuffers);
        b = BlurPoolSlot{};
    }
    hdrFBO = 0; colorBuffers[0] = colorBuffers[1] = 0; depthRBO = 0;
    exportFBO = 0; exportTex = 0;
    pingpongFBO[0] = pingpongFBO[1] = 0;
    pingpongColorbuffers[0] = pingpongColorbuffers[1] = 0;
    current_fbo_w = current_fbo_h = 0;
    current_blur_w = current_blur_h = 0;
}

// Part A-1: 4슬롯 GPU FBO 캐시 풀 — 적응형 해상도 Full<->Half<->Quarter 전환 시 재할당 스톨(0.1~0.2초) 완전 제거
inline void ResizeFBO(int w, int h, int blurW = 0, int blurH = 0) {
    if (blurW <= 0) blurW = w;
    if (blurH <= 0) blurH = h;
    bool mainChanged = (w != current_fbo_w || h != current_fbo_h || hdrFBO == 0 || exportFBO == 0);
    bool blurChanged = (blurW != current_blur_w || blurH != current_blur_h || pingpongFBO[0] == 0);
    if (!mainChanged && !blurChanged) return;

    ++g_FboPoolTick;

    if (mainChanged) {
        int hitIdx = -1;
        int evictIdx = 0;
        uint64_t oldestTick = UINT64_MAX;
        for (int i = 0; i < FBO_POOL_CAPACITY; ++i) {
            if (g_MainFboPool[i].hdrFBO != 0 && g_MainFboPool[i].w == w && g_MainFboPool[i].h == h) {
                hitIdx = i;
                break;
            }
            if (g_MainFboPool[i].hdrFBO == 0) {
                evictIdx = i;
                oldestTick = 0;
            }
            else if (g_MainFboPool[i].lastUsedTick < oldestTick) {
                oldestTick = g_MainFboPool[i].lastUsedTick;
                evictIdx = i;
            }
        }
        int useIdx = (hitIdx >= 0) ? hitIdx : evictIdx;
        FboPoolSlot& s = g_MainFboPool[useIdx];
        if (hitIdx < 0) {
            if (s.hdrFBO) glDeleteFramebuffers(1, &s.hdrFBO);
            if (s.colorBuffers[0]) glDeleteTextures(2, s.colorBuffers);
            if (s.depthRBO) glDeleteRenderbuffers(1, &s.depthRBO);
            if (s.exportFBO) glDeleteFramebuffers(1, &s.exportFBO);
            if (s.exportTex) glDeleteTextures(1, &s.exportTex);
            s = FboPoolSlot{};
            s.w = w; s.h = h;

            glGenFramebuffers(1, &s.hdrFBO); glBindFramebuffer(GL_FRAMEBUFFER, s.hdrFBO);
            glGenTextures(2, s.colorBuffers);
            for (int i = 0; i < 2; i++) {
                glBindTexture(GL_TEXTURE_2D, s.colorBuffers[i]);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, NULL);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, s.colorBuffers[i], 0);
            }
            glGenRenderbuffers(1, &s.depthRBO); glBindRenderbuffer(GL_RENDERBUFFER, s.depthRBO);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s.depthRBO);
            unsigned int attachments[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 }; glDrawBuffers(2, attachments);

            glGenFramebuffers(1, &s.exportFBO); glBindFramebuffer(GL_FRAMEBUFFER, s.exportFBO); glGenTextures(1, &s.exportTex);
            glBindTexture(GL_TEXTURE_2D, s.exportTex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s.exportTex, 0);
        }
        s.lastUsedTick = g_FboPoolTick;
        current_fbo_w = w; current_fbo_h = h;
        hdrFBO = s.hdrFBO;
        colorBuffers[0] = s.colorBuffers[0];
        colorBuffers[1] = s.colorBuffers[1];
        depthRBO = s.depthRBO;
        exportFBO = s.exportFBO;
        exportTex = s.exportTex;
    }

    if (blurChanged) {
        int hitIdx = -1;
        int evictIdx = 0;
        uint64_t oldestTick = UINT64_MAX;
        for (int i = 0; i < FBO_POOL_CAPACITY; ++i) {
            if (g_BlurFboPool[i].pingpongFBO[0] != 0 && g_BlurFboPool[i].w == blurW && g_BlurFboPool[i].h == blurH) {
                hitIdx = i;
                break;
            }
            if (g_BlurFboPool[i].pingpongFBO[0] == 0) {
                evictIdx = i;
                oldestTick = 0;
            }
            else if (g_BlurFboPool[i].lastUsedTick < oldestTick) {
                oldestTick = g_BlurFboPool[i].lastUsedTick;
                evictIdx = i;
            }
        }
        int useIdx = (hitIdx >= 0) ? hitIdx : evictIdx;
        BlurPoolSlot& b = g_BlurFboPool[useIdx];
        if (hitIdx < 0) {
            if (b.pingpongFBO[0]) glDeleteFramebuffers(2, b.pingpongFBO);
            if (b.pingpongColorbuffers[0]) glDeleteTextures(2, b.pingpongColorbuffers);
            b = BlurPoolSlot{};
            b.w = blurW; b.h = blurH;

            glGenFramebuffers(2, b.pingpongFBO); glGenTextures(2, b.pingpongColorbuffers);
            for (int i = 0; i < 2; i++) {
                glBindFramebuffer(GL_FRAMEBUFFER, b.pingpongFBO[i]); glBindTexture(GL_TEXTURE_2D, b.pingpongColorbuffers[i]);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, blurW, blurH, 0, GL_RGBA, GL_FLOAT, NULL);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, b.pingpongColorbuffers[i], 0);
            }
        }
        b.lastUsedTick = g_FboPoolTick;
        current_blur_w = blurW; current_blur_h = blurH;
        pingpongFBO[0] = b.pingpongFBO[0];
        pingpongFBO[1] = b.pingpongFBO[1];
        pingpongColorbuffers[0] = b.pingpongColorbuffers[0];
        pingpongColorbuffers[1] = b.pingpongColorbuffers[1];
    }
}

inline void ApplyWindowDwmTheme(GLFWwindow* win) {
    if (!win) return;
    HWND hwnd = glfwGetWin32Window(win);
    if (!hwnd) return;
    const StudioThemePalette& T = GetTheme();
    BOOL useDark = T.isLight ? FALSE : TRUE;
    // Windows 10 20H1+ (20) & older Win10 fallback (19)
    if (FAILED(DwmSetWindowAttribute(hwnd, 20, &useDark, sizeof(useDark)))) {
        DwmSetWindowAttribute(hwnd, 19, &useDark, sizeof(useDark));
    }
    // Windows 11 둥근 모서리 (전체화면 시에는 직각으로 밀착해 1px 틈새 방지)
    DWORD cornerPref = isMonitorFullscreen ? 1u /*DWMWCP_DONOTROUND*/ : 2u /*DWMWCP_ROUND*/;
    DwmSetWindowAttribute(hwnd, 33, &cornerPref, sizeof(cornerPref));

    // Windows 11 타이틀바·외곽선 색상을 현재 Dark/Light 테마 팔레트와 동기화 (COLORREF = 0x00BBGGRR)
    ImVec4 cap = ColU32ToVec4(T.panelBg);
    COLORREF captionRef = RGB((BYTE)(cap.x * 255.0f), (BYTE)(cap.y * 255.0f), (BYTE)(cap.z * 255.0f));
    DwmSetWindowAttribute(hwnd, 35, &captionRef, sizeof(captionRef));
    ImVec4 brd = ColU32ToVec4(T.border);
    COLORREF borderRef = RGB((BYTE)(brd.x * 255.0f), (BYTE)(brd.y * 255.0f), (BYTE)(brd.z * 255.0f));
    DwmSetWindowAttribute(hwnd, 34, &borderRef, sizeof(borderRef));
}

inline void ApplyStudioTheme() {
    const StudioThemePalette& T = GetTheme();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = isMonitorFullscreen ? 0.0f : 8.0f;
    style.ChildRounding = 7.0f;
    style.FrameRounding = 6.0f;
    style.PopupRounding = 8.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding = 5.0f;
    style.TabRounding = 6.0f;
    style.WindowPadding = ImVec2(12.0f, 11.0f);
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 7.0f);
    style.ItemInnerSpacing = ImVec2(7.0f, 5.0f);
    style.ScrollbarSize = 11.0f;
    style.GrabMinSize = 12.0f;
    style.DisplaySafeAreaPadding = ImVec2(0.0f, 0.0f);
    style.DisplayWindowPadding = ImVec2(0.0f, 0.0f);
    style.WindowBorderSize = isMonitorFullscreen ? 0.0f : 1.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text]                 = ColU32ToVec4(T.textPrimary);
    colors[ImGuiCol_TextDisabled]         = ColU32ToVec4(T.textDisabled);
    colors[ImGuiCol_WindowBg]             = ColU32ToVec4(T.glassWindowBg);
    colors[ImGuiCol_ChildBg]              = ColU32ToVec4(T.depth0);
    colors[ImGuiCol_PopupBg]              = ColU32ToVec4(T.glassPopupBg);
    colors[ImGuiCol_Border]               = ColU32ToVec4(T.depth3Border);
    colors[ImGuiCol_BorderShadow]         = ColU32ToVec4(T.glassShadow);
    colors[ImGuiCol_FrameBg]              = ColU32ToVec4(T.depth3);
    colors[ImGuiCol_FrameBgHovered]       = ColU32ToVec4(T.depth1);
    colors[ImGuiCol_FrameBgActive]        = ColU32ToVec4(T.isLight ? T.sliderGrab : T.depth2);
    colors[ImGuiCol_TitleBg]              = ColU32ToVec4(T.canvasBg);
    colors[ImGuiCol_TitleBgActive]        = ColU32ToVec4(T.depth1);
    colors[ImGuiCol_TitleBgCollapsed]     = ColU32ToVec4(T.canvasBg);
    colors[ImGuiCol_MenuBarBg]            = ColU32ToVec4(T.depth0);
    colors[ImGuiCol_ScrollbarBg]          = ColU32ToVec4(T.depth3);
    colors[ImGuiCol_ScrollbarGrab]        = ColU32ToVec4(T.sliderGrab);
    colors[ImGuiCol_ScrollbarGrabHovered] = ColU32ToVec4(T.sliderGrabHover);
    colors[ImGuiCol_ScrollbarGrabActive]  = ColU32ToVec4(T.sliderGrabActive);
    colors[ImGuiCol_CheckMark]            = ColU32ToVec4(T.isLight ? T.textPrimary : T.accent);
    colors[ImGuiCol_SliderGrab]           = ColU32ToVec4(T.sliderGrab);
    colors[ImGuiCol_SliderGrabActive]     = ColU32ToVec4(T.sliderGrabActive);
    colors[ImGuiCol_Button]               = ColU32ToVec4(T.depth1);
    colors[ImGuiCol_ButtonHovered]        = ColU32ToVec4(T.isLight ? T.sliderGrab : T.depth2);
    colors[ImGuiCol_ButtonActive]         = ColU32ToVec4(T.isLight ? T.sliderGrabActive : T.tintAccentBg);
    colors[ImGuiCol_Header]               = ColU32ToVec4(T.depth1);
    colors[ImGuiCol_HeaderHovered]        = ColU32ToVec4(T.isLight ? T.sliderGrab : T.depth2);
    colors[ImGuiCol_HeaderActive]         = ColU32ToVec4(T.isLight ? T.sliderGrabHover : T.tintAccentBg);
    colors[ImGuiCol_Separator]            = ColU32ToVec4(T.depth3Border);
    colors[ImGuiCol_SeparatorHovered]     = ColU32ToVec4(T.accentHover);
    colors[ImGuiCol_SeparatorActive]      = ColU32ToVec4(T.accentActive);
    colors[ImGuiCol_ResizeGrip]           = ImVec4(ColU32ToVec4(T.accent).x, ColU32ToVec4(T.accent).y, ColU32ToVec4(T.accent).z, 0.24f);
    colors[ImGuiCol_ResizeGripHovered]    = ImVec4(ColU32ToVec4(T.accent).x, ColU32ToVec4(T.accent).y, ColU32ToVec4(T.accent).z, 0.55f);
    colors[ImGuiCol_ResizeGripActive]     = ColU32ToVec4(T.accentActive);
    colors[ImGuiCol_Tab]                  = ColU32ToVec4(T.depth0);
    colors[ImGuiCol_TabHovered]           = ColU32ToVec4(T.isLight ? T.sliderGrabHover : T.depth2);
    colors[ImGuiCol_TabActive]            = ColU32ToVec4(T.isLight ? T.sliderGrab : T.tintAccentBg);
    colors[ImGuiCol_TextSelectedBg]       = T.isLight ? ImVec4(0.76f, 0.80f, 0.85f, 0.48f) : ImVec4(ColU32ToVec4(T.accent).x, ColU32ToVec4(T.accent).y, ColU32ToVec4(T.accent).z, 0.26f);
    colors[ImGuiCol_NavHighlight]         = ColU32ToVec4(T.accent);
    colors[ImGuiCol_ModalWindowDimBg]     = T.isLight ? ImVec4(0.11f, 0.15f, 0.20f, 0.24f) : ImVec4(0.03f, 0.04f, 0.06f, 0.54f);

    ApplyWindowDwmTheme(g_Window);
}

inline void SetupMaterialDesignStyle() {
    ApplyStudioTheme();
}

inline std::string GetAppSettingsFilePath() {
    char exePath[MAX_PATH] = { 0 };
    DWORD len = GetModuleFileNameA(NULL, exePath, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        std::string s(exePath);
        size_t pos = s.find_last_of("\\/");
        if (pos != std::string::npos) return s.substr(0, pos + 1) + "aethervision_settings.ini";
    }
    return "aethervision_settings.ini";
}

inline void SaveAppSettings() {
    std::ofstream f(GetAppSettingsFilePath(), std::ios::trunc);
    if (!f.is_open()) return;
    f << "App_Theme = " << u_app_theme << "\n";
    f << "App_Language = " << u_app_language << "\n";
    f << "Spacebar_Behavior = " << u_spacebar_behavior << "\n";
    f << "Render_Backend = " << u_render_backend_idx << "\n";
    f << "Render_Chroma = " << u_render_chroma_idx << "\n";
    f << "Gpu_Perf_Profile = " << u_gpu_perf_profile << "\n";
    f << "Preview_Res_Scale = " << u_preview_res_scale << "\n";
    f << "Adaptive_Res = " << (u_adaptive_res ? 1 : 0) << "\n";
    f << "Preview_Glow_Scale = " << u_preview_glow_scale << "\n";
    f << "Preview_Particle_Density = " << u_preview_particle_density << "\n";
    f << "Preview_Fps_Limit = " << u_preview_fps_limit << "\n";
    f << "Vsync_Enabled = " << (u_vsync_enabled ? 1 : 0) << "\n";
    f << "Idle_Throttle = " << (u_idle_throttle ? 1 : 0) << "\n";
    f << "Cpu_Core_Limit = " << u_cpu_core_limit_idx << "\n";
    f << "Process_Priority = " << u_process_priority_idx << "\n";
    f << "Show_Perf_Hud = " << (u_show_perf_hud ? 1 : 0) << "\n";
    f << "Monitor_Vst_Audio = " << (u_monitor_vst_audio ? 1 : 0) << "\n";
    f << "Advanced_Mode = " << (u_advanced_mode ? 1 : 0) << "\n";
}

inline void LoadAppSettings() {
    std::ifstream f(GetAppSettingsFilePath());
    if (!f.is_open()) {
        u_monitor_vst_audio = false;
        g_ActivePreviewScaleIdx = u_preview_res_scale;
        return;
    }
    bool hasMonitorVst = false;
    std::string line;
    while (std::getline(f, line)) {
        size_t eqPos = line.find(" = ");
        if (eqPos == std::string::npos) continue;
        std::string key = line.substr(0, eqPos);
        int val = std::atoi(line.substr(eqPos + 3).c_str());
        if (key == "App_Theme") u_app_theme = std::clamp(val, 0, 1);
        else if (key == "App_Language") u_app_language = std::clamp(val, 0, 1);
        else if (key == "Spacebar_Behavior") u_spacebar_behavior = std::clamp(val, 0, 1);
        else if (key == "Render_Backend") u_render_backend_idx = std::clamp(val, 0, 1);
        else if (key == "Render_Chroma") u_render_chroma_idx = std::clamp(val, 0, 1);
        else if (key == "Gpu_Perf_Profile") u_gpu_perf_profile = std::clamp(val, 0, 3);
        else if (key == "Preview_Res_Scale") u_preview_res_scale = std::clamp(val, 0, 3);
        else if (key == "Adaptive_Res") u_adaptive_res = (val != 0);
        else if (key == "Preview_Glow_Scale") u_preview_glow_scale = std::clamp(val, 0, 2);
        else if (key == "Preview_Particle_Density") u_preview_particle_density = std::clamp(val, 0, 2);
        else if (key == "Preview_Fps_Limit") u_preview_fps_limit = std::clamp(val, 0, 3);
        else if (key == "Vsync_Enabled") u_vsync_enabled = (val != 0);
        else if (key == "Idle_Throttle") u_idle_throttle = (val != 0);
        else if (key == "Cpu_Core_Limit") u_cpu_core_limit_idx = std::clamp(val, 0, 3);
        else if (key == "Process_Priority") u_process_priority_idx = std::clamp(val, 0, 2);
        else if (key == "Show_Perf_Hud") u_show_perf_hud = (val != 0);
        else if (key == "Monitor_Vst_Audio") { u_monitor_vst_audio = (val != 0); hasMonitorVst = true; }
        else if (key == "Advanced_Mode") u_advanced_mode = (val != 0);
    }
    if (!hasMonitorVst) u_monitor_vst_audio = false;
    g_ActivePreviewScaleIdx = u_preview_res_scale;
}

// 공통 트랜스포트 제어 (Play / Pause / Stop 3버튼 및 Spacebar 동작 통일)
inline void TransportPlay() {
    currentMode = MODE_MEDIA;
    SyncAudioPlaybackSpans();
    if (!isMediaPlaying.load(std::memory_order_relaxed)) {
        double sr = (double)std::max(1, audioSampleRate.load(std::memory_order_relaxed));
        double masterDur = ComputeMasterTimelineDurationSec();
        ma_uint64 endFrames = (ma_uint64)std::max<long long>(1LL, std::llround(std::max(1.0, masterDur) * sr));
        ma_uint64 cur = timeline_pos.load(std::memory_order_relaxed);
        bool loopOn = g_LoopEnabledAtomic.load(std::memory_order_acquire);
        ma_uint64 loopStartF = g_LoopStartFrameAtomic.load(std::memory_order_relaxed);
        ma_uint64 loopEndF = g_LoopEndFrameAtomic.load(std::memory_order_relaxed);
        if (loopOn && loopEndF > loopStartF) {
            if (cur >= loopEndF || cur < loopStartF) {
                cur = loopStartF;
                timeline_pos.store(cur, std::memory_order_relaxed);
            }
        }
        else if (cur >= endFrames) {
            cur = 0;
            timeline_pos.store(0, std::memory_order_relaxed);
        }
        g_LastPlayStartFrame = cur;
        isMediaPlaying.store(true, std::memory_order_relaxed);
    }
}

inline void TransportPause() {
    isMediaPlaying.store(false, std::memory_order_relaxed);
}

inline void TransportStop(bool forceZero = false) {
    bool wasPlaying = isMediaPlaying.exchange(false, std::memory_order_relaxed);
    ma_uint64 cur = timeline_pos.load(std::memory_order_relaxed);
    if (!forceZero && wasPlaying && g_LastPlayStartFrame > 0 && cur != g_LastPlayStartFrame) {
        timeline_pos.store(g_LastPlayStartFrame, std::memory_order_relaxed);
    }
    else {
        timeline_pos.store(0, std::memory_order_relaxed);
        g_LastPlayStartFrame = 0;
    }
    current_bass.store(0.0f, std::memory_order_relaxed);
    meter_in.store(0.0f, std::memory_order_relaxed);
    meter_out.store(0.0f, std::memory_order_relaxed);
    meter_gr.store(1.0f, std::memory_order_relaxed);
    lim_env = 0.0f;
    ResetAllTrackMeters();
    std::fill_n(lim_hist_in, LIM_HIST_SIZE, 0.0f);
    std::fill_n(lim_hist_out, LIM_HIST_SIZE, 0.0f);
    std::fill_n(lim_hist_gr, LIM_HIST_SIZE, 1.0f);
}

inline FILE* OpenHiddenPipe(const char* command, const char* mode, HANDLE* outProcess = nullptr) {
    SECURITY_ATTRIBUTES saAttr = { sizeof(SECURITY_ATTRIBUTES), NULL, TRUE };
    HANDLE hRd = NULL, hWr = NULL;
    if (!CreatePipe(&hRd, &hWr, &saAttr, 0)) return nullptr;
    SetHandleInformation(hRd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOA si = { sizeof(STARTUPINFOA) };
    si.hStdError = hWr; si.hStdOutput = hWr; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = { 0 };
    char cmdLine[2048]; snprintf(cmdLine, sizeof(cmdLine), "cmd.exe /c %s", command);
    if (!CreateProcessA(NULL, cmdLine, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) { CloseHandle(hRd); CloseHandle(hWr); return nullptr; }
    CloseHandle(hWr); CloseHandle(pi.hThread);
    if (outProcess) *outProcess = pi.hProcess; else CloseHandle(pi.hProcess);
    int fd = _open_osfhandle((intptr_t)hRd, _O_RDONLY | _O_BINARY);
    return (fd != -1) ? _fdopen(fd, mode) : nullptr;
}

// ====================================================================================
// --- Part A: 다중 독립 미디어 애셋 매니저 (정지 이미지 공유 캐시 + 레이어별 독립 비디오 디코더) ---
// ====================================================================================
inline bool IsVideoFileExtension(const std::string& path) {
    size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = path.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    return (ext == ".mp4" || ext == ".mov" || ext == ".avi" || ext == ".mkv" || ext == ".webm" || ext == ".m4v" || ext == ".wmv");
}

inline bool IsImageFileExtension(const std::string& path) {
    size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = path.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    return (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".webp" || ext == ".tga");
}

inline GLuint AcquireCachedImageTexture(const std::string& path, int& outW, int& outH) {
    outW = 0; outH = 0;
    if (path.empty()) return 0;
    auto it = g_MediaAssetCache.images.find(path);
    if (it != g_MediaAssetCache.images.end() && it->second.valid && it->second.tex != 0) {
        outW = it->second.width;
        outH = it->second.height;
        return it->second.tex;
    }

    int w = 0, h = 0, nrChannels = 0;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &nrChannels, 4);
    if (!data || w <= 0 || h <= 0) {
        if (data) stbi_image_free(data);
        return 0;
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    stbi_image_free(data);

    CachedImageAsset asset;
    asset.tex = tex;
    asset.width = w;
    asset.height = h;
    asset.refCount = 1;
    asset.valid = true;
    g_MediaAssetCache.images[path] = asset;
    outW = w; outH = h;
    return tex;
}

inline bool ProbeVideoFileMetadata(const std::string& path, VideoMetaInfo& outMeta) {
    outMeta = VideoMetaInfo{};
    if (path.empty()) return false;
    auto it = g_MediaAssetCache.videoMeta.find(path);
    if (it != g_MediaAssetCache.videoMeta.end() && it->second.valid) {
        outMeta = it->second;
        return true;
    }

    char probeCmd[2048];
    snprintf(probeCmd, sizeof(probeCmd),
        "ffprobe -v error -select_streams v:0 -show_entries stream=width,height,r_frame_rate,duration -show_entries format=duration -of default=noprint_wrappers=1 \"%s\"",
        path.c_str());
    FILE* probePipe = OpenHiddenPipe(probeCmd, "r");
    if (!probePipe) return false;

    int w = 0, h = 0;
    double fps = 30.0;
    double dur = 0.0;
    char lineBuf[256] = { 0 };
    while (fgets(lineBuf, sizeof(lineBuf), probePipe)) {
        if (std::strncmp(lineBuf, "width=", 6) == 0) w = std::atoi(lineBuf + 6);
        else if (std::strncmp(lineBuf, "height=", 7) == 0) h = std::atoi(lineBuf + 7);
        else if (std::strncmp(lineBuf, "r_frame_rate=", 13) == 0) {
            int num = 0, den = 1;
            if (sscanf(lineBuf + 13, "%d/%d", &num, &den) == 2 && num > 0 && den > 0) {
                fps = std::clamp((double)num / (double)den, 1.0, 240.0);
            }
            else {
                double f = std::atof(lineBuf + 13);
                if (f >= 1.0 && f <= 240.0) fps = f;
            }
        }
        else if (std::strncmp(lineBuf, "duration=", 9) == 0) {
            double d = std::atof(lineBuf + 9);
            if (d > 0.01 && (dur <= 0.01 || d > dur)) dur = d;
        }
    }
    fclose(probePipe);

    if (w <= 0 || h <= 0) return false;
    if (dur <= 0.01) dur = 16.0;
    outMeta.width = w;
    outMeta.height = h;
    outMeta.fps = fps;
    outMeta.durationSec = dur;
    outMeta.valid = true;
    g_MediaAssetCache.videoMeta[path] = outMeta;
    return true;
}

// Part A-1: 비디오 프레임 디코딩 내부 헬퍼 (백그라운드 워커 스레드 & 오프라인 Export 공용 — 메인 스레드 블로킹 제로)
inline bool DecodeVideoFrameToBuffer(VideoStreamDecoderState& dec, double targetSec, bool reverseMode, bool loopMode, bool isOfflineExport, std::vector<uint8_t>& outRgb) {
    size_t fBytes = (size_t)dec.width * (size_t)dec.height * 3;
    if (fBytes == 0 || dec.path.empty()) return false;
    if (outRgb.size() != fBytes) outRgb.resize(fBytes);
    double frameStepSec = 1.0 / std::clamp(dec.fps, 1.0, 120.0);

    char vfOpt[128] = "";
    if (dec.workerScaleToDim && dec.workerFlipV) snprintf(vfOpt, sizeof(vfOpt), "-vf \"scale=%d:%d,vflip\"", dec.width, dec.height);
    else if (dec.workerScaleToDim) snprintf(vfOpt, sizeof(vfOpt), "-vf \"scale=%d:%d\"", dec.width, dec.height);
    else if (dec.workerFlipV) snprintf(vfOpt, sizeof(vfOpt), "-vf vflip");

    if (reverseMode) {
        dec.ClosePipe();
        double chunkEnd = dec.revChunkStartSec + (double)(dec.revChunkFrames.empty() ? 0 : (dec.revChunkFrames.size() - 1)) * std::max(1e-4, dec.revChunkStepSec);
        bool inChunk = (!dec.revChunkFrames.empty() && targetSec >= dec.revChunkStartSec - frameStepSec * 0.55 && targetSec <= chunkEnd + frameStepSec * 0.55);
        if (!inChunk) {
            size_t memCapFrames = std::max<size_t>(4, (size_t)(64 * 1024 * 1024) / std::max<size_t>(1, fBytes));
            int chunkFrames = (int)std::min<size_t>(36, memCapFrames);
            double chunkStart = std::max(0.0, targetSec - (double)(chunkFrames - 1) * frameStepSec);
            dec.revChunkFrames.clear();
            dec.revChunkStartSec = chunkStart;
            dec.revChunkStepSec = frameStepSec;

            char cmd[2048];
            snprintf(cmd, sizeof(cmd),
                "ffmpeg -v error -ss %.4f -i \"%s\" -frames:v %d %s -f image2pipe -pix_fmt rgb24 -vcodec rawvideo -an -",
                chunkStart, dec.path.c_str(), chunkFrames, vfOpt);
            HANDLE hTmp = NULL;
            FILE* tmpPipe = OpenHiddenPipe(cmd, "rb", &hTmp);
            if (tmpPipe) {
                dec.revChunkFrames.reserve((size_t)chunkFrames);
                for (int fi = 0; fi < chunkFrames; ++fi) {
                    std::vector<uint8_t> fb(fBytes);
                    size_t got = fread(fb.data(), 1, fBytes, tmpPipe);
                    if (got == fBytes) dec.revChunkFrames.push_back(std::move(fb));
                    else break;
                }
                if (hTmp) { TerminateProcess(hTmp, 0); CloseHandle(hTmp); }
                fclose(tmpPipe);
            }
        }
        if (!dec.revChunkFrames.empty()) {
            int idx = (int)std::llround((targetSec - dec.revChunkStartSec) / std::max(1e-4, dec.revChunkStepSec));
            idx = std::clamp(idx, 0, (int)dec.revChunkFrames.size() - 1);
            std::memcpy(outRgb.data(), dec.revChunkFrames[idx].data(), fBytes);
            return true;
        }
        return false;
    }

    if (!dec.revChunkFrames.empty()) {
        dec.revChunkFrames.clear();
        dec.revChunkStartSec = -1.0;
    }

    auto openAndReadFirst = [&](double seekSec) -> bool {
        dec.ClosePipe();
        char cmd[2048];
        snprintf(cmd, sizeof(cmd),
            "ffmpeg -v error -ss %.4f -i \"%s\" %s -f image2pipe -pix_fmt rgb24 -vcodec rawvideo -an -",
            std::max(0.0, seekSec), dec.path.c_str(), vfOpt);
        dec.pipe = OpenHiddenPipe(cmd, "rb", &dec.hProc);
        if (!dec.pipe) return false;
        size_t got = fread(dec.frameBuf.data(), 1, fBytes, dec.pipe);
        if (got == fBytes) {
            dec.pipeCurrentSec = seekSec;
            std::memcpy(outRgb.data(), dec.frameBuf.data(), fBytes);
            return true;
        }
        dec.ClosePipe();
        return false;
    };

    double maxForwardJump = isOfflineExport ? 0.35 : 0.75;
    bool needSeek = (!dec.pipe) || (dec.pipeCurrentSec < -0.5)
        || (targetSec < dec.pipeCurrentSec - frameStepSec * 1.25)
        || (targetSec > dec.pipeCurrentSec + maxForwardJump);

    if (needSeek) {
        return openAndReadFirst(targetSec);
    }

    if (targetSec >= dec.pipeCurrentSec + frameStepSec * 0.55) {
        int maxReads = isOfflineExport ? 24 : 10;
        int reads = 0;
        bool gotNew = false;
        while (reads < maxReads && dec.pipe && dec.pipeCurrentSec + frameStepSec * 0.55 <= targetSec) {
            size_t got = fread(dec.frameBuf.data(), 1, fBytes, dec.pipe);
            if (got == fBytes) {
                dec.pipeCurrentSec += frameStepSec;
                gotNew = true;
                ++reads;
            }
            else {
                dec.ClosePipe();
                if (loopMode) {
                    return openAndReadFirst(targetSec);
                }
                break;
            }
        }
        if (gotNew) {
            std::memcpy(outRgb.data(), dec.frameBuf.data(), fBytes);
            return true;
        }
    }
    return false;
}

inline void EnsureAsyncVideoWorkerRunning(VideoStreamDecoderState& dec) {
    if (dec.workerRunning && dec.workerThread.joinable()) return;
    dec.workerStop = false;
    dec.workerRunning = true;
    dec.workerThread = std::thread([&dec]() {
        std::vector<uint8_t> workBuf;
        double lastDecodedSec = -999.0;
        bool lastDecodedRev = false;
        while (true) {
            double reqSec = 0.0;
            bool reqRev = false;
            bool reqLoop = true;
            {
                std::unique_lock<std::mutex> lk(dec.workerMutex);
                dec.workerCv.wait(lk, [&]() {
                    return dec.workerStop || dec.workerReqValid;
                });
                if (dec.workerStop) break;
                reqSec = dec.workerReqTargetSec;
                reqRev = dec.workerReqReverse;
                reqLoop = dec.workerReqLoop;
                dec.workerReqValid = false;
            }
            double stepSec = 1.0 / std::clamp(dec.fps, 1.0, 120.0);
            if (lastDecodedSec >= -0.5 && reqRev == lastDecodedRev && std::abs(reqSec - lastDecodedSec) < stepSec * 0.25) {
                continue;
            }
            if (DecodeVideoFrameToBuffer(dec, reqSec, reqRev, reqLoop, false, workBuf)) {
                lastDecodedSec = reqSec;
                lastDecodedRev = reqRev;
                std::lock_guard<std::mutex> lk(dec.workerMutex);
                dec.asyncReadyBuf.swap(workBuf);
                dec.asyncReadySec = reqSec;
                dec.asyncFrameReady.store(true, std::memory_order_release);
            }
        }
        dec.ClosePipe();
    });
}

inline void PumpAsyncOrSyncVideoTexture(VideoStreamDecoderState& dec, double targetSec, bool reverseMode, bool loopMode, bool isOfflineExport) {
    size_t fBytes = (size_t)dec.width * (size_t)dec.height * 3;
    if (fBytes == 0) return;
    double frameStepSec = 1.0 / std::clamp(dec.fps, 1.0, 120.0);

    if (isOfflineExport) {
        // 오프라인 Export: 워커 정지 후 100% 프레임 정확 동기 디코딩
        if (dec.workerRunning) dec.StopWorker();
        if (!dec.hasUploadedFrame || std::abs(targetSec - dec.lastTargetSec) > frameStepSec * 0.20) {
            static std::vector<uint8_t> s_SyncBuf;
            if (DecodeVideoFrameToBuffer(dec, targetSec, reverseMode, loopMode, true, s_SyncBuf) && s_SyncBuf.size() == fBytes) {
                glBindTexture(GL_TEXTURE_2D, dec.tex);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, dec.width, dec.height, GL_RGB, GL_UNSIGNED_BYTE, s_SyncBuf.data());
                dec.hasUploadedFrame = true;
            }
        }
        dec.lastTargetSec = targetSec;
        return;
    }

    // 실시간 프리뷰: 백그라운드 워커에 요청만 전달하고, 준비된 최신 프레임만 Non-blocking 업로드 (0.2초 멈춤 제로!)
    EnsureAsyncVideoWorkerRunning(dec);
    if (dec.asyncFrameReady.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> lk(dec.workerMutex, std::try_to_lock);
        if (lk.owns_lock() && dec.asyncFrameReady.exchange(false, std::memory_order_acq_rel)) {
            if (dec.asyncReadyBuf.size() == fBytes) {
                glBindTexture(GL_TEXTURE_2D, dec.tex);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, dec.width, dec.height, GL_RGB, GL_UNSIGNED_BYTE, dec.asyncReadyBuf.data());
                dec.hasUploadedFrame = true;
            }
        }
    }

    bool shouldNotify = (!dec.hasUploadedFrame) || (std::abs(targetSec - dec.lastTargetSec) >= frameStepSec * 0.25);
    if (shouldNotify) {
        std::unique_lock<std::mutex> lk(dec.workerMutex, std::try_to_lock);
        if (lk.owns_lock()) {
            dec.workerReqTargetSec = targetSec;
            dec.workerReqReverse = reverseMode;
            dec.workerReqLoop = loopMode;
            dec.workerReqValid = true;
            dec.lastTargetSec = targetSec;
            lk.unlock();
            dec.workerCv.notify_one();
        }
    }
}

inline GLuint UpdateAndGetMediaLayerTexture(const FormLayer& layer, float mediaTimeSec, bool isOfflineExport, int& outW, int& outH) {
    outW = 0; outH = 0;
    if (layer.mediaPath.empty()) return 0;
    if (!layer.mediaIsVideo) {
        return AcquireCachedImageTexture(layer.mediaPath, outW, outH);
    }

    auto& decPtr = g_MediaAssetCache.videoDecoders[layer.layerId];
    if (!decPtr) decPtr = std::make_unique<VideoStreamDecoderState>();
    VideoStreamDecoderState& dec = *decPtr;

    if (dec.path != layer.mediaPath || dec.width <= 0 || dec.height <= 0 || dec.tex == 0) {
        dec.DestroyAll();
        dec.path = layer.mediaPath;
        dec.workerFlipV = true;
        dec.workerScaleToDim = false;
        VideoMetaInfo meta;
        if (!ProbeVideoFileMetadata(layer.mediaPath, meta)) return 0;
        dec.width = meta.width;
        dec.height = meta.height;
        dec.durationSec = meta.durationSec;
        dec.fps = std::clamp(meta.fps, 1.0, 120.0);
        dec.frameBuf.assign((size_t)dec.width * (size_t)dec.height * 3, 0);

        glGenTextures(1, &dec.tex);
        glBindTexture(GL_TEXTURE_2D, dec.tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, dec.width, dec.height, 0, GL_RGB, GL_UNSIGNED_BYTE, dec.frameBuf.data());
    }

    outW = dec.width;
    outH = dec.height;
    double frameStepSec = 1.0 / std::clamp(dec.fps, 1.0, 120.0);
    double targetSec = std::max(0.0, (double)mediaTimeSec);
    if (dec.durationSec > 0.05) {
        if (layer.mediaLoop) {
            targetSec = std::fmod(targetSec, dec.durationSec);
            if (targetSec < 0.0) targetSec += dec.durationSec;
        }
        else {
            targetSec = std::min(targetSec, std::max(0.0, dec.durationSec - frameStepSec));
        }
    }

    PumpAsyncOrSyncVideoTexture(dec, targetSec, layer.mediaReverse, layer.mediaLoop, isOfflineExport);
    return dec.tex;
}

// 3단계-B1: Animated Video Sprite 전용 레이어별 독립 비동기 비디오 텍스처 업데이터 (정방향 Top-Down UV)
inline GLuint UpdateAndGetSpriteVideoTexture(const FormLayer& layer, float timeSec, bool isOfflineExport, int& outW, int& outH) {
    outW = 0; outH = 0;
    if (!layer.spriteIsVideo || layer.spriteFilePath.empty()) return 0;

    int decKey = -(layer.layerId * 1000 + 7);
    auto& decPtr = g_MediaAssetCache.videoDecoders[decKey];
    if (!decPtr) decPtr = std::make_unique<VideoStreamDecoderState>();
    VideoStreamDecoderState& dec = *decPtr;

    if (dec.path != layer.spriteFilePath || dec.width <= 0 || dec.height <= 0 || dec.tex == 0) {
        dec.DestroyAll();
        dec.path = layer.spriteFilePath;
        dec.workerFlipV = false;
        dec.workerScaleToDim = true;
        VideoMetaInfo meta;
        if (!ProbeVideoFileMetadata(layer.spriteFilePath, meta)) return 0;
        int tw = meta.width, th = meta.height;
        if (tw > 512 || th > 512) {
            double sc = 512.0 / (double)std::max(tw, th);
            tw = std::max(2, ((int)std::round(tw * sc)) & ~1);
            th = std::max(2, ((int)std::round(th * sc)) & ~1);
        }
        dec.width = tw;
        dec.height = th;
        dec.durationSec = meta.durationSec;
        dec.fps = std::clamp(meta.fps, 1.0, 120.0);
        dec.frameBuf.assign((size_t)dec.width * (size_t)dec.height * 3, 0);

        glGenTextures(1, &dec.tex);
        glBindTexture(GL_TEXTURE_2D, dec.tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, dec.width, dec.height, 0, GL_RGB, GL_UNSIGNED_BYTE, dec.frameBuf.data());
    }

    outW = dec.width; outH = dec.height;
    double targetSec = std::max(0.0, (double)timeSec);
    if (dec.durationSec > 0.05) {
        targetSec = std::fmod(targetSec, dec.durationSec);
        if (targetSec < 0.0) targetSec += dec.durationSec;
    }

    PumpAsyncOrSyncVideoTexture(dec, targetSec, false, true, isOfflineExport);
    return dec.tex;
}

inline void ReleaseVideoDecoderForLayer(int layerId) {
    auto it = g_MediaAssetCache.videoDecoders.find(layerId);
    if (it != g_MediaAssetCache.videoDecoders.end()) {
        if (it->second) it->second->DestroyAll();
        g_MediaAssetCache.videoDecoders.erase(it);
    }
    int sprKey = -(layerId * 1000 + 7);
    auto sit = g_MediaAssetCache.videoDecoders.find(sprKey);
    if (sit != g_MediaAssetCache.videoDecoders.end()) {
        if (sit->second) sit->second->DestroyAll();
        g_MediaAssetCache.videoDecoders.erase(sit);
    }
}

inline void ShutdownMediaAssetCache() {
    for (auto& kv : g_MediaAssetCache.videoDecoders) {
        if (kv.second) kv.second->DestroyAll();
    }
    g_MediaAssetCache.videoDecoders.clear();
    for (auto& kv : g_MediaAssetCache.images) {
        if (kv.second.tex != 0) {
            glDeleteTextures(1, &kv.second.tex);
            kv.second.tex = 0;
        }
    }
    g_MediaAssetCache.images.clear();
    g_MediaAssetCache.videoMeta.clear();
}

inline void UnloadLayerMapImage() {
    if (layerMapTexture != 0) {
        glDeleteTextures(1, &layerMapTexture);
        layerMapTexture = 0;
    }
    layerMapTexW = 0;
    layerMapTexH = 0;
    u_lmap_custom_path = "";
    u_lmap_slots[0].customPath = "";
}

inline bool LoadLayerMapImage(const std::string& path, bool switchMode = true, int slotIdx = -1) {
    if (path.empty()) return false;
    int targetSlot = (slotIdx >= 0 && slotIdx < MAX_LMAP_SLOTS) ? slotIdx : std::clamp(u_lmap_active_slot_tab, 0, MAX_LMAP_SLOTS - 1);
    int w = 0, h = 0;
    GLuint cachedTex = AcquireCachedImageTexture(path, w, h);
    if (cachedTex == 0 || w <= 0 || h <= 0) {
        g_ErrorMessage = std::string(Tr("Layer Map 이미지를 불러올 수 없습니다:\n", "Failed to load Layer Map image:\n")) + path;
        g_ShowError = true;
        return false;
    }

    u_lmap_slots[targetSlot].customPath = path;
    if (switchMode) u_lmap_slots[targetSlot].sourceMode = LMAP_CUSTOM_IMAGE;
    if (targetSlot == 0) {
        layerMapTexW = w;
        layerMapTexH = h;
        u_lmap_custom_path = path;
        if (switchMode) u_lmap_source_mode = LMAP_CUSTOM_IMAGE;
    }
    if (!g_FormLayers.empty() && active_form_layer_idx >= 0 && active_form_layer_idx < (int)g_FormLayers.size()) {
        auto& activeL = g_FormLayers[active_form_layer_idx];
        activeL.lmapSlots[targetSlot].customPath = path;
        if (switchMode) activeL.lmapSlots[targetSlot].sourceMode = LMAP_CUSTOM_IMAGE;
        if (targetSlot == 0) {
            activeL.lmapCustomPath = path;
            if (switchMode) activeL.lmapSourceMode = LMAP_CUSTOM_IMAGE;
        }
    }
    const char* slotNames[3] = { "Slot A", "Slot B", "Slot C" };
    g_SaveStatusText = std::string(Tr("Layer Map 로드 완료 (", "Loaded Layer Map (")) + slotNames[targetSlot] + "): " + GetShortFileName(path);
    g_SaveStatusTimer = 2.5f;
    return true;
}

inline void UnloadCustomSpriteImage() {
    if (customSpriteTexture != 0) {
        glDeleteTextures(1, &customSpriteTexture);
        customSpriteTexture = 0;
    }
    customSpriteTexW = 0;
    customSpriteTexH = 0;
    u_sprite_file_path = "";
}

inline bool LoadCustomSpriteImage(const std::string& path, bool switchType = true) {
    if (path.empty()) return false;
    if (IsVideoFileExtension(path)) {
        VideoMetaInfo meta;
        if (!ProbeVideoFileMetadata(path, meta)) {
            g_ErrorMessage = std::string(Tr("비디오 스프라이트 정보를 읽을 수 없습니다 (FFmpeg/ffprobe 확인):\n",
                "Failed to read video sprite metadata (check FFmpeg/ffprobe):\n")) + path;
            g_ShowError = true;
            return false;
        }
        customSpriteTexW = meta.width;
        customSpriteTexH = meta.height;
        u_sprite_file_path = path;
        u_sprite_is_video = true;
        if (switchType && u_particle_type != PARTICLE_TEXTURED_POLYGON_3D) {
            u_particle_type = PARTICLE_CUSTOM_SPRITE;
        }
        if (!g_FormLayers.empty() && active_form_layer_idx >= 0 && active_form_layer_idx < (int)g_FormLayers.size()) {
            auto& activeL = g_FormLayers[active_form_layer_idx];
            activeL.spriteFilePath = path;
            activeL.spriteIsVideo = true;
            if (switchType && activeL.particleType != PARTICLE_TEXTURED_POLYGON_3D) {
                activeL.particleType = PARTICLE_CUSTOM_SPRITE;
            }
        }
        g_SaveStatusText = std::string(Tr("비디오 스프라이트 로드 완료: ", "Loaded Video Sprite: ")) + GetShortFileName(path);
        g_SaveStatusTimer = 2.5f;
        return true;
    }

    int w = 0, h = 0, nrChannels = 0;
    // OpenGL gl_PointCoord는 (0,0)이 좌상단이므로 flip=false로 로드해 스프라이트가 정방향으로 표시되게 함
    stbi_set_flip_vertically_on_load(false);
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &nrChannels, 4);
    stbi_set_flip_vertically_on_load(true);
    if (!data || w <= 0 || h <= 0) {
        g_ErrorMessage = std::string(Tr("Custom Sprite 이미지를 불러올 수 없습니다:\n", "Failed to load Custom Sprite image:\n")) + path;
        g_ShowError = true;
        return false;
    }
    if (customSpriteTexture != 0) glDeleteTextures(1, &customSpriteTexture);
    glGenTextures(1, &customSpriteTexture);
    glBindTexture(GL_TEXTURE_2D, customSpriteTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    stbi_image_free(data);
    customSpriteTexW = w;
    customSpriteTexH = h;
    u_sprite_file_path = path;
    u_sprite_is_video = false;
    if (switchType && u_particle_type != PARTICLE_TEXTURED_POLYGON_3D) u_particle_type = PARTICLE_CUSTOM_SPRITE;
    if (!g_FormLayers.empty() && active_form_layer_idx >= 0 && active_form_layer_idx < (int)g_FormLayers.size()) {
        auto& activeL = g_FormLayers[active_form_layer_idx];
        activeL.spriteFilePath = path;
        activeL.spriteIsVideo = false;
        if (switchType && activeL.particleType != PARTICLE_TEXTURED_POLYGON_3D) activeL.particleType = PARTICLE_CUSTOM_SPRITE;
    }
    g_SaveStatusText = std::string(Tr("스프라이트 로드 완료: ", "Loaded Custom Sprite: ")) + GetShortFileName(path);
    g_SaveStatusTimer = 2.5f;
    return true;
}

inline void UnloadBuiltInTextTexture() {
    if (textMapTex != 0) {
        glDeleteTextures(1, &textMapTex);
        textMapTex = 0;
    }
    g_TextMapDirty = true;
}

inline std::wstring ConvertUtf8ToWideText(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), nullptr, 0);
    if (wlen <= 0) return L"";
    std::wstring out((size_t)wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &out[0], wlen);
    return out;
}

// 5단계: Windows GDI 기반 오프스크린 고해상도(2048x1024) UTF-8 텍스트 -> 지정 OpenGL 텍스처 렌더러
inline void RenderGdiTextToGlTexture(GLuint& targetTex, const std::string& content, const std::string& fontName,
    bool bold, float fontSize, float letterSpacing, float lineSpacing, int alignMode) {
    const int W = TEXT_MAP_TEX_W;
    const int H = TEXT_MAP_TEX_H;

    HDC hdc = CreateCompatibleDC(NULL);
    if (!hdc) return;

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = W;
    bmi.bmiHeader.biHeight = H; // 양수 높이 = Bottom-Up DIB (OpenGL UV bottom=0, top=1과 1:1 정합)
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = nullptr;
    HBITMAP hBmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);
    if (!hBmp || !pBits) {
        if (hBmp) DeleteObject(hBmp);
        DeleteDC(hdc);
        return;
    }

    HGDIOBJ oldBmp = SelectObject(hdc, hBmp);
    std::memset(pBits, 0, (size_t)W * (size_t)H * 4);

    std::wstring wFont = ConvertUtf8ToWideText(fontName.empty() ? std::string("Malgun Gothic") : fontName);
    int fontPx = std::clamp((int)std::llround(fontSize), 16, 680);
    HFONT hFont = CreateFontW(
        -fontPx, 0, 0, 0,
        bold ? FW_BOLD : FW_NORMAL,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET,
        OUT_TT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        wFont.c_str()
    );
    HGDIOBJ oldFont = hFont ? SelectObject(hdc, hFont) : NULL;

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    SetTextCharacterExtra(hdc, (int)std::llround(std::clamp(letterSpacing, -40.0f, 120.0f)));

    std::wstring wAll = ConvertUtf8ToWideText(content);
    std::vector<std::wstring> lines;
    {
        std::wstring cur;
        for (wchar_t ch : wAll) {
            if (ch == L'\r') continue;
            if (ch == L'\n') {
                lines.push_back(cur);
                cur.clear();
            }
            else {
                cur.push_back(ch);
            }
        }
        lines.push_back(cur);
    }

    TEXTMETRICW tm = {};
    GetTextMetricsW(hdc, &tm);
    int baseLineH = std::max(1, (int)tm.tmHeight);
    int lineStep = std::max(1, (int)std::llround((double)baseLineH * (double)std::clamp(lineSpacing, 0.5f, 3.0f)));
    int numLines = (int)lines.size();
    int totalBlockH = (numLines > 0) ? ((numLines - 1) * lineStep + baseLineH) : 0;
    int startY = (H - totalBlockH) / 2;
    int marginX = 88;
    UINT alignFlag = (alignMode == 0) ? DT_LEFT : ((alignMode == 2) ? DT_RIGHT : DT_CENTER);

    for (int i = 0; i < numLines; ++i) {
        if (lines[i].empty()) continue;
        RECT rcLine;
        rcLine.left = marginX;
        rcLine.top = startY + i * lineStep;
        rcLine.right = W - marginX;
        rcLine.bottom = rcLine.top + baseLineH + 64;
        DrawTextW(hdc, lines[i].c_str(), (int)lines[i].size(), &rcLine,
            alignFlag | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
    }

    GdiFlush();

    // GDI 그레이스케일 안티앨리어싱 픽셀을 RGBA(c, c, c, c)로 정규화해 Alpha & Luminance 맵 동시 호환
    uint8_t* px = static_cast<uint8_t*>(pBits);
    const size_t totalPx = (size_t)W * (size_t)H;
    for (size_t i = 0; i < totalPx; ++i) {
        size_t o = i * 4;
        uint8_t cov = std::max(px[o], std::max(px[o + 1], px[o + 2]));
        px[o + 0] = cov;
        px[o + 1] = cov;
        px[o + 2] = cov;
        px[o + 3] = cov;
    }

    bool firstCreate = (targetTex == 0);
    if (firstCreate) {
        glGenTextures(1, &targetTex);
    }
    glBindTexture(GL_TEXTURE_2D, targetTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (firstCreate) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    }
    else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px);
    }

    if (oldFont) SelectObject(hdc, oldFont);
    if (hFont) DeleteObject(hFont);
    SelectObject(hdc, oldBmp);
    DeleteObject(hBmp);
    DeleteDC(hdc);
}

inline void UpdateBuiltInTextTextureIfNeeded() {
    static std::string s_LastText = "";
    static std::string s_LastFont = "";
    static bool  s_LastBold = true;
    static float s_LastSize = -1.0f;
    static float s_LastLetter = -9999.0f;
    static float s_LastLine = -1.0f;
    static int   s_LastAlign = -1;

    bool paramsChanged = (s_LastText != u_text_content)
        || (s_LastFont != u_text_font_name)
        || (s_LastBold != u_text_bold)
        || (std::abs(s_LastSize - u_text_font_size) > 0.25f)
        || (std::abs(s_LastLetter - u_text_letter_spacing) > 0.1f)
        || (std::abs(s_LastLine - u_text_line_spacing) > 0.005f)
        || (s_LastAlign != u_text_align);

    if (textMapTex != 0 && !g_TextMapDirty && !paramsChanged) return;

    s_LastText = u_text_content;
    s_LastFont = u_text_font_name;
    s_LastBold = u_text_bold;
    s_LastSize = u_text_font_size;
    s_LastLetter = u_text_letter_spacing;
    s_LastLine = u_text_line_spacing;
    s_LastAlign = u_text_align;
    g_TextMapDirty = false;

    RenderGdiTextToGlTexture(textMapTex, u_text_content, u_text_font_name, u_text_bold,
        u_text_font_size, u_text_letter_spacing, u_text_line_spacing, u_text_align);
}

// ====================================================================================
// --- 6단계: 멀티 Form 레이어 동기화 · 독립 GPU 캐시 · 레이어 CRUD 관리 ---
// ====================================================================================
inline void EnsureSceneLayerIdsValidForList(std::vector<FormLayer>& layers) {
    int maxId = 0;
    for (auto& L : layers) {
        if (L.layerId > maxId) maxId = L.layerId;
    }
    for (size_t i = 0; i < layers.size(); ++i) {
        bool dup = (layers[i].layerId <= 0);
        if (!dup) {
            for (size_t j = 0; j < i; ++j) {
                if (layers[j].layerId == layers[i].layerId) { dup = true; break; }
            }
        }
        if (dup) {
            layers[i].layerId = ++maxId;
        }
    }
    g_NextLayerId = std::max(g_NextLayerId, maxId + 1);
}

inline void EnsureActiveFormLayerValid() {
    if (g_FormLayers.empty()) {
        g_FormLayers.push_back(FormLayer{});
    }
    if ((int)g_FormLayers.size() > MAX_FORM_LAYERS) {
        g_FormLayers.resize(MAX_FORM_LAYERS);
    }
    EnsureSceneLayerIdsValidForList(g_FormLayers);
    active_form_layer_idx = std::clamp(active_form_layer_idx, 0, (int)g_FormLayers.size() - 1);
}

inline void EnsureCompositionsInitialized() {
    EnsureActiveFormLayerValid();
    if (g_Compositions.empty()) {
        SceneComposition mainC;
        mainC.compId = 1;
        mainC.name = "Main Comp";
        mainC.layers = g_FormLayers;
        mainC.activeLayerIdx = active_form_layer_idx;
        g_Compositions.push_back(mainC);
        g_ActiveCompIdx = 0;
        g_NextCompId = 2;
    }
    g_ActiveCompIdx = std::clamp(g_ActiveCompIdx, 0, (int)g_Compositions.size() - 1);
}

inline void SyncActiveCompFromGlobals() {
    EnsureCompositionsInitialized();
    SceneComposition& cur = g_Compositions[g_ActiveCompIdx];
    cur.layers = g_FormLayers;
    cur.activeLayerIdx = active_form_layer_idx;
}

inline int FindCompositionIndexById(int compId) {
    if (compId <= 0) return -1;
    for (int i = 0; i < (int)g_Compositions.size(); ++i) {
        if (g_Compositions[i].compId == compId) return i;
    }
    return -1;
}

inline bool CompReferencesTargetRecursive(int srcCompId, int targetCompId, int depth) {
    if (srcCompId <= 0 || targetCompId <= 0) return false;
    if (srcCompId == targetCompId) return true;
    if (depth > MAX_COMPOSITIONS + 1) return true;
    int idx = FindCompositionIndexById(srcCompId);
    if (idx < 0) return false;
    const auto& layers = (idx == g_ActiveCompIdx) ? g_FormLayers : g_Compositions[idx].layers;
    for (const auto& L : layers) {
        if (L.layerType == LAYER_PRECOMP && L.precompSourceCompId > 0) {
            if (L.precompSourceCompId == targetCompId) return true;
            if (CompReferencesTargetRecursive(L.precompSourceCompId, targetCompId, depth + 1)) return true;
        }
        if (L.layerType == LAYER_FORM && L.lmapSourceMode == LMAP_PRECOMP && L.lmapPrecompId > 0) {
            if (L.lmapPrecompId == targetCompId) return true;
            if (CompReferencesTargetRecursive(L.lmapPrecompId, targetCompId, depth + 1)) return true;
        }
    }
    return false;
}

inline bool WouldCreateCompCycle(int parentCompId, int candidateChildCompId) {
    if (candidateChildCompId <= 0) return false;
    if (parentCompId == candidateChildCompId) return true;
    return CompReferencesTargetRecursive(candidateChildCompId, parentCompId, 0);
}

inline std::string SerializeMaskPointsStr(const std::vector<Vec2f>& pts) {
    std::ostringstream oss;
    for (size_t i = 0; i < pts.size(); ++i) {
        if (i > 0) oss << ";";
        oss << pts[i].x << "," << pts[i].y;
    }
    return oss.str();
}

inline void ParseMaskPointsStr(const std::string& s, std::vector<Vec2f>& outPts) {
    outPts.clear();
    std::stringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, ';')) {
        float px = 0.5f, py = 0.5f;
        if (sscanf(tok.c_str(), "%f,%f", &px, &py) == 2 && std::isfinite(px) && std::isfinite(py)) {
            outPts.push_back({ std::clamp(px, -0.5f, 1.5f), std::clamp(py, -0.5f, 1.5f) });
            if ((int)outPts.size() >= MAX_MASK_POINTS) break;
        }
    }
    if (outPts.size() < 3) {
        outPts = DefaultMaskPolygonPoints();
    }
}

// 10단계: 베지어/폴리곤 마스크 제어점을 GPU용 부드러운 폐곡선 정점 배열(최대 32개)로 변환
inline void BuildMaskGpuPolygonVerts(const FormLayer& L, float outPts[MAX_MASK_GPU_VERTS * 2], int& outCount) {
    std::vector<Vec2f> pts = (L.maskPoints.size() >= 3) ? L.maskPoints : DefaultMaskPolygonPoints();
    if (L.maskSmoothBezier && pts.size() >= 3) {
        int passes = (pts.size() <= 8) ? 2 : 1;
        for (int p = 0; p < passes; ++p) {
            if (pts.size() * 2 > (size_t)MAX_MASK_GPU_VERTS) break;
            std::vector<Vec2f> nextPts;
            nextPts.reserve(pts.size() * 2);
            size_t n = pts.size();
            for (size_t i = 0; i < n; ++i) {
                const Vec2f& a = pts[i];
                const Vec2f& b = pts[(i + 1) % n];
                nextPts.push_back({ a.x * 0.75f + b.x * 0.25f, a.y * 0.75f + b.y * 0.25f });
                nextPts.push_back({ a.x * 0.25f + b.x * 0.75f, a.y * 0.25f + b.y * 0.75f });
            }
            pts.swap(nextPts);
        }
    }
    outCount = std::min((int)pts.size(), MAX_MASK_GPU_VERTS);
    for (int i = 0; i < outCount; ++i) {
        outPts[i * 2 + 0] = pts[i].x;
        outPts[i * 2 + 1] = pts[i].y;
    }
}

// ====================================================================================
// --- 7단계-B: Quick Maps 커브/그라데이션 평가, 프리셋 & 256x4 GL_RGBA16F LUT 베이크 ---
// ====================================================================================
inline float EvaluateQuickMapCurve(const QuickMapAxisCurve& c, float t) {
    if (!c.enabled || c.points.empty()) return 1.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    if (c.points.size() == 1) return std::clamp(c.points[0].v, 0.0f, 1.0f);
    if (t <= c.points.front().t) return std::clamp(c.points.front().v, 0.0f, 1.0f);
    if (t >= c.points.back().t) return std::clamp(c.points.back().v, 0.0f, 1.0f);
    for (size_t i = 0; i + 1 < c.points.size(); ++i) {
        const auto& a = c.points[i];
        const auto& b = c.points[i + 1];
        if (t >= a.t && t <= b.t) {
            float u = (b.t - a.t > 1e-5f) ? ((t - a.t) / (b.t - a.t)) : 0.0f;
            float s = u * u * (3.0f - 2.0f * u); // 부드러운 Smoothstep 보간
            return std::clamp(a.v + (b.v - a.v) * s, 0.0f, 1.0f);
        }
    }
    return 1.0f;
}

inline void EvaluateQuickMapColor(const QuickMapState& qm, float t, float outRgba[4]) {
    if (qm.colorStops.empty()) {
        outRgba[0] = outRgba[1] = outRgba[2] = outRgba[3] = 1.0f;
        return;
    }
    t = std::clamp(t, 0.0f, 1.0f);
    if (qm.colorStops.size() == 1 || t <= qm.colorStops.front().t) {
        for (int k = 0; k < 4; ++k) outRgba[k] = qm.colorStops.front().rgba[k];
        return;
    }
    if (t >= qm.colorStops.back().t) {
        for (int k = 0; k < 4; ++k) outRgba[k] = qm.colorStops.back().rgba[k];
        return;
    }
    for (size_t i = 0; i + 1 < qm.colorStops.size(); ++i) {
        const auto& a = qm.colorStops[i];
        const auto& b = qm.colorStops[i + 1];
        if (t >= a.t && t <= b.t) {
            float u = (b.t - a.t > 1e-5f) ? ((t - a.t) / (b.t - a.t)) : 0.0f;
            for (int k = 0; k < 4; ++k) outRgba[k] = a.rgba[k] + (b.rgba[k] - a.rgba[k]) * u;
            return;
        }
    }
    for (int k = 0; k < 4; ++k) outRgba[k] = qm.colorStops.back().rgba[k];
}

// 0: Linear(Flat), 1: Bell Curve, 2: Fade Ends, 3: Ramp Up, 4: Ramp Down
inline void ApplyQuickMapCurvePreset(QuickMapAxisCurve& c, int presetIdx) {
    c.enabled = true;
    c.points.clear();
    if (presetIdx == 1) { // Bell Curve
        c.points = { {0.0f, 0.05f}, {0.25f, 0.55f}, {0.5f, 1.0f}, {0.75f, 0.55f}, {1.0f, 0.05f} };
    }
    else if (presetIdx == 2) { // Fade Ends
        c.points = { {0.0f, 0.0f}, {0.15f, 1.0f}, {0.85f, 1.0f}, {1.0f, 0.0f} };
    }
    else if (presetIdx == 3) { // Ramp Up
        c.points = { {0.0f, 0.0f}, {1.0f, 1.0f} };
    }
    else if (presetIdx == 4) { // Ramp Down
        c.points = { {0.0f, 1.0f}, {1.0f, 0.0f} };
    }
    else { // Linear (Flat 1.0)
        c.points = { {0.0f, 1.0f}, {1.0f, 1.0f} };
    }
}

inline void UploadQuickMapLutTexture(GLuint& texId, const QuickMapState& qm) {
    constexpr int LUT_W = 256;
    constexpr int LUT_H = 4;
    static std::vector<float> lutBuf(LUT_W * LUT_H * 4, 1.0f);

    for (int i = 0; i < LUT_W; ++i) {
        float t = (float)i / (float)(LUT_W - 1);
        // Row 0: Size over X, Y, Z
        int r0 = (0 * LUT_W + i) * 4;
        lutBuf[r0 + 0] = EvaluateQuickMapCurve(qm.sizeCurves[0], t);
        lutBuf[r0 + 1] = EvaluateQuickMapCurve(qm.sizeCurves[1], t);
        lutBuf[r0 + 2] = EvaluateQuickMapCurve(qm.sizeCurves[2], t);
        lutBuf[r0 + 3] = 1.0f;

        // Row 1: Opacity over X, Y, Z
        int r1 = (1 * LUT_W + i) * 4;
        lutBuf[r1 + 0] = EvaluateQuickMapCurve(qm.opacityCurves[0], t);
        lutBuf[r1 + 1] = EvaluateQuickMapCurve(qm.opacityCurves[1], t);
        lutBuf[r1 + 2] = EvaluateQuickMapCurve(qm.opacityCurves[2], t);
        lutBuf[r1 + 3] = 1.0f;

        // Row 2: Color Gradient RGBA
        int r2 = (2 * LUT_W + i) * 4;
        float rgba[4];
        EvaluateQuickMapColor(qm, t, rgba);
        lutBuf[r2 + 0] = rgba[0];
        lutBuf[r2 + 1] = rgba[1];
        lutBuf[r2 + 2] = rgba[2];
        lutBuf[r2 + 3] = rgba[3];

        // Row 3: Reserved
        int r3 = (3 * LUT_W + i) * 4;
        lutBuf[r3 + 0] = 1.0f; lutBuf[r3 + 1] = 1.0f; lutBuf[r3 + 2] = 1.0f; lutBuf[r3 + 3] = 1.0f;
    }

    if (texId == 0) {
        glGenTextures(1, &texId);
        glBindTexture(GL_TEXTURE_2D, texId);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, LUT_W, LUT_H, 0, GL_RGBA, GL_FLOAT, lutBuf.data());
    }
    else {
        glBindTexture(GL_TEXTURE_2D, texId);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, LUT_W, LUT_H, GL_RGBA, GL_FLOAT, lutBuf.data());
    }
}

inline std::string SerializeQuickMapCurveStr(const QuickMapAxisCurve& c) {
    std::ostringstream oss;
    oss << (c.enabled ? 1 : 0);
    for (const auto& pt : c.points) {
        oss << ";" << pt.t << "," << pt.v;
    }
    return oss.str();
}

inline void ParseQuickMapCurveStr(const std::string& s, QuickMapAxisCurve& outC) {
    outC.points.clear();
    std::stringstream ss(s);
    std::string tok;
    int idx = 0;
    while (std::getline(ss, tok, ';')) {
        if (idx == 0) {
            outC.enabled = (std::atoi(tok.c_str()) != 0);
        }
        else {
            float t = 0.0f, v = 1.0f;
            if (sscanf(tok.c_str(), "%f,%f", &t, &v) == 2) {
                outC.points.push_back({ std::clamp(t, 0.0f, 1.0f), std::clamp(v, 0.0f, 1.0f) });
            }
        }
        ++idx;
    }
    if (outC.points.size() < 2) {
        outC.points = { {0.0f, 1.0f}, {1.0f, 1.0f} };
    }
    std::sort(outC.points.begin(), outC.points.end(), [](const QuickMapCurvePoint& a, const QuickMapCurvePoint& b) { return a.t < b.t; });
}

inline std::string SerializeQuickMapColorStopsStr(const std::vector<QuickMapColorStop>& stops) {
    std::ostringstream oss;
    for (size_t i = 0; i < stops.size(); ++i) {
        if (i > 0) oss << ";";
        const auto& st = stops[i];
        oss << st.t << "," << st.rgba[0] << "," << st.rgba[1] << "," << st.rgba[2] << "," << st.rgba[3];
    }
    return oss.str();
}

inline void ParseQuickMapColorStopsStr(const std::string& s, std::vector<QuickMapColorStop>& outStops) {
    outStops.clear();
    std::stringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, ';')) {
        QuickMapColorStop st;
        if (sscanf(tok.c_str(), "%f,%f,%f,%f,%f", &st.t, &st.rgba[0], &st.rgba[1], &st.rgba[2], &st.rgba[3]) == 5) {
            st.t = std::clamp(st.t, 0.0f, 1.0f);
            for (int k = 0; k < 4; ++k) st.rgba[k] = std::clamp(st.rgba[k], 0.0f, 1.0f);
            outStops.push_back(st);
        }
    }
    if (outStops.size() < 2) {
        outStops = { {0.0f, {0.35f, 0.72f, 1.0f, 1.0f}}, {1.0f, {1.0f, 0.52f, 0.32f, 1.0f}} };
    }
    std::sort(outStops.begin(), outStops.end(), [](const QuickMapColorStop& a, const QuickMapColorStop& b) { return a.t < b.t; });
}

inline void SyncActiveEffectMirrorsFromLayer(const FormLayer& L) {
    if (L.effects.empty()) return;
    int idx = (L.selectedEffectIdx >= 0 && L.selectedEffectIdx < (int)L.effects.size()) ? L.selectedEffectIdx : 0;
    const LayerEffect& fx = L.effects[idx];
    if (fx.type == FX_COLOR_CORRECTION) {
        u_fx_cc_exposure = fx.ccExposure; u_fx_cc_brightness = fx.ccBrightness;
        u_fx_cc_contrast = fx.ccContrast; u_fx_cc_saturation = fx.ccSaturation; u_fx_cc_hue = fx.ccHueShift;
    }
    else if (fx.type == FX_GAUSSIAN_BLUR) { u_fx_blur_radius = fx.blurRadius; }
    else if (fx.type == FX_DIR_RADIAL_BLUR) { u_fx_dirblur_amount = fx.dirBlurAmount; u_fx_dirblur_angle = fx.dirBlurAngle; }
    else if (fx.type == FX_GLOW) {
        u_fx_glow_threshold = fx.glowThreshold; u_fx_glow_radius = fx.glowRadius; u_fx_glow_intensity = fx.glowIntensity;
        u_fx_glow_shadow_op = fx.glowShadowOpacity; u_fx_glow_white_hot = fx.glowWhiteHotMix; u_fx_glow_chroma = fx.glowChromaShift;
    }
    else if (fx.type == FX_CHROMATIC_ABERRATION) { u_fx_chroma_amount = fx.chromaAmount; }
    else if (fx.type == FX_TURBULENT_DISPLACE) { u_fx_turb_amount = fx.turbAmount; u_fx_turb_evolution = fx.turbEvolution; u_fx_glitch_amount = fx.glitchAmount; }
    else if (fx.type == FX_DISPLACEMENT_MAP) { u_fx_dmap_h = fx.dmapMaxH; u_fx_dmap_v = fx.dmapMaxV; }
}

inline void SyncActiveEffectMirrorsToLayer(FormLayer& L) {
    if (L.effects.empty()) return;
    int idx = (L.selectedEffectIdx >= 0 && L.selectedEffectIdx < (int)L.effects.size()) ? L.selectedEffectIdx : 0;
    LayerEffect& fx = L.effects[idx];
    if (fx.type == FX_COLOR_CORRECTION) {
        fx.ccExposure = u_fx_cc_exposure; fx.ccBrightness = u_fx_cc_brightness;
        fx.ccContrast = u_fx_cc_contrast; fx.ccSaturation = u_fx_cc_saturation; fx.ccHueShift = u_fx_cc_hue;
    }
    else if (fx.type == FX_GAUSSIAN_BLUR) { fx.blurRadius = u_fx_blur_radius; }
    else if (fx.type == FX_DIR_RADIAL_BLUR) { fx.dirBlurAmount = u_fx_dirblur_amount; fx.dirBlurAngle = u_fx_dirblur_angle; }
    else if (fx.type == FX_GLOW) {
        fx.glowThreshold = u_fx_glow_threshold; fx.glowRadius = u_fx_glow_radius; fx.glowIntensity = u_fx_glow_intensity;
        fx.glowShadowOpacity = u_fx_glow_shadow_op; fx.glowWhiteHotMix = u_fx_glow_white_hot; fx.glowChromaShift = u_fx_glow_chroma;
    }
    else if (fx.type == FX_CHROMATIC_ABERRATION) { fx.chromaAmount = u_fx_chroma_amount; }
    else if (fx.type == FX_TURBULENT_DISPLACE) { fx.turbAmount = u_fx_turb_amount; fx.turbEvolution = u_fx_turb_evolution; fx.glitchAmount = u_fx_glitch_amount; }
    else if (fx.type == FX_DISPLACEMENT_MAP) { fx.dmapMaxH = u_fx_dmap_h; fx.dmapMaxV = u_fx_dmap_v; }
}

inline void SyncGlobalsToFormLayer(FormLayer& L) {
    SyncActiveEffectMirrorsToLayer(L);
    L.anchorX = u_layer_anchor_x; L.anchorY = u_layer_anchor_y; L.anchorZ = u_layer_anchor_z;
    L.layerPosX = u_layer_pos_x; L.layerPosY = u_layer_pos_y; L.layerPosZ = u_layer_pos_z;
    L.layerRotX = u_layer_rot_x; L.layerRotY = u_layer_rot_y; L.layerRotZ = u_layer_rot_z;
    L.layerScale = u_layer_scale;
    L.layerScaleX = u_layer_scale_x; L.layerScaleY = u_layer_scale_y; L.layerScaleZ = u_layer_scale_z;
    L.layerOpacity = u_layer_opacity;
    L.glowWeight = u_layer_glow_weight;

    L.solidWidth = u_solid_w; L.solidHeight = u_solid_h;
    for (int c = 0; c < 4; ++c) { L.solidColor[c] = u_solid_color[c]; L.solidColor2[c] = u_solid_color2[c]; }
    L.solidGradEnabled = u_solid_grad_en;

    L.adjBrightness = u_adj_brightness;
    L.adjContrast = u_adj_contrast;
    L.adjHueShift = u_adj_hue_shift;
    L.adjSaturation = u_adj_saturation;
    L.adjExposure = u_adj_exposure;
    L.adjGlowBoost = u_adj_glow_boost;

    L.maskEnabled = u_mask_enabled;
    L.maskShape = u_mask_shape;
    L.maskMode = u_mask_mode;
    L.maskFeather = u_mask_feather;
    L.maskExpansion = u_mask_expansion;
    L.maskOpacity = u_mask_opacity;
    L.maskPosX = u_mask_pos_x;
    L.maskPosY = u_mask_pos_y;
    L.maskScaleX = u_mask_scale_x;
    L.maskScaleY = u_mask_scale_y;
    L.maskRotation = u_mask_rotation;
    L.maskSmoothBezier = u_mask_smooth_bezier;
    if (L.maskPoints.size() < 3) L.maskPoints = DefaultMaskPolygonPoints();

    L.trackMatteMode = u_track_matte_mode;
    L.trackMatteSourceLayerId = u_track_matte_source_id;
    L.trackMatteHideSource = u_track_matte_hide_source;

    L.precompSourceCompId = u_precomp_source_id;

    // 다중 독립 3D 미디어 레이어(LAYER_MEDIA)
    L.mediaPath = u_media_path;
    L.mediaIsVideo = u_media_is_video;
    L.mediaFitMode = u_media_fit_mode;
    L.mediaUvMin[0] = u_media_uv_min[0]; L.mediaUvMin[1] = u_media_uv_min[1];
    L.mediaUvMax[0] = u_media_uv_max[0]; L.mediaUvMax[1] = u_media_uv_max[1];
    L.mediaTimeOffset = u_media_time_offset;
    L.mediaLoop = u_media_loop;
    L.mediaPlaybackSpeed = u_media_playback_speed;
    L.mediaReverse = u_media_reverse;
    L.mediaOrigDurationSec = u_media_orig_duration_sec;

    L.baseFormType = u_base_form_type;
    L.formParticlesX = u_form_particles_x; L.formParticlesY = u_form_particles_y; L.formParticlesZ = u_form_particles_z;
    L.formSizeX = u_form_size_x; L.formSizeY = u_form_size_y; L.formSizeZ = u_form_size_z;
    L.formSphereRadius = u_form_sphere_radius;
    L.formSphereHollow = u_form_sphere_hollow;
    L.formStringsDensity = u_form_strings_density;
    L.formStringsAxis = u_form_strings_axis;
    L.stringTaperSize = u_string_taper_size;
    L.stringTaperOpacity = u_string_taper_opacity;
    L.stringTaperCurve = u_string_taper_curve;
    L.objFilePath = u_obj_file_path;
    L.objScale = u_obj_scale;
    L.objSampleMode = u_obj_sample_mode;
    L.objSurfaceCount = u_obj_surface_count;
    L.objSequenceEnabled = u_obj_sequence_enabled;
    L.objSequenceFps = u_obj_sequence_fps;
    L.objSequenceLoop = u_obj_sequence_loop;
    L.objSolidBaseEnabled = u_obj_solid_base_enabled;
    L.objSolidDissolveThresh = u_obj_solid_dissolve_thresh;

    L.ptSize = u_pt_size;
    L.coreRatio = u_core_ratio;
    L.particleType = u_particle_type;
    L.particleFeather = u_particle_feather;
    L.particleSizeRandom = u_particle_size_random;
    L.particleOpacityRandom = u_particle_opacity_random;
    L.particleRotation = u_particle_rotation;
    L.particleRotRandom = u_particle_rot_random;
    L.ptRotX = u_pt_rot_x; L.ptRotY = u_pt_rot_y; L.ptRotZ = u_pt_rot_z;
    L.ptRotRandomX = u_pt_rot_random_x; L.ptRotRandomY = u_pt_rot_random_y; L.ptRotRandomZ = u_pt_rot_random_z;
    L.ptRotSpeedX = u_pt_rot_speed_x; L.ptRotSpeedY = u_pt_rot_speed_y; L.ptRotSpeedZ = u_pt_rot_speed_z;
    L.polygonOrientToCamera = u_polygon_orient_to_camera;
    L.polygonDoubleSidedLighting = u_polygon_double_sided_lighting;
    L.spriteFilePath = u_sprite_file_path;
    L.spriteGridCols = u_sprite_grid_cols;
    L.spriteGridRows = u_sprite_grid_rows;
    L.spriteAnimFps = u_sprite_anim_fps;
    L.spriteTimeMode = u_sprite_time_mode;
    L.spriteIsVideo = u_sprite_is_video;
    g_QuickMap.colorStrength = u_qmap_color_strength;
    L.quickMap = g_QuickMap;

    // Slot A(0)와 기존 u_lmap_* 전역 미러(오토메이션 호환) 동기화
    u_lmap_slots[0].uvScale = u_lmap_uv_scale;
    u_lmap_slots[0].uvOffsetX = u_lmap_uv_offset_x;
    u_lmap_slots[0].uvOffsetY = u_lmap_uv_offset_y;
    u_lmap_slots[0].freezeTime = u_lmap_freeze_time;
    u_lmap_source_mode = u_lmap_slots[0].sourceMode;
    u_lmap_axis = u_lmap_slots[0].axis;
    u_lmap_custom_path = u_lmap_slots[0].customPath;
    u_lmap_precomp_id = u_lmap_slots[0].precompId;
    u_lmap_time_mode = u_lmap_slots[0].timeMode;
    u_lmap_invert_luma = u_lmap_slots[0].invertLuma;

    for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
        L.lmapSlots[s] = u_lmap_slots[s];
    }
    L.lmapSourceMode = L.lmapSlots[0].sourceMode;
    L.lmapAxis = L.lmapSlots[0].axis;
    L.lmapCustomPath = L.lmapSlots[0].customPath;
    L.lmapPrecompId = L.lmapSlots[0].precompId;
    L.lmapColorEn = u_lmap_color_en;
    L.lmapColorStrength = u_lmap_color_strength;
    L.lmapColorSlotIdx = std::clamp(u_lmap_color_slot, 0, MAX_LMAP_SLOTS - 1);
    L.lmapOpacityEn = u_lmap_opacity_en;
    L.lmapOpacityStrength = u_lmap_opacity_strength;
    L.lmapOpacityInvert = u_lmap_opacity_invert;
    L.lmapOpacitySlotIdx = std::clamp(u_lmap_opacity_slot, 0, MAX_LMAP_SLOTS - 1);
    L.lmapSizeEn = u_lmap_size_en;
    L.lmapSizeStrength = u_lmap_size_strength;
    L.lmapSizeSlotIdx = std::clamp(u_lmap_size_slot, 0, MAX_LMAP_SLOTS - 1);
    L.lmapDispEn = u_lmap_disp_en;
    L.lmapDispBipolar = u_lmap_disp_bipolar;
    L.lmapDispX = u_lmap_disp_x; L.lmapDispY = u_lmap_disp_y; L.lmapDispZ = u_lmap_disp_z;
    L.lmapDispSlotIdx = std::clamp(u_lmap_disp_slot, 0, MAX_LMAP_SLOTS - 1);
    L.lmapFractalEn = u_lmap_fractal_en;
    L.lmapFractalStrength = u_lmap_fractal_strength;
    L.lmapFractalSlotIdx = std::clamp(u_lmap_fractal_slot, 0, MAX_LMAP_SLOTS - 1);
    L.lmapDisperseSlotIdx = std::clamp(u_lmap_disperse_slot, 0, MAX_LMAP_SLOTS - 1);
    L.lmapRotEn = u_lmap_rot_en;
    L.lmapRotStrength = u_lmap_rot_strength;
    L.lmapRotSlotIdx = std::clamp(u_lmap_rot_slot, 0, MAX_LMAP_SLOTS - 1);
    L.lmapTwistEn = u_lmap_twist_en;
    L.lmapTwistStrength = u_lmap_twist_strength;
    L.lmapTwistSlotIdx = std::clamp(u_lmap_twist_slot, 0, MAX_LMAP_SLOTS - 1);
    L.lmapAudioEn = u_lmap_audio_en;
    L.lmapAudioStrength = u_lmap_audio_strength;
    L.lmapAudioSlotIdx = std::clamp(u_lmap_audio_slot, 0, MAX_LMAP_SLOTS - 1);
    L.lmapTimeMode = L.lmapSlots[0].timeMode;
    L.lmapFreezeTime = L.lmapSlots[0].freezeTime;
    L.lmapInvertLuma = L.lmapSlots[0].invertLuma;
    L.lmapUvScale = L.lmapSlots[0].uvScale;
    L.lmapUvOffsetX = L.lmapSlots[0].uvOffsetX; L.lmapUvOffsetY = L.lmapSlots[0].uvOffsetY;

    L.textContent = u_text_content;
    L.textFontName = u_text_font_name;
    L.textBold = u_text_bold;
    L.textFontSize = u_text_font_size;
    L.textLetterSpacing = u_text_letter_spacing;
    L.textLineSpacing = u_text_line_spacing;
    L.textAlign = u_text_align;

    L.formGenerationMode = u_form_generation_mode;
    L.fractalType = u_fractal_type;
    L.baseJitter = u_base_jitter;
    L.reactJitter = u_react_jitter;
    L.noiseScale = u_noise_scale;
    L.flowSpeed = u_flow_speed;
    L.flowX = u_flow_x; L.flowY = u_flow_y; L.flowZ = u_flow_z;
    L.fractalFlowLoop = u_fractal_flow_loop;
    L.fractalLoopSeconds = u_fractal_loop_seconds;
    L.fractalAffectSize = u_fractal_affect_size;
    L.fractalAffectOpacity = u_fractal_affect_opacity;
    L.fractalDispMode = u_fractal_disp_mode;
    L.fracDisplace = u_frac_displace;
    L.reactFrac = u_react_frac;
    L.reactSph = u_react_sph;

    L.motionBlurEnabled = u_motion_blur_enabled;
    L.motionBlurShutter = u_motion_blur_shutter;
    L.motionBlurSamples = u_motion_blur_samples;

    L.disperseAmount = u_disperse_amount;
    L.disperseSeed = u_disperse_seed;
    L.disperseLmapStrength = u_disperse_lmap_strength;
    L.twistAmount = u_twist_amount;
    L.twistAxis = u_twist_axis;
    L.kaleidoMode = u_kaleido_mode;
    L.kaleidoOffsetX = u_kaleido_offset_x; L.kaleidoOffsetY = u_kaleido_offset_y; L.kaleidoOffsetZ = u_kaleido_offset_z;
    for (int s = 0; s < MAX_SPHERICAL_FIELDS; ++s) L.sphericalFields[s] = g_SphericalFields[s];

    L.audioMapAxis = u_audio_map_axis;
    L.audioFreqMin = u_audio_freq_min;
    L.audioFreqMax = u_audio_freq_max;
    L.audioTargetDisplace = u_audio_target_displace;
    L.audioTargetSize = u_audio_target_size;
    L.audioTargetOpacity = u_audio_target_opacity;
    L.audioTargetDisperse = u_audio_target_disperse;

    L.windX = u_wind_x; L.windY = u_wind_y; L.windZ = u_wind_z;
    L.windAffectDisperse = u_wind_affect_disperse;
    L.fluidEnabled = u_fluid_enabled;
    L.fluidStrength = u_fluid_strength;
    L.fluidScale = u_fluid_scale;
    L.fluidSpeed = u_fluid_speed;
    L.fluidSwirl = u_fluid_swirl;

    for (int c = 0; c < 4; ++c) L.color[c] = u_color[c];
    L.ptHue = u_pt_hue; L.ptSat = u_pt_sat; L.ptVal = u_pt_val; L.ptAlpha = u_pt_alpha;
    L.reactHue = u_react_hue; L.reactSat = u_react_sat; L.reactVal = u_react_val;
    L.reactAlpha = u_react_alpha; L.reactGamma = u_react_gamma;
}

inline void SyncFormLayerToGlobals(const FormLayer& L) {
    u_layer_anchor_x = L.anchorX; u_layer_anchor_y = L.anchorY; u_layer_anchor_z = L.anchorZ;
    u_layer_pos_x = L.layerPosX; u_layer_pos_y = L.layerPosY; u_layer_pos_z = L.layerPosZ;
    u_layer_rot_x = L.layerRotX; u_layer_rot_y = L.layerRotY; u_layer_rot_z = L.layerRotZ;
    u_layer_scale = L.layerScale;
    u_layer_scale_x = L.layerScaleX; u_layer_scale_y = L.layerScaleY; u_layer_scale_z = L.layerScaleZ;
    u_layer_opacity = L.layerOpacity;
    u_layer_glow_weight = L.glowWeight;

    u_solid_w = L.solidWidth; u_solid_h = L.solidHeight;
    for (int c = 0; c < 4; ++c) { u_solid_color[c] = L.solidColor[c]; u_solid_color2[c] = L.solidColor2[c]; }
    u_solid_grad_en = L.solidGradEnabled;

    u_adj_brightness = L.adjBrightness;
    u_adj_contrast = L.adjContrast;
    u_adj_hue_shift = L.adjHueShift;
    u_adj_saturation = L.adjSaturation;
    u_adj_exposure = L.adjExposure;
    u_adj_glow_boost = L.adjGlowBoost;

    u_mask_enabled = L.maskEnabled;
    u_mask_shape = L.maskShape;
    u_mask_mode = L.maskMode;
    u_mask_feather = L.maskFeather;
    u_mask_expansion = L.maskExpansion;
    u_mask_opacity = L.maskOpacity;
    u_mask_pos_x = L.maskPosX;
    u_mask_pos_y = L.maskPosY;
    u_mask_scale_x = L.maskScaleX;
    u_mask_scale_y = L.maskScaleY;
    u_mask_rotation = L.maskRotation;
    u_mask_smooth_bezier = L.maskSmoothBezier;

    u_track_matte_mode = L.trackMatteMode;
    u_track_matte_source_id = L.trackMatteSourceLayerId;
    u_track_matte_hide_source = L.trackMatteHideSource;

    u_precomp_source_id = L.precompSourceCompId;
    u_lmap_precomp_id = L.lmapSlots[0].precompId;
    u_media_path = L.mediaPath;
    u_media_is_video = L.mediaIsVideo;
    u_media_fit_mode = L.mediaFitMode;
    u_media_uv_min[0] = L.mediaUvMin[0]; u_media_uv_min[1] = L.mediaUvMin[1];
    u_media_uv_max[0] = L.mediaUvMax[0]; u_media_uv_max[1] = L.mediaUvMax[1];
    u_media_time_offset = L.mediaTimeOffset;
    u_media_loop = L.mediaLoop;
    u_media_playback_speed = L.mediaPlaybackSpeed;
    u_media_reverse = L.mediaReverse;
    u_media_orig_duration_sec = L.mediaOrigDurationSec;
    SyncActiveEffectMirrorsFromLayer(L);

    u_base_form_type = L.baseFormType;
    u_form_particles_x = L.formParticlesX; u_form_particles_y = L.formParticlesY; u_form_particles_z = L.formParticlesZ;
    u_form_size_x = L.formSizeX; u_form_size_y = L.formSizeY; u_form_size_z = L.formSizeZ;
    u_form_sphere_radius = L.formSphereRadius;
    u_form_sphere_hollow = L.formSphereHollow;
    u_form_strings_density = L.formStringsDensity;
    u_form_strings_axis = L.formStringsAxis;
    u_string_taper_size = L.stringTaperSize;
    u_string_taper_opacity = L.stringTaperOpacity;
    u_string_taper_curve = L.stringTaperCurve;
    u_obj_file_path = L.objFilePath;
    u_obj_scale = L.objScale;
    u_obj_sample_mode = L.objSampleMode;
    u_obj_surface_count = L.objSurfaceCount;
    u_obj_sequence_enabled = L.objSequenceEnabled;
    u_obj_sequence_fps = L.objSequenceFps;
    u_obj_sequence_loop = L.objSequenceLoop;
    u_obj_solid_base_enabled = L.objSolidBaseEnabled;
    u_obj_solid_dissolve_thresh = L.objSolidDissolveThresh;

    u_pt_size = L.ptSize;
    u_core_ratio = L.coreRatio;
    u_particle_type = L.particleType;
    u_particle_feather = L.particleFeather;
    u_particle_size_random = L.particleSizeRandom;
    u_particle_opacity_random = L.particleOpacityRandom;
    u_particle_rotation = L.particleRotation;
    u_particle_rot_random = L.particleRotRandom;
    u_pt_rot_x = L.ptRotX; u_pt_rot_y = L.ptRotY; u_pt_rot_z = L.ptRotZ;
    u_pt_rot_random_x = L.ptRotRandomX; u_pt_rot_random_y = L.ptRotRandomY; u_pt_rot_random_z = L.ptRotRandomZ;
    u_pt_rot_speed_x = L.ptRotSpeedX; u_pt_rot_speed_y = L.ptRotSpeedY; u_pt_rot_speed_z = L.ptRotSpeedZ;
    u_polygon_orient_to_camera = L.polygonOrientToCamera;
    u_polygon_double_sided_lighting = L.polygonDoubleSidedLighting;
    u_sprite_file_path = L.spriteFilePath;
    u_sprite_grid_cols = L.spriteGridCols;
    u_sprite_grid_rows = L.spriteGridRows;
    u_sprite_anim_fps = L.spriteAnimFps;
    u_sprite_time_mode = L.spriteTimeMode;
    u_sprite_is_video = L.spriteIsVideo;
    g_QuickMap = L.quickMap;
    u_qmap_color_strength = L.quickMap.colorStrength;

    for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
        u_lmap_slots[s] = L.lmapSlots[s];
    }
    u_lmap_source_mode = L.lmapSlots[0].sourceMode;
    u_lmap_axis = L.lmapSlots[0].axis;
    u_lmap_custom_path = L.lmapSlots[0].customPath;
    u_lmap_precomp_id = L.lmapSlots[0].precompId;
    u_lmap_color_en = L.lmapColorEn;
    u_lmap_color_strength = L.lmapColorStrength;
    u_lmap_color_slot = std::clamp(L.lmapColorSlotIdx, 0, MAX_LMAP_SLOTS - 1);
    u_lmap_opacity_en = L.lmapOpacityEn;
    u_lmap_opacity_strength = L.lmapOpacityStrength;
    u_lmap_opacity_invert = L.lmapOpacityInvert;
    u_lmap_opacity_slot = std::clamp(L.lmapOpacitySlotIdx, 0, MAX_LMAP_SLOTS - 1);
    u_lmap_size_en = L.lmapSizeEn;
    u_lmap_size_strength = L.lmapSizeStrength;
    u_lmap_size_slot = std::clamp(L.lmapSizeSlotIdx, 0, MAX_LMAP_SLOTS - 1);
    u_lmap_disp_en = L.lmapDispEn;
    u_lmap_disp_bipolar = L.lmapDispBipolar;
    u_lmap_disp_x = L.lmapDispX; u_lmap_disp_y = L.lmapDispY; u_lmap_disp_z = L.lmapDispZ;
    u_lmap_disp_slot = std::clamp(L.lmapDispSlotIdx, 0, MAX_LMAP_SLOTS - 1);
    u_lmap_fractal_en = L.lmapFractalEn;
    u_lmap_fractal_strength = L.lmapFractalStrength;
    u_lmap_fractal_slot = std::clamp(L.lmapFractalSlotIdx, 0, MAX_LMAP_SLOTS - 1);
    u_lmap_disperse_slot = std::clamp(L.lmapDisperseSlotIdx, 0, MAX_LMAP_SLOTS - 1);
    u_lmap_rot_en = L.lmapRotEn;
    u_lmap_rot_strength = L.lmapRotStrength;
    u_lmap_rot_slot = std::clamp(L.lmapRotSlotIdx, 0, MAX_LMAP_SLOTS - 1);
    u_lmap_twist_en = L.lmapTwistEn;
    u_lmap_twist_strength = L.lmapTwistStrength;
    u_lmap_twist_slot = std::clamp(L.lmapTwistSlotIdx, 0, MAX_LMAP_SLOTS - 1);
    u_lmap_audio_en = L.lmapAudioEn;
    u_lmap_audio_strength = L.lmapAudioStrength;
    u_lmap_audio_slot = std::clamp(L.lmapAudioSlotIdx, 0, MAX_LMAP_SLOTS - 1);
    u_lmap_time_mode = L.lmapSlots[0].timeMode;
    u_lmap_freeze_time = L.lmapSlots[0].freezeTime;
    u_lmap_invert_luma = L.lmapSlots[0].invertLuma;
    u_lmap_uv_scale = L.lmapSlots[0].uvScale;
    u_lmap_uv_offset_x = L.lmapSlots[0].uvOffsetX; u_lmap_uv_offset_y = L.lmapSlots[0].uvOffsetY;

    u_text_content = L.textContent;
    u_text_font_name = L.textFontName;
    u_text_bold = L.textBold;
    u_text_font_size = L.textFontSize;
    u_text_letter_spacing = L.textLetterSpacing;
    u_text_line_spacing = L.textLineSpacing;
    u_text_align = L.textAlign;
    g_TextMapDirty = true;

    u_form_generation_mode = L.formGenerationMode;
    u_fractal_type = L.fractalType;
    u_base_jitter = L.baseJitter;
    u_react_jitter = L.reactJitter;
    u_noise_scale = L.noiseScale;
    u_flow_speed = L.flowSpeed;
    u_flow_x = L.flowX; u_flow_y = L.flowY; u_flow_z = L.flowZ;
    u_fractal_flow_loop = L.fractalFlowLoop;
    u_fractal_loop_seconds = L.fractalLoopSeconds;
    u_fractal_affect_size = L.fractalAffectSize;
    u_fractal_affect_opacity = L.fractalAffectOpacity;
    u_fractal_disp_mode = L.fractalDispMode;
    u_frac_displace = L.fracDisplace;
    u_react_frac = L.reactFrac;
    u_react_sph = L.reactSph;

    u_motion_blur_enabled = L.motionBlurEnabled;
    u_motion_blur_shutter = L.motionBlurShutter;
    u_motion_blur_samples = L.motionBlurSamples;

    u_disperse_amount = L.disperseAmount;
    u_disperse_seed = L.disperseSeed;
    u_disperse_lmap_strength = L.disperseLmapStrength;
    u_twist_amount = L.twistAmount;
    u_twist_axis = L.twistAxis;
    u_kaleido_mode = L.kaleidoMode;
    u_kaleido_offset_x = L.kaleidoOffsetX; u_kaleido_offset_y = L.kaleidoOffsetY; u_kaleido_offset_z = L.kaleidoOffsetZ;
    for (int s = 0; s < MAX_SPHERICAL_FIELDS; ++s) g_SphericalFields[s] = L.sphericalFields[s];

    u_audio_map_axis = L.audioMapAxis;
    u_audio_freq_min = L.audioFreqMin;
    u_audio_freq_max = L.audioFreqMax;
    u_audio_target_displace = L.audioTargetDisplace;
    u_audio_target_size = L.audioTargetSize;
    u_audio_target_opacity = L.audioTargetOpacity;
    u_audio_target_disperse = L.audioTargetDisperse;

    u_wind_x = L.windX; u_wind_y = L.windY; u_wind_z = L.windZ;
    u_wind_affect_disperse = L.windAffectDisperse;
    u_fluid_enabled = L.fluidEnabled;
    u_fluid_strength = L.fluidStrength;
    u_fluid_scale = L.fluidScale;
    u_fluid_speed = L.fluidSpeed;
    u_fluid_swirl = L.fluidSwirl;

    for (int c = 0; c < 4; ++c) u_color[c] = L.color[c];
    u_pt_hue = L.ptHue; u_pt_sat = L.ptSat; u_pt_val = L.ptVal; u_pt_alpha = L.ptAlpha;
    u_react_hue = L.reactHue; u_react_sat = L.reactSat; u_react_val = L.reactVal;
    u_react_alpha = L.reactAlpha; u_react_gamma = L.reactGamma;
    SyncHSVAToRGB();

    ComputeSafeParticleGridDims(u_form_particles_x, u_form_particles_y, u_form_particles_z,
        g_SafeGridX, g_SafeGridY, g_SafeGridZ, total_particles);
}

inline void SelectFormLayer(int newIdx) {
    EnsureActiveFormLayerValid();
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    active_form_layer_idx = std::clamp(newIdx, 0, (int)g_FormLayers.size() - 1);
    SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    RebuildParticleBuffer();
}

inline void RecordUndoHistoryIfChanged();

inline void EnsureSceneLayerIdsValid() {
    EnsureSceneLayerIdsValidForList(g_FormLayers);
}

inline int FindSceneLayerIndexByIdForList(const std::vector<FormLayer>& layers, int layerId) {
    if (layerId <= 0) return -1;
    for (int i = 0; i < (int)layers.size(); ++i) {
        if (layers[i].layerId == layerId) return i;
    }
    return -1;
}

inline int FindSceneLayerIndexById(int layerId) {
    return FindSceneLayerIndexByIdForList(g_FormLayers, layerId);
}

inline bool WouldCreateParentCycle(int childLayerId, int candidateParentId) {
    if (candidateParentId <= 0) return false;
    if (candidateParentId == childLayerId) return true;
    int curId = candidateParentId;
    for (int depth = 0; depth < MAX_SCENE_LAYERS + 2; ++depth) {
        int idx = FindSceneLayerIndexById(curId);
        if (idx < 0) return false;
        int nextParent = g_FormLayers[idx].parentLayerId;
        if (nextParent <= 0) return false;
        if (nextParent == childLayerId) return true;
        curId = nextParent;
    }
    return true;
}

inline Mat4f ComputeLayerLocalMatrix(const FormLayer& L) {
    float sx = std::max(0.001f, (L.layerScaleX / 100.0f) * std::max(0.05f, L.layerScale));
    float sy = std::max(0.001f, (L.layerScaleY / 100.0f) * std::max(0.05f, L.layerScale));
    float sz = std::max(0.001f, (L.layerScaleZ / 100.0f) * std::max(0.05f, L.layerScale));
    Mat4f Tpos = MakeTranslateMatrix(L.layerPosX, L.layerPosY, L.layerPosZ);
    Mat4f Rz = MakeRotateZMatrix(L.layerRotZ);
    Mat4f Ry = MakeRotateYMatrix(L.layerRotY);
    Mat4f Rx = MakeRotateXMatrix(L.layerRotX);
    Mat4f S = MakeScaleMatrix(sx, sy, sz);
    Mat4f Tanc = MakeTranslateMatrix(-L.anchorX, -L.anchorY, -L.anchorZ);
    return Mat4Mul(Tpos, Mat4Mul(Rz, Mat4Mul(Ry, Mat4Mul(Rx, Mat4Mul(S, Tanc)))));
}

inline Mat4f ComputeLayerWorldMatrixForList(const std::vector<FormLayer>& layers, int layerIdx) {
    if (layerIdx < 0 || layerIdx >= (int)layers.size()) return Mat4f{};
    int chain[MAX_SCENE_LAYERS];
    int chainLen = 0;
    uint32_t visitedMask = 0u;
    int curIdx = layerIdx;
    while (curIdx >= 0 && curIdx < (int)layers.size() && chainLen < MAX_SCENE_LAYERS) {
        uint32_t bit = (1u << (uint32_t)curIdx);
        if (visitedMask & bit) break;
        visitedMask |= bit;
        chain[chainLen++] = curIdx;
        int pid = layers[curIdx].parentLayerId;
        if (pid <= 0) break;
        curIdx = FindSceneLayerIndexByIdForList(layers, pid);
    }
    Mat4f world;
    for (int k = chainLen - 1; k >= 0; --k) {
        world = Mat4Mul(world, ComputeLayerLocalMatrix(layers[chain[k]]));
    }
    return world;
}

inline Mat4f ComputeLayerWorldMatrix(int layerIdx) {
    return ComputeLayerWorldMatrixForList(g_FormLayers, layerIdx);
}

inline Mat4f ComputeLayerParentWorldMatrix(int layerIdx) {
    if (layerIdx < 0 || layerIdx >= (int)g_FormLayers.size()) return Mat4f{};
    int pIdx = FindSceneLayerIndexById(g_FormLayers[layerIdx].parentLayerId);
    if (pIdx < 0) return Mat4f{};
    return ComputeLayerWorldMatrix(pIdx);
}

inline Mat4f ComputeSceneBaseMatrix() {
    // Part A-2: 레이어 3D Transform / Null Object / 3D Camera 중심 표준 구조 — 신규 프로젝트에서는 항상 항등 행렬
    return Mat4f{};
}

inline void ComputeEffectiveCameraVectorsForList(const std::vector<FormLayer>& layers, Vec3f& outEye, Vec3f& outTgt, Vec3f& outBaseUp) {
    outEye = { u_cam_pos_x, u_cam_pos_y, u_cam_pos_z };
    outTgt = { u_cam_target_x, u_cam_target_y, u_cam_target_z };
    outBaseUp = { 0.0f, 1.0f, 0.0f };
    int pIdx = FindSceneLayerIndexByIdForList(layers, u_cam_parent_layer_id);
    if (pIdx >= 0) {
        Mat4f parentW = ComputeLayerWorldMatrixForList(layers, pIdx);
        outEye = TransformPoint3(parentW, outEye);
        outTgt = TransformPoint3(parentW, outTgt);
        outBaseUp = Vec3Normalize(TransformDir3(parentW, outBaseUp), { 0.0f, 1.0f, 0.0f });
    }
}

inline void ComputeEffectiveCameraVectors(Vec3f& outEye, Vec3f& outTgt, Vec3f& outBaseUp) {
    ComputeEffectiveCameraVectorsForList(g_FormLayers, outEye, outTgt, outBaseUp);
}

inline void CleanupSingleFormLayerGpuCache(FormLayerGpuCache& c) {
    if (c.particleSSBO != 0) { glDeleteBuffers(1, &c.particleSSBO); c.particleSSBO = 0; }
    if (c.objVertexSSBO != 0) { glDeleteBuffers(1, &c.objVertexSSBO); c.objVertexSSBO = 0; }
    if (c.objSolidVAO != 0) { glDeleteVertexArrays(1, &c.objSolidVAO); c.objSolidVAO = 0; }
    if (c.objSolidVBO != 0) { glDeleteBuffers(1, &c.objSolidVBO); c.objSolidVBO = 0; }
    c.objSolidVertCount = 0;
    c.objSeqPaths.clear();
    c.objSeqFrameCache.clear();
    c.objSeqSolidCache.clear();
    c.objSeqCacheOrder.clear();
    c.objSeqCurFrame = -1;
    c.objSeqHasNormBounds = false;
    c.loadedObjPath.clear();
    c.loadedObjSampleMode = -1;
    c.loadedObjSurfaceCount = -1;
    c.loadedObjSeqEnabled = false;
    if (c.lmapTex != 0) { glDeleteTextures(1, &c.lmapTex); c.lmapTex = 0; }
    if (c.spriteTex != 0) { glDeleteTextures(1, &c.spriteTex); c.spriteTex = 0; }
    if (c.textTex != 0) { glDeleteTextures(1, &c.textTex); c.textTex = 0; }
    if (c.quickMapLutTex != 0) { glDeleteTextures(1, &c.quickMapLutTex); c.quickMapLutTex = 0; }
    if (c.lmapFreezeTex != 0) { glDeleteTextures(1, &c.lmapFreezeTex); c.lmapFreezeTex = 0; }
    for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
        if (c.slotLmapTex[s] != 0) { glDeleteTextures(1, &c.slotLmapTex[s]); c.slotLmapTex[s] = 0; }
        if (c.slotFreezeTex[s] != 0) { glDeleteTextures(1, &c.slotFreezeTex[s]); c.slotFreezeTex[s] = 0; }
        c.slotLmapW[s] = c.slotLmapH[s] = 0;
        c.slotLoadedLmapPath[s].clear();
        c.slotFreezePath[s].clear();
        c.slotFreezeTime[s] = -999.0f;
    }
    c.lastQuickMapRev = 0;
    c.velocityInitialized = false;
    c.lastBaseFormType = -1;
    c.loadedFreezeVideoPath.clear();
    c.loadedFreezeTime = -999.0f;
    c.ssboCapacity = 0;
    c.objVertexCount = 0;
}

inline void CleanupCompositionFBO(SceneComposition& comp) {
    if (comp.colorTex[0] != 0 || comp.colorTex[1] != 0) {
        glDeleteTextures(2, comp.colorTex);
        comp.colorTex[0] = comp.colorTex[1] = 0;
    }
    if (comp.depthRbo != 0) { glDeleteRenderbuffers(1, &comp.depthRbo); comp.depthRbo = 0; }
    if (comp.fbo != 0) { glDeleteFramebuffers(1, &comp.fbo); comp.fbo = 0; }
    comp.fboW = comp.fboH = 0;
}

inline void EnsureCompositionFBO(SceneComposition& comp, int w, int h) {
    w = std::max(1, w);
    h = std::max(1, h);
    if (comp.fbo != 0 && comp.fboW == w && comp.fboH == h) return;
    if (comp.fbo == 0) glGenFramebuffers(1, &comp.fbo);
    if (comp.colorTex[0] == 0) glGenTextures(2, comp.colorTex);
    if (comp.depthRbo == 0) glGenRenderbuffers(1, &comp.depthRbo);

    glBindFramebuffer(GL_FRAMEBUFFER, comp.fbo);
    for (int i = 0; i < 2; ++i) {
        glBindTexture(GL_TEXTURE_2D, comp.colorTex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, comp.colorTex[i], 0);
    }
    glBindRenderbuffer(GL_RENDERBUFFER, comp.depthRbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, comp.depthRbo);
    GLenum att[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glDrawBuffers(2, att);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    comp.fboW = w;
    comp.fboH = h;
}

inline void EnsureLayerTempFBOs(int w, int h) {
    w = std::max(1, w);
    h = std::max(1, h);
    if (layerTempFBO != 0 && matteTempFBO != 0 && current_layer_temp_w == w && current_layer_temp_h == h) return;

    auto setupTarget = [&](GLuint& fbo, GLuint tex[2], GLuint& depthRbo) {
        if (fbo == 0) glGenFramebuffers(1, &fbo);
        if (tex[0] == 0) glGenTextures(2, tex);
        if (depthRbo == 0) glGenRenderbuffers(1, &depthRbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        for (int i = 0; i < 2; ++i) {
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, tex[i], 0);
        }
        glBindRenderbuffer(GL_RENDERBUFFER, depthRbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRbo);
        GLenum att[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glDrawBuffers(2, att);
    };
    setupTarget(layerTempFBO, layerTempColorTex, layerTempDepthRbo);
    setupTarget(matteTempFBO, matteTempColorTex, matteTempDepthRbo);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    current_layer_temp_w = w;
    current_layer_temp_h = h;
}

inline void EnsureEffectPingPongFBOs(int w, int h) {
    w = std::max(1, w);
    h = std::max(1, h);
    if (fxPingFBO[0] != 0 && fxPingFBO[1] != 0 && fxGlowTempFBO[0] != 0 && current_fx_fbo_w == w && current_fx_fbo_h == h) return;

    for (int p = 0; p < 2; ++p) {
        if (fxPingFBO[p] == 0) glGenFramebuffers(1, &fxPingFBO[p]);
        if (fxPingColorTex[p][0] == 0) glGenTextures(2, fxPingColorTex[p]);
        if (fxPingDepthRbo[p] == 0) glGenRenderbuffers(1, &fxPingDepthRbo[p]);
        glBindFramebuffer(GL_FRAMEBUFFER, fxPingFBO[p]);
        for (int a = 0; a < 2; ++a) {
            glBindTexture(GL_TEXTURE_2D, fxPingColorTex[p][a]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + a, GL_TEXTURE_2D, fxPingColorTex[p][a], 0);
        }
        glBindRenderbuffer(GL_RENDERBUFFER, fxPingDepthRbo[p]);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, fxPingDepthRbo[p]);
        GLenum att[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glDrawBuffers(2, att);

        if (fxGlowTempFBO[p] == 0) glGenFramebuffers(1, &fxGlowTempFBO[p]);
        if (fxGlowTempTex[p] == 0) glGenTextures(1, &fxGlowTempTex[p]);
        glBindFramebuffer(GL_FRAMEBUFFER, fxGlowTempFBO[p]);
        glBindTexture(GL_TEXTURE_2D, fxGlowTempTex[p]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fxGlowTempTex[p], 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    current_fx_fbo_w = w;
    current_fx_fbo_h = h;
}

inline void CleanupEffectPingPongFBOs() {
    for (int p = 0; p < 2; ++p) {
        if (fxPingColorTex[p][0] != 0 || fxPingColorTex[p][1] != 0) {
            glDeleteTextures(2, fxPingColorTex[p]);
            fxPingColorTex[p][0] = fxPingColorTex[p][1] = 0;
        }
        if (fxPingDepthRbo[p] != 0) { glDeleteRenderbuffers(1, &fxPingDepthRbo[p]); fxPingDepthRbo[p] = 0; }
        if (fxPingFBO[p] != 0) { glDeleteFramebuffers(1, &fxPingFBO[p]); fxPingFBO[p] = 0; }
        if (fxGlowTempTex[p] != 0) { glDeleteTextures(1, &fxGlowTempTex[p]); fxGlowTempTex[p] = 0; }
        if (fxGlowTempFBO[p] != 0) { glDeleteFramebuffers(1, &fxGlowTempFBO[p]); fxGlowTempFBO[p] = 0; }
    }
    current_fx_fbo_w = current_fx_fbo_h = 0;
}

inline void CleanupViewportPaneFBOs() {
    for (int i = 0; i < 4; ++i) {
        ViewportPaneState& p = g_ViewportPanes[i];
        if (p.hdrColorTex[0] != 0 || p.hdrColorTex[1] != 0) {
            glDeleteTextures(2, p.hdrColorTex);
            p.hdrColorTex[0] = p.hdrColorTex[1] = 0;
        }
        if (p.hdrDepthRbo != 0) { glDeleteRenderbuffers(1, &p.hdrDepthRbo); p.hdrDepthRbo = 0; }
        if (p.hdrFbo != 0) { glDeleteFramebuffers(1, &p.hdrFbo); p.hdrFbo = 0; }
        if (p.outTex != 0) { glDeleteTextures(1, &p.outTex); p.outTex = 0; }
        if (p.outFbo != 0) { glDeleteFramebuffers(1, &p.outFbo); p.outFbo = 0; }
        p.fboW = p.fboH = 0;
    }
}

inline void EnsureViewportPaneFBO(ViewportPaneState& p, int w, int h) {
    w = std::max(64, w);
    h = std::max(64, h);
    if (p.hdrFbo != 0 && p.outFbo != 0 && p.fboW == w && p.fboH == h) return;

    if (p.hdrColorTex[0] != 0 || p.hdrColorTex[1] != 0) { glDeleteTextures(2, p.hdrColorTex); p.hdrColorTex[0] = p.hdrColorTex[1] = 0; }
    if (p.hdrDepthRbo != 0) { glDeleteRenderbuffers(1, &p.hdrDepthRbo); p.hdrDepthRbo = 0; }
    if (p.hdrFbo != 0) { glDeleteFramebuffers(1, &p.hdrFbo); p.hdrFbo = 0; }
    if (p.outTex != 0) { glDeleteTextures(1, &p.outTex); p.outTex = 0; }
    if (p.outFbo != 0) { glDeleteFramebuffers(1, &p.outFbo); p.outFbo = 0; }

    glGenFramebuffers(1, &p.hdrFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, p.hdrFbo);
    glGenTextures(2, p.hdrColorTex);
    for (int k = 0; k < 2; ++k) {
        glBindTexture(GL_TEXTURE_2D, p.hdrColorTex[k]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + k, GL_TEXTURE_2D, p.hdrColorTex[k], 0);
    }
    glGenRenderbuffers(1, &p.hdrDepthRbo);
    glBindRenderbuffer(GL_RENDERBUFFER, p.hdrDepthRbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, p.hdrDepthRbo);
    GLenum att[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glDrawBuffers(2, att);

    glGenFramebuffers(1, &p.outFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, p.outFbo);
    glGenTextures(1, &p.outTex);
    glBindTexture(GL_TEXTURE_2D, p.outTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, p.outTex, 0);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    p.fboW = w;
    p.fboH = h;
}

inline void CleanupStage10FBOs() {
    CleanupEffectPingPongFBOs();
    CleanupViewportPaneFBOs();
    for (auto& comp : g_Compositions) {
        CleanupCompositionFBO(comp);
    }
    if (layerTempColorTex[0] != 0 || layerTempColorTex[1] != 0) {
        glDeleteTextures(2, layerTempColorTex);
        layerTempColorTex[0] = layerTempColorTex[1] = 0;
    }
    if (layerTempDepthRbo != 0) { glDeleteRenderbuffers(1, &layerTempDepthRbo); layerTempDepthRbo = 0; }
    if (layerTempFBO != 0) { glDeleteFramebuffers(1, &layerTempFBO); layerTempFBO = 0; }
    if (matteTempColorTex[0] != 0 || matteTempColorTex[1] != 0) {
        glDeleteTextures(2, matteTempColorTex);
        matteTempColorTex[0] = matteTempColorTex[1] = 0;
    }
    if (matteTempDepthRbo != 0) { glDeleteRenderbuffers(1, &matteTempDepthRbo); matteTempDepthRbo = 0; }
    if (matteTempFBO != 0) { glDeleteFramebuffers(1, &matteTempFBO); matteTempFBO = 0; }
    current_layer_temp_w = current_layer_temp_h = 0;
}

inline void SwitchActiveComposition(int newCompIdx) {
    EnsureCompositionsInitialized();
    EnsureActiveFormLayerValid();
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    SyncActiveCompFromGlobals();

    g_ActiveCompIdx = std::clamp(newCompIdx, 0, (int)g_Compositions.size() - 1);
    SceneComposition& nextC = g_Compositions[g_ActiveCompIdx];
    if (nextC.layers.empty()) nextC.layers.push_back(FormLayer{});
    g_FormLayers = nextC.layers;
    EnsureSceneLayerIdsValid();
    active_form_layer_idx = std::clamp(nextC.activeLayerIdx, 0, (int)g_FormLayers.size() - 1);
    u_mask_edit_mode = false;
    SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    RebuildParticleBuffer();
}

inline int AddNewPreComp(bool switchToNew = true) {
    EnsureCompositionsInitialized();
    if ((int)g_Compositions.size() >= MAX_COMPOSITIONS) return -1;
    EnsureActiveFormLayerValid();
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    SyncActiveCompFromGlobals();

    SceneComposition nc;
    nc.compId = g_NextCompId++;
    int preNum = (int)g_Compositions.size();
    nc.name = "Pre-Comp " + std::to_string(preNum);
    FormLayer starter;
    starter.layerId = 1;
    starter.layerType = LAYER_FORM;
    starter.name = "Pre-Comp Form 1";
    starter.baseFormType = FORM_SPHERE;
    starter.ptHue = 205.0f;
    starter.ptSat = 85.0f;
    starter.ptVal = 100.0f;
    ImGui::ColorConvertHSVtoRGB(starter.ptHue / 360.0f, 0.85f, 1.0f, starter.color[0], starter.color[1], starter.color[2]);
    starter.color[3] = 1.0f;
    nc.layers = { starter };
    nc.activeLayerIdx = 0;

    g_Compositions.push_back(nc);
    int newIdx = (int)g_Compositions.size() - 1;
    if (switchToNew) {
        SwitchActiveComposition(newIdx);
    }
    RecordUndoHistoryIfChanged();
    return nc.compId;
}

inline void DeletePreComp(int compIdx) {
    EnsureCompositionsInitialized();
    if (compIdx <= 0 || compIdx >= (int)g_Compositions.size()) return;
    EnsureActiveFormLayerValid();
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    SyncActiveCompFromGlobals();

    int deletedCompId = g_Compositions[compIdx].compId;
    for (const auto& delL : g_Compositions[compIdx].layers) {
        ReleaseVideoDecoderForLayer(delL.layerId);
        CleanupOrphanedBindingsForLayer(delL.layerId);
        if (u_cam_parent_layer_id == delL.layerId) u_cam_parent_layer_id = -1;
    }
    g_PlaylistClips.erase(
        std::remove_if(g_PlaylistClips.begin(), g_PlaylistClips.end(),
            [&](const PlaylistClip& c) {
                return (c.linkedCompId == deletedCompId && (c.clipType == CLIP_LAYER || c.clipType == CLIP_IMAGE || c.clipType == CLIP_VIDEO || c.clipType == CLIP_AUTOMATION));
            }),
        g_PlaylistClips.end());
    CleanupCompositionFBO(g_Compositions[compIdx]);
    for (int l = 0; l < MAX_FORM_LAYERS; ++l) {
        CleanupSingleFormLayerGpuCache(g_CompLayerGpu[compIdx][l]);
    }
    g_Compositions.erase(g_Compositions.begin() + compIdx);
    for (int c = compIdx; c + 1 < MAX_COMPOSITIONS; ++c) {
        for (int l = 0; l < MAX_FORM_LAYERS; ++l) {
            std::swap(g_CompLayerGpu[c][l], g_CompLayerGpu[c + 1][l]);
        }
    }
    for (auto& comp : g_Compositions) {
        for (auto& L : comp.layers) {
            if (L.precompSourceCompId == deletedCompId) L.precompSourceCompId = -1;
            if (L.lmapPrecompId == deletedCompId) L.lmapPrecompId = -1;
            for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
                if (L.lmapSlots[s].precompId == deletedCompId) L.lmapSlots[s].precompId = -1;
            }
            for (auto& fx : L.effects) {
                if (fx.dmapPrecompId == deletedCompId) fx.dmapPrecompId = -1;
            }
        }
    }
    int nextActive = (g_ActiveCompIdx == compIdx) ? 0 : ((g_ActiveCompIdx > compIdx) ? g_ActiveCompIdx - 1 : g_ActiveCompIdx);
    g_ActiveCompIdx = std::clamp(nextActive, 0, (int)g_Compositions.size() - 1);
    g_FormLayers = g_Compositions[g_ActiveCompIdx].layers;
    EnsureSceneLayerIdsValid();
    active_form_layer_idx = std::clamp(g_Compositions[g_ActiveCompIdx].activeLayerIdx, 0, (int)g_FormLayers.size() - 1);
    SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    RebuildParticleBuffer();
    RecordUndoHistoryIfChanged();
}

inline void AddNewSceneLayer(int layerType) {
    EnsureCompositionsInitialized();
    EnsureActiveFormLayerValid();
    EnsureSceneLayerIdsValid();
    if ((int)g_FormLayers.size() >= MAX_FORM_LAYERS) return;
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);

    FormLayer nl;
    nl.layerId = g_NextLayerId++;
    nl.layerType = std::clamp(layerType, (int)LAYER_FORM, (int)LAYER_MEDIA);

    int typeCount = 0;
    for (const auto& existing : g_FormLayers) {
        if (existing.layerType == nl.layerType) ++typeCount;
    }

    if (nl.layerType == LAYER_FORM) {
        int idx = typeCount;
        nl.name = "Form Layer " + std::to_string(idx + 1);
        // 순수 3D 흰색 파티클 격자 표준 초기값
        nl.ptHue = 0.0f;
        nl.ptSat = 0.0f;
        nl.ptVal = 100.0f;
        nl.ptAlpha = 100.0f;
        nl.color[0] = 1.0f; nl.color[1] = 1.0f; nl.color[2] = 1.0f; nl.color[3] = 1.0f;
        nl.baseFormType = FORM_BOX_GRID;
        nl.layerPosZ = -80.0f * (float)idx;
        nl.blendMode = LAYER_BLEND_ADDITIVE;
    }
    else if (nl.layerType == LAYER_SOLID) {
        nl.name = "Solid " + std::to_string(typeCount + 1);
        nl.blendMode = LAYER_BLEND_ALPHA;
        nl.glowWeight = 0.0f;
        nl.solidWidth = 600.0f;
        nl.solidHeight = 400.0f;
        nl.solidColor[0] = 0.16f; nl.solidColor[1] = 0.24f; nl.solidColor[2] = 0.38f; nl.solidColor[3] = 1.0f;
        nl.solidColor2[0] = 0.04f; nl.solidColor2[1] = 0.07f; nl.solidColor2[2] = 0.12f; nl.solidColor2[3] = 1.0f;
        nl.solidGradEnabled = true;
        nl.layerPosZ = -180.0f;
        nl.is3DLayer = false; // 신규 Solid는 화면 정합 2D 평면으로 시작
    }
    else if (nl.layerType == LAYER_NULL) {
        nl.name = "Null Object " + std::to_string(typeCount + 1);
        nl.blendMode = LAYER_BLEND_ALPHA;
    }
    else if (nl.layerType == LAYER_ADJUSTMENT) {
        nl.name = "Adjustment " + std::to_string(typeCount + 1);
        nl.blendMode = LAYER_BLEND_ALPHA;
        nl.adjBrightness = 0.0f;
        nl.adjContrast = 1.0f;
        nl.adjHueShift = 0.0f;
        nl.adjSaturation = 1.0f;
        nl.adjExposure = 0.0f;
        nl.adjGlowBoost = 0.0f;
    }
    else if (nl.layerType == LAYER_PRECOMP) {
        nl.name = "Pre-Comp Layer " + std::to_string(typeCount + 1);
        nl.blendMode = LAYER_BLEND_ALPHA;
        nl.is3DLayer = false; // 신규 Pre-Comp는 화면 정합 2D 평면으로 시작
        nl.solidWidth = 960.0f;
        nl.solidHeight = 540.0f;
        int curCompId = g_Compositions[g_ActiveCompIdx].compId;
        int foundCompId = -1;
        for (int c = 0; c < (int)g_Compositions.size(); ++c) {
            if (!WouldCreateCompCycle(curCompId, g_Compositions[c].compId)) {
                foundCompId = g_Compositions[c].compId;
                break;
            }
        }
        if (foundCompId < 0 && (int)g_Compositions.size() < MAX_COMPOSITIONS) {
            foundCompId = AddNewPreComp(false);
        }
        nl.precompSourceCompId = foundCompId;
    }
    else if (nl.layerType == LAYER_MEDIA) {
        nl.name = "Media Layer " + std::to_string(typeCount + 1);
        nl.blendMode = LAYER_BLEND_ALPHA;
        nl.glowWeight = 0.0f;
        nl.is3DLayer = false; // 신규 미디어는 화면 정합 2D 배경으로 시작
        nl.mediaFitMode = MEDIA_FIT_CONTAIN;
        nl.mediaLoop = true;
        nl.mediaPlaybackSpeed = 1.0f;
        nl.mediaReverse = false;
    }

    g_FormLayers.push_back(nl);
    active_form_layer_idx = (int)g_FormLayers.size() - 1;
    // Part 2-1: 새 시각 레이어 생성 시 타임라인 빈 트랙에 기본 1칸 길이의 클립 자동 배치
    if (nl.layerType != LAYER_NULL) {
        int curCompId = g_Compositions[g_ActiveCompIdx].compId;
        CreateLayerClipOnTimeline(g_FormLayers[active_form_layer_idx], curCompId, -1, false);
    }
    SyncActiveCompFromGlobals();
    SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    RebuildParticleBuffer();
    RecordUndoHistoryIfChanged();
}

inline int CreateMediaSceneLayerFromPath(const std::string& path, bool isVideo, int preferredTrack = -1, bool insertAtBottom = false) {
    if (path.empty()) return -1;
    EnsureCompositionsInitialized();
    EnsureActiveFormLayerValid();
    EnsureSceneLayerIdsValid();
    if ((int)g_FormLayers.size() >= MAX_FORM_LAYERS) {
        g_ErrorMessage = Tr("최대 씬 레이어 수(12개)에 도달했습니다. 기존 레이어를 삭제한 뒤 미디어를 추가해 주세요.",
            "Maximum scene layer count (12) reached. Delete a layer before importing more media.");
        g_ShowError = true;
        return -1;
    }

    int mw = 0, mh = 0;
    float mediaDurSec = -1.0f;
    if (isVideo) {
        VideoMetaInfo meta;
        if (!ProbeVideoFileMetadata(path, meta)) {
            g_ErrorMessage = Tr("비디오 정보를 읽을 수 없습니다 (FFmpeg / ffprobe 설치를 확인해 주세요).",
                "Failed to read video metadata (please check FFmpeg / ffprobe installation).");
            g_ShowError = true;
            return -1;
        }
        mw = meta.width; mh = meta.height;
        mediaDurSec = (float)std::max(0.5, meta.durationSec);
    }
    else {
        GLuint tex = AcquireCachedImageTexture(path, mw, mh);
        if (tex == 0 || mw <= 0 || mh <= 0) {
            g_ErrorMessage = std::string(Tr("이미지 파일을 불러올 수 없습니다:\n", "Failed to load image file:\n")) + path;
            g_ShowError = true;
            return -1;
        }
        mediaDurSec = GetDefaultNewClipDurationSec();
    }

    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);

    FormLayer nl;
    nl.layerId = g_NextLayerId++;
    nl.layerType = LAYER_MEDIA;
    nl.name = GetShortFileName(path);
    nl.visible = true;
    nl.blendMode = LAYER_BLEND_ALPHA;
    nl.glowWeight = 0.0f;
    nl.is3DLayer = false; // 가져온 이미지/비디오는 기본 2D 화면 고정 배경
    nl.mediaPath = path;
    nl.mediaIsVideo = isVideo;
    nl.mediaFitMode = MEDIA_FIT_CONTAIN;
    nl.mediaUvMin[0] = 0.0f; nl.mediaUvMin[1] = 0.0f;
    nl.mediaUvMax[0] = 1.0f; nl.mediaUvMax[1] = 1.0f;
    nl.mediaTimeOffset = 0.0f;
    nl.mediaLoop = true;
    nl.mediaPlaybackSpeed = 1.0f;
    nl.mediaReverse = false;
    nl.mediaOrigDurationSec = isVideo ? mediaDurSec : 0.0f;
    nl.solidWidth = (float)mw;
    nl.solidHeight = (float)mh;

    if (insertAtBottom) {
        g_FormLayers.insert(g_FormLayers.begin(), nl);
        for (int i = MAX_FORM_LAYERS - 1; i > 0; --i) {
            std::swap(g_CompLayerGpu[g_ActiveCompIdx][i], g_CompLayerGpu[g_ActiveCompIdx][i - 1]);
        }
        active_form_layer_idx = 0;
    }
    else {
        g_FormLayers.push_back(nl);
        active_form_layer_idx = (int)g_FormLayers.size() - 1;
    }

    int curCompId = g_Compositions[g_ActiveCompIdx].compId;
    CreateLayerClipOnTimeline(g_FormLayers[active_form_layer_idx], curCompId, preferredTrack, insertAtBottom, mediaDurSec);
    SyncActiveCompFromGlobals();
    SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    RecordUndoHistoryIfChanged();
    g_SaveStatusText = std::string(Tr("3D 미디어 레이어 추가: ", "Added 3D Media Layer: ")) + nl.name;
    g_SaveStatusTimer = 2.8f;
    return nl.layerId;
}

inline bool ReplaceActiveMediaLayerFile(const std::string& path) {
    if (path.empty()) return false;
    EnsureActiveFormLayerValid();
    FormLayer& activeL = g_FormLayers[active_form_layer_idx];
    if (activeL.layerType != LAYER_MEDIA) return false;
    bool isVid = IsVideoFileExtension(path);
    int mw = 0, mh = 0;
    float newDur = -1.0f;
    if (isVid) {
        VideoMetaInfo meta;
        if (!ProbeVideoFileMetadata(path, meta)) {
            g_ErrorMessage = Tr("비디오 정보를 읽을 수 없습니다 (FFmpeg / ffprobe 설치를 확인해 주세요).",
                "Failed to read video metadata (please check FFmpeg / ffprobe installation).");
            g_ShowError = true;
            return false;
        }
        mw = meta.width; mh = meta.height;
        newDur = (float)std::max(0.5, meta.durationSec);
    }
    else {
        GLuint tex = AcquireCachedImageTexture(path, mw, mh);
        if (tex == 0) {
            g_ErrorMessage = std::string(Tr("이미지 파일을 불러올 수 없습니다:\n", "Failed to load image file:\n")) + path;
            g_ShowError = true;
            return false;
        }
    }

    ReleaseVideoDecoderForLayer(activeL.layerId);
    activeL.mediaPath = path;
    activeL.mediaIsVideo = isVid;
    activeL.mediaOrigDurationSec = isVid ? newDur : 0.0f;
    activeL.name = GetShortFileName(path);
    activeL.solidWidth = (float)mw;
    activeL.solidHeight = (float)mh;
    activeL.mediaUvMin[0] = 0.0f; activeL.mediaUvMin[1] = 0.0f;
    activeL.mediaUvMax[0] = 1.0f; activeL.mediaUvMax[1] = 1.0f;

    int curCompId = g_Compositions[g_ActiveCompIdx].compId;
    for (auto& c : g_PlaylistClips) {
        if (c.linkedLayerId == activeL.layerId && c.linkedCompId == curCompId) {
            c.clipType = isVid ? CLIP_VIDEO : CLIP_IMAGE;
            c.mediaPath = path;
            c.name = activeL.name;
            if (isVid && newDur > 0.1f) {
                c.origMediaDurationSec = newDur;
                c.durationSec = std::max(0.05f, newDur / std::clamp(activeL.mediaPlaybackSpeed, 0.05f, 8.0f));
            }
        }
    }
    SyncFormLayerToGlobals(activeL);
    SyncActiveCompFromGlobals();
    RecordUndoHistoryIfChanged();
    return true;
}

inline void SelectSceneLayerForClip(const PlaylistClip& clip) {
    if ((clip.clipType != CLIP_LAYER && clip.clipType != CLIP_IMAGE && clip.clipType != CLIP_VIDEO) || clip.linkedLayerId <= 0) return;
    EnsureCompositionsInitialized();
    int targetCompIdx = FindCompositionIndexById(clip.linkedCompId);
    if (targetCompIdx >= 0 && targetCompIdx != g_ActiveCompIdx) {
        SwitchActiveComposition(targetCompIdx);
    }
    int layerIdx = FindSceneLayerIndexById(clip.linkedLayerId);
    if (layerIdx >= 0 && layerIdx < (int)g_FormLayers.size() && layerIdx != active_form_layer_idx) {
        SelectFormLayer(layerIdx);
    }
}

inline void EnsureDefaultLayerClipOnTimeline() {
    EnsureCompositionsInitialized();
    EnsureActiveFormLayerValid();
    EnsureSceneLayerIdsValid();
    if (g_FormLayers.empty()) return;
    int compId = g_Compositions[g_ActiveCompIdx].compId;
    for (const auto& c : g_PlaylistClips) {
        if (c.clipType == CLIP_LAYER) return;
    }
    CreateLayerClipOnTimeline(g_FormLayers[0], compId, 0, true);
    SyncActiveCompFromGlobals();
}

inline void AddNewFormLayer() {
    AddNewSceneLayer(LAYER_FORM);
}

inline void MoveActiveFormLayer(int delta) {
    EnsureCompositionsInitialized();
    EnsureActiveFormLayerValid();
    int n = (int)g_FormLayers.size();
    int targetIdx = active_form_layer_idx + delta;
    if (targetIdx < 0 || targetIdx >= n || targetIdx == active_form_layer_idx) return;
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    std::swap(g_FormLayers[active_form_layer_idx], g_FormLayers[targetIdx]);
    std::swap(g_CompLayerGpu[g_ActiveCompIdx][active_form_layer_idx], g_CompLayerGpu[g_ActiveCompIdx][targetIdx]);
    active_form_layer_idx = targetIdx;
    SyncActiveCompFromGlobals();
    SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    RecordUndoHistoryIfChanged();
}

inline void DuplicateActiveFormLayer() {
    EnsureCompositionsInitialized();
    EnsureActiveFormLayerValid();
    EnsureSceneLayerIdsValid();
    if ((int)g_FormLayers.size() >= MAX_FORM_LAYERS) return;
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);

    FormLayer dup = g_FormLayers[active_form_layer_idx];
    dup.layerId = g_NextLayerId++;
    dup.name = dup.name + " Copy";
    dup.layerPosX += 40.0f;
    g_FormLayers.insert(g_FormLayers.begin() + active_form_layer_idx + 1, dup);
    for (int i = MAX_FORM_LAYERS - 1; i > active_form_layer_idx + 1; --i) {
        std::swap(g_CompLayerGpu[g_ActiveCompIdx][i], g_CompLayerGpu[g_ActiveCompIdx][i - 1]);
    }
    g_CompLayerGpu[g_ActiveCompIdx][active_form_layer_idx + 1].velocityInitialized = false;
    active_form_layer_idx += 1;
    if (g_FormLayers[active_form_layer_idx].layerType != LAYER_NULL) {
        int curCompId = g_Compositions[g_ActiveCompIdx].compId;
        CreateLayerClipOnTimeline(g_FormLayers[active_form_layer_idx], curCompId, -1, false);
    }
    SyncActiveCompFromGlobals();
    SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    RebuildParticleBuffer();
    RecordUndoHistoryIfChanged();
}

inline void DeleteActiveFormLayer() {
    EnsureCompositionsInitialized();
    EnsureActiveFormLayerValid();
    if (g_FormLayers.size() <= 1) return;
    int deletedId = g_FormLayers[active_form_layer_idx].layerId;
    int delIdx = active_form_layer_idx;
    g_FormLayers.erase(g_FormLayers.begin() + delIdx);
    for (int i = delIdx; i + 1 < MAX_FORM_LAYERS; ++i) {
        std::swap(g_CompLayerGpu[g_ActiveCompIdx][i], g_CompLayerGpu[g_ActiveCompIdx][i + 1]);
    }
    for (auto& L : g_FormLayers) {
        if (L.parentLayerId == deletedId) L.parentLayerId = -1;
        if (L.trackMatteSourceLayerId == deletedId) L.trackMatteSourceLayerId = -1;
        for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
            if (L.lmapSlots[s].mediaLayerId == deletedId) L.lmapSlots[s].mediaLayerId = -1;
        }
    }
    ReleaseVideoDecoderForLayer(deletedId);
    CleanupOrphanedBindingsForLayer(deletedId);
    if (u_cam_parent_layer_id == deletedId) u_cam_parent_layer_id = -1;
    int delCompId = g_Compositions[g_ActiveCompIdx].compId;
    g_PlaylistClips.erase(
        std::remove_if(g_PlaylistClips.begin(), g_PlaylistClips.end(),
            [&](const PlaylistClip& c) {
                return ((c.clipType == CLIP_LAYER || c.clipType == CLIP_IMAGE || c.clipType == CLIP_VIDEO)
                    && c.linkedLayerId == deletedId && c.linkedCompId == delCompId);
            }),
        g_PlaylistClips.end());
    SyncAudioPlaybackSpans();
    active_form_layer_idx = std::clamp(active_form_layer_idx, 0, (int)g_FormLayers.size() - 1);
    SyncActiveCompFromGlobals();
    SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    RebuildParticleBuffer();
    RecordUndoHistoryIfChanged();
}

// 9단계: Adjustment Layer 후처리용 스크래치 FBO (hdrFBO의 2개 컬러 버퍼와 동일 포맷)
inline void EnsureAdjustmentScratchFBO(int w, int h) {
    w = std::max(1, w);
    h = std::max(1, h);
    if (adjScratchFBO != 0 && current_adj_w == w && current_adj_h == h) return;
    if (adjScratchFBO == 0) glGenFramebuffers(1, &adjScratchFBO);
    if (adjScratchColorTex[0] == 0) glGenTextures(2, adjScratchColorTex);
    glBindFramebuffer(GL_FRAMEBUFFER, adjScratchFBO);
    for (int i = 0; i < 2; ++i) {
        glBindTexture(GL_TEXTURE_2D, adjScratchColorTex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, adjScratchColorTex[i], 0);
    }
    GLenum att[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glDrawBuffers(2, att);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    current_adj_w = w;
    current_adj_h = h;
}

inline void CleanupAdjustmentScratchFBO() {
    if (adjScratchColorTex[0] != 0 || adjScratchColorTex[1] != 0) {
        glDeleteTextures(2, adjScratchColorTex);
        adjScratchColorTex[0] = adjScratchColorTex[1] = 0;
    }
    if (adjScratchFBO != 0) { glDeleteFramebuffers(1, &adjScratchFBO); adjScratchFBO = 0; }
    current_adj_w = current_adj_h = 0;
}

// 8단계-A4: 실제 Shadow Map FBO (512x512 GL_DEPTH_COMPONENT24) 초기화/정리
inline void EnsureShadowMapFBO() {
    if (shadowMapFBO != 0 && shadowMapDepthTex != 0) return;
    if (shadowMapFBO == 0) glGenFramebuffers(1, &shadowMapFBO);
    if (shadowMapDepthTex == 0) glGenTextures(1, &shadowMapDepthTex);
    glBindTexture(GL_TEXTURE_2D, shadowMapDepthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float borderCol[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderCol);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowMapDepthTex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

inline void CleanupShadowMapFBO() {
    if (shadowMapDepthTex != 0) { glDeleteTextures(1, &shadowMapDepthTex); shadowMapDepthTex = 0; }
    if (shadowMapFBO != 0) { glDeleteFramebuffers(1, &shadowMapFBO); shadowMapFBO = 0; }
}

// 8단계-A2: Layer Maps 비디오 Freeze Frame 단일 프레임 추출 캐싱
inline bool ExtractVideoFreezeFrameToTexture(GLuint& texId, const std::string& videoPath, int vidW, int vidH, float freezeSec) {
    if (videoPath.empty() || vidW <= 0 || vidH <= 0) return false;
    int targetW = std::min(vidW, 1024);
    int targetH = std::max(1, (int)std::round((double)targetW * (double)vidH / (double)std::max(1, vidW)));
    targetW = std::max(2, targetW & ~1);
    targetH = std::max(2, targetH & ~1);
    float safeSec = std::max(0.0f, freezeSec);
    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
        "ffmpeg -v error -ss %.3f -i \"%s\" -frames:v 1 -vf \"scale=%d:%d,vflip\" -f image2pipe -pix_fmt rgb24 -vcodec rawvideo -",
        safeSec, videoPath.c_str(), targetW, targetH);
    HANDLE hProc = NULL;
    FILE* pipe = OpenHiddenPipe(cmd, "rb", &hProc);
    if (!pipe) return false;
    size_t byteCount = (size_t)targetW * (size_t)targetH * 3;
    std::vector<uint8_t> buf(byteCount, 0);
    size_t got = fread(buf.data(), 1, byteCount, pipe);
    fclose(pipe);
    if (hProc) { WaitForSingleObject(hProc, 1500); CloseHandle(hProc); }
    if (got < byteCount) return false;

    if (texId == 0) glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, targetW, targetH, 0, GL_RGB, GL_UNSIGNED_BYTE, buf.data());
    return true;
}

// 컴포지션·레이어별 독립 GPU 캐시(SSBO / OBJ / Custom LayerMap / Built-in Text / Custom Sprite / Quick Maps LUT / Freeze Frame) 지연 갱신
inline void EnsureFormLayerGpuReadyForComp(int compIdx, int slotIdx, const FormLayer& L, int& outGx, int& outGy, int& outGz, int& outTotal, float evalTimeSec = 0.0f) {
    compIdx = std::clamp(compIdx, 0, MAX_COMPOSITIONS - 1);
    slotIdx = std::clamp(slotIdx, 0, MAX_FORM_LAYERS - 1);
    FormLayerGpuCache& cache = g_CompLayerGpu[compIdx][slotIdx];

    ComputeSafeParticleGridDims(L.formParticlesX, L.formParticlesY, L.formParticlesZ, outGx, outGy, outGz, outTotal);

    // 1) OBJ 정점/모서리/표면 SSBO + .OBJ 시퀀스 애니메이션 (바운디드 64프레임 캐시)
    if (L.baseFormType == FORM_OBJ_MODEL && !L.objFilePath.empty()) {
        int reqMode = std::clamp(L.objSampleMode, (int)OBJ_SAMPLE_VERTICES, (int)OBJ_SAMPLE_SURFACE);
        int reqCount = std::clamp(L.objSurfaceCount, 1000, MAX_TOTAL_PARTICLES);
        bool objConfigChanged = (cache.loadedObjPath != L.objFilePath)
            || (cache.loadedObjSampleMode != reqMode)
            || (reqMode != OBJ_SAMPLE_VERTICES && cache.loadedObjSurfaceCount != reqCount)
            || (cache.loadedObjSeqEnabled != L.objSequenceEnabled)
            || (cache.objVertexSSBO == 0);

        if (objConfigChanged) {
            cache.loadedObjPath = L.objFilePath;
            cache.loadedObjSampleMode = reqMode;
            cache.loadedObjSurfaceCount = reqCount;
            cache.loadedObjSeqEnabled = L.objSequenceEnabled;
            cache.objSeqFrameCache.clear();
            cache.objSeqSolidCache.clear();
            cache.objSeqCacheOrder.clear();
            cache.objSeqCurFrame = -1;
            cache.objSeqHasNormBounds = false;
            cache.objVertexCount = 0;
            cache.objSolidVertCount = 0;
            cache.objSeqPaths = L.objSequenceEnabled ? DiscoverObjSequencePaths(L.objFilePath) : std::vector<std::string>{ L.objFilePath };
            if (cache.objSeqPaths.empty()) cache.objSeqPaths.push_back(L.objFilePath);
        }

        int targetFrameIdx = 0;
        if (L.objSequenceEnabled && cache.objSeqPaths.size() > 1) {
            int nFrames = (int)cache.objSeqPaths.size();
            float fps = std::clamp(L.objSequenceFps, 1.0f, 120.0f);
            long long rawFi = (long long)std::floor(std::max(0.0f, evalTimeSec) * fps);
            if (L.objSequenceLoop) {
                targetFrameIdx = (int)(rawFi % nFrames);
                if (targetFrameIdx < 0) targetFrameIdx += nFrames;
            }
            else {
                targetFrameIdx = (int)std::clamp<long long>(rawFi, 0, nFrames - 1);
            }
        }

        if (targetFrameIdx != cache.objSeqCurFrame || cache.objVertexCount <= 0) {
            auto itF = cache.objSeqFrameCache.find(targetFrameIdx);
            if (itF == cache.objSeqFrameCache.end()) {
                // 첫 프레임 정규화 경계를 캐시해 시퀀스 프레임 간 스케일/중심 흔들림 방지
                if (!cache.objSeqHasNormBounds && targetFrameIdx != 0 && !cache.objSeqPaths.empty()) {
                    std::vector<float> f0Verts, f0Solid;
                    if (ParseAndSampleObjMesh(cache.objSeqPaths[0], reqMode, reqCount, false,
                        cache.objSeqNormCx, cache.objSeqNormCy, cache.objSeqNormCz, cache.objSeqNormInvE, f0Verts, nullptr, nullptr, &f0Solid)) {
                        cache.objSeqHasNormBounds = true;
                        cache.objSeqFrameCache[0] = std::move(f0Verts);
                        cache.objSeqSolidCache[0] = std::move(f0Solid);
                        cache.objSeqCacheOrder.push_back(0);
                    }
                }
                std::vector<float> sampled, solidMesh;
                bool ok = ParseAndSampleObjMesh(cache.objSeqPaths[targetFrameIdx], reqMode, reqCount,
                    cache.objSeqHasNormBounds,
                    cache.objSeqNormCx, cache.objSeqNormCy, cache.objSeqNormCz, cache.objSeqNormInvE, sampled, nullptr, nullptr, &solidMesh);
                if (ok && !sampled.empty()) {
                    cache.objSeqHasNormBounds = true;
                    constexpr size_t MAX_OBJ_SEQ_CACHE_FRAMES = 64;
                    while (cache.objSeqCacheOrder.size() >= MAX_OBJ_SEQ_CACHE_FRAMES) {
                        int evictIdx = cache.objSeqCacheOrder.front();
                        cache.objSeqCacheOrder.erase(cache.objSeqCacheOrder.begin());
                        if (evictIdx != targetFrameIdx) {
                            cache.objSeqFrameCache.erase(evictIdx);
                            cache.objSeqSolidCache.erase(evictIdx);
                        }
                    }
                    cache.objSeqFrameCache[targetFrameIdx] = std::move(sampled);
                    cache.objSeqSolidCache[targetFrameIdx] = std::move(solidMesh);
                    cache.objSeqCacheOrder.push_back(targetFrameIdx);
                    itF = cache.objSeqFrameCache.find(targetFrameIdx);
                }
            }
            if (itF != cache.objSeqFrameCache.end() && !itF->second.empty()) {
                if (cache.objVertexSSBO == 0) glGenBuffers(1, &cache.objVertexSSBO);
                glBindBuffer(GL_SHADER_STORAGE_BUFFER, cache.objVertexSSBO);
                glBufferData(GL_SHADER_STORAGE_BUFFER, itF->second.size() * sizeof(float), itF->second.data(), GL_DYNAMIC_DRAW);
                cache.objVertexCount = (int)(itF->second.size() / 4);
                cache.objSeqCurFrame = targetFrameIdx;

                // Part B-2: .OBJ Solid Triangle Mesh VAO/VBO 갱신 (pos.xyz, norm.xyz = 6 floats/vert)
                auto itS = cache.objSeqSolidCache.find(targetFrameIdx);
                if (itS != cache.objSeqSolidCache.end() && !itS->second.empty()) {
                    if (cache.objSolidVAO == 0) glGenVertexArrays(1, &cache.objSolidVAO);
                    if (cache.objSolidVBO == 0) glGenBuffers(1, &cache.objSolidVBO);
                    glBindVertexArray(cache.objSolidVAO);
                    glBindBuffer(GL_ARRAY_BUFFER, cache.objSolidVBO);
                    glBufferData(GL_ARRAY_BUFFER, itS->second.size() * sizeof(float), itS->second.data(), GL_DYNAMIC_DRAW);
                    glEnableVertexAttribArray(0);
                    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
                    glEnableVertexAttribArray(1);
                    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
                    glBindVertexArray(0);
                    cache.objSolidVertCount = (int)(itS->second.size() / 6);
                }
                else {
                    cache.objSolidVertCount = 0;
                }
            }
        }
        if (compIdx == g_ActiveCompIdx && slotIdx == active_form_layer_idx) {
            g_ObjVertexCount = cache.objVertexCount;
            g_ObjSequenceCount = (int)cache.objSeqPaths.size();
            g_ObjSequenceCurFrame = std::max(0, cache.objSeqCurFrame);
        }
        if (cache.objVertexCount > 0) {
            outTotal = std::clamp(cache.objVertexCount, 1, MAX_TOTAL_PARTICLES);
        }
    }
    if (cache.objVertexSSBO == 0) {
        static const float kDummyV[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        glGenBuffers(1, &cache.objVertexSSBO);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, cache.objVertexSSBO);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(kDummyV), kDummyV, GL_STATIC_DRAW);
    }

    // 2) 레이어별 파티클 SSBO (48바이트: pos/size, colorMod, vel/rotOffset)
    if (cache.particleSSBO == 0 || cache.ssboCapacity < outTotal) {
        std::vector<Particle> initPts((size_t)outTotal, Particle{ 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f });
        if (cache.particleSSBO != 0) glDeleteBuffers(1, &cache.particleSSBO);
        glGenBuffers(1, &cache.particleSSBO);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, cache.particleSSBO);
        glBufferData(GL_SHADER_STORAGE_BUFFER, initPts.size() * sizeof(Particle), initPts.data(), GL_DYNAMIC_DRAW);
        cache.ssboCapacity = outTotal;
        cache.velocityInitialized = false;
    }
    if (cache.lastBaseFormType != L.baseFormType) {
        cache.lastBaseFormType = L.baseFormType;
        cache.velocityInitialized = false;
    }

    // 3) 레이어별 독립 3슬롯(A/B/C) Custom Layer Map 이미지 캐시
    bool anySlotUsesBuiltinText = false;
    for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
        const LayerMapSlot& sl = L.lmapSlots[s];
        if (sl.sourceMode == LMAP_BUILTIN_TEXT) {
            anySlotUsesBuiltinText = true;
        }
        if (sl.sourceMode == LMAP_CUSTOM_IMAGE && !sl.customPath.empty()) {
            if (cache.slotLoadedLmapPath[s] != sl.customPath || cache.slotLmapTex[s] == 0) {
                cache.slotLoadedLmapPath[s] = sl.customPath;
                int w = 0, h = 0, ch = 0;
                stbi_set_flip_vertically_on_load(true);
                unsigned char* data = stbi_load(sl.customPath.c_str(), &w, &h, &ch, 4);
                if (data && w > 0 && h > 0) {
                    if (cache.slotLmapTex[s] == 0) glGenTextures(1, &cache.slotLmapTex[s]);
                    glBindTexture(GL_TEXTURE_2D, cache.slotLmapTex[s]);
                    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
                    stbi_image_free(data);
                    cache.slotLmapW[s] = w; cache.slotLmapH[s] = h;
                    if (s == 0) { cache.lmapW = w; cache.lmapH = h; }
                }
                else if (data) {
                    stbi_image_free(data);
                }
            }
        }
    }

    // 4) 레이어별 Built-in Text 텍스처 (어느 슬롯이든 Built-in Text 사용 시 Dirty Diff 캐싱)
    if (anySlotUsesBuiltinText || L.lmapSourceMode == LMAP_BUILTIN_TEXT) {
        bool textChanged = (cache.textTex == 0)
            || (cache.lastText != L.textContent)
            || (cache.lastFont != L.textFontName)
            || (cache.lastBold != L.textBold)
            || (std::abs(cache.lastSize - L.textFontSize) > 0.25f)
            || (std::abs(cache.lastLetter - L.textLetterSpacing) > 0.1f)
            || (std::abs(cache.lastLine - L.textLineSpacing) > 0.005f)
            || (cache.lastAlign != L.textAlign);
        if (textChanged) {
            cache.lastText = L.textContent;
            cache.lastFont = L.textFontName;
            cache.lastBold = L.textBold;
            cache.lastSize = L.textFontSize;
            cache.lastLetter = L.textLetterSpacing;
            cache.lastLine = L.textLineSpacing;
            cache.lastAlign = L.textAlign;
            RenderGdiTextToGlTexture(cache.textTex, L.textContent, L.textFontName, L.textBold,
                L.textFontSize, L.textLetterSpacing, L.textLineSpacing, L.textAlign);
        }
    }

    // 5) 레이어별 Custom Sprite 텍스처 (정지 이미지 및 스프라이트 시트; 비디오 스프라이트는 렌더 단계에서 시간 동기화)
    if ((L.particleType == PARTICLE_CUSTOM_SPRITE || L.particleType == PARTICLE_TEXTURED_POLYGON_3D) && !L.spriteFilePath.empty() && !L.spriteIsVideo) {
        if (cache.loadedSpritePath != L.spriteFilePath || cache.spriteTex == 0) {
            cache.loadedSpritePath = L.spriteFilePath;
            int w = 0, h = 0, ch = 0;
            stbi_set_flip_vertically_on_load(false);
            unsigned char* data = stbi_load(L.spriteFilePath.c_str(), &w, &h, &ch, 4);
            stbi_set_flip_vertically_on_load(true);
            if (data && w > 0 && h > 0) {
                if (cache.spriteTex == 0) glGenTextures(1, &cache.spriteTex);
                glBindTexture(GL_TEXTURE_2D, cache.spriteTex);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
                glGenerateMipmap(GL_TEXTURE_2D);
                stbi_image_free(data);
                cache.spriteW = w; cache.spriteH = h;
            }
            else if (data) {
                stbi_image_free(data);
            }
        }
    }

    // 6) 레이어별 Quick Maps 256x4 GL_RGBA16F LUT 텍스처 (Dirty Flag 변경 시에만 GPU 베이크)
    if (cache.quickMapLutTex == 0 || cache.lastQuickMapRev != L.quickMap.revision) {
        UploadQuickMapLutTexture(cache.quickMapLutTex, L.quickMap);
        cache.lastQuickMapRev = L.quickMap.revision;
    }

    // 7) 레이어별 3슬롯 Layer Maps 비디오 Freeze Frame 캐시 (LMAP_TIME_FREEZE 모드일 때만 1회 추출)
    const std::vector<FormLayer>& compLayerList = (compIdx == g_ActiveCompIdx) ? g_FormLayers : g_Compositions[compIdx].layers;
    for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
        const LayerMapSlot& sl = L.lmapSlots[s];
        if (sl.sourceMode == LMAP_TIMELINE_MEDIA && sl.timeMode == LMAP_TIME_FREEZE) {
            std::string freezeVidPath = "";
            int fvW = 0, fvH = 0;
            // 지정 LAYER_MEDIA 또는 첫 번째 비디오 LAYER_MEDIA 검색
            for (const auto& ml : compLayerList) {
                if (ml.layerType != LAYER_MEDIA || !ml.mediaIsVideo || ml.mediaPath.empty()) continue;
                if (sl.mediaLayerId > 0 && ml.layerId != sl.mediaLayerId) continue;
                VideoMetaInfo vm;
                if (ProbeVideoFileMetadata(ml.mediaPath, vm)) {
                    freezeVidPath = ml.mediaPath; fvW = vm.width; fvH = vm.height;
                    break;
                }
            }
            if (freezeVidPath.empty() && useBgVideo && !loadedBgVideoPath.empty() && bgVideoW > 0 && bgVideoH > 0) {
                freezeVidPath = loadedBgVideoPath; fvW = bgVideoW; fvH = bgVideoH;
            }
            if (!freezeVidPath.empty() && fvW > 0 && fvH > 0) {
                if (cache.slotFreezeTex[s] == 0 || cache.slotFreezePath[s] != freezeVidPath || std::abs(cache.slotFreezeTime[s] - sl.freezeTime) > 0.04f) {
                    if (ExtractVideoFreezeFrameToTexture(cache.slotFreezeTex[s], freezeVidPath, fvW, fvH, sl.freezeTime)) {
                        cache.slotFreezePath[s] = freezeVidPath;
                        cache.slotFreezeTime[s] = sl.freezeTime;
                    }
                }
            }
        }
    }
}

inline void EnsureFormLayerGpuReady(int slotIdx, const FormLayer& L, int& outGx, int& outGy, int& outGz, int& outTotal) {
    EnsureFormLayerGpuReadyForComp(g_ActiveCompIdx, slotIdx, L, outGx, outGy, outGz, outTotal);
}

inline void CleanupAllFormLayerGpuCaches() {
    for (int i = 0; i < MAX_FORM_LAYERS; ++i) {
        CleanupSingleFormLayerGpuCache(g_FormLayerGpu[i]);
    }
    for (int c = 0; c < MAX_COMPOSITIONS; ++c) {
        for (int i = 0; i < MAX_FORM_LAYERS; ++i) {
            CleanupSingleFormLayerGpuCache(g_CompLayerGpu[c][i]);
        }
    }
    CleanupStage10FBOs();
    ShutdownMediaAssetCache();
}

// Part B-1: 트랙 삭제/삽입 후 기본 자동 이름("Track N" / "트랙 N")을 1번부터 빈틈없이 연속 재정렬 (사용자 커스텀 이름은 보존)
inline void RenumberDefaultTrackNames() {
    auto isAllDigits = [](const std::string& s, size_t startPos) -> bool {
        if (startPos >= s.size()) return false;
        for (size_t k = startPos; k < s.size(); ++k) {
            if (s[k] < '0' || s[k] > '9') return false;
        }
        return true;
    };
    const std::string kPrefixEn = "Track ";
    const std::string kPrefixKo = "트랙 ";
    for (size_t i = 0; i < g_PlaylistTracks.size(); ++i) {
        if (g_PlaylistTracks[i].hasCustomName) continue;
        std::string& nm = g_PlaylistTracks[i].name;
        if (nm.size() > kPrefixEn.size() && nm.compare(0, kPrefixEn.size(), kPrefixEn) == 0 && isAllDigits(nm, kPrefixEn.size())) {
            nm = kPrefixEn + std::to_string(i + 1);
        }
        else if (nm.size() > kPrefixKo.size() && nm.compare(0, kPrefixKo.size(), kPrefixKo) == 0 && isAllDigits(nm, kPrefixKo.size())) {
            nm = kPrefixKo + std::to_string(i + 1);
        }
    }
}

inline std::string EscapeSingleLineText(const std::string& raw) {
    std::string out;
    out.reserve(raw.size() + 16);
    for (char c : raw) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out.push_back(c);
    }
    return out;
}

inline std::string UnescapeSingleLineText(const std::string& esc) {
    std::string out;
    out.reserve(esc.size());
    for (size_t i = 0; i < esc.size(); ++i) {
        if (esc[i] == '\\' && i + 1 < esc.size()) {
            char nxt = esc[++i];
            if (nxt == 'n') out.push_back('\n');
            else if (nxt == 'r') out.push_back('\r');
            else if (nxt == '\\') out.push_back('\\');
            else out.push_back(nxt);
        }
        else {
            out.push_back(esc[i]);
        }
    }
    return out;
}

// ====================================================================================
// --- 오디오 기반 범용 모듈레이션 소스 엔진 & 비파괴(Non-Destructive) Modulation Matrix 평가기 ---
// ====================================================================================
inline void UpdateModulationSources(float dtSec) {
    float safeDt = std::clamp(dtSec, 0.0005f, 0.1f);
    float dtNorm = safeDt * 60.0f;

    bool audioIdle = (currentMode == MODE_MEDIA && !isMediaPlaying.load(std::memory_order_relaxed));
    float rawBands[MOD_SOURCE_COUNT] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

    if (!audioIdle && !eq_spectrum_db.empty()) {
        int nBins = (int)eq_spectrum_db.size();
        auto avgBand = [&](float fLo, float fHi) -> float {
            int b0 = std::clamp((int)std::floor((std::log10(std::max(20.0f, fLo) / 20.0f) / 3.0f) * (float)(nBins - 1)), 0, nBins - 1);
            int b1 = std::clamp((int)std::ceil((std::log10(std::max(20.0f, fHi) / 20.0f) / 3.0f) * (float)(nBins - 1)), b0, nBins - 1);
            float sum = 0.0f;
            float peak = 0.0f;
            int cnt = 0;
            for (int b = b0; b <= b1; ++b) {
                float norm = std::clamp((eq_spectrum_db[b] + 54.0f) / 48.0f, 0.0f, 1.0f);
                sum += norm;
                if (norm > peak) peak = norm;
                ++cnt;
            }
            float avg = (cnt > 0) ? (sum / (float)cnt) : 0.0f;
            return std::clamp((avg * 0.55f + peak * 0.45f) * std::max(0.25f, u_audio_sense * 0.55f), 0.0f, 1.0f);
        };

        rawBands[MOD_AUDIO_SUB]  = avgBand(20.0f, 60.0f);
        rawBands[MOD_AUDIO_BASS] = avgBand(60.0f, 250.0f);
        rawBands[MOD_AUDIO_MID]  = avgBand(250.0f, 2000.0f);
        rawBands[MOD_AUDIO_HIGH] = avgBand(2000.0f, 16000.0f);

        float rmsLin = std::clamp(meter_out.load(std::memory_order_relaxed) * std::max(0.3f, u_audio_sense * 0.75f), 0.0f, 1.0f);
        float specAvg = (rawBands[0] + rawBands[1] + rawBands[2] + rawBands[3]) * 0.25f;
        rawBands[MOD_AUDIO_RMS] = std::clamp(std::max(rmsLin, specAvg), 0.0f, 1.0f);

        static float s_SlowPeakEnv = 0.0f;
        float instPeak = std::clamp(std::max(meter_in.load(std::memory_order_relaxed), current_bass.load(std::memory_order_relaxed)) * std::max(0.3f, u_audio_sense * 0.8f), 0.0f, 1.0f);
        s_SlowPeakEnv = s_SlowPeakEnv * std::pow(0.90f, dtNorm) + instPeak * (1.0f - std::pow(0.90f, dtNorm));
        float transient = std::clamp((instPeak - s_SlowPeakEnv) * 2.4f + instPeak * 0.45f, 0.0f, 1.0f);
        rawBands[MOD_AUDIO_PEAK] = transient;
    }

    for (int s = 0; s < MOD_SOURCE_COUNT; ++s) {
        float cur = g_ModSourceValues[s];
        float target = rawBands[s];
        float baseCoeff = (target > cur) ? g_ModSourceSmoothAttack[s] : g_ModSourceSmoothRelease[s];
        float alpha = 1.0f - std::pow(1.0f - std::clamp(baseCoeff, 0.02f, 0.99f), dtNorm);
        g_ModSourceValues[s] = std::clamp(cur + (target - cur) * alpha, 0.0f, 1.0f);
        if (g_ModSourceValues[s] < 0.0002f) g_ModSourceValues[s] = 0.0f;
    }
}

inline void AddModulationRoute(int source, const std::string& targetParamIdOrName, float amount = 0.25f) {
    if (targetParamIdOrName.empty()) return;
    if (source < 0 || source >= (int)MOD_SOURCE_COUNT) return;
    int clampedSrc = source;
    std::string canonicalKey = MakeScopedParamKey(targetParamIdOrName, GetActiveLayerIdSafe());
    int parsedLid = -1; std::string baseName;
    ParseScopedParamKey(canonicalKey, parsedLid, baseName);
    std::string dispName = FormatScopedParamDisplayName(canonicalKey);

    for (auto& r : g_ModulationRoutes) {
        if (r.source == clampedSrc && r.targetParamId == canonicalKey) {
            r.enabled = true;
            g_SaveStatusText = std::string(Tr("모듈레이션 이미 연결됨: ", "Modulation already linked: "))
                + GetModSourceShortName(clampedSrc) + " -> " + dispName;
            g_SaveStatusTimer = 2.0f;
            return;
        }
    }
    ModulationRoute nr;
    nr.source = clampedSrc;
    nr.targetParamId = canonicalKey;
    nr.targetLayerId = parsedLid;
    nr.targetCompId = (parsedLid > 0) ? GetActiveCompIdSafe() : -1;
    nr.amount = std::clamp(amount, -1.0f, 1.0f);
    nr.bipolar = false;
    nr.smoothing = 0.18f;
    nr.enabled = true;
    nr.smoothedSrc = g_ModSourceValues[clampedSrc];
    g_ModulationRoutes.push_back(nr);
    RecordUndoHistoryIfChanged();
    g_SaveStatusText = std::string(Tr("모듈레이션 연결: ", "Linked Modulator: "))
        + GetModSourceShortName(clampedSrc) + " -> " + dispName;
    g_SaveStatusTimer = 2.4f;
}

inline void RemoveModulationRoutesForTarget(const std::string& targetParamId) {
    g_ModulationRoutes.erase(
        std::remove_if(g_ModulationRoutes.begin(), g_ModulationRoutes.end(),
            [&](const ModulationRoute& r) { return r.targetParamId == targetParamId; }),
        g_ModulationRoutes.end());
    RecordUndoHistoryIfChanged();
}

inline const ModParamEvalInfo* GetParamModEvalByKey(const std::string& targetKey) {
    if (targetKey.empty() || g_ModParamEvals.empty()) return nullptr;
    for (const auto& e : g_ModParamEvals) {
        if (e.targetKey == targetKey) return &e;
    }
    return nullptr;
}

inline const ModParamEvalInfo* GetParamModEval(float* ptr) {
    if (!ptr || g_ModParamEvals.empty()) return nullptr;
    // 매 프레임 std::string 힙 할당 없이 포인터 + 활성 layerId 정수 비교로 O(K) 조회
    const AutomatableParamDesc* desc = FindAutomatableParamByPtr(ptr);
    int activeLid = (desc && desc->isLayerScoped) ? GetActiveLayerIdSafe() : -1;
    for (const auto& e : g_ModParamEvals) {
        if (e.ptr != ptr) continue;
        if (activeLid > 0) {
            if (e.targetLayerId == activeLid) return &e;
        }
        else if (e.targetLayerId <= 0) {
            return &e;
        }
    }
    if (activeLid > 0 && active_form_layer_idx == 0) {
        for (const auto& e : g_ModParamEvals) {
            if (e.ptr == ptr && e.targetLayerId <= 0) return &e;
        }
    }
    return nullptr;
}

inline void EvaluateModulationRoutes(float dtSec) {
    g_ModParamEvals.clear();
    if (g_ModulationRoutes.empty()) return;

    float dtNorm = std::clamp(dtSec, 0.0005f, 0.1f) * 60.0f;
    g_ModParamEvals.reserve(g_ModulationRoutes.size());

    for (auto& r : g_ModulationRoutes) {
        int sIdx = std::clamp(r.source, 0, (int)MOD_SOURCE_COUNT - 1);
        float srcRaw = g_ModSourceValues[sIdx];
        float sm = std::clamp(r.smoothing, 0.0f, 0.98f);
        float alpha = (sm <= 0.001f) ? 1.0f : (1.0f - std::pow(sm, dtNorm));
        r.smoothedSrc = r.smoothedSrc + (srcRaw - r.smoothedSrc) * alpha;
        if (!r.enabled || std::abs(r.amount) < 0.0001f) continue;

        int parsedLid = -1;
        std::string baseName;
        ParseScopedParamKey(r.targetParamId, parsedLid, baseName);
        if (parsedLid > 0) r.targetLayerId = parsedLid;
        else if (r.targetLayerId > 0) parsedLid = r.targetLayerId;

        auto* desc = FindAutomatableParamByName(baseName);
        if (!desc || !desc->ptr) continue;

        float baseValNow = *desc->ptr;
        if (parsedLid > 0) {
            if (FormLayer* tL = FindSceneLayerPtrByIdAcrossComps(parsedLid)) {
                if (float* fPtr = ResolveLayerFieldPtr(*tL, baseName)) {
                    baseValNow = *fPtr;
                }
            }
            else {
                continue;
            }
        }

        float span = desc->maxVal - desc->minVal;
        float modNorm = r.bipolar ? (r.smoothedSrc * 2.0f - 1.0f) : r.smoothedSrc;
        float offset = modNorm * r.amount * span;
        float minOff = r.bipolar ? (-std::abs(r.amount) * span) : std::min(0.0f, r.amount * span);
        float maxOff = r.bipolar ? (std::abs(r.amount) * span) : std::max(0.0f, r.amount * span);

        ModParamEvalInfo* slot = nullptr;
        for (auto& e : g_ModParamEvals) {
            if (e.targetKey == r.targetParamId) { slot = &e; break; }
        }
        if (!slot) {
            ModParamEvalInfo ne;
            ne.targetKey = r.targetParamId;
            ne.targetLayerId = parsedLid;
            ne.ptr = desc->ptr;
            ne.baseVal = baseValNow;
            ne.effectiveVal = ne.baseVal;
            ne.minModVal = ne.baseVal;
            ne.maxModVal = ne.baseVal;
            ne.routeCount = 0;
            g_ModParamEvals.push_back(ne);
            slot = &g_ModParamEvals.back();
        }
        slot->effectiveVal += offset;
        slot->minModVal += minOff;
        slot->maxModVal += maxOff;
        slot->routeCount += 1;
    }

    for (auto& e : g_ModParamEvals) {
        if (auto* desc = FindAutomatableParamByPtr(e.ptr)) {
            e.effectiveVal = std::clamp(e.effectiveVal, desc->minVal, desc->maxVal);
            e.minModVal = std::clamp(e.minModVal, desc->minVal, desc->maxVal);
            e.maxModVal = std::clamp(e.maxModVal, desc->minVal, desc->maxVal);
        }
    }
}

// ====================================================================================
// --- 12단계-B1: 경량 바이트코드 수식 표현식 엔진 (컴파일 1회 -> 프레임당 고속 스택 평가) ---
// ====================================================================================
inline uint32_t HashExprParamSeed(const std::string& s) {
    uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        h ^= (uint32_t)c;
        h *= 16777619u;
    }
    return h ? h : 1u;
}

inline float ExprHash1D(int n, uint32_t seed) {
    uint32_t x = (uint32_t)n ^ (seed * 2654435761u);
    x = (x << 13u) ^ x;
    x = x * (x * x * 15731u + 789221u) + 1376312589u;
    return ((float)(x & 0x7fffffffu) / 1073741823.5f) - 1.0f; // -1.0 ~ +1.0
}

inline float ExprSmoothNoise1D(float x, uint32_t seed) {
    if (!std::isfinite(x)) return 0.0f;
    int i0 = (int)std::floor(x);
    float f = x - (float)i0;
    float u = f * f * (3.0f - 2.0f * f);
    float v0 = ExprHash1D(i0, seed);
    float v1 = ExprHash1D(i0 + 1, seed);
    return v0 + (v1 - v0) * u;
}

inline float ExprWiggleNoise(float tSec, float freq, float amp, uint32_t seed) {
    if (!std::isfinite(freq) || !std::isfinite(amp) || std::abs(amp) <= 1e-7f) return 0.0f;
    float p = tSec * std::clamp(freq, 0.0f, 120.0f);
    float n1 = ExprSmoothNoise1D(p, seed);
    float n2 = ExprSmoothNoise1D(p * 2.03f + 19.7f, seed ^ 0x9e3779b9u) * 0.45f;
    return ((n1 + n2) / 1.45f) * amp;
}

struct ExprCompiler {
    const char* src = nullptr;
    size_t pos = 0;
    size_t len = 0;
    std::vector<ExprInstr>* out = nullptr;
    std::string error;

    void skipWs() {
        while (pos < len && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == '\r' || src[pos] == '\n')) pos++;
    }
    bool matchChar(char c) {
        skipWs();
        if (pos < len && src[pos] == c) { pos++; return true; }
        return false;
    }
    char peekChar() {
        skipWs();
        return (pos < len) ? src[pos] : '\0';
    }
    void setErr(const std::string& msg) {
        if (error.empty()) error = msg;
    }

    bool parseExpression() {
        if (!parseAddSub()) return false;
        skipWs();
        if (pos < len) {
            setErr(std::string("Unexpected token '") + src[pos] + "'");
            return false;
        }
        return error.empty();
    }

    bool parseAddSub() {
        if (!parseMulDiv()) return false;
        while (error.empty()) {
            if (matchChar('+')) {
                if (!parseMulDiv()) return false;
                out->push_back({ EX_ADD, 0.0f, 0 });
            }
            else if (matchChar('-')) {
                if (!parseMulDiv()) return false;
                out->push_back({ EX_SUB, 0.0f, 0 });
            }
            else break;
        }
        return error.empty();
    }

    bool parseMulDiv() {
        if (!parsePow()) return false;
        while (error.empty()) {
            if (matchChar('*')) {
                if (!parsePow()) return false;
                out->push_back({ EX_MUL, 0.0f, 0 });
            }
            else if (matchChar('/')) {
                if (!parsePow()) return false;
                out->push_back({ EX_DIV, 0.0f, 0 });
            }
            else if (matchChar('%')) {
                if (!parsePow()) return false;
                out->push_back({ EX_MOD, 0.0f, 0 });
            }
            else break;
        }
        return error.empty();
    }

    bool parsePow() {
        if (!parseUnary()) return false;
        if (error.empty() && matchChar('^')) {
            if (!parsePow()) return false; // right-associative
            out->push_back({ EX_POW, 0.0f, 0 });
        }
        return error.empty();
    }

    bool parseUnary() {
        skipWs();
        if (matchChar('+')) return parseUnary();
        if (matchChar('-')) {
            if (!parseUnary()) return false;
            out->push_back({ EX_NEG, 0.0f, 0 });
            return true;
        }
        return parsePrimary();
    }

    bool parsePrimary() {
        skipWs();
        if (pos >= len) {
            setErr("Unexpected end of expression");
            return false;
        }
        char c = src[pos];
        if (c == '(') {
            pos++;
            if (!parseAddSub()) return false;
            if (!matchChar(')')) {
                setErr("Missing closing ')'");
                return false;
            }
            return true;
        }
        if ((c >= '0' && c <= '9') || c == '.') {
            char* endPtr = nullptr;
            double v = std::strtod(src + pos, &endPtr);
            if (!endPtr || endPtr == src + pos) {
                setErr("Invalid number literal");
                return false;
            }
            pos = (size_t)(endPtr - src);
            out->push_back({ EX_PUSH_CONST, (float)v, 0 });
            return true;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
            size_t start = pos;
            while (pos < len && ((src[pos] >= 'a' && src[pos] <= 'z') || (src[pos] >= 'A' && src[pos] <= 'Z') || (src[pos] >= '0' && src[pos] <= '9') || src[pos] == '_')) {
                pos++;
            }
            std::string ident(src + start, pos - start);
            std::string low = ident;
            for (char& ch : low) ch = (char)std::tolower((unsigned char)ch);

            if (peekChar() == '(') {
                pos++; // consume '('
                int argCnt = 0;
                if (peekChar() != ')') {
                    while (true) {
                        if (!parseAddSub()) return false;
                        argCnt++;
                        if (matchChar(',')) continue;
                        break;
                    }
                }
                if (!matchChar(')')) {
                    setErr("Missing ')' in call to " + ident);
                    return false;
                }
                auto reqArgs = [&](int req, ExprOpCode op) -> bool {
                    if (argCnt != req) {
                        setErr(ident + "() expects " + std::to_string(req) + " arg(s)");
                        return false;
                    }
                    out->push_back({ op, 0.0f, 0 });
                    return true;
                };
                if (low == "sin") return reqArgs(1, EX_SIN);
                if (low == "cos") return reqArgs(1, EX_COS);
                if (low == "tan") return reqArgs(1, EX_TAN);
                if (low == "abs") return reqArgs(1, EX_ABS);
                if (low == "floor") return reqArgs(1, EX_FLOOR);
                if (low == "fract") return reqArgs(1, EX_FRACT);
                if (low == "sqrt") return reqArgs(1, EX_SQRT);
                if (low == "noise") return reqArgs(1, EX_NOISE);
                if (low == "min") return reqArgs(2, EX_MIN);
                if (low == "max") return reqArgs(2, EX_MAX);
                if (low == "pow") return reqArgs(2, EX_POW);
                if (low == "wiggle") return reqArgs(2, EX_WIGGLE);
                if (low == "clamp") return reqArgs(3, EX_CLAMP);
                if (low == "lerp" || low == "mix") return reqArgs(3, EX_LERP);
                if (low == "smoothstep") return reqArgs(3, EX_SMOOTHSTEP);
                setErr("Unknown function: " + ident);
                return false;
            }
            else {
                if (low == "time" || low == "t") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_TIME }); return true; }
                if (low == "frame") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_FRAME }); return true; }
                if (low == "bpm") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_BPM }); return true; }
                if (low == "beat") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_BEAT }); return true; }
                if (low == "value" || low == "val") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_VALUE }); return true; }
                if (low == "audiolevel" || low == "audio") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_AUDIO_LEVEL }); return true; }
                if (low == "bass") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_BASS }); return true; }
                if (low == "mid") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_MID }); return true; }
                if (low == "high") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_HIGH }); return true; }
                if (low == "pi") { out->push_back({ EX_PUSH_VAR, 0.0f, EXVAR_PI }); return true; }
                setErr("Unknown variable: " + ident);
                return false;
            }
        }
        setErr(std::string("Unexpected character '") + c + "'");
        return false;
    }
};

inline bool CompileParamExpression(ParamExpression& expr) {
    expr.bytecode.clear();
    expr.errorMsg.clear();
    expr.seedHash = HashExprParamSeed(expr.paramName);

    // 공백뿐인 수식은 value 그대로 패스스루
    bool onlyWs = true;
    for (char c : expr.code) {
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') { onlyWs = false; break; }
    }
    if (onlyWs) {
        expr.valid = true;
        expr.bytecode.push_back({ EX_PUSH_VAR, 0.0f, EXVAR_VALUE });
        return true;
    }

    ExprCompiler comp;
    comp.src = expr.code.c_str();
    comp.pos = 0;
    comp.len = expr.code.size();
    comp.out = &expr.bytecode;
    bool ok = comp.parseExpression();
    expr.valid = ok && !expr.bytecode.empty();
    if (!expr.valid) {
        expr.errorMsg = comp.error.empty() ? "Invalid expression syntax" : comp.error;
        expr.bytecode.clear();
    }
    return expr.valid;
}

inline float EvalCompiledExpression(
    const ParamExpression& expr,
    float timeSec, float frameNum, float bpmVal, float beatVal,
    float baseVal, float audioLvl, float bassVal, float midVal, float highVal,
    bool* outDivZeroOrNan = nullptr)
{
    if (outDivZeroOrNan) *outDivZeroOrNan = false;
    if (!expr.valid || expr.bytecode.empty()) return baseVal;

    float st[64];
    int sp = 0;
    auto push = [&](float v) {
        if (sp < 64) st[sp++] = v;
    };
    auto pop = [&]() -> float {
        return (sp > 0) ? st[--sp] : 0.0f;
    };

    for (const auto& ins : expr.bytecode) {
        switch (ins.op) {
        case EX_PUSH_CONST: push(ins.imm); break;
        case EX_PUSH_VAR:
            switch (ins.varId) {
            case EXVAR_TIME:        push(timeSec); break;
            case EXVAR_FRAME:       push(frameNum); break;
            case EXVAR_BPM:         push(bpmVal); break;
            case EXVAR_BEAT:        push(beatVal); break;
            case EXVAR_VALUE:       push(baseVal); break;
            case EXVAR_AUDIO_LEVEL: push(audioLvl); break;
            case EXVAR_BASS:        push(bassVal); break;
            case EXVAR_MID:         push(midVal); break;
            case EXVAR_HIGH:        push(highVal); break;
            case EXVAR_PI:          push(3.1415926535f); break;
            default:                push(0.0f); break;
            }
            break;
        case EX_ADD: { float b = pop(), a = pop(); push(a + b); break; }
        case EX_SUB: { float b = pop(), a = pop(); push(a - b); break; }
        case EX_MUL: { float b = pop(), a = pop(); push(a * b); break; }
        case EX_DIV: {
            float b = pop(), a = pop();
            if (std::abs(b) < 1e-7f) {
                if (outDivZeroOrNan) *outDivZeroOrNan = true;
                return baseVal;
            }
            push(a / b);
            break;
        }
        case EX_MOD: {
            float b = pop(), a = pop();
            if (std::abs(b) < 1e-7f) {
                if (outDivZeroOrNan) *outDivZeroOrNan = true;
                return baseVal;
            }
            push(std::fmod(a, b));
            break;
        }
        case EX_POW: {
            float b = pop(), a = pop();
            if (a < 0.0f && std::floor(b) != b) {
                push(std::pow(std::abs(a), b));
            }
            else {
                push(std::pow(a, b));
            }
            break;
        }
        case EX_NEG: { push(-pop()); break; }
        case EX_SIN: { push(std::sin(pop())); break; }
        case EX_COS: { push(std::cos(pop())); break; }
        case EX_TAN: { push(std::tan(pop())); break; }
        case EX_ABS: { push(std::abs(pop())); break; }
        case EX_FLOOR: { push(std::floor(pop())); break; }
        case EX_FRACT: { float a = pop(); push(a - std::floor(a)); break; }
        case EX_SQRT: { float a = pop(); push(std::sqrt(std::max(0.0f, a))); break; }
        case EX_NOISE: { float a = pop(); push(ExprSmoothNoise1D(a, expr.seedHash)); break; }
        case EX_MIN: { float b = pop(), a = pop(); push(std::min(a, b)); break; }
        case EX_MAX: { float b = pop(), a = pop(); push(std::max(a, b)); break; }
        case EX_WIGGLE: {
            float amp = pop(), freq = pop();
            push(baseVal + ExprWiggleNoise(timeSec, freq, amp, expr.seedHash));
            break;
        }
        case EX_CLAMP: {
            float hi = pop(), lo = pop(), x = pop();
            if (lo > hi) std::swap(lo, hi);
            push(std::clamp(x, lo, hi));
            break;
        }
        case EX_LERP: {
            float t = pop(), b = pop(), a = pop();
            push(a + (b - a) * t);
            break;
        }
        case EX_SMOOTHSTEP: {
            float x = pop(), e1 = pop(), e0 = pop();
            float denom = e1 - e0;
            if (std::abs(denom) < 1e-7f) push((x < e0) ? 0.0f : 1.0f);
            else {
                float t = std::clamp((x - e0) / denom, 0.0f, 1.0f);
                push(t * t * (3.0f - 2.0f * t));
            }
            break;
        }
        default: break;
        }
    }

    float res = (sp > 0) ? st[sp - 1] : baseVal;
    if (!std::isfinite(res)) {
        if (outDivZeroOrNan) *outDivZeroOrNan = true;
        return baseVal;
    }
    return res;
}

inline ParamExpression* FindParamExpressionByName(const std::string& paramName) {
    for (auto& ex : g_ParamExpressions) {
        if (ex.paramName == paramName) return &ex;
    }
    return nullptr;
}

inline ParamExpression* FindParamExpressionByPtr(float* ptr) {
    if (!ptr || g_ParamExpressions.empty()) return nullptr;
    // 매 프레임 std::string 힙 할당 없이 캐시된 전역 포인터 + 활성 layerId 정수 비교로 고속 조회
    const AutomatableParamDesc* desc = FindAutomatableParamByPtr(ptr);
    int activeLid = (desc && desc->isLayerScoped) ? GetActiveLayerIdSafe() : -1;
    for (auto& ex : g_ParamExpressions) {
        if (!ex.cachedGlobalPtr) {
            if (const AutomatableParamDesc* ed = FindAutomatableParamByName(ex.paramName)) {
                ex.cachedGlobalPtr = ed->ptr;
            }
        }
        if (ex.cachedGlobalPtr != ptr) continue;
        if (activeLid > 0) {
            if (ex.targetLayerId == activeLid) return &ex;
        }
        else if (ex.targetLayerId <= 0) {
            return &ex;
        }
    }
    if (activeLid > 0 && active_form_layer_idx == 0) {
        for (auto& ex : g_ParamExpressions) {
            if (ex.cachedGlobalPtr == ptr && ex.targetLayerId <= 0) return &ex;
        }
    }
    return nullptr;
}

inline ParamExpression& GetOrCreateParamExpression(const std::string& paramNameOrKey) {
    std::string canonicalKey = MakeScopedParamKey(paramNameOrKey, GetActiveLayerIdSafe());
    if (auto* ex = FindParamExpressionByName(canonicalKey)) return *ex;
    int parsedLid = -1; std::string baseName;
    ParseScopedParamKey(canonicalKey, parsedLid, baseName);
    const AutomatableParamDesc* desc = FindAutomatableParamByName(baseName);
    ParamExpression ne;
    ne.paramName = canonicalKey;
    ne.targetLayerId = parsedLid;
    ne.targetCompId = (parsedLid > 0) ? GetActiveCompIdSafe() : -1;
    ne.cachedGlobalPtr = desc ? desc->ptr : nullptr;
    ne.code = "value";
    ne.enabled = true;
    CompileParamExpression(ne);
    g_ParamExpressions.push_back(ne);
    return g_ParamExpressions.back();
}

inline void OpenExpressionEditorForParam(const std::string& paramNameOrKey) {
    ParamExpression& ex = GetOrCreateParamExpression(paramNameOrKey);
    g_ActiveExprParamName = ex.paramName;
    snprintf(g_ExprEditorBuf, sizeof(g_ExprEditorBuf), "%s", ex.code.c_str());
    show_expression_editor = true;
}

inline void RemoveParamExpressionByName(const std::string& paramName) {
    g_ParamExpressions.erase(
        std::remove_if(g_ParamExpressions.begin(), g_ParamExpressions.end(),
            [&](const ParamExpression& e) { return e.paramName == paramName; }),
        g_ParamExpressions.end());
    if (g_ActiveExprParamName == paramName) g_ActiveExprParamName.clear();
    RecordUndoHistoryIfChanged();
}

inline std::vector<std::pair<float*, float>> g_ModSavedBaseValues;
inline bool g_ModSavedHsvaTouched = false;

inline void BeginNonDestructiveModulationFrame(float exprTimeSec = 0.0f) {
    g_ModSavedBaseValues.clear();
    g_ModSavedHsvaTouched = false;

    bool hasAnyGlobalExpr = false;
    for (const auto& ex : g_ParamExpressions) {
        if (ex.enabled && ex.targetLayerId <= 0) { hasAnyGlobalExpr = true; break; }
    }
    if (g_ModParamEvals.empty() && !hasAnyGlobalExpr) return;

    auto savePtrOnce = [&](float* ptr) {
        for (const auto& kv : g_ModSavedBaseValues) {
            if (kv.first == ptr) return;
        }
        g_ModSavedBaseValues.push_back({ ptr, *ptr });
    };

    g_ModSavedBaseValues.reserve(g_ModParamEvals.size() + g_ParamExpressions.size());
    for (const auto& e : g_ModParamEvals) {
        if (!e.ptr || e.targetLayerId > 0) continue;
        const AutomatableParamDesc* d = FindAutomatableParamByPtr(e.ptr);
        if (d && d->isLayerScoped) continue;
        savePtrOnce(e.ptr);
        *e.ptr = e.effectiveVal;
        if (e.ptr == &u_pt_hue || e.ptr == &u_pt_sat || e.ptr == &u_pt_val || e.ptr == &u_pt_alpha) {
            g_ModSavedHsvaTouched = true;
        }
    }

    if (hasAnyGlobalExpr) {
        float fpsVal = (float)std::max(1, target_render_fps);
        float frameNum = (currentMode == MODE_RENDER) ? (float)render_current_frame : (exprTimeSec * fpsVal);
        float bpmVal = std::max(20.0f, u_bpm);
        float beatVal = exprTimeSec * (bpmVal / 60.0f);
        float audioLvl = std::max(g_ModSourceValues[MOD_AUDIO_RMS], g_ModSourceValues[MOD_AUDIO_PEAK]);
        float bassVal = std::max(g_ModSourceValues[MOD_AUDIO_BASS], g_ModSourceValues[MOD_AUDIO_SUB]);
        float midVal = g_ModSourceValues[MOD_AUDIO_MID];
        float highVal = g_ModSourceValues[MOD_AUDIO_HIGH];

        for (auto& ex : g_ParamExpressions) {
            if (!ex.enabled || !ex.valid || ex.bytecode.empty() || ex.targetLayerId > 0) continue;
            const AutomatableParamDesc* desc = FindAutomatableParamByName(ex.paramName);
            if (!desc || !desc->ptr || desc->isLayerScoped) continue;

            float baseNow = *(desc->ptr);
            bool runtimeErr = false;
            float res = EvalCompiledExpression(ex, exprTimeSec, frameNum, bpmVal, beatVal, baseNow, audioLvl, bassVal, midVal, highVal, &runtimeErr);
            ex.lastBaseVal = baseNow;
            if (!runtimeErr && std::isfinite(res)) {
                float clamped = std::clamp(res, desc->minVal, desc->maxVal);
                ex.lastEvalVal = clamped;
                savePtrOnce(desc->ptr);
                *(desc->ptr) = clamped;
                if (desc->ptr == &u_pt_hue || desc->ptr == &u_pt_sat || desc->ptr == &u_pt_val || desc->ptr == &u_pt_alpha) {
                    g_ModSavedHsvaTouched = true;
                }
            }
            else {
                ex.lastEvalVal = baseNow;
            }
        }
    }

    if (g_ModSavedHsvaTouched) SyncHSVAToRGB();
}

// 2단계 Part B-1: 각 씬 레이어(evalL)에 대해 해당 layerId의 모듈레이션 + 수식 표현식(fx)을 비파괴 독립 평가
inline void EvaluateLayerNonDestructiveBindings(FormLayer& evalL, float exprTimeSec, bool acceptLegacyUnscoped) {
    if (g_ModulationRoutes.empty() && g_ParamExpressions.empty()) return;

    bool hsvaTouched = false;
    auto markIfHsvaOrLmap = [&](float* fPtr, float val) {
        if (fPtr == &evalL.ptHue || fPtr == &evalL.ptSat || fPtr == &evalL.ptVal || fPtr == &evalL.ptAlpha) {
            hsvaTouched = true;
        }
        else if (fPtr == &evalL.lmapSlots[0].uvScale) evalL.lmapUvScale = val;
        else if (fPtr == &evalL.lmapSlots[0].uvOffsetX) evalL.lmapUvOffsetX = val;
        else if (fPtr == &evalL.lmapSlots[0].uvOffsetY) evalL.lmapUvOffsetY = val;
        else if (fPtr == &evalL.lmapSlots[0].freezeTime) evalL.lmapFreezeTime = val;
    };

    for (const auto& r : g_ModulationRoutes) {
        if (!r.enabled || std::abs(r.amount) < 0.0001f) continue;
        bool matchThisLayer = (r.targetLayerId == evalL.layerId);
        if (!matchThisLayer && acceptLegacyUnscoped && r.targetLayerId <= 0) {
            const AutomatableParamDesc* dChk = FindAutomatableParamByName(r.targetParamId);
            if (dChk && dChk->isLayerScoped) matchThisLayer = true;
        }
        if (!matchThisLayer) continue;

        int parsedLid = -1; std::string baseName;
        ParseScopedParamKey(r.targetParamId, parsedLid, baseName);
        const AutomatableParamDesc* desc = FindAutomatableParamByName(baseName);
        if (!desc) continue;
        float* fPtr = ResolveLayerFieldPtr(evalL, desc->name);
        if (!fPtr) continue;

        float span = desc->maxVal - desc->minVal;
        float modNorm = r.bipolar ? (r.smoothedSrc * 2.0f - 1.0f) : r.smoothedSrc;
        float nextVal = std::clamp(*fPtr + modNorm * r.amount * span, desc->minVal, desc->maxVal);
        *fPtr = nextVal;
        markIfHsvaOrLmap(fPtr, nextVal);
    }

    if (!g_ParamExpressions.empty()) {
        float fpsVal = (float)std::max(1, target_render_fps);
        float frameNum = (currentMode == MODE_RENDER) ? (float)render_current_frame : (exprTimeSec * fpsVal);
        float bpmVal = std::max(20.0f, u_bpm);
        float beatVal = exprTimeSec * (bpmVal / 60.0f);
        float audioLvl = std::max(g_ModSourceValues[MOD_AUDIO_RMS], g_ModSourceValues[MOD_AUDIO_PEAK]);
        float bassVal = std::max(g_ModSourceValues[MOD_AUDIO_BASS], g_ModSourceValues[MOD_AUDIO_SUB]);
        float midVal = g_ModSourceValues[MOD_AUDIO_MID];
        float highVal = g_ModSourceValues[MOD_AUDIO_HIGH];

        for (auto& ex : g_ParamExpressions) {
            if (!ex.enabled || !ex.valid || ex.bytecode.empty()) continue;
            bool matchThisLayer = (ex.targetLayerId == evalL.layerId);
            if (!matchThisLayer && acceptLegacyUnscoped && ex.targetLayerId <= 0) {
                const AutomatableParamDesc* dChk = FindAutomatableParamByName(ex.paramName);
                if (dChk && dChk->isLayerScoped) matchThisLayer = true;
            }
            if (!matchThisLayer) continue;

            int parsedLid = -1; std::string baseName;
            ParseScopedParamKey(ex.paramName, parsedLid, baseName);
            const AutomatableParamDesc* desc = FindAutomatableParamByName(baseName);
            if (!desc) continue;
            float* fPtr = ResolveLayerFieldPtr(evalL, desc->name);
            if (!fPtr) continue;

            float baseNow = *fPtr;
            bool runtimeErr = false;
            float res = EvalCompiledExpression(ex, exprTimeSec, frameNum, bpmVal, beatVal, baseNow, audioLvl, bassVal, midVal, highVal, &runtimeErr);
            ex.lastBaseVal = baseNow;
            if (!runtimeErr && std::isfinite(res)) {
                float clamped = std::clamp(res, desc->minVal, desc->maxVal);
                ex.lastEvalVal = clamped;
                *fPtr = clamped;
                markIfHsvaOrLmap(fPtr, clamped);
            }
            else {
                ex.lastEvalVal = baseNow;
            }
        }
    }

    if (hsvaTouched) {
        float h = std::fmod(std::max(0.0f, evalL.ptHue), 360.0f) / 360.0f;
        float s = std::clamp(evalL.ptSat / 100.0f, 0.0f, 1.0f);
        float v = std::clamp(evalL.ptVal / 100.0f, 0.0f, 1.0f);
        ImGui::ColorConvertHSVtoRGB(h, s, v, evalL.color[0], evalL.color[1], evalL.color[2]);
        evalL.color[3] = std::clamp(evalL.ptAlpha / 100.0f, 0.0f, 1.0f);
    }
}

inline void EndNonDestructiveModulationFrame() {
    if (g_ModSavedBaseValues.empty()) return;
    for (const auto& kv : g_ModSavedBaseValues) {
        if (kv.first) *(kv.first) = kv.second;
    }
    if (g_ModSavedHsvaTouched) SyncHSVAToRGB();
    g_ModSavedBaseValues.clear();
    g_ModSavedHsvaTouched = false;
    if (!g_FormLayers.empty() && active_form_layer_idx >= 0 && active_form_layer_idx < (int)g_FormLayers.size()) {
        SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    }
}

inline void SyncAudioPlaybackSpans();

inline bool DeleteTimelineClipById(int clipId) {
    if (clipId < 0) return false;
    int removedType = -1;
    int removedTrack = -1;
    for (size_t i = 0; i < g_PlaylistClips.size(); ++i) {
        if (g_PlaylistClips[i].id == clipId) {
            removedType = g_PlaylistClips[i].clipType;
            removedTrack = g_PlaylistClips[i].trackIdx;
            g_PlaylistClips.erase(g_PlaylistClips.begin() + i);
            break;
        }
    }
    if (removedType == -1) return false;

    g_SelectedTimelineClipIds.erase(
        std::remove(g_SelectedTimelineClipIds.begin(), g_SelectedTimelineClipIds.end(), clipId),
        g_SelectedTimelineClipIds.end());
    if (g_SelectedTimelineClipId == clipId) {
        g_SelectedTimelineClipId = g_SelectedTimelineClipIds.empty() ? -1 : g_SelectedTimelineClipIds.back();
    }

    // 재생 중이든 정지 상태이든 오디오 재생 스팬을 뮤텍스로 즉시 갱신해 크래시·잔여 소리 원천 차단
    SyncAudioPlaybackSpans();
    if (removedType == CLIP_AUDIO) {
        if (removedTrack >= 0 && removedTrack < MAX_TRACK_METERS) {
            g_TrackMeters[removedTrack].peakL.store(0.0f, std::memory_order_relaxed);
            g_TrackMeters[removedTrack].peakR.store(0.0f, std::memory_order_relaxed);
        }
        bool anyAudioLeft = false;
        for (const auto& c : g_PlaylistClips) {
            if (c.clipType == CLIP_AUDIO) { anyAudioLeft = true; break; }
        }
        if (!anyAudioLeft) {
            ResetAllTrackMeters();
        }
    }
    RecordUndoHistoryIfChanged();
    return true;
}

inline bool DeleteSelectedTimelineClips() {
    std::vector<int> targets = g_SelectedTimelineClipIds;
    if (targets.empty() && g_SelectedTimelineClipId >= 0) targets.push_back(g_SelectedTimelineClipId);
    if (targets.empty()) return false;

    bool anyRemoved = false;
    bool anyAudioRemoved = false;
    g_PlaylistClips.erase(
        std::remove_if(g_PlaylistClips.begin(), g_PlaylistClips.end(),
            [&](const PlaylistClip& c) {
                for (int tid : targets) {
                    if (c.id == tid) {
                        anyRemoved = true;
                        if (c.clipType == CLIP_AUDIO) anyAudioRemoved = true;
                        return true;
                    }
                }
                return false;
            }),
        g_PlaylistClips.end());
    if (!anyRemoved) return false;

    ClearClipSelection();
    SyncAudioPlaybackSpans();
    if (anyAudioRemoved) {
        bool anyAudioLeft = false;
        for (const auto& c : g_PlaylistClips) if (c.clipType == CLIP_AUDIO) { anyAudioLeft = true; break; }
        if (!anyAudioLeft) ResetAllTrackMeters();
    }
    RecordUndoHistoryIfChanged();
    return true;
}

inline bool MakeAutomationClipUniqueById(int clipId) {
    if (clipId < 0) return false;
    for (auto& c : g_PlaylistClips) {
        if (c.id == clipId && c.clipType == CLIP_AUTOMATION) {
            c.autoGroupId = g_NextAutoGroupId++;
            RecordUndoHistoryIfChanged();
            g_SaveStatusText = Tr("오토메이션 클립 독립 분리 완료 (Make Unique)", "Automation Clip Made Unique");
            g_SaveStatusTimer = 2.5f;
            return true;
        }
    }
    return false;
}

inline bool DuplicateTimelineClipById(int clipId) {
    if (clipId < 0) return false;
    for (size_t i = 0; i < g_PlaylistClips.size(); ++i) {
        if (g_PlaylistClips[i].id == clipId) {
            if (g_PlaylistClips[i].clipType == CLIP_AUTOMATION && g_PlaylistClips[i].autoGroupId <= 0) {
                g_PlaylistClips[i].autoGroupId = g_NextAutoGroupId++;
            }
            PlaylistClip dup = g_PlaylistClips[i];
            dup.id = g_NextClipId++;
            dup.startTimeSec = g_PlaylistClips[i].startTimeSec + g_PlaylistClips[i].durationSec;
            g_PlaylistClips.push_back(dup);
            SelectSingleClip(dup.id);
            SyncAudioPlaybackSpans();
            RecordUndoHistoryIfChanged();
            return true;
        }
    }
    return false;
}

inline bool DuplicateSelectedTimelineClips() {
    std::vector<int> targets = g_SelectedTimelineClipIds;
    if (targets.empty() && g_SelectedTimelineClipId >= 0) targets.push_back(g_SelectedTimelineClipId);
    if (targets.empty()) return false;
    if (targets.size() == 1) return DuplicateTimelineClipById(targets[0]);

    float minStart = 1e9f, maxEnd = 0.0f;
    std::vector<PlaylistClip> copies;
    for (auto& c : g_PlaylistClips) {
        for (int tid : targets) {
            if (c.id == tid) {
                if (c.clipType == CLIP_AUTOMATION && c.autoGroupId <= 0) {
                    c.autoGroupId = g_NextAutoGroupId++;
                }
                minStart = std::min(minStart, c.startTimeSec);
                maxEnd = std::max(maxEnd, c.startTimeSec + c.durationSec);
                copies.push_back(c);
                break;
            }
        }
    }
    if (copies.empty()) return false;
    float shiftSec = std::max(0.25f, maxEnd - minStart);
    ClearClipSelection();
    for (auto& dup : copies) {
        dup.id = g_NextClipId++;
        dup.startTimeSec += shiftSec;
        g_PlaylistClips.push_back(dup);
        AddClipToSelection(dup.id);
    }
    SyncAudioPlaybackSpans();
    RecordUndoHistoryIfChanged();
    return true;
}

inline bool SplitSingleClipAtTimeEngine(int clipIdx, float sliceTimeSec) {
    if (clipIdx < 0 || clipIdx >= (int)g_PlaylistClips.size()) return false;
    PlaylistClip orig = g_PlaylistClips[clipIdx];
    float localSplit = sliceTimeSec - orig.startTimeSec;
    if (localSplit <= 0.02f || localSplit >= orig.durationSec - 0.02f) return false;

    PlaylistClip rightClip = orig;
    rightClip.id = g_NextClipId++;
    rightClip.startTimeSec = sliceTimeSec;
    rightClip.durationSec = orig.durationSec - localSplit;
    if (orig.clipType == CLIP_VIDEO) {
        float spd = 1.0f;
        for (const auto& L : g_FormLayers) {
            if (L.layerId == orig.linkedLayerId) { spd = std::clamp(L.mediaPlaybackSpeed, 0.05f, 8.0f); break; }
        }
        rightClip.sourceOffsetSec = orig.sourceOffsetSec + localSplit * spd;
        g_PlaylistClips[clipIdx].origMediaDurationSec = localSplit * spd;
        rightClip.origMediaDurationSec = rightClip.durationSec * spd;
    }
    else {
        rightClip.sourceOffsetSec = orig.sourceOffsetSec + localSplit;
    }

    g_PlaylistClips[clipIdx].durationSec = localSplit;

    if (orig.clipType == CLIP_AUTOMATION) {
        float splitVal = EvaluateAutomationClipNormalized(orig, localSplit);
        int splitMode = CURVE_SINGLE;
        float splitTension = 0.0f;
        for (size_t i = 0; i + 1 < orig.points.size(); ++i) {
            if (localSplit >= orig.points[i].timeOffsetSec && localSplit <= orig.points[i + 1].timeOffsetSec) {
                splitMode = orig.points[i + 1].mode;
                splitTension = orig.points[i + 1].tension;
                break;
            }
        }
        std::vector<AutomationPoint> leftPts, rightPts;
        for (const auto& pt : orig.points) {
            if (pt.timeOffsetSec < localSplit - 1e-4f) leftPts.push_back(pt);
        }
        leftPts.push_back({ localSplit, splitVal, splitTension * 0.5f, splitMode });

        rightPts.push_back({ 0.0f, splitVal, 0.0f, splitMode });
        for (const auto& pt : orig.points) {
            if (pt.timeOffsetSec > localSplit + 1e-4f) {
                AutomationPoint shifted = pt;
                shifted.timeOffsetSec -= localSplit;
                rightPts.push_back(shifted);
            }
        }
        if (rightPts.size() == 1) {
            rightPts.push_back({ rightClip.durationSec, splitVal, 0.0f, splitMode });
        }
        g_PlaylistClips[clipIdx].points = leftPts;
        rightClip.points = rightPts;
        // Slice 분할 시 좌/우 조각을 독립 편집할 수 있도록 각각 고유 autoGroupId 부여
        g_PlaylistClips[clipIdx].autoGroupId = g_NextAutoGroupId++;
        rightClip.autoGroupId = g_NextAutoGroupId++;
    }

    g_PlaylistClips.push_back(rightClip);
    return true;
}

inline int SplitSelectedClipsAtTime(float sliceTimeSec) {
    std::vector<int> targets = g_SelectedTimelineClipIds;
    if (targets.empty() && g_SelectedTimelineClipId >= 0) targets.push_back(g_SelectedTimelineClipId);
    if (targets.empty()) return 0;

    int splitCount = 0;
    int origCount = (int)g_PlaylistClips.size();
    for (int i = 0; i < origCount; ++i) {
        bool isTarget = false;
        for (int tid : targets) {
            if (g_PlaylistClips[i].id == tid) { isTarget = true; break; }
        }
        if (isTarget) {
            if (SplitSingleClipAtTimeEngine(i, sliceTimeSec)) {
                splitCount++;
            }
        }
    }
    if (splitCount > 0) {
        SyncAudioPlaybackSpans();
        RecordUndoHistoryIfChanged();
    }
    return splitCount;
}

inline void EnsureAudioFft1DTexture() {
    if (audioFftTex1D != 0) return;
    glGenTextures(1, &audioFftTex1D);
    glBindTexture(GL_TEXTURE_1D, audioFftTex1D);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_1D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_1D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_1D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage1D(GL_TEXTURE_1D, 0, GL_R32F, AUDIO_FFT_TEX_BINS, 0, GL_RED, GL_FLOAT, g_AudioFftGpuData);
}

// 실시간 로그 스케일 FFT 스펙트럼(eq_spectrum_db)을 256-bin GL_R32F 1D 텍스처로 스무딩 업로드
inline void UpdateAudioFft1DTexture(float dtScale) {
    EnsureAudioFft1DTexture();
    bool isPausedMedia = (currentMode == MODE_MEDIA && !isMediaPlaying.load(std::memory_order_relaxed));
    if (isPausedMedia) {
        float decay = std::pow(0.84f, std::clamp(dtScale, 0.1f, 4.0f));
        for (int i = 0; i < AUDIO_FFT_TEX_BINS; ++i) {
            g_AudioFftGpuData[i] *= decay;
            if (g_AudioFftGpuData[i] < 1e-4f) g_AudioFftGpuData[i] = 0.0f;
        }
    }
    else if (!eq_spectrum_db.empty()) {
        int srcN = (int)eq_spectrum_db.size();
        float gainScale = std::max(0.1f, u_audio_sense * 0.55f);
        for (int i = 0; i < AUDIO_FFT_TEX_BINS; ++i) {
            float fIdx = ((float)i / (float)(AUDIO_FFT_TEX_BINS - 1)) * (float)(srcN - 1);
            int i0 = std::clamp((int)std::floor(fIdx), 0, srcN - 1);
            int i1 = std::min(srcN - 1, i0 + 1);
            float frac = fIdx - (float)i0;
            float db = eq_spectrum_db[i0] * (1.0f - frac) + eq_spectrum_db[i1] * frac;
            // -56 dB ~ -4 dB 로그 스펙트럼 정규화 [0, 1] + 감마 커브
            float norm = std::clamp((db + 56.0f) / 52.0f, 0.0f, 1.0f);
            float shaped = std::pow(norm, 1.25f) * gainScale;
            float prev = g_AudioFftGpuData[i];
            g_AudioFftGpuData[i] = (shaped > prev) ? (prev * 0.35f + shaped * 0.65f) : (prev * 0.78f + shaped * 0.22f);
        }
    }

    glBindTexture(GL_TEXTURE_1D, audioFftTex1D);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage1D(GL_TEXTURE_1D, 0, 0, AUDIO_FFT_TEX_BINS, GL_RED, GL_FLOAT, g_AudioFftGpuData);
}

inline void EnsureDummyWhiteTexture() {
    if (dummyWhiteTex != 0) return;
    static const uint8_t whitePx[4] = { 255, 255, 255, 255 };
    glGenTextures(1, &dummyWhiteTex);
    glBindTexture(GL_TEXTURE_2D, dummyWhiteTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, whitePx);
}

inline void UnloadBackgroundImage() {
    if (useBgVideo) {
        stopBgVideoThread = true;
        if (hBgVideoProcess) { TerminateProcess(hBgVideoProcess, 0); CloseHandle(hBgVideoProcess); hBgVideoProcess = NULL; }
        if (bgVideoPipe) { fclose(bgVideoPipe); bgVideoPipe = nullptr; }
        if (bgVideoThread.joinable()) bgVideoThread.join();
        if (bgVideoBuffer) { delete[] bgVideoBuffer; bgVideoBuffer = nullptr; }
        useBgVideo = false; bgVideoFrameReady = false; loadedBgVideoPath = "";
    }
    if (bgTexture != 0) { glDeleteTextures(1, &bgTexture); bgTexture = 0; }
    useBgImage = false; loadedBgPath = "";
    u_bg_uv_min[0] = 0.0f; u_bg_uv_min[1] = 0.0f; u_bg_uv_max[0] = 1.0f; u_bg_uv_max[1] = 1.0f;
    g_PlaylistClips.erase(std::remove_if(g_PlaylistClips.begin(), g_PlaylistClips.end(),
        [](const PlaylistClip& c) { return c.clipType == CLIP_IMAGE || c.clipType == CLIP_VIDEO; }), g_PlaylistClips.end());
}

inline void LoadBackgroundImage(std::string path, int preferredTrack = -1) {
    if (path.empty()) return;
    CreateMediaSceneLayerFromPath(path, false, preferredTrack, false);
}

inline void BgVideoDecodeThread() {
    size_t frameSize = (size_t)bgVideoW * (size_t)bgVideoH * 3;
    while (!stopBgVideoThread) {
        if (!bgVideoFrameReady && bgVideoPipe && bgVideoBuffer) {
            if (fread(bgVideoBuffer, 1, frameSize, bgVideoPipe) < frameSize) { stopBgVideoThread = true; break; }
            bgVideoFrameReady = true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

inline void LoadBackgroundVideo(std::string path, int preferredTrack = -1) {
    if (path.empty()) return;
    CreateMediaSceneLayerFromPath(path, true, preferredTrack, false);
}

inline float SoftLimitAudioSample(float x);

// ====================================================================================
// --- Windows Native Media Foundation (IMFSinkWriter) MP4 (H.264 + AAC) 백엔드 ---
// ====================================================================================
inline std::wstring ConvertPathToWide(const std::string& path) {
    if (path.empty()) return L"";
    int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.c_str(), -1, nullptr, 0);
    UINT cp = CP_UTF8;
    if (wlen <= 0) {
        cp = CP_ACP;
        wlen = MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, nullptr, 0);
    }
    if (wlen <= 0) return L"";
    std::wstring out((size_t)wlen - 1, L'\0');
    MultiByteToWideChar(cp, 0, path.c_str(), -1, &out[0], wlen);
    return out;
}

// OpenGL Bottom-Up RGBA -> Top-Down NV12 (정확한 ITU-R BT.709 TV Range: Y 16..235, Cb/Cr 16..240)
inline void ConvertRgbaBottomUpToNv12Bt709Tv(const uint8_t* rgba, uint8_t* nv12, int width, int height) {
    const size_t yPlaneSize = (size_t)width * (size_t)height;
    uint8_t* yPlane = nv12;
    uint8_t* uvPlane = nv12 + yPlaneSize;

    for (int y = 0; y < height; y += 2) {
        const uint8_t* src0 = rgba + (size_t)(height - 1 - y) * (size_t)width * 4;
        const uint8_t* src1 = rgba + (size_t)(height - 2 - y) * (size_t)width * 4;
        uint8_t* dstY0 = yPlane + (size_t)y * (size_t)width;
        uint8_t* dstY1 = yPlane + (size_t)(y + 1) * (size_t)width;
        uint8_t* dstUV = uvPlane + (size_t)(y / 2) * (size_t)width;

        for (int x = 0; x < width; x += 2) {
            const uint8_t* p00 = src0 + (size_t)x * 4;
            const uint8_t* p01 = p00 + 4;
            const uint8_t* p10 = src1 + (size_t)x * 4;
            const uint8_t* p11 = p10 + 4;

            auto rgbToY709 = [](int r, int g, int b) -> uint8_t {
                int yv = ((11966 * r + 40254 * g + 4064 * b + 32768) >> 16) + 16;
                return (uint8_t)std::clamp(yv, 16, 235);
            };

            dstY0[x]     = rgbToY709(p00[0], p00[1], p00[2]);
            dstY0[x + 1] = rgbToY709(p01[0], p01[1], p01[2]);
            dstY1[x]     = rgbToY709(p10[0], p10[1], p10[2]);
            dstY1[x + 1] = rgbToY709(p11[0], p11[1], p11[2]);

            int rAvg = ((int)p00[0] + (int)p01[0] + (int)p10[0] + (int)p11[0] + 2) >> 2;
            int gAvg = ((int)p00[1] + (int)p01[1] + (int)p10[1] + (int)p11[1] + 2) >> 2;
            int bAvg = ((int)p00[2] + (int)p01[2] + (int)p10[2] + (int)p11[2] + 2) >> 2;

            int cb = ((-6596 * rAvg - 22189 * gAvg + 28785 * bAvg + 32768) >> 16) + 128;
            int cr = ((28785 * rAvg - 26145 * gAvg -  2640 * bAvg + 32768) >> 16) + 128;
            dstUV[x]     = (uint8_t)std::clamp(cb, 16, 240);
            dstUV[x + 1] = (uint8_t)std::clamp(cr, 16, 240);
        }
    }
}

struct NativeMp4RenderState {
    bool mfStarted = false;
    bool active = false;
    IMFSinkWriter* writer = nullptr;
    DWORD videoStreamIdx = 0;
    DWORD audioStreamIdx = 0;
    bool hasAudio = false;
    int width = 0;
    int height = 0;
    int fps = 60;
    int srcAudioSampleRate = 48000;
    int encAudioSampleRate = 48000;
    ma_uint64 totalEncAudioFrames = 0;
    ma_uint64 audioFramesWritten = 0;
    std::string lastError = "";

    void ReleaseWriter() {
        if (writer) {
            writer->Release();
            writer = nullptr;
        }
        active = false;
        hasAudio = false;
        audioFramesWritten = 0;
        totalEncAudioFrames = 0;
    }

    void Shutdown(bool finalizeFile) {
        if (writer) {
            if (finalizeFile && active) {
                HRESULT hr = writer->Finalize();
                if (FAILED(hr)) {
                    char hrBuf[64];
                    snprintf(hrBuf, sizeof(hrBuf), "0x%08lX", (unsigned long)hr);
                    g_ErrorMessage = std::string(Tr("Windows Native MP4 마무리(Finalize) 중 오류가 발생했습니다. (HRESULT: ",
                        "An error occurred while finalizing Windows Native MP4. (HRESULT: ")) + hrBuf + ")";
                    g_ShowError = true;
                }
            }
            writer->Release();
            writer = nullptr;
        }
        active = false;
        hasAudio = false;
        audioFramesWritten = 0;
        totalEncAudioFrames = 0;
        if (mfStarted) {
            MFShutdown();
            mfStarted = false;
        }
    }

    bool TryInitWithMode(const std::wstring& wPath, int w, int h, int targetFps, int srcSr, bool enableHw, HRESULT& outHr) {
        ReleaseWriter();
        IMFAttributes* pAttrs = nullptr;
        outHr = MFCreateAttributes(&pAttrs, 2);
        if (FAILED(outHr)) return false;
        pAttrs->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
        pAttrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, enableHw ? TRUE : FALSE);

        outHr = MFCreateSinkWriterFromURL(wPath.c_str(), nullptr, pAttrs, &writer);
        pAttrs->Release();
        if (FAILED(outHr) || !writer) return false;

        // 1) H.264 출력 비디오 미디어 타입 (BT.709 TV Range 명시)
        IMFMediaType* pOutVideo = nullptr;
        outHr = MFCreateMediaType(&pOutVideo);
        if (FAILED(outHr)) { ReleaseWriter(); return false; }

        uint64_t pxPerSec = (uint64_t)w * (uint64_t)h * (uint64_t)std::max(1, targetFps);
        UINT32 bitrate = (UINT32)std::clamp<uint64_t>((pxPerSec * 16ULL) / 100ULL, 6000000ULL, 60000000ULL);

        pOutVideo->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        pOutVideo->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
        pOutVideo->SetUINT32(MF_MT_AVG_BITRATE, bitrate);
        pOutVideo->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        MFSetAttributeSize(pOutVideo, MF_MT_FRAME_SIZE, (UINT32)w, (UINT32)h);
        MFSetAttributeRatio(pOutVideo, MF_MT_FRAME_RATE, (UINT32)targetFps, 1);
        MFSetAttributeRatio(pOutVideo, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        pOutVideo->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
        pOutVideo->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
        pOutVideo->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
        pOutVideo->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
        pOutVideo->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);

        outHr = writer->AddStream(pOutVideo, &videoStreamIdx);
        pOutVideo->Release();
        if (FAILED(outHr)) { ReleaseWriter(); return false; }

        // 2) NV12 입력 비디오 미디어 타입 (BT.709 TV Range 명시)
        IMFMediaType* pInVideo = nullptr;
        outHr = MFCreateMediaType(&pInVideo);
        if (FAILED(outHr)) { ReleaseWriter(); return false; }

        pInVideo->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        pInVideo->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
        pInVideo->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        pInVideo->SetUINT32(MF_MT_DEFAULT_STRIDE, (UINT32)w);
        MFSetAttributeSize(pInVideo, MF_MT_FRAME_SIZE, (UINT32)w, (UINT32)h);
        MFSetAttributeRatio(pInVideo, MF_MT_FRAME_RATE, (UINT32)targetFps, 1);
        MFSetAttributeRatio(pInVideo, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        pInVideo->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
        pInVideo->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
        pInVideo->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
        pInVideo->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);

        outHr = writer->SetInputMediaType(videoStreamIdx, pInVideo, nullptr);
        pInVideo->Release();
        if (FAILED(outHr)) { ReleaseWriter(); return false; }

        // 3) AAC 오디오 스트림 (다중 클립 실시간 믹싱 지원, 오디오 클립이 없으면 영상 전용 MP4로 깔끔하게 인코딩)
        hasAudio = false;
        std::vector<AudioClipPlaybackSpan> snapSpans;
        {
            std::lock_guard<std::mutex> lk(g_AudioSpanMutex);
            snapSpans = g_AudioPlaybackSpans;
        }
        double masterDur = ComputeMasterTimelineDurationSec();
        if (!snapSpans.empty() && masterDur > 0.05) {
            encAudioSampleRate = (srcSr == 44100) ? 44100 : 48000;
            const UINT32 tryBitrates[] = { 24000, 16000 }; // 192 kbps, 128 kbps
            for (UINT32 avgBytesPerSec : tryBitrates) {
                IMFMediaType* pOutAudio = nullptr;
                if (FAILED(MFCreateMediaType(&pOutAudio))) continue;
                pOutAudio->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
                pOutAudio->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
                pOutAudio->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
                pOutAudio->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, (UINT32)encAudioSampleRate);
                pOutAudio->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
                pOutAudio->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, avgBytesPerSec);
                pOutAudio->SetUINT32(MF_MT_AAC_PAYLOAD_TYPE, 0);
                pOutAudio->SetUINT32(MF_MT_AAC_AUDIO_PROFILE_LEVEL_INDICATION, 0x29);

                HRESULT hrAddA = writer->AddStream(pOutAudio, &audioStreamIdx);
                pOutAudio->Release();
                if (FAILED(hrAddA)) continue;

                IMFMediaType* pInAudio = nullptr;
                if (FAILED(MFCreateMediaType(&pInAudio))) continue;
                pInAudio->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
                pInAudio->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
                pInAudio->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
                pInAudio->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, (UINT32)encAudioSampleRate);
                pInAudio->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
                pInAudio->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
                pInAudio->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, (UINT32)(encAudioSampleRate * 4));
                pInAudio->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);

                HRESULT hrInA = writer->SetInputMediaType(audioStreamIdx, pInAudio, nullptr);
                pInAudio->Release();
                if (SUCCEEDED(hrInA)) {
                    hasAudio = true;
                    break;
                }
            }
        }

        outHr = writer->BeginWriting();
        if (FAILED(outHr)) { ReleaseWriter(); return false; }

        width = w;
        height = h;
        fps = std::max(1, targetFps);
        srcAudioSampleRate = std::max(1, srcSr);
        totalEncAudioFrames = hasAudio ? (ma_uint64)std::max<long long>(1LL, std::llround(masterDur * (double)encAudioSampleRate)) : 0;
        audioFramesWritten = 0;
        active = true;
        return true;
    }

    bool Start(const std::string& savePath, int w, int h, int targetFps, int srcSr) {
        Shutdown(false);
        HRESULT hr = MFStartup(MF_VERSION);
        if (FAILED(hr)) {
            char hrBuf[64]; snprintf(hrBuf, sizeof(hrBuf), "0x%08lX", (unsigned long)hr);
            lastError = std::string(Tr("Media Foundation 초기화(MFStartup) 실패 (HRESULT: ",
                "Failed to initialize Media Foundation (MFStartup) (HRESULT: ")) + hrBuf + ")";
            return false;
        }
        mfStarted = true;

        std::wstring wPath = ConvertPathToWide(savePath);
        if (wPath.empty()) {
            lastError = Tr("출력 파일 경로를 유니코드로 변환할 수 없습니다.",
                "Failed to convert output file path to Unicode.");
            Shutdown(false);
            return false;
        }

        // 하드웨어 가속 MFT 우선 시도 -> 실패 시 소프트웨어 Microsoft H.264 MFT 자동 폴백
        HRESULT hrInit = S_OK;
        if (!TryInitWithMode(wPath, w, h, targetFps, srcSr, true, hrInit)) {
            if (!TryInitWithMode(wPath, w, h, targetFps, srcSr, false, hrInit)) {
                char hrBuf[64]; snprintf(hrBuf, sizeof(hrBuf), "0x%08lX", (unsigned long)hrInit);
                lastError = std::string(Tr("Windows Native MP4(H.264 + AAC) 인코더 시작 실패 (HRESULT: ",
                    "Failed to start Windows Native MP4 (H.264 + AAC) encoder (HRESULT: ")) + hrBuf + ")";
                Shutdown(false);
                return false;
            }
        }
        return true;
    }

    bool WriteFrame(const uint8_t* rgbaBottomUp, int frameIdx) {
        if (!active || !writer || !rgbaBottomUp) return false;

        const DWORD nv12Size = (DWORD)((size_t)width * (size_t)height * 3 / 2);
        IMFMediaBuffer* pBuf = nullptr;
        HRESULT hr = MFCreateMemoryBuffer(nv12Size, &pBuf);
        if (FAILED(hr) || !pBuf) return false;

        BYTE* pDst = nullptr;
        hr = pBuf->Lock(&pDst, nullptr, nullptr);
        if (FAILED(hr) || !pDst) { pBuf->Release(); return false; }

        ConvertRgbaBottomUpToNv12Bt709Tv(rgbaBottomUp, pDst, width, height);
        pBuf->Unlock();
        pBuf->SetCurrentLength(nv12Size);

        IMFSample* pSample = nullptr;
        hr = MFCreateSample(&pSample);
        if (FAILED(hr) || !pSample) { pBuf->Release(); return false; }

        LONGLONG rtStart = (LONGLONG)std::llround((double)frameIdx * 10000000.0 / (double)fps);
        LONGLONG rtEnd   = (LONGLONG)std::llround((double)(frameIdx + 1) * 10000000.0 / (double)fps);
        LONGLONG rtDur   = std::max<LONGLONG>(1LL, rtEnd - rtStart);

        pSample->AddBuffer(pBuf);
        pSample->SetSampleTime(rtStart);
        pSample->SetSampleDuration(rtDur);
        hr = writer->WriteSample(videoStreamIdx, pSample);
        pSample->Release();
        pBuf->Release();
        if (FAILED(hr)) return false;

        // 해당 비디오 프레임 구간까지의 다중 오디오 클립 믹스 PCM을 16-bit 스테레오로 인터리빙 기록
        if (hasAudio && totalEncAudioFrames > 0) {
            ma_uint64 targetEncFrame = (ma_uint64)std::llround(((double)(frameIdx + 1) / (double)fps) * (double)encAudioSampleRate);
            targetEncFrame = std::min(targetEncFrame, totalEncAudioFrames);
            if (targetEncFrame > audioFramesWritten) {
                size_t count = (size_t)(targetEncFrame - audioFramesWritten);
                DWORD aBytes = (DWORD)(count * 4);
                IMFMediaBuffer* pABuf = nullptr;
                if (SUCCEEDED(MFCreateMemoryBuffer(aBytes, &pABuf)) && pABuf) {
                    BYTE* pADst = nullptr;
                    if (SUCCEEDED(pABuf->Lock(&pADst, nullptr, nullptr)) && pADst) {
                        int16_t* pcm16 = reinterpret_cast<int16_t*>(pADst);
                        std::vector<AudioClipPlaybackSpan> encSpans;
                        {
                            std::lock_guard<std::mutex> lk(g_AudioSpanMutex);
                            encSpans = g_AudioPlaybackSpans;
                        }
                        // 스팬 프레임은 장치 샘플레이트 기준이므로 인코더 샘플레이트와 다르면 비율 보정
                        int devSr = std::max(1, audioSampleRate.load(std::memory_order_relaxed));
                        if (devSr != encAudioSampleRate) {
                            double scale = (double)encAudioSampleRate / (double)devSr;
                            for (auto& sp : encSpans) {
                                sp.startFrame = (ma_uint64)std::llround((double)sp.startFrame * scale);
                                sp.durationFrames = (ma_uint64)std::max<long long>(1LL, std::llround((double)sp.durationFrames * scale));
                                sp.sourceOffsetFrames = (ma_uint64)std::llround((double)sp.sourceOffsetFrames * scale);
                            }
                        }
                        static std::vector<float> encMixBuf;
                        if (encMixBuf.size() < count * 2) encMixBuf.resize(count * 2);
                        MixTimelineAudioChunk(audioFramesWritten, (int)count, encAudioSampleRate, encSpans, encMixBuf.data(), nullptr, nullptr, 192);
                        for (size_t i = 0; i < count; ++i) {
                            float l = std::clamp(SoftLimitAudioSample(encMixBuf[i * 2 + 0]), -1.0f, 1.0f);
                            float r = std::clamp(SoftLimitAudioSample(encMixBuf[i * 2 + 1]), -1.0f, 1.0f);
                            pcm16[i * 2]     = (int16_t)std::llround((double)l * 32767.0);
                            pcm16[i * 2 + 1] = (int16_t)std::llround((double)r * 32767.0);
                        }
                        pABuf->Unlock();
                        pABuf->SetCurrentLength(aBytes);

                        IMFSample* pASample = nullptr;
                        if (SUCCEEDED(MFCreateSample(&pASample)) && pASample) {
                            LONGLONG rtAStart = (LONGLONG)std::llround((double)audioFramesWritten * 10000000.0 / (double)encAudioSampleRate);
                            LONGLONG rtADur   = (LONGLONG)std::llround((double)count * 10000000.0 / (double)encAudioSampleRate);
                            pASample->AddBuffer(pABuf);
                            pASample->SetSampleTime(rtAStart);
                            pASample->SetSampleDuration(std::max<LONGLONG>(1LL, rtADur));
                            writer->WriteSample(audioStreamIdx, pASample);
                            pASample->Release();
                        }
                    }
                    pABuf->Release();
                }
                audioFramesWritten = targetEncFrame;
            }
        }
        return true;
    }
};
inline NativeMp4RenderState g_NativeMp4Render;

inline void StopRenderVideo(bool completed = false) {
    if (g_NativeMp4Render.active || g_NativeMp4Render.mfStarted) {
        g_NativeMp4Render.Shutdown(completed);
    }
    if (ffmpegPipe) { _pclose(ffmpegPipe); ffmpegPipe = nullptr; }
    if (!g_TempExportAudioWavPath.empty()) {
        DeleteFileA(g_TempExportAudioWavPath.c_str());
        g_TempExportAudioWavPath.clear();
    }
    if (frameBuffer) { delete[] frameBuffer; frameBuffer = nullptr; }
    isRendering = false; currentMode = MODE_MEDIA;
    std::lock_guard<std::mutex> lock(audioMutex);
    current_bass = 0.0f; meter_in = 0.0f; meter_out = 0.0f; meter_gr = 1.0f; lim_env = 0.0f;
}

inline bool WriteMixedTimelineAudioWavFile(const std::string& wavPath, double durationSec, int sampleRate) {
    std::vector<AudioClipPlaybackSpan> spans;
    {
        std::lock_guard<std::mutex> lk(g_AudioSpanMutex);
        spans = g_AudioPlaybackSpans;
    }
    if (spans.empty() || durationSec <= 0.01) return false;

    int devSr = std::max(1, audioSampleRate.load(std::memory_order_relaxed));
    if (devSr != sampleRate) {
        double scale = (double)sampleRate / (double)devSr;
        for (auto& sp : spans) {
            sp.startFrame = (ma_uint64)std::llround((double)sp.startFrame * scale);
            sp.durationFrames = (ma_uint64)std::max<long long>(1LL, std::llround((double)sp.durationFrames * scale));
            sp.sourceOffsetFrames = (ma_uint64)std::llround((double)sp.sourceOffsetFrames * scale);
        }
    }

    uint64_t totalFrames = (uint64_t)std::max<long long>(1LL, std::llround(durationSec * (double)sampleRate));
    uint32_t dataBytes = (uint32_t)std::min<uint64_t>(totalFrames * 4ULL, 0xFFFFFF00ULL);
    totalFrames = dataBytes / 4ULL;

    std::ofstream out(wavPath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;

    uint32_t riffSize = 36u + dataBytes;
    uint32_t fmtSize = 16u;
    uint16_t audioFmt = 1u;
    uint16_t numCh = 2u;
    uint32_t srU32 = (uint32_t)sampleRate;
    uint32_t byteRate = srU32 * 4u;
    uint16_t blockAlign = 4u;
    uint16_t bitsPerSample = 16u;

    out.write("RIFF", 4); out.write((const char*)&riffSize, 4); out.write("WAVE", 4);
    out.write("fmt ", 4); out.write((const char*)&fmtSize, 4); out.write((const char*)&audioFmt, 2);
    out.write((const char*)&numCh, 2); out.write((const char*)&srU32, 4); out.write((const char*)&byteRate, 4);
    out.write((const char*)&blockAlign, 2); out.write((const char*)&bitsPerSample, 2);
    out.write("data", 4); out.write((const char*)&dataBytes, 4);

    constexpr int CHUNK = 4096;
    std::vector<float> mixF(CHUNK * 2);
    std::vector<int16_t> pcm16(CHUNK * 2);
    uint64_t written = 0;
    while (written < totalFrames) {
        int n = (int)std::min<uint64_t>((uint64_t)CHUNK, totalFrames - written);
        MixTimelineAudioChunk(written, n, sampleRate, spans, mixF.data(), nullptr, nullptr, 192);
        for (int i = 0; i < n * 2; ++i) {
            float v = std::clamp(SoftLimitAudioSample(mixF[i]), -1.0f, 1.0f);
            pcm16[i] = (int16_t)std::llround((double)v * 32767.0);
        }
        out.write((const char*)pcm16.data(), (std::streamsize)n * 4);
        written += (uint64_t)n;
    }
    return out.good();
}

inline void WriteRenderedVideoFrame(int frameIdx) {
    if (!frameBuffer) return;
    if (g_NativeMp4Render.active) {
        if (!g_NativeMp4Render.WriteFrame(frameBuffer, frameIdx)) {
            g_ErrorMessage = Tr("Windows Native MP4 프레임 기록 중 오류가 발생했습니다.",
                "An error occurred while writing a frame to Windows Native MP4.");
            g_ShowError = true;
            StopRenderVideo(false);
        }
    }
    else if (ffmpegPipe) {
        size_t written = fwrite(frameBuffer, (size_t)render_w_fixed * (size_t)render_h_fixed * 4, 1, ffmpegPipe);
        if (written > 0) fflush(ffmpegPipe);
    }
}

inline void StartRenderVideoWithPath(std::string savePath, int base_width, int target_fps) {
    SyncAudioPlaybackSpans();
    double masterDur = ComputeMasterTimelineDurationSec();
    if (masterDur <= 0.05) {
        g_ErrorMessage = Tr("타임라인에 렌더링할 클립(오디오·비디오·이미지·오토메이션)이 없습니다.",
            "There are no clips on the timeline to render.");
        g_ShowError = true;
        return;
    }
    if (savePath.empty()) return;
    renderSavePath = savePath;
    for (const auto& c : g_PlaylistClips) {
        if (c.clipType == CLIP_AUDIO && !c.mediaPath.empty() && renderSavePath == c.mediaPath) {
            g_ErrorMessage = Tr("원본 오디오 파일에 덮어쓸 수 없습니다. 다른 파일 이름을 선택해 주세요.",
                "Cannot overwrite an original audio file. Please choose a different filename.");
            g_ShowError = true;
            return;
        }
    }

    if (u_render_backend_idx == 0) u_render_format_idx = 0;
    const bool useNativeBackend = (u_render_backend_idx == 0);
    const char* reqExt = (u_render_format_idx == 1) ? ".mov" : (u_render_format_idx == 2 ? ".webm" : ".mp4");
    std::string lowerSave = renderSavePath;
    std::transform(lowerSave.begin(), lowerSave.end(), lowerSave.begin(), ::tolower);
    size_t reqLen = std::strlen(reqExt);
    if (lowerSave.size() < reqLen || lowerSave.compare(lowerSave.size() - reqLen, reqLen, reqExt) != 0) {
        renderSavePath += reqExt;
    }

    ComputeRenderResolution(base_width, render_w_fixed, render_h_fixed);
    int exportSr = std::max(44100, audioSampleRate.load(std::memory_order_relaxed));

    if (useNativeBackend) {
        if (g_NativeMp4Render.Start(renderSavePath, render_w_fixed, render_h_fixed, target_fps, exportSr)) {
            if (frameBuffer) delete[] frameBuffer;
            frameBuffer = new uint8_t[(size_t)render_w_fixed * (size_t)render_h_fixed * 4];
            render_total_frames = std::max(1, (int)std::llround(masterDur * (double)target_fps));
            render_current_frame = 0; isRendering = true; currentMode = MODE_RENDER;
            std::lock_guard<std::mutex> lock(audioMutex);
            current_bass = 0.0f; meter_in = 0.0f; meter_out = 0.0f; meter_gr = 1.0f; lim_env = 0.0f;
        }
        else {
            g_ErrorMessage = g_NativeMp4Render.lastError.empty()
                ? Tr("Windows Native MP4 인코더를 시작할 수 없습니다.", "Unable to start Windows Native MP4 encoder.")
                : g_NativeMp4Render.lastError;
            g_ShowError = true;
        }
        return;
    }

    // FFmpeg 백엔드: 다중 오디오 클립이 있으면 마스터 길이 기준 믹스 WAV 생성, 오디오가 없으면 영상 전용 출력
    g_TempExportAudioWavPath.clear();
    bool hasMixedAudio = false;
    {
        bool anySpan = false;
        {
            std::lock_guard<std::mutex> lk(g_AudioSpanMutex);
            anySpan = !g_AudioPlaybackSpans.empty();
        }
        if (anySpan) {
            std::string wavTmp = renderSavePath + ".avmix.wav";
            if (WriteMixedTimelineAudioWavFile(wavTmp, masterDur, exportSr)) {
                g_TempExportAudioWavPath = wavTmp;
                hasMixedAudio = true;
            }
        }
    }

    char cmd[2048];
    if (u_render_format_idx == 1) {
        if (hasMixedAudio) {
            snprintf(cmd, sizeof(cmd),
                "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s %dx%d -r %d -i - -i \"%s\" "
                "-map 0:v:0 -map 1:a:0 -vf \"vflip\" "
                "-c:v qtrle -pix_fmt argb -color_primaries bt709 -color_trc bt709 -color_range pc "
                "-c:a aac -b:a 320k -shortest \"%s\"",
                render_w_fixed, render_h_fixed, target_fps, g_TempExportAudioWavPath.c_str(), renderSavePath.c_str());
        }
        else {
            snprintf(cmd, sizeof(cmd),
                "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s %dx%d -r %d -i - "
                "-map 0:v:0 -vf \"vflip\" "
                "-c:v qtrle -pix_fmt argb -color_primaries bt709 -color_trc bt709 -color_range pc \"%s\"",
                render_w_fixed, render_h_fixed, target_fps, renderSavePath.c_str());
        }
    }
    else if (u_render_format_idx == 2) {
        if (hasMixedAudio) {
            snprintf(cmd, sizeof(cmd),
                "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s %dx%d -r %d -i - -i \"%s\" "
                "-map 0:v:0 -map 1:a:0 -vf \"vflip,scale=in_range=full:out_color_matrix=bt709:out_range=tv\" "
                "-c:v libvpx-vp9 -pix_fmt yuva420p -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv "
                "-b:v 0 -crf 18 -c:a libopus -b:a 192k -shortest \"%s\"",
                render_w_fixed, render_h_fixed, target_fps, g_TempExportAudioWavPath.c_str(), renderSavePath.c_str());
        }
        else {
            snprintf(cmd, sizeof(cmd),
                "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s %dx%d -r %d -i - "
                "-map 0:v:0 -vf \"vflip,scale=in_range=full:out_color_matrix=bt709:out_range=tv\" "
                "-c:v libvpx-vp9 -pix_fmt yuva420p -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv "
                "-b:v 0 -crf 18 \"%s\"",
                render_w_fixed, render_h_fixed, target_fps, renderSavePath.c_str());
        }
    }
    else {
        const char* pixFmt = (u_render_chroma_idx == 1) ? "yuv444p" : "yuv420p";
        if (hasMixedAudio) {
            snprintf(cmd, sizeof(cmd),
                "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s %dx%d -r %d -i - -i \"%s\" "
                "-map 0:v:0 -map 1:a:0 -vf \"vflip,scale=in_range=full:out_color_matrix=bt709:out_range=tv\" "
                "-c:v libx264 -pix_fmt %s -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv "
                "-preset fast -crf 18 -movflags +faststart -c:a aac -b:a 320k -shortest \"%s\"",
                render_w_fixed, render_h_fixed, target_fps, g_TempExportAudioWavPath.c_str(), pixFmt, renderSavePath.c_str());
        }
        else {
            snprintf(cmd, sizeof(cmd),
                "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s %dx%d -r %d -i - "
                "-map 0:v:0 -vf \"vflip,scale=in_range=full:out_color_matrix=bt709:out_range=tv\" "
                "-c:v libx264 -pix_fmt %s -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv "
                "-preset fast -crf 18 -movflags +faststart \"%s\"",
                render_w_fixed, render_h_fixed, target_fps, pixFmt, renderSavePath.c_str());
        }
    }
    ffmpegPipe = _popen(cmd, "wb");
    if (ffmpegPipe) {
        if (frameBuffer) delete[] frameBuffer;
        frameBuffer = new uint8_t[(size_t)render_w_fixed * (size_t)render_h_fixed * 4];
        render_total_frames = std::max(1, (int)std::llround(masterDur * (double)target_fps));
        render_current_frame = 0; isRendering = true; currentMode = MODE_RENDER;
        std::lock_guard<std::mutex> lock(audioMutex);
        current_bass = 0.0f; meter_in = 0.0f; meter_out = 0.0f; meter_gr = 1.0f; lim_env = 0.0f;
    }
    else {
        if (!g_TempExportAudioWavPath.empty()) {
            DeleteFileA(g_TempExportAudioWavPath.c_str());
            g_TempExportAudioWavPath.clear();
        }
        g_ErrorMessage = Tr("FFmpeg를 시작할 수 없습니다. 시스템 PATH에 ffmpeg.exe가 있는지 확인하거나, Render Settings에서 Native (Windows Built-in) 백엔드를 선택해 주세요.",
            "Failed to start FFmpeg. Check that ffmpeg.exe is in your system PATH, or switch to the Native (Windows Built-in) backend in Render Settings.");
        g_ShowError = true;
    }
}

inline int GetHoveredHandle(ImVec2 mpos, ImVec2 cTL, ImVec2 cTR, ImVec2 cBL, ImVec2 cBR, float radius) {
    auto in_circle = [=](ImVec2 p) { return (mpos.x - p.x) * (mpos.x - p.x) + (mpos.y - p.y) * (mpos.y - p.y) <= radius * radius * 4.0f; };
    if (in_circle(cTL)) return 0;
    if (in_circle(cTR)) return 1;
    if (in_circle(cBR)) return 2;
    if (in_circle(cBL)) return 3;

    auto in_rect = [=](ImVec2 p) { return mpos.x > p.x - radius * 2.0f && mpos.x < p.x + radius * 2.0f && mpos.y > p.y - radius * 2.0f && mpos.y < p.y + radius * 2.0f; };
    if (in_rect(ImVec2((cTL.x + cTR.x) * 0.5f, cTL.y))) return 4;
    if (in_rect(ImVec2(cTR.x, (cTR.y + cBR.y) * 0.5f))) return 5;
    if (in_rect(ImVec2((cBL.x + cBR.x) * 0.5f, cBL.y))) return 6;
    if (in_rect(ImVec2(cTL.x, (cTL.y + cBL.y) * 0.5f))) return 7;

    if (mpos.x > cTL.x && mpos.x < cTR.x && mpos.y > cTL.y && mpos.y < cBL.y) return 8;
    return -1;
}

inline void ApplyLockedCropRatioImmediate(int ratio_idx, float comp_aspect) {
    float target_r = (ratio_idx == 0) ? (16.0f / 9.0f) : (ratio_idx == 1 ? (4.0f / 3.0f) : (ratio_idx == 2 ? 1.0f : (ratio_idx == 4 ? comp_aspect : 0.0f)));
    if (target_r <= 0.0f) return;
    float img_r = (float)loaded_bg_w / std::max(1.0f, (float)loaded_bg_h);
    float uv_w = (img_r > target_r) ? (target_r / img_r) : 1.0f;
    float uv_h = (img_r > target_r) ? 1.0f : (img_r / target_r);
    u_bg_uv_min[0] = (1.0f - uv_w) * 0.5f; u_bg_uv_max[0] = (1.0f + uv_w) * 0.5f;
    u_bg_uv_min[1] = (1.0f - uv_h) * 0.5f; u_bg_uv_max[1] = (1.0f + uv_h) * 0.5f;
}

inline std::string SerializeCurrentStateToString();
inline void LoadProjectSectionFromPath(std::string path, bool loadPreviousVersion);

inline void SavePresetToPath(std::string path) {
    if (path.empty()) return;
    std::ofstream f(path);
    f << SerializeCurrentStateToString();
    f.close();
}

inline void LoadPresetFromPath(std::string path) {
    LoadProjectSectionFromPath(path, false);
}

inline void ApplyFFT(std::vector<float>& real, std::vector<float>& imag) {
    int n = (int)real.size();
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap(real[i], real[j]); std::swap(imag[i], imag[j]); }
    }
    for (int len = 2; len <= n; len <<= 1) {
        float angle = -2.0f * PI_F / len;
        float wlen_r = std::cos(angle), wlen_i = std::sin(angle);
        for (int i = 0; i < n; i += len) {
            float w_r = 1.0f, w_i = 0.0f;
            for (int j = 0; j < len / 2; j++) {
                float u_r = real[i + j], u_i = imag[i + j];
                float v_r = real[i + j + len / 2] * w_r - imag[i + j + len / 2] * w_i;
                float v_i = real[i + j + len / 2] * w_i + imag[i + j + len / 2] * w_r;
                real[i + j] = u_r + v_r; imag[i + j] = u_i + v_i;
                real[i + j + len / 2] = u_r - v_r; imag[i + j + len / 2] = u_i - v_i;
                float next_w_r = w_r * wlen_r - w_i * wlen_i;
                float next_w_i = w_r * wlen_i + w_i * wlen_r;
                w_r = next_w_r; w_i = next_w_i;
            }
        }
    }
}

inline void UpdateCoreFilterCoeffs(float sampleRate) {
    if (u_flt_type == FLT_BYPASS) {
        g_CoreFilter.b0 = 1.0f; g_CoreFilter.b1 = 0.0f; g_CoreFilter.b2 = 0.0f;
        g_CoreFilter.a1 = 0.0f; g_CoreFilter.a2 = 0.0f;
        return;
    }
    float fc = std::clamp(u_eq_fc, 20.0f, std::min(20000.0f, sampleRate * 0.48f));
    float Q = std::clamp(u_eq_q, 0.1f, 12.0f);
    if (u_flt_slope == 1) Q = std::sqrt(Q);

    float w0 = 2.0f * PI_F * fc / sampleRate;
    float cosw = std::cos(w0);
    float sinw = std::sin(w0);
    float alpha = sinw / (2.0f * Q);

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a0 = 1.0f, a1 = 0.0f, a2 = 0.0f;
    switch (u_flt_type) {
    case FLT_LOWPASS:
        b0 = (1.0f - cosw) * 0.5f; b1 = 1.0f - cosw; b2 = (1.0f - cosw) * 0.5f;
        a0 = 1.0f + alpha; a1 = -2.0f * cosw; a2 = 1.0f - alpha;
        break;
    case FLT_HIGHPASS:
        b0 = (1.0f + cosw) * 0.5f; b1 = -(1.0f + cosw); b2 = (1.0f + cosw) * 0.5f;
        a0 = 1.0f + alpha; a1 = -2.0f * cosw; a2 = 1.0f - alpha;
        break;
    case FLT_BANDPASS:
        b0 = alpha; b1 = 0.0f; b2 = -alpha;
        a0 = 1.0f + alpha; a1 = -2.0f * cosw; a2 = 1.0f - alpha;
        break;
    case FLT_NOTCH:
        b0 = 1.0f; b1 = -2.0f * cosw; b2 = 1.0f;
        a0 = 1.0f + alpha; a1 = -2.0f * cosw; a2 = 1.0f - alpha;
        break;
    }
    if (std::abs(a0) < 1e-6f) a0 = 1.0f;
    g_CoreFilter.b0 = b0 / a0; g_CoreFilter.b1 = b1 / a0; g_CoreFilter.b2 = b2 / a0;
    g_CoreFilter.a1 = a1 / a0; g_CoreFilter.a2 = a2 / a0;
}

inline float SoftLimitAudioSample(float x) {
    if (std::isnan(x) || std::isinf(x)) return 0.0f;
    if (x > 0.98f) return 0.98f + 0.02f * std::tanh((x - 0.98f) / 0.02f);
    if (x < -0.98f) return -0.98f + 0.02f * std::tanh((x + 0.98f) / 0.02f);
    return x;
}

inline float ProcessCoreFilterSample(float in, float driveLin, int ch) {
    float sig = in * driveLin;
    if (u_flt_type == FLT_BYPASS) return sig;

    int stages = (u_flt_slope == 0) ? 1 : 2;
    for (int s = 0; s < stages; ++s) {
        float out = g_CoreFilter.b0 * sig + g_CoreFilter.b1 * g_CoreFilter.x1[ch][s] + g_CoreFilter.b2 * g_CoreFilter.x2[ch][s]
            - g_CoreFilter.a1 * g_CoreFilter.y1[ch][s] - g_CoreFilter.a2 * g_CoreFilter.y2[ch][s];
        if (std::isnan(out) || std::isinf(out)) {
            out = 0.0f;
            g_CoreFilter.x1[ch][s] = g_CoreFilter.x2[ch][s] = g_CoreFilter.y1[ch][s] = g_CoreFilter.y2[ch][s] = 0.0f;
        }
        else if (std::abs(out) < 1e-20f) {
            out = 0.0f;
        }
        g_CoreFilter.x2[ch][s] = g_CoreFilter.x1[ch][s]; g_CoreFilter.x1[ch][s] = sig;
        g_CoreFilter.y2[ch][s] = g_CoreFilter.y1[ch][s]; g_CoreFilter.y1[ch][s] = out;
        sig = out;
    }
    return sig;
}

inline float EvaluateCoreFilterDb(float freq, float sampleRate) {
    if (u_flt_type == FLT_BYPASS) return u_flt_drive_db;
    float w = 2.0f * PI_F * freq / sampleRate;
    float cosw = std::cos(w), sinw = std::sin(w);
    float cos2w = std::cos(2.0f * w), sin2w = std::sin(2.0f * w);
    float num = std::pow(g_CoreFilter.b0 + g_CoreFilter.b1 * cosw + g_CoreFilter.b2 * cos2w, 2.0f)
        + std::pow(g_CoreFilter.b1 * sinw + g_CoreFilter.b2 * sin2w, 2.0f);
    float den = std::pow(1.0f + g_CoreFilter.a1 * cosw + g_CoreFilter.a2 * cos2w, 2.0f)
        + std::pow(g_CoreFilter.a1 * sinw + g_CoreFilter.a2 * sin2w, 2.0f);
    float db = 10.0f * std::log10(std::max(num / std::max(den, 1e-9f), 1e-9f));
    int stages = (u_flt_slope == 0) ? 1 : 2;
    return db * stages + u_flt_drive_db;
}

// 메인 스레드에서 락프리 링버퍼의 샘플을 소비해 4096-pt FFT + Catmull-Rom 스펙트럼 갱신 (실시간 오디오 스레드 부하 제거)
inline void UpdateAudioSpectrumFromRingBuffer() {
    static constexpr int FFT_SIZE = 4096;
    static constexpr int NUM_BINS = 320;
    static std::vector<float> fft_ring(FFT_SIZE, 0.0f);
    static std::vector<float> hann_win;
    static std::vector<float> bin_freq;
    static std::vector<float> bin_prev_freq;
    static std::vector<float> bin_next_freq;
    static std::vector<float> bin_tilt;
    static std::vector<float> real(FFT_SIZE, 0.0f), imag(FFT_SIZE, 0.0f), mag_arr(FFT_SIZE / 2, 0.0f);
    static int ring_write_pos = 0;
    static int hop_counter = 0;

    if (hann_win.empty()) {
        hann_win.resize(FFT_SIZE);
        for (int k = 0; k < FFT_SIZE; ++k) {
            hann_win[k] = 0.5f * (1.0f - std::cos(2.0f * PI_F * k / (float)(FFT_SIZE - 1)));
        }
        bin_freq.resize(NUM_BINS);
        bin_prev_freq.resize(NUM_BINS);
        bin_next_freq.resize(NUM_BINS);
        bin_tilt.resize(NUM_BINS);
        for (int p = 0; p < NUM_BINS; ++p) {
            bin_freq[p] = 20.0f * std::pow(1000.0f, p / (float)(NUM_BINS - 1));
            bin_tilt[p] = std::pow(bin_freq[p] / 1000.0f, 0.45f);
        }
        for (int p = 0; p < NUM_BINS; ++p) {
            bin_prev_freq[p] = (p > 0) ? bin_freq[p - 1] : bin_freq[p];
            bin_next_freq[p] = (p < NUM_BINS - 1) ? bin_freq[p + 1] : bin_freq[p];
        }
    }

    if ((int)eq_spectrum_db.size() != NUM_BINS) {
        eq_spectrum_db.assign(NUM_BINS, -60.0f);
    }

    uint32_t w = g_FftRing.writeIdx.load(std::memory_order_acquire);
    uint32_t r = g_FftRing.readIdx.load(std::memory_order_relaxed);
    uint32_t avail = w - r;
    if (avail == 0) return;

    if (avail > FftAnalysisRingBuffer::CAPACITY) {
        r = w - FftAnalysisRingBuffer::CAPACITY;
        avail = FftAnalysisRingBuffer::CAPACITY;
    }

    float sr = std::max(8000.0f, g_FftRing.sampleRate.load(std::memory_order_relaxed));
    float bin_hz = sr / (float)FFT_SIZE;
    int fftRuns = 0;

    while (r != w) {
        fft_ring[ring_write_pos] = g_FftRing.data[r & FftAnalysisRingBuffer::MASK];
        ring_write_pos = (ring_write_pos + 1) & (FFT_SIZE - 1);
        r++;
        hop_counter++;

        if (hop_counter >= 1024) {
            hop_counter = 0;
            // 백로그가 쌓였을 때는 최신 윈도우만 FFT 실행해 UI 프레임 드롭 방지
            if ((w - r) >= 2048 && fftRuns >= 1) continue;
            fftRuns++;

            for (int k = 0; k < FFT_SIZE; ++k) {
                float s = fft_ring[(ring_write_pos + k) & (FFT_SIZE - 1)];
                real[k] = s * hann_win[k];
                imag[k] = 0.0f;
            }
            ApplyFFT(real, imag);

            for (int b = 0; b < FFT_SIZE / 2; ++b) {
                mag_arr[b] = std::sqrt(real[b] * real[b] + imag[b] * imag[b]) / 1024.0f;
            }

            for (int p = 0; p < NUM_BINS; ++p) {
                float freq = bin_freq[p];
                float bin_f = freq / bin_hz;
                int b1 = std::clamp((int)std::floor(bin_f), 1, (FFT_SIZE / 2) - 3);
                float t = std::clamp(bin_f - b1, 0.0f, 1.0f);

                float mag = 0.0f;
                if (bin_f < 28.0f) {
                    float m0 = mag_arr[std::max(1, b1 - 1)];
                    float m1 = mag_arr[b1];
                    float m2 = mag_arr[b1 + 1];
                    float m3 = mag_arr[b1 + 2];
                    float t2 = t * t, t3 = t2 * t;
                    mag = 0.5f * ((2.0f * m1) + (-m0 + m2) * t + (2.0f * m0 - 5.0f * m1 + 4.0f * m2 - m3) * t2 + (-m0 + 3.0f * m1 - 3.0f * m2 + m3) * t3);
                    mag = std::max(mag, std::min(m1, m2) * 0.85f);
                }
                else {
                    int b_start = std::clamp((int)std::floor((freq + bin_prev_freq[p]) * 0.5f / bin_hz), 1, (FFT_SIZE / 2) - 2);
                    int b_end = std::clamp((int)std::ceil((freq + bin_next_freq[p]) * 0.5f / bin_hz), b_start, (FFT_SIZE / 2) - 2);
                    for (int b = b_start; b <= b_end; ++b) {
                        mag = std::max(mag, mag_arr[b]);
                    }
                }

                float db = 20.0f * std::log10(std::max(mag * bin_tilt[p], 1e-5f));
                float prev_db = eq_spectrum_db[p];
                eq_spectrum_db[p] = (db > prev_db) ? (prev_db * 0.45f + db * 0.55f) : (prev_db * 0.82f + db * 0.18f);
            }
        }
    }

    g_FftRing.readIdx.store(r, std::memory_order_release);
}

inline void ProcessAudioChunk(const float* pcmIn, float* pcmOutOptional, int frameCount, int channels, float sampleRate, bool runFftImmediate = false) {
    if (frameCount <= 0 || sampleRate <= 0.0f) return;
    UpdateCoreFilterCoeffs(sampleRate);

    // 사전 할당된 버퍼 사용 (실시간 오디오 콜백 내 힙 재할당 방지)
    static std::vector<float> dryL(8192, 0.0f), dryR(8192, 0.0f), bufL(8192, 0.0f), bufR(8192, 0.0f), outL(8192, 0.0f), outR(8192, 0.0f), fftMonoScratch(8192, 0.0f);
    if ((int)bufL.size() < frameCount) {
        dryL.resize(frameCount); dryR.resize(frameCount);
        bufL.resize(frameCount); bufR.resize(frameCount);
        outL.resize(frameCount); outR.resize(frameCount);
        fftMonoScratch.resize(frameCount);
    }

    int safeChannels = std::max(1, channels);
    for (int i = 0; i < frameCount; ++i) {
        float L = pcmIn[i * safeChannels];
        float R = (safeChannels > 1) ? pcmIn[i * safeChannels + 1] : L;
        dryL[i] = L; dryR[i] = R;
        bufL[i] = L; bufR[i] = R;
    }

    // VST3 이펙트 랙 먼저 처리 (플러그인 내부 미터 / 비주얼라이저 / 스피커 모니터링 모두 스테레오 L/R 보존)
    ProcessVstRackChain(bufL.data(), bufR.data(), outL.data(), outR.data(), frameCount, sampleRate, timeline_pos.load(std::memory_order_relaxed));

    if (pcmOutOptional != nullptr && !u_monitor_dsp_audio) {
        const float* srcL = u_monitor_vst_audio ? bufL.data() : dryL.data();
        const float* srcR = u_monitor_vst_audio ? bufR.data() : dryR.data();
        for (int i = 0; i < frameCount; ++i) {
            pcmOutOptional[i * 2] = SoftLimitAudioSample(srcL[i]);
            pcmOutOptional[i * 2 + 1] = SoftLimitAudioSample(srcR[i]);
        }
    }

    float flt_drive_lin = std::pow(10.0f, u_flt_drive_db / 20.0f);
    float pre_gain_lin = std::pow(10.0f, u_dyn_gain_db / 20.0f);
    float ceiling_lin = std::pow(10.0f, u_lim_ceiling_db / 20.0f);
    float thres_lin = std::pow(10.0f, u_dyn_thres_db / 20.0f);
    float gate_thres_lin = (u_dyn_gate_thres_db <= -59.5f) ? 0.0f : std::pow(10.0f, u_dyn_gate_thres_db / 20.0f);
    float gate_gain_lin = std::pow(10.0f, u_dyn_gate_gain_db / 20.0f);
    float sat_clip_lin = (u_dyn_sat_db >= -0.05f) ? 100.0f : std::pow(10.0f, u_dyn_sat_db / 20.0f);

    float curve_factor = 0.5f + (u_dyn_curve - 1) * 0.25f;
    float attack_sec = std::max(u_lim_attack_ms, 0.1f) / 1000.0f;
    float release_sec = (std::max(u_lim_release_ms, 1.0f) / 1000.0f) / curve_factor;
    float sustain_samples = (u_dyn_sustain_ms / 1000.0f) * sampleRate;

    float env_attack_coef = std::exp(-1.0f / (attack_sec * sampleRate));
    float env_release_coef = std::exp(-1.0f / (release_sec * sampleRate));

    float local_max_in = 0.0f, local_max_out = 0.0f, local_min_gr = 1.0f;
    double sum_sq_out = 0.0;
    bool monitorDsp = (pcmOutOptional != nullptr && u_monitor_dsp_audio);

    for (int i = 0; i < frameCount; ++i) {
        float filteredL = ProcessCoreFilterSample(bufL[i], flt_drive_lin, 0);
        float filteredR = ProcessCoreFilterSample(bufR[i], flt_drive_lin, 1);

        if (monitorDsp) {
            pcmOutOptional[i * 2] = SoftLimitAudioSample(filteredL);
            pcmOutOptional[i * 2 + 1] = SoftLimitAudioSample(filteredR);
        }

        float filtered = (filteredL + filteredR) * 0.5f;
        fftMonoScratch[i] = filtered;

        float rect = std::abs(filtered) * pre_gain_lin;
        if (gate_thres_lin > 0.0f && rect < gate_thres_lin) rect *= gate_gain_lin;

        if (rect > lim_env) {
            lim_env = rect + env_attack_coef * (lim_env - rect);
            sustain_hold_timer = sustain_samples;
        }
        else {
            if (sustain_hold_timer > 0.0f) sustain_hold_timer -= 1.0f;
            else lim_env = rect + env_release_coef * (lim_env - rect);
        }

        float gr_comp = 1.0f;
        if (lim_env > thres_lin && u_dyn_ratio > 1.001f) {
            float env_db = 20.0f * std::log10(std::max(lim_env, 1e-6f));
            float over_db = env_db - u_dyn_thres_db;
            float knee_width = u_dyn_knee * 12.0f;
            if (knee_width > 0.1f && over_db < knee_width) over_db = (over_db * over_db) / (2.0f * knee_width);
            float reduction_db = (over_db / u_dyn_ratio) - over_db;
            gr_comp = std::pow(10.0f, reduction_db / 20.0f);
        }

        float after_comp_env = lim_env * gr_comp;
        float gr_lim = (after_comp_env > ceiling_lin) ? (ceiling_lin / std::max(after_comp_env, 1e-6f)) : 1.0f;
        float total_gr = std::clamp(gr_comp * gr_lim, 0.0f, 1.0f);
        float out_signal = rect * total_gr;
        if (sat_clip_lin < 10.0f && out_signal > 0.0f) out_signal = sat_clip_lin * std::tanh(out_signal / std::max(sat_clip_lin, 0.01f));

        local_max_in = std::max(local_max_in, rect);
        local_max_out = std::max(local_max_out, out_signal);
        local_min_gr = std::min(local_min_gr, total_gr);
        sum_sq_out += (double)out_signal * (double)out_signal;
    }

    // FFT 분석은 락프리 링버퍼에 샘플만 적재하고 오디오 콜백 외부(메인 스레드)에서 수행
    g_FftRing.pushBlock(fftMonoScratch.data(), frameCount, sampleRate);
    if (runFftImmediate) {
        UpdateAudioSpectrumFromRingBuffer();
    }

    float chunk_dt_sec = (float)frameCount / sampleRate, dt_scale = chunk_dt_sec * 60.0f;
    float prevIn = meter_in.load(std::memory_order_relaxed);
    float prevOut = meter_out.load(std::memory_order_relaxed);
    float prevGr = meter_gr.load(std::memory_order_relaxed);
    float prevBass = current_bass.load(std::memory_order_relaxed);

    meter_in.store(std::max(local_max_in, prevIn * std::pow(0.82f, dt_scale)), std::memory_order_relaxed);
    meter_out.store(std::max(local_max_out, prevOut * std::pow(0.82f, dt_scale)), std::memory_order_relaxed);
    meter_gr.store(std::min(local_min_gr, prevGr * 0.80f + 0.20f), std::memory_order_relaxed);

    // Detection Mode: 0 = Peak (어택/트랜지언트 즉시 반응), 1 = RMS (부드러운 평균 에너지)
    float nextBass = prevBass;
    if (u_audio_detect_mode == 0) {
        float targetPeak = local_max_out * u_audio_sense;
        if (targetPeak >= prevBass) {
            nextBass = prevBass + (targetPeak - prevBass) * (1.0f - std::pow(0.32f, dt_scale));
        }
        else {
            nextBass = prevBass + (targetPeak - prevBass) * (1.0f - std::pow(0.82f, dt_scale));
        }
    }
    else {
        float rmsVal = (frameCount > 0) ? (float)std::sqrt(sum_sq_out / (double)frameCount) : 0.0f;
        float targetRms = rmsVal * 1.41421356f * u_audio_sense;
        nextBass = prevBass + (targetRms - prevBass) * (1.0f - std::pow(0.80f, dt_scale));
    }
    current_bass.store(nextBass, std::memory_order_relaxed);
}

inline void loopback_data_callback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    if (pInput == nullptr || currentMode != MODE_REALTIME) return;
    std::unique_lock<std::mutex> lock(audioMutex, std::try_to_lock);
    if (!lock.owns_lock()) return;
    int ch = (pDevice && pDevice->capture.channels > 0) ? (int)pDevice->capture.channels : 2;
    float sr = (pDevice && pDevice->sampleRate > 0) ? (float)pDevice->sampleRate : 48000.0f;
    ProcessAudioChunk((const float*)pInput, nullptr, (int)frameCount, ch, sr, false);
}

inline void ApplyFadeOutRamp(float* outStereo, int maxFrames, int declickFrames) {
    if (g_PlaybackDeclick.wasAudible) {
        g_PlaybackDeclick.fadeOutStartL = g_PlaybackDeclick.lastOutL;
        g_PlaybackDeclick.fadeOutStartR = g_PlaybackDeclick.lastOutR;
        g_PlaybackDeclick.fadeOutTotal = declickFrames;
        g_PlaybackDeclick.fadeOutRemaining = declickFrames;
        g_PlaybackDeclick.wasAudible = false;
        g_PlaybackDeclick.expectedNextTimelineFrame = UINT64_MAX;
    }
    if (g_PlaybackDeclick.fadeOutRemaining > 0 && maxFrames > 0) {
        int n = std::min(maxFrames, g_PlaybackDeclick.fadeOutRemaining);
        float denom = (float)std::max(1, g_PlaybackDeclick.fadeOutTotal);
        for (int i = 0; i < n; ++i) {
            float g = (float)(g_PlaybackDeclick.fadeOutRemaining - 1) / denom;
            outStereo[i * 2] = g_PlaybackDeclick.fadeOutStartL * g;
            outStereo[i * 2 + 1] = g_PlaybackDeclick.fadeOutStartR * g;
            g_PlaybackDeclick.fadeOutRemaining--;
        }
        g_PlaybackDeclick.lastOutL = outStereo[(n - 1) * 2];
        g_PlaybackDeclick.lastOutR = outStereo[(n - 1) * 2 + 1];
        if (g_PlaybackDeclick.fadeOutRemaining == 0) {
            g_PlaybackDeclick.lastOutL = 0.0f;
            g_PlaybackDeclick.lastOutR = 0.0f;
        }
    }
}

inline void media_playback_callback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    float* outF = (float*)pOutput;
    std::fill_n(outF, (size_t)frameCount * 2, 0.0f);

    int devRate = (pDevice && pDevice->sampleRate > 0) ? (int)pDevice->sampleRate : std::max(1, audioSampleRate.load(std::memory_order_relaxed));
    int declickFrames = std::clamp((int)std::llround((double)devRate * 0.004), 64, 512); // ~4ms de-click

    if (currentMode != MODE_MEDIA || !isMediaPlaying.load(std::memory_order_relaxed)) {
        ResetAllTrackMeters();
        ApplyFadeOutRamp(outF, (int)frameCount, declickFrames);
        return;
    }

    // 파일 로드/언로드 중에도 오디오 스레드가 블로킹(언더런)되지 않도록 try_to_lock 사용
    std::unique_lock<std::mutex> lock(audioMutex, std::try_to_lock);
    if (!lock.owns_lock()) {
        ApplyFadeOutRamp(outF, (int)frameCount, declickFrames);
        return;
    }

    // 타임라인 클립 스팬 스냅샷 (논블로킹 복사)
    static std::vector<AudioClipPlaybackSpan> localSpans;
    static ma_uint64 localMaxTimelineFrames = 48000;
    {
        std::unique_lock<std::mutex> spanLock(g_AudioSpanMutex, std::try_to_lock);
        if (spanLock.owns_lock()) {
            localSpans = g_AudioPlaybackSpans;
            localMaxTimelineFrames = g_AudioTimelineEndFrames;
        }
    }

    ma_uint64 origTimelinePos = timeline_pos.load(std::memory_order_relaxed);
    ma_uint64 curTimelineFrame = origTimelinePos;
    bool loopOn = g_LoopEnabledAtomic.load(std::memory_order_acquire);
    ma_uint64 loopStartF = g_LoopStartFrameAtomic.load(std::memory_order_relaxed);
    ma_uint64 loopEndF = g_LoopEndFrameAtomic.load(std::memory_order_relaxed);
    if (!(loopOn && loopEndF > loopStartF)) {
        loopOn = false;
    }

    ma_uint64 maxTimelineFrames = std::max<ma_uint64>(1ULL, localMaxTimelineFrames);
    if (loopOn && loopEndF > maxTimelineFrames) maxTimelineFrames = loopEndF;

    if (!loopOn && curTimelineFrame >= maxTimelineFrames) {
        isMediaPlaying.store(false, std::memory_order_relaxed);
        ResetAllTrackMeters();
        ApplyFadeOutRamp(outF, (int)frameCount, declickFrames);
        return;
    }
    if (loopOn && curTimelineFrame >= loopEndF) {
        curTimelineFrame = loopStartF;
    }

    static std::vector<float> mixBuf(8192 * 2, 0.0f);
    if ((int)mixBuf.size() < (int)frameCount * 2) mixBuf.resize((size_t)frameCount * 2, 0.0f);

    float blkTrackPeakL[MAX_TRACK_METERS] = { 0 };
    float blkTrackPeakR[MAX_TRACK_METERS] = { 0 };

    ma_uint32 processed = 0;
    while (processed < frameCount) {
        if (loopOn && curTimelineFrame >= loopEndF) {
            curTimelineFrame = loopStartF;
        }
        if (!loopOn && curTimelineFrame >= maxTimelineFrames) {
            isMediaPlaying.store(false, std::memory_order_relaxed);
            ApplyFadeOutRamp(outF + (size_t)processed * 2, (int)(frameCount - processed), declickFrames);
            break;
        }

        ma_uint64 limitEnd = loopOn ? loopEndF : maxTimelineFrames;
        ma_uint64 remAvail = std::min<ma_uint64>((ma_uint64)(frameCount - processed), limitEnd - curTimelineFrame);
        int chunkFrames = (int)remAvail;
        if (chunkFrames <= 0) break;

        float* chunkOut = outF + (size_t)processed * 2;
        bool anyAudible = MixTimelineAudioChunk(curTimelineFrame, chunkFrames, devRate, localSpans,
            mixBuf.data(), blkTrackPeakL, blkTrackPeakR, declickFrames);

        if (anyAudible) {
            ProcessAudioChunk(mixBuf.data(), chunkOut, chunkFrames, 2, (float)devRate, false);

            // 재생 시작 / 탐색(Seek) / 루프 점프 / DSP·VST3 모니터 전환 시 4ms 디클릭 크로스페이드
            bool discontinuous = (!g_PlaybackDeclick.wasAudible)
                || (curTimelineFrame != g_PlaybackDeclick.expectedNextTimelineFrame)
                || (u_monitor_dsp_audio != g_PlaybackDeclick.prevMonitorDsp)
                || (u_monitor_vst_audio != g_PlaybackDeclick.prevMonitorVst);
            if (discontinuous) {
                int nFade = std::min(chunkFrames, declickFrames);
                float prevL = g_PlaybackDeclick.lastOutL;
                float prevR = g_PlaybackDeclick.lastOutR;
                for (int i = 0; i < nFade; ++i) {
                    float g = (float)(i + 1) / (float)nFade;
                    chunkOut[i * 2]     = prevL * (1.0f - g) + chunkOut[i * 2] * g;
                    chunkOut[i * 2 + 1] = prevR * (1.0f - g) + chunkOut[i * 2 + 1] * g;
                }
            }

            g_PlaybackDeclick.lastOutL = chunkOut[(chunkFrames - 1) * 2];
            g_PlaybackDeclick.lastOutR = chunkOut[(chunkFrames - 1) * 2 + 1];
            g_PlaybackDeclick.expectedNextTimelineFrame = curTimelineFrame + (ma_uint64)chunkFrames;
            g_PlaybackDeclick.wasAudible = true;
            g_PlaybackDeclick.prevMonitorDsp = u_monitor_dsp_audio;
            g_PlaybackDeclick.prevMonitorVst = u_monitor_vst_audio;
            g_PlaybackDeclick.fadeOutRemaining = 0;
        }
        else {
            ApplyFadeOutRamp(chunkOut, chunkFrames, declickFrames);
            ProcessAudioChunk(mixBuf.data(), nullptr, chunkFrames, 2, (float)devRate, false);
            g_PlaybackDeclick.expectedNextTimelineFrame = curTimelineFrame + (ma_uint64)chunkFrames;
        }

        curTimelineFrame += (ma_uint64)chunkFrames;
        if (loopOn && curTimelineFrame >= loopEndF) {
            curTimelineFrame = loopStartF;
        }
        processed += (ma_uint32)chunkFrames;
    }

    // 트랙별 L/R 스테레오 피크를 락프리 atomic으로 UI에 게시
    for (int t = 0; t < MAX_TRACK_METERS; ++t) {
        g_TrackMeters[t].peakL.store(blkTrackPeakL[t], std::memory_order_relaxed);
        g_TrackMeters[t].peakR.store(blkTrackPeakR[t], std::memory_order_relaxed);
    }

    // 콜백 도중 UI가 탐색(Seek)으로 timeline_pos를 바꿨다면 새 위치를 덮어쓰지 않음
    timeline_pos.compare_exchange_strong(origTimelinePos, curTimelineFrame, std::memory_order_relaxed);
}

inline void RealtimeAudioThread() {
    ma_device_config loopCfg = ma_device_config_init(ma_device_type_loopback);
    loopCfg.capture.format = ma_format_f32;
    loopCfg.capture.channels = 2;
    loopCfg.periodSizeInMilliseconds = 20;
    loopCfg.periods = 3;
    loopCfg.dataCallback = loopback_data_callback;

    ma_device_config playCfg = ma_device_config_init(ma_device_type_playback);
    playCfg.playback.format = ma_format_f32;
    playCfg.playback.channels = 2;
    playCfg.sampleRate = 0; // 장치 네이티브 샘플레이트 사용 (OS 재샘플링 노이즈 방지)
    playCfg.periodSizeInMilliseconds = 20;
    playCfg.periods = 3;
    playCfg.dataCallback = media_playback_callback;

    ma_device loopDev, playDev;
    bool loopOk = (ma_device_init(NULL, &loopCfg, &loopDev) == MA_SUCCESS);
    bool playOk = (ma_device_init(NULL, &playCfg, &playDev) == MA_SUCCESS);
    if (playOk) {
        int nativeRate = (playDev.sampleRate > 0) ? (int)playDev.sampleRate : 48000;
        audioSampleRate.store(nativeRate, std::memory_order_relaxed);
        ma_device_start(&playDev);
    }
    if (loopOk) ma_device_start(&loopDev);

    while (isAppRunning.load(std::memory_order_relaxed)) std::this_thread::sleep_for(std::chrono::milliseconds(10));

    if (playOk) ma_device_uninit(&playDev);
    if (loopOk) ma_device_uninit(&loopDev);
}

inline void BuildWaveformLodCache(ma_uint64 totalFrames) {
    g_WaveformLods.clear();
    g_WaveformTotalFrames = totalFrames;
    if (totalFrames == 0 || fullAudioPCM.empty() || audioChannels <= 0) return;

    // Level 0: 64 샘플 단위 Min/Max/RMS
    const int baseBlock = 64;
    size_t nBase = (size_t)((totalFrames + baseBlock - 1) / baseBlock);
    WaveformLodLevel lod64;
    lod64.blockSize = baseBlock;
    lod64.peaks.resize(nBase);

    const size_t ch = (size_t)audioChannels;
    const size_t pcmSize = fullAudioPCM.size();
    for (size_t b = 0; b < nBase; ++b) {
        ma_uint64 fStart = (ma_uint64)b * baseBlock;
        ma_uint64 fEnd = std::min<ma_uint64>(totalFrames, fStart + baseBlock);
        float min_v = 0.0f, max_v = 0.0f, sum_sq = 0.0f;
        bool first = true;
        ma_uint64 count = 0;
        for (ma_uint64 f = fStart; f < fEnd; ++f) {
            size_t idx = (size_t)f * ch;
            if (idx >= pcmSize) break;
            float L = fullAudioPCM[idx];
            float R = (ch > 1 && idx + 1 < pcmSize) ? fullAudioPCM[idx + 1] : L;
            float mono = (L + R) * 0.5f;
            if (first) { min_v = max_v = mono; first = false; }
            else {
                if (mono < min_v) min_v = mono;
                if (mono > max_v) max_v = mono;
            }
            sum_sq += mono * mono;
            ++count;
        }
        float rms = (count > 0) ? std::sqrt(sum_sq / (float)count) : 0.0f;
        lod64.peaks[b] = { min_v, max_v, rms };
    }
    g_WaveformLods.push_back(std::move(lod64));

    // 상위 LOD 단계 (512 = 8x64, 4096 = 8x512) 계층 집계
    const int higherBlocks[] = { 512, 4096 };
    for (int blk : higherBlocks) {
        const WaveformLodLevel& prev = g_WaveformLods.back();
        int ratio = std::max(1, blk / prev.blockSize);
        size_t nCur = (prev.peaks.size() + (size_t)ratio - 1) / (size_t)ratio;
        WaveformLodLevel cur;
        cur.blockSize = blk;
        cur.peaks.resize(nCur);
        for (size_t b = 0; b < nCur; ++b) {
            size_t p0 = b * (size_t)ratio;
            size_t p1 = std::min(prev.peaks.size(), p0 + (size_t)ratio);
            float min_v = prev.peaks[p0].minVal;
            float max_v = prev.peaks[p0].maxVal;
            float sumRmsSq = 0.0f;
            size_t cnt = 0;
            for (size_t p = p0; p < p1; ++p) {
                min_v = std::min(min_v, prev.peaks[p].minVal);
                max_v = std::max(max_v, prev.peaks[p].maxVal);
                float r = prev.peaks[p].rmsVal;
                sumRmsSq += r * r;
                ++cnt;
            }
            float rms = (cnt > 0) ? std::sqrt(sumRmsSq / (float)cnt) : 0.0f;
            cur.peaks[b] = { min_v, max_v, rms };
        }
        g_WaveformLods.push_back(std::move(cur));
    }
}

inline void UnloadMediaFile() {
    std::lock_guard<std::mutex> lock(audioMutex);
    isMediaPlaying.store(false, std::memory_order_relaxed);
    loadedAudioPath = ""; waveformUI.clear(); waveformPeaks.clear(); g_WaveformLods.clear(); g_WaveformTotalFrames = 0; fullAudioPCM.clear();
    timeline_pos.store(0, std::memory_order_relaxed);
    current_bass.store(0.0f, std::memory_order_relaxed);
    meter_in.store(0.0f, std::memory_order_relaxed);
    meter_out.store(0.0f, std::memory_order_relaxed);
    meter_gr.store(1.0f, std::memory_order_relaxed);
    lim_env = 0.0f;
    ResetCoreFilterState();
    g_PlaybackDeclick.reset();
    g_FftRing.clear();
    std::fill(eq_spectrum_db.begin(), eq_spectrum_db.end(), -60.0f);
    g_PlaylistClips.erase(std::remove_if(g_PlaylistClips.begin(), g_PlaylistClips.end(),
        [](const PlaylistClip& c) { return c.clipType == CLIP_AUDIO; }), g_PlaylistClips.end());
    SyncAudioPlaybackSpans();
}

// UTF-8(Drag&Drop) 및 Windows CP949/ANSI(GetOpenFileNameA) 경로 모두 지원하는 안전 Wide 경로 변환
inline std::wstring ResolveWindowsWidePath(const std::string& path, bool* outFileExists = nullptr) {
    if (outFileExists) *outFileExists = false;
    if (path.empty()) return L"";

    auto convertCp = [&](UINT cp, DWORD flags) -> std::wstring {
        int needed = MultiByteToWideChar(cp, flags, path.c_str(), -1, nullptr, 0);
        if (needed <= 1) return L"";
        std::wstring ws((size_t)(needed - 1), L'\0');
        if (MultiByteToWideChar(cp, flags, path.c_str(), -1, ws.data(), needed) <= 0) return L"";
        return ws;
    };

    std::wstring wUtf8 = convertCp(CP_UTF8, MB_ERR_INVALID_CHARS);
    if (!wUtf8.empty() && GetFileAttributesW(wUtf8.c_str()) != INVALID_FILE_ATTRIBUTES) {
        if (outFileExists) *outFileExists = true;
        return wUtf8;
    }
    std::wstring wAcp = convertCp(CP_ACP, 0);
    if (!wAcp.empty() && GetFileAttributesW(wAcp.c_str()) != INVALID_FILE_ATTRIBUTES) {
        if (outFileExists) *outFileExists = true;
        return wAcp;
    }
    return !wUtf8.empty() ? wUtf8 : wAcp;
}

// 1차 디코더: miniaudio 내장 디코더 (WAV / MP3 / FLAC, Wide 경로로 한글/유니코드 경로 완벽 대응)
inline bool DecodeAudioWithMiniaudioW(const std::wstring& wpath, int targetSampleRate,
    std::vector<float>& outPCM, int& outChannels, int& outSampleRate, std::string& outErr) {
    ma_decoder decoder;
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 2, (ma_uint32)targetSampleRate);
    ma_result initRes = ma_decoder_init_file_w(wpath.c_str(), &cfg, &decoder);
    if (initRes != MA_SUCCESS) {
        outErr = std::string("miniaudio init failed (") + ma_result_description(initRes) + ")";
        return false;
    }

    int ch = (decoder.outputChannels > 0) ? (int)decoder.outputChannels : 2;
    int sr = (decoder.outputSampleRate > 0) ? (int)decoder.outputSampleRate : targetSampleRate;

    ma_uint64 estFrames = 0;
    ma_decoder_get_length_in_pcm_frames(&decoder, &estFrames);
    outPCM.clear();
    if (estFrames > 0 && estFrames < 500000000ULL) {
        outPCM.reserve((size_t)estFrames * (size_t)ch);
    }

    constexpr ma_uint64 CHUNK_FRAMES = 65536;
    std::vector<float> readBuf((size_t)CHUNK_FRAMES * (size_t)ch);
    ma_uint64 totalFrames = 0;
    while (true) {
        ma_uint64 framesRead = 0;
        ma_result r = ma_decoder_read_pcm_frames(&decoder, readBuf.data(), CHUNK_FRAMES, &framesRead);
        if (framesRead > 0) {
            outPCM.insert(outPCM.end(), readBuf.begin(), readBuf.begin() + (size_t)framesRead * (size_t)ch);
            totalFrames += framesRead;
        }
        if (r != MA_SUCCESS || framesRead == 0) break;
    }
    ma_decoder_uninit(&decoder);

    if (totalFrames == 0) {
        outPCM.clear();
        outErr = "miniaudio decoded 0 PCM frames";
        return false;
    }
    outChannels = ch;
    outSampleRate = sr;
    return true;
}

// 2차 폴백 디코더: Windows 내장 Media Foundation (IMFSourceReader) — FLAC(24/32-bit)/M4A(AAC/ALAC)/OGG/MP3/WAV 네이티브 지원
inline bool DecodeAudioWithMediaFoundationW(const std::wstring& wpath, int targetSampleRate,
    std::vector<float>& outPCM, int& outChannels, int& outSampleRate, std::string& outErr) {
    outPCM.clear();
    HRESULT hrCom = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    bool didComInit = (hrCom == S_OK || hrCom == S_FALSE);

    HRESULT hrMf = MFStartup(MF_VERSION, MFSTARTUP_LITE);
    if (FAILED(hrMf)) {
        char buf[96];
        snprintf(buf, sizeof(buf), "MFStartup failed (0x%08lX)", (unsigned long)hrMf);
        outErr = buf;
        if (didComInit) CoUninitialize();
        return false;
    }

    IMFSourceReader* reader = nullptr;
    IMFMediaType* partialType = nullptr;
    IMFMediaType* actualType = nullptr;
    bool ok = false;

    auto cleanup = [&]() {
        if (actualType) { actualType->Release(); actualType = nullptr; }
        if (partialType) { partialType->Release(); partialType = nullptr; }
        if (reader) { reader->Release(); reader = nullptr; }
        MFShutdown();
        if (didComInit) CoUninitialize();
    };

    HRESULT hr = MFCreateSourceReaderFromURL(wpath.c_str(), nullptr, &reader);
    if (FAILED(hr) || !reader) {
        char buf[128];
        snprintf(buf, sizeof(buf), "MFCreateSourceReaderFromURL failed (0x%08lX)", (unsigned long)hr);
        outErr = buf;
        cleanup();
        return false;
    }

    reader->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
    hr = reader->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
    if (FAILED(hr)) {
        char buf[128];
        snprintf(buf, sizeof(buf), "MF no audio stream found (0x%08lX)", (unsigned long)hr);
        outErr = buf;
        cleanup();
        return false;
    }

    // 32-bit IEEE Float 출력 포맷 요청 (가능하면 스테레오, 거절 시 기본 채널/SR 허용 후 리샘플링)
    hr = MFCreateMediaType(&partialType);
    if (SUCCEEDED(hr) && partialType) {
        partialType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        partialType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
        hr = reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, partialType);
        if (FAILED(hr)) {
            partialType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
            hr = reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, partialType);
        }
    }
    if (FAILED(hr)) {
        char buf[128];
        snprintf(buf, sizeof(buf), "MF SetCurrentMediaType failed (0x%08lX)", (unsigned long)hr);
        outErr = buf;
        cleanup();
        return false;
    }

    hr = reader->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, &actualType);
    if (FAILED(hr) || !actualType) {
        char buf[128];
        snprintf(buf, sizeof(buf), "MF GetCurrentMediaType failed (0x%08lX)", (unsigned long)hr);
        outErr = buf;
        cleanup();
        return false;
    }

    GUID subType = GUID_NULL;
    actualType->GetGUID(MF_MT_SUBTYPE, &subType);
    UINT32 srcCh = 2, srcSr = (UINT32)targetSampleRate, srcBits = 32;
    actualType->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &srcCh);
    actualType->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &srcSr);
    actualType->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &srcBits);
    if (srcCh == 0) srcCh = 2;
    if (srcSr == 0) srcSr = (UINT32)targetSampleRate;
    bool isFloatFmt = (subType == MFAudioFormat_Float);

    std::vector<float> stereoNative;
    stereoNative.reserve((size_t)srcSr * 2 * 60);

    while (true) {
        DWORD streamFlags = 0;
        IMFSample* sample = nullptr;
        hr = reader->ReadSample((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &streamFlags, nullptr, &sample);
        if (FAILED(hr)) {
            if (sample) sample->Release();
            break;
        }
        if (streamFlags & MF_SOURCE_READERF_ENDOFSTREAM) {
            if (sample) sample->Release();
            break;
        }
        if (sample) {
            IMFMediaBuffer* mediaBuf = nullptr;
            if (SUCCEEDED(sample->ConvertToContiguousBuffer(&mediaBuf)) && mediaBuf) {
                BYTE* pData = nullptr;
                DWORD cbCurrent = 0;
                if (SUCCEEDED(mediaBuf->Lock(&pData, nullptr, &cbCurrent)) && pData && cbCurrent > 0) {
                    size_t bytesPerSample = std::max<size_t>(1, srcBits / 8);
                    size_t frameBytes = bytesPerSample * (size_t)srcCh;
                    size_t nFrames = (frameBytes > 0) ? ((size_t)cbCurrent / frameBytes) : 0;
                    size_t oldSz = stereoNative.size();
                    stereoNative.resize(oldSz + nFrames * 2);

                    for (size_t f = 0; f < nFrames; ++f) {
                        auto readSampleCh = [&](UINT32 cIdx) -> float {
                            const BYTE* ptr = pData + f * frameBytes + (size_t)cIdx * bytesPerSample;
                            if (isFloatFmt && srcBits == 32) {
                                float v = 0.0f;
                                std::memcpy(&v, ptr, sizeof(float));
                                return std::isfinite(v) ? v : 0.0f;
                            }
                            else if (srcBits == 16) {
                                int16_t s16 = 0;
                                std::memcpy(&s16, ptr, sizeof(int16_t));
                                return (float)s16 / 32768.0f;
                            }
                            else if (srcBits == 24) {
                                int32_t s24 = ((int32_t)ptr[0]) | ((int32_t)ptr[1] << 8) | ((int32_t)(int8_t)ptr[2] << 16);
                                return (float)s24 / 8388608.0f;
                            }
                            else if (srcBits == 32) {
                                int32_t s32 = 0;
                                std::memcpy(&s32, ptr, sizeof(int32_t));
                                return (float)((double)s32 / 2147483648.0);
                            }
                            return ((float)ptr[0] - 128.0f) / 128.0f;
                        };
                        float L = readSampleCh(0);
                        float R = (srcCh > 1) ? readSampleCh(1) : L;
                        stereoNative[oldSz + f * 2 + 0] = L;
                        stereoNative[oldSz + f * 2 + 1] = R;
                    }
                    mediaBuf->Unlock();
                }
                mediaBuf->Release();
            }
            sample->Release();
        }
    }

    size_t nativeFrames = stereoNative.size() / 2;
    if (nativeFrames == 0) {
        outErr = "Media Foundation decoded 0 PCM frames";
        cleanup();
        return false;
    }

    // 장치 샘플레이트와 다르면 miniaudio 고품질 리샘플러(ma_resampler)로 targetSampleRate 변환
    if ((int)srcSr == targetSampleRate) {
        outPCM.swap(stereoNative);
    }
    else {
        ma_resampler resampler;
        ma_resampler_config rcfg = ma_resampler_config_init(ma_format_f32, 2, srcSr, (ma_uint32)targetSampleRate, ma_resample_algorithm_linear);
        if (ma_resampler_init(&rcfg, nullptr, &resampler) == MA_SUCCESS) {
            ma_uint64 estOut = 0;
            ma_resampler_get_expected_output_frame_count(&resampler, (ma_uint64)nativeFrames, &estOut);
            outPCM.resize((size_t)(estOut + 256) * 2, 0.0f);
            ma_uint64 inCount = (ma_uint64)nativeFrames;
            ma_uint64 outCount = (ma_uint64)(outPCM.size() / 2);
            if (ma_resampler_process_pcm_frames(&resampler, stereoNative.data(), &inCount, outPCM.data(), &outCount) == MA_SUCCESS && outCount > 0) {
                outPCM.resize((size_t)outCount * 2);
            }
            else {
                outPCM.swap(stereoNative);
                targetSampleRate = (int)srcSr;
            }
            ma_resampler_uninit(&resampler, nullptr);
        }
        else {
            outPCM.swap(stereoNative);
            targetSampleRate = (int)srcSr;
        }
    }

    outChannels = 2;
    outSampleRate = targetSampleRate;
    ok = !outPCM.empty();
    cleanup();
    return ok;
}

// 3차 폴백 디코더: FFmpeg 파이프 디코딩 (OGG Vorbis/Opus, 특수 FLAC/M4A 등 전 코덱 완벽 폴백)
inline bool DecodeAudioWithFFmpegW(const std::wstring& wpath, int targetSampleRate,
    std::vector<float>& outPCM, int& outChannels, int& outSampleRate, std::string& outErr) {
    outPCM.clear();
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE hStdoutRead = NULL, hStdoutWrite = NULL;
    HANDLE hStderrRead = NULL, hStderrWrite = NULL;
    if (!CreatePipe(&hStdoutRead, &hStdoutWrite, &sa, 0) || !CreatePipe(&hStderrRead, &hStderrWrite, &sa, 0)) {
        if (hStdoutRead) CloseHandle(hStdoutRead);
        if (hStdoutWrite) CloseHandle(hStdoutWrite);
        if (hStderrRead) CloseHandle(hStderrRead);
        if (hStderrWrite) CloseHandle(hStderrWrite);
        outErr = "FFmpeg pipe creation failed";
        return false;
    }
    SetHandleInformation(hStdoutRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(hStderrRead, HANDLE_FLAG_INHERIT, 0);

    std::wstring cmd = L"ffmpeg.exe -hide_banner -v error -i \"" + wpath
        + L"\" -vn -f f32le -ac 2 -ar " + std::to_wstring(targetSampleRate) + L" pipe:1";

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hStdoutWrite;
    si.hStdError = hStderrWrite;
    si.hStdInput = NULL;

    PROCESS_INFORMATION pi = {};
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');

    BOOL created = CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(hStdoutWrite);
    CloseHandle(hStderrWrite);

    if (!created) {
        CloseHandle(hStdoutRead);
        CloseHandle(hStderrRead);
        outErr = "ffmpeg.exe not found in PATH";
        return false;
    }

    std::string stderrText;
    std::thread errReader([&]() {
        char ebuf[1024];
        DWORD eRead = 0;
        while (ReadFile(hStderrRead, ebuf, sizeof(ebuf), &eRead, nullptr) && eRead > 0) {
            if (stderrText.size() < 512) stderrText.append(ebuf, eRead);
        }
        });

    std::vector<uint8_t> rawBytes;
    rawBytes.reserve(1024 * 1024);
    uint8_t chunk[65536];
    DWORD bytesRead = 0;
    while (ReadFile(hStdoutRead, chunk, sizeof(chunk), &bytesRead, nullptr) && bytesRead > 0) {
        rawBytes.insert(rawBytes.end(), chunk, chunk + bytesRead);
    }

    WaitForSingleObject(pi.hProcess, 15000);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    if (errReader.joinable()) errReader.join();

    CloseHandle(hStdoutRead);
    CloseHandle(hStderrRead);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    size_t totalFrames = rawBytes.size() / (sizeof(float) * 2);
    if (exitCode != 0 || totalFrames == 0) {
        outErr = stderrText.empty() ? "FFmpeg decoded 0 PCM frames" : ("FFmpeg: " + stderrText);
        return false;
    }

    outPCM.resize(totalFrames * 2);
    std::memcpy(outPCM.data(), rawBytes.data(), totalFrames * 2 * sizeof(float));
    outChannels = 2;
    outSampleRate = targetSampleRate;
    return true;
}

inline void BuildWaveformLodsForAsset(AudioAssetBuffer& asset) {
    asset.lods.clear();
    asset.peaks.clear();
    if (asset.totalFrames == 0 || asset.pcm.empty() || asset.channels <= 0) return;

    const size_t ch = (size_t)asset.channels;
    const size_t pcmSize = asset.pcm.size();

    // Level 0: 64-샘플 블록
    const int kBaseBlk = 64;
    size_t nBase = (size_t)((asset.totalFrames + kBaseBlk - 1) / kBaseBlk);
    WaveformLodLevel lvl0;
    lvl0.blockSize = kBaseBlk;
    lvl0.peaks.resize(nBase);
    for (size_t b = 0; b < nBase; ++b) {
        ma_uint64 f0 = (ma_uint64)b * (ma_uint64)kBaseBlk;
        ma_uint64 f1 = std::min<ma_uint64>(asset.totalFrames, f0 + (ma_uint64)kBaseBlk);
        float min_v = 1.0f, max_v = -1.0f, sum_sq = 0.0f;
        ma_uint64 cnt = 0;
        for (ma_uint64 f = f0; f < f1; ++f) {
            size_t idx = (size_t)f * ch;
            if (idx >= pcmSize) break;
            float L = asset.pcm[idx];
            float R = (ch > 1 && idx + 1 < pcmSize) ? asset.pcm[idx + 1] : L;
            float m = (L + R) * 0.5f;
            if (m < min_v) min_v = m;
            if (m > max_v) max_v = m;
            sum_sq += m * m;
            ++cnt;
        }
        if (cnt == 0) { min_v = 0.0f; max_v = 0.0f; }
        float rms = (cnt > 0) ? std::sqrt(sum_sq / (float)cnt) : 0.0f;
        lvl0.peaks[b] = { min_v, max_v, rms };
    }
    asset.lods.push_back(std::move(lvl0));

    // 상위 LOD (512, 4096)
    const int nextBlocks[2] = { 512, 4096 };
    for (int blk : nextBlocks) {
        const auto& prev = asset.lods.back();
        int ratio = std::max(1, blk / prev.blockSize);
        size_t nCur = (prev.peaks.size() + (size_t)ratio - 1) / (size_t)ratio;
        WaveformLodLevel cur;
        cur.blockSize = blk;
        cur.peaks.resize(nCur);
        for (size_t b = 0; b < nCur; ++b) {
            size_t p0 = b * (size_t)ratio;
            size_t p1 = std::min(prev.peaks.size(), p0 + (size_t)ratio);
            float min_v = prev.peaks[p0].minVal;
            float max_v = prev.peaks[p0].maxVal;
            float sumRmsSq = 0.0f;
            size_t cnt = 0;
            for (size_t p = p0; p < p1; ++p) {
                if (prev.peaks[p].minVal < min_v) min_v = prev.peaks[p].minVal;
                if (prev.peaks[p].maxVal > max_v) max_v = prev.peaks[p].maxVal;
                float r = prev.peaks[p].rmsVal;
                sumRmsSq += r * r;
                ++cnt;
            }
            cur.peaks[b] = { min_v, max_v, (cnt > 0) ? std::sqrt(sumRmsSq / (float)cnt) : 0.0f };
        }
        asset.lods.push_back(std::move(cur));
    }

    // 8192 폴백 피크
    const int numBuckets = 8192;
    asset.peaks.assign(numBuckets, { 0.0f, 0.0f, 0.0f });
    for (int i = 0; i < numBuckets; ++i) {
        ma_uint64 f0 = (ma_uint64)i * asset.totalFrames / numBuckets;
        ma_uint64 f1 = std::min<ma_uint64>(asset.totalFrames, ((ma_uint64)(i + 1) * asset.totalFrames) / numBuckets);
        if (f1 <= f0) f1 = std::min<ma_uint64>(asset.totalFrames, f0 + 1);
        float min_v = 0.0f, max_v = 0.0f, sum_sq = 0.0f;
        ma_uint64 cnt = 0;
        for (ma_uint64 f = f0; f < f1; ++f) {
            size_t idx = (size_t)f * ch;
            if (idx < pcmSize) {
                float L = asset.pcm[idx];
                float R = (ch > 1 && idx + 1 < pcmSize) ? asset.pcm[idx + 1] : L;
                float m = (L + R) * 0.5f;
                if (m < min_v) min_v = m;
                if (m > max_v) max_v = m;
                sum_sq += m * m;
                ++cnt;
            }
        }
        asset.peaks[i] = { min_v, max_v, (cnt > 0) ? std::sqrt(sum_sq / (float)cnt) : 0.0f };
    }
}

inline std::shared_ptr<AudioAssetBuffer> LoadOrGetAudioAsset(const std::string& path, bool showError) {
    if (path.empty()) return nullptr;
    if (auto cached = GetCachedAudioAsset(path)) return cached;

    int targetSampleRate = audioSampleRate.load(std::memory_order_relaxed);
    if (targetSampleRate <= 0) { targetSampleRate = 48000; audioSampleRate.store(48000, std::memory_order_relaxed); }

    bool fileExists = false;
    std::wstring wpath = ResolveWindowsWidePath(path, &fileExists);
    if (wpath.empty() || !fileExists) {
        if (showError) {
            g_ErrorMessage = std::string(Tr("오디오 파일을 찾을 수 없습니다:\n", "Audio file not found:\n")) + path;
            g_ShowError = true;
        }
        return nullptr;
    }

    std::vector<float> decodedPCM;
    int decodedCh = 2;
    int decodedSr = targetSampleRate;
    std::string errMa, errMf, errFf;

    bool ok = DecodeAudioWithMiniaudioW(wpath, targetSampleRate, decodedPCM, decodedCh, decodedSr, errMa);
    if (!ok) ok = DecodeAudioWithMediaFoundationW(wpath, targetSampleRate, decodedPCM, decodedCh, decodedSr, errMf);
    if (!ok) ok = DecodeAudioWithFFmpegW(wpath, targetSampleRate, decodedPCM, decodedCh, decodedSr, errFf);

    if (!ok || decodedPCM.empty()) {
        if (showError) {
            std::ostringstream oss;
            oss << Tr("오디오 파일을 디코딩할 수 없습니다 (손상된 파일이거나 미지원 코덱):\n",
                      "Failed to decode audio file (corrupted file or unsupported codec):\n")
                << path << "\n\n"
                << "1) miniaudio: " << errMa << "\n"
                << "2) Media Foundation: " << errMf << "\n"
                << "3) FFmpeg Fallback: " << errFf;
            g_ErrorMessage = oss.str();
            g_ShowError = true;
        }
        return nullptr;
    }

    auto asset = std::make_shared<AudioAssetBuffer>();
    asset->path = path;
    asset->channels = std::max(1, decodedCh);
    asset->sampleRate = std::max(1, decodedSr);
    asset->pcm.swap(decodedPCM);
    asset->totalFrames = (ma_uint64)(asset->pcm.size() / (size_t)asset->channels);
    asset->durationSec = (double)asset->totalFrames / (double)asset->sampleRate;
    BuildWaveformLodsForAsset(*asset);

    {
        std::lock_guard<std::mutex> lk(g_AudioAssetCacheMutex);
        g_AudioAssetCache[path] = asset;
    }
    return asset;
}

// Part A-1: 기존 오디오 클립을 삭제하지 않고 경로별 캐시 + 새 타임라인 클립으로 비파괴 추가
inline void LoadMediaFile(std::string path, int preferredTrack = -1) {
    if (path.empty()) return;
    auto asset = LoadOrGetAudioAsset(path, true);
    if (!asset || asset->totalFrames == 0) return;

    {
        std::lock_guard<std::mutex> lock(audioMutex);
        loadedAudioPath = path;
        audioChannels = asset->channels;
        decodedAudioSampleRate = asset->sampleRate;
        g_PlaybackDeclick.reset();
    }

    SyncMediaClipToTimeline(CLIP_AUDIO, GetShortFileName(path), path, (float)asset->durationSec, preferredTrack);
    currentMode = MODE_MEDIA;
}

inline void SerializeFormLayerBlockWithPrefix(std::ostringstream& f, const FormLayer& L, const std::string& p) {
    f << p << "Id = " << L.layerId << "\n";
    f << p << "Type = " << L.layerType << "\n";
    f << p << "ParentId = " << L.parentLayerId << "\n";
    f << p << "Name = " << EscapeSingleLineText(L.name) << "\n";
    f << p << "Visible = " << (L.visible ? 1 : 0) << "\n";
    f << p << "Blend = " << L.blendMode << "\n";
    f << p << "AncX = " << L.anchorX << "\n";
    f << p << "AncY = " << L.anchorY << "\n";
    f << p << "AncZ = " << L.anchorZ << "\n";
    f << p << "PosX = " << L.layerPosX << "\n";
    f << p << "PosY = " << L.layerPosY << "\n";
    f << p << "PosZ = " << L.layerPosZ << "\n";
    f << p << "RotX = " << L.layerRotX << "\n";
    f << p << "RotY = " << L.layerRotY << "\n";
    f << p << "RotZ = " << L.layerRotZ << "\n";
    f << p << "Scale = " << L.layerScale << "\n";
    f << p << "ScX = " << L.layerScaleX << "\n";
    f << p << "ScY = " << L.layerScaleY << "\n";
    f << p << "ScZ = " << L.layerScaleZ << "\n";
    f << p << "Opac = " << L.layerOpacity << "\n";
    f << p << "GlowW = " << L.glowWeight << "\n";
    f << p << "Is3D = " << (L.is3DLayer ? 1 : 0) << "\n";
    f << p << "SolW = " << L.solidWidth << "\n";
    f << p << "SolH = " << L.solidHeight << "\n";
    f << p << "SolR = " << L.solidColor[0] << "\n";
    f << p << "SolG = " << L.solidColor[1] << "\n";
    f << p << "SolB = " << L.solidColor[2] << "\n";
    f << p << "SolA = " << L.solidColor[3] << "\n";
    f << p << "SolGrad = " << (L.solidGradEnabled ? 1 : 0) << "\n";
    f << p << "SolR2 = " << L.solidColor2[0] << "\n";
    f << p << "SolG2 = " << L.solidColor2[1] << "\n";
    f << p << "SolB2 = " << L.solidColor2[2] << "\n";
    f << p << "SolA2 = " << L.solidColor2[3] << "\n";
    f << p << "AdjBr = " << L.adjBrightness << "\n";
    f << p << "AdjCt = " << L.adjContrast << "\n";
    f << p << "AdjHu = " << L.adjHueShift << "\n";
    f << p << "AdjSa = " << L.adjSaturation << "\n";
    f << p << "AdjEx = " << L.adjExposure << "\n";
    f << p << "AdjGl = " << L.adjGlowBoost << "\n";
    f << p << "MaskEn = " << (L.maskEnabled ? 1 : 0) << "\n";
    f << p << "MaskSh = " << L.maskShape << "\n";
    f << p << "MaskMd = " << L.maskMode << "\n";
    f << p << "MaskFea = " << L.maskFeather << "\n";
    f << p << "MaskExp = " << L.maskExpansion << "\n";
    f << p << "MaskOp = " << L.maskOpacity << "\n";
    f << p << "MaskPX = " << L.maskPosX << "\n";
    f << p << "MaskPY = " << L.maskPosY << "\n";
    f << p << "MaskSX = " << L.maskScaleX << "\n";
    f << p << "MaskSY = " << L.maskScaleY << "\n";
    f << p << "MaskRot = " << L.maskRotation << "\n";
    f << p << "MaskBez = " << (L.maskSmoothBezier ? 1 : 0) << "\n";
    f << p << "MaskPts = " << SerializeMaskPointsStr(L.maskPoints) << "\n";
    f << p << "MatteMd = " << L.trackMatteMode << "\n";
    f << p << "MatteSrc = " << L.trackMatteSourceLayerId << "\n";
    f << p << "MatteHide = " << (L.trackMatteHideSource ? 1 : 0) << "\n";
    f << p << "PreCompId = " << L.precompSourceCompId << "\n";
    f << p << "LMPreCompId = " << L.lmapSlots[0].precompId << "\n";
    // Part A: LAYER_MEDIA
    f << p << "MedPath = " << EscapeSingleLineText(L.mediaPath) << "\n";
    f << p << "MedVid = " << (L.mediaIsVideo ? 1 : 0) << "\n";
    f << p << "MedFit = " << L.mediaFitMode << "\n";
    f << p << "MedUvMinX = " << L.mediaUvMin[0] << "\n";
    f << p << "MedUvMinY = " << L.mediaUvMin[1] << "\n";
    f << p << "MedUvMaxX = " << L.mediaUvMax[0] << "\n";
    f << p << "MedUvMaxY = " << L.mediaUvMax[1] << "\n";
    f << p << "MedOff = " << L.mediaTimeOffset << "\n";
    f << p << "MedLoop = " << (L.mediaLoop ? 1 : 0) << "\n";
    f << p << "MedSpd = " << L.mediaPlaybackSpeed << "\n";
    f << p << "MedRev = " << (L.mediaReverse ? 1 : 0) << "\n";
    f << p << "MedOrigDur = " << L.mediaOrigDurationSec << "\n";
    f << p << "TlBound = " << (L.hasTimelineClipBound ? 1 : 0) << "\n";
    f << p << "FXCount = " << L.effects.size() << "\n";
    for (size_t fi = 0; fi < L.effects.size(); ++fi) {
        const LayerEffect& fx = L.effects[fi];
        f << p << "FX_" << fi << " = "
          << fx.effectId << " " << fx.type << " " << (fx.enabled ? 1 : 0) << " "
          << fx.ccExposure << " " << fx.ccBrightness << " " << fx.ccContrast << " " << fx.ccSaturation << " "
          << fx.ccHueShift << " " << fx.ccTemperature << " " << fx.ccTint << " "
          << fx.ccBlackPoint << " " << fx.ccWhitePoint << " " << fx.ccGamma << " "
          << fx.blurRadius << " " << fx.blurEdgeMode << " "
          << fx.dirBlurMode << " " << fx.dirBlurAmount << " " << fx.dirBlurAngle << " "
          << fx.dirBlurCenterX << " " << fx.dirBlurCenterY << " " << fx.dirBlurSamples << " "
          << fx.glowThreshold << " " << fx.glowRadius << " " << fx.glowIntensity << " " << fx.glowBlendMode << " "
          << fx.glowTint[0] << " " << fx.glowTint[1] << " " << fx.glowTint[2] << " "
          << fx.chromaAmount << " " << fx.chromaMode << " " << fx.chromaAngle << " "
          << fx.turbAmount << " " << fx.turbSize << " " << fx.turbEvolution << " "
          << fx.glitchAmount << " " << fx.glitchScanlines << " "
          << fx.dmapSourceMode << " " << fx.dmapPrecompId << " " << fx.dmapChannelMode << " "
          << fx.dmapMaxH << " " << fx.dmapMaxV << "\n";
        if (fx.type == FX_GLOW) {
            f << p << "FXOG_" << fi << " = "
              << fx.glowOpticalMode << " " << fx.glowShadowOpacity << " "
              << fx.glowWhiteHotMix << " " << fx.glowChromaShift << "\n";
        }
    }

    f << p << "FormType = " << L.baseFormType << "\n";
    f << p << "Px = " << L.formParticlesX << "\n";
    f << p << "Py = " << L.formParticlesY << "\n";
    f << p << "Pz = " << L.formParticlesZ << "\n";
    f << p << "Sx = " << L.formSizeX << "\n";
    f << p << "Sy = " << L.formSizeY << "\n";
    f << p << "Sz = " << L.formSizeZ << "\n";
    f << p << "SphRad = " << L.formSphereRadius << "\n";
    f << p << "SphHol = " << L.formSphereHollow << "\n";
    f << p << "StrDen = " << L.formStringsDensity << "\n";
    f << p << "StrAx = " << L.formStringsAxis << "\n";
    f << p << "StrTapSz = " << L.stringTaperSize << "\n";
    f << p << "StrTapOp = " << L.stringTaperOpacity << "\n";
    f << p << "StrTapCrv = " << L.stringTaperCurve << "\n";
    f << p << "ObjPath = " << EscapeSingleLineText(L.objFilePath) << "\n";
    f << p << "ObjScale = " << L.objScale << "\n";
    f << p << "ObjMode = " << L.objSampleMode << "\n";
    f << p << "ObjSurfCnt = " << L.objSurfaceCount << "\n";
    f << p << "ObjSeqEn = " << (L.objSequenceEnabled ? 1 : 0) << "\n";
    f << p << "ObjSeqFps = " << L.objSequenceFps << "\n";
    f << p << "ObjSeqLoop = " << (L.objSequenceLoop ? 1 : 0) << "\n";
    f << p << "ObjSolidEn = " << (L.objSolidBaseEnabled ? 1 : 0) << "\n";
    f << p << "ObjSolidThr = " << L.objSolidDissolveThresh << "\n";

    f << p << "PtSize = " << L.ptSize << "\n";
    f << p << "CoreR = " << L.coreRatio << "\n";
    f << p << "PtType = " << L.particleType << "\n";
    f << p << "PtFea = " << L.particleFeather << "\n";
    f << p << "PtSzRnd = " << L.particleSizeRandom << "\n";
    f << p << "PtOpRnd = " << L.particleOpacityRandom << "\n";
    f << p << "PtRot = " << L.particleRotation << "\n";
    f << p << "PtRotRnd = " << L.particleRotRandom << "\n";
    f << p << "PtRot3X = " << L.ptRotX << "\n";
    f << p << "PtRot3Y = " << L.ptRotY << "\n";
    f << p << "PtRot3Z = " << L.ptRotZ << "\n";
    f << p << "PtRot3RX = " << L.ptRotRandomX << "\n";
    f << p << "PtRot3RY = " << L.ptRotRandomY << "\n";
    f << p << "PtRot3RZ = " << L.ptRotRandomZ << "\n";
    f << p << "PtRot3SX = " << L.ptRotSpeedX << "\n";
    f << p << "PtRot3SY = " << L.ptRotSpeedY << "\n";
    f << p << "PtRot3SZ = " << L.ptRotSpeedZ << "\n";
    f << p << "PolyCam = " << (L.polygonOrientToCamera ? 1 : 0) << "\n";
    f << p << "PolyDbl = " << (L.polygonDoubleSidedLighting ? 1 : 0) << "\n";
    f << p << "SpritePath = " << EscapeSingleLineText(L.spriteFilePath) << "\n";
    f << p << "SprCols = " << L.spriteGridCols << "\n";
    f << p << "SprRows = " << L.spriteGridRows << "\n";
    f << p << "SprFps = " << L.spriteAnimFps << "\n";
    f << p << "SprTimeMd = " << L.spriteTimeMode << "\n";
    f << p << "SprVid = " << (L.spriteIsVideo ? 1 : 0) << "\n";

    f << p << "QmSzX = " << SerializeQuickMapCurveStr(L.quickMap.sizeCurves[0]) << "\n";
    f << p << "QmSzY = " << SerializeQuickMapCurveStr(L.quickMap.sizeCurves[1]) << "\n";
    f << p << "QmSzZ = " << SerializeQuickMapCurveStr(L.quickMap.sizeCurves[2]) << "\n";
    f << p << "QmOpX = " << SerializeQuickMapCurveStr(L.quickMap.opacityCurves[0]) << "\n";
    f << p << "QmOpY = " << SerializeQuickMapCurveStr(L.quickMap.opacityCurves[1]) << "\n";
    f << p << "QmOpZ = " << SerializeQuickMapCurveStr(L.quickMap.opacityCurves[2]) << "\n";
    f << p << "QmColAx = " << L.quickMap.colorAxis << "\n";
    f << p << "QmColStr = " << L.quickMap.colorStrength << "\n";
    f << p << "QmColStops = " << SerializeQuickMapColorStopsStr(L.quickMap.colorStops) << "\n";

    f << p << "LmSrc = " << L.lmapSourceMode << "\n";
    f << p << "LmAx = " << L.lmapSlots[0].axis << "\n";
    f << p << "LmPath = " << EscapeSingleLineText(L.lmapSlots[0].customPath) << "\n";
    f << p << "LmColEn = " << (L.lmapColorEn ? 1 : 0) << "\n";
    f << p << "LmColStr = " << L.lmapColorStrength << "\n";
    f << p << "LmColSl = " << L.lmapColorSlotIdx << "\n";
    f << p << "LmOpEn = " << (L.lmapOpacityEn ? 1 : 0) << "\n";
    f << p << "LmOpStr = " << L.lmapOpacityStrength << "\n";
    f << p << "LmOpInv = " << (L.lmapOpacityInvert ? 1 : 0) << "\n";
    f << p << "LmOpSl = " << L.lmapOpacitySlotIdx << "\n";
    f << p << "LmSzEn = " << (L.lmapSizeEn ? 1 : 0) << "\n";
    f << p << "LmSzStr = " << L.lmapSizeStrength << "\n";
    f << p << "LmSzSl = " << L.lmapSizeSlotIdx << "\n";
    f << p << "LmDpEn = " << (L.lmapDispEn ? 1 : 0) << "\n";
    f << p << "LmDpBip = " << (L.lmapDispBipolar ? 1 : 0) << "\n";
    f << p << "LmDpX = " << L.lmapDispX << "\n";
    f << p << "LmDpY = " << L.lmapDispY << "\n";
    f << p << "LmDpZ = " << L.lmapDispZ << "\n";
    f << p << "LmDpSl = " << L.lmapDispSlotIdx << "\n";
    f << p << "LmFrEn = " << (L.lmapFractalEn ? 1 : 0) << "\n";
    f << p << "LmFrStr = " << L.lmapFractalStrength << "\n";
    f << p << "LmFrSl = " << L.lmapFractalSlotIdx << "\n";
    f << p << "LmDispSl = " << L.lmapDisperseSlotIdx << "\n";
    f << p << "LmRotEn = " << (L.lmapRotEn ? 1 : 0) << "\n";
    f << p << "LmRotStr = " << L.lmapRotStrength << "\n";
    f << p << "LmRotSl = " << L.lmapRotSlotIdx << "\n";
    f << p << "LmTwEn = " << (L.lmapTwistEn ? 1 : 0) << "\n";
    f << p << "LmTwStr = " << L.lmapTwistStrength << "\n";
    f << p << "LmTwSl = " << L.lmapTwistSlotIdx << "\n";
    f << p << "LmAudEn = " << (L.lmapAudioEn ? 1 : 0) << "\n";
    f << p << "LmAudStr = " << L.lmapAudioStrength << "\n";
    f << p << "LmAudSl = " << L.lmapAudioSlotIdx << "\n";
    f << p << "LmTimeMode = " << L.lmapSlots[0].timeMode << "\n";
    f << p << "LmFreezeT = " << L.lmapSlots[0].freezeTime << "\n";
    f << p << "LmInv = " << (L.lmapSlots[0].invertLuma ? 1 : 0) << "\n";
    f << p << "LmUvSc = " << L.lmapSlots[0].uvScale << "\n";
    f << p << "LmUvOx = " << L.lmapSlots[0].uvOffsetX << "\n";
    f << p << "LmUvOy = " << L.lmapSlots[0].uvOffsetY << "\n";
    for (int s = 0; s < MAX_LMAP_SLOTS; ++s) {
        const LayerMapSlot& sl = L.lmapSlots[s];
        f << p << "LmS" << s << "_Src = " << sl.sourceMode << "\n";
        f << p << "LmS" << s << "_MedId = " << sl.mediaLayerId << "\n";
        f << p << "LmS" << s << "_PcId = " << sl.precompId << "\n";
        f << p << "LmS" << s << "_Path = " << EscapeSingleLineText(sl.customPath) << "\n";
        f << p << "LmS" << s << "_Ax = " << sl.axis << "\n";
        f << p << "LmS" << s << "_Inv = " << (sl.invertLuma ? 1 : 0) << "\n";
        f << p << "LmS" << s << "_UvSc = " << sl.uvScale << "\n";
        f << p << "LmS" << s << "_UvOx = " << sl.uvOffsetX << "\n";
        f << p << "LmS" << s << "_UvOy = " << sl.uvOffsetY << "\n";
        f << p << "LmS" << s << "_Tm = " << sl.timeMode << "\n";
        f << p << "LmS" << s << "_Frz = " << sl.freezeTime << "\n";
    }

    f << p << "Txt = " << EscapeSingleLineText(L.textContent) << "\n";
    f << p << "TxtFont = " << EscapeSingleLineText(L.textFontName) << "\n";
    f << p << "TxtBold = " << (L.textBold ? 1 : 0) << "\n";
    f << p << "TxtSz = " << L.textFontSize << "\n";
    f << p << "TxtLet = " << L.textLetterSpacing << "\n";
    f << p << "TxtLine = " << L.textLineSpacing << "\n";
    f << p << "TxtAln = " << L.textAlign << "\n";

    f << p << "GenMode = " << L.formGenerationMode << "\n";
    f << p << "FracType = " << L.fractalType << "\n";
    f << p << "BaseJit = " << L.baseJitter << "\n";
    f << p << "ReactJit = " << L.reactJitter << "\n";
    f << p << "NoiseSc = " << L.noiseScale << "\n";
    f << p << "FlowSpd = " << L.flowSpeed << "\n";
    f << p << "FlowX = " << L.flowX << "\n";
    f << p << "FlowY = " << L.flowY << "\n";
    f << p << "FlowZ = " << L.flowZ << "\n";
    f << p << "FracLoop = " << (L.fractalFlowLoop ? 1 : 0) << "\n";
    f << p << "FracLoopSec = " << L.fractalLoopSeconds << "\n";
    f << p << "FracAffSz = " << L.fractalAffectSize << "\n";
    f << p << "FracAffOp = " << L.fractalAffectOpacity << "\n";
    f << p << "FracDispMode = " << L.fractalDispMode << "\n";
    f << p << "FracDp = " << L.fracDisplace << "\n";
    f << p << "ReactFr = " << L.reactFrac << "\n";
    f << p << "ReactSph = " << L.reactSph << "\n";
    f << p << "MbEn = " << (L.motionBlurEnabled ? 1 : 0) << "\n";
    f << p << "MbShut = " << L.motionBlurShutter << "\n";
    f << p << "MbSamp = " << L.motionBlurSamples << "\n";

    f << p << "DispAmt = " << L.disperseAmount << "\n";
    f << p << "DispSeed = " << L.disperseSeed << "\n";
    f << p << "DispLm = " << L.disperseLmapStrength << "\n";
    f << p << "TwistAmt = " << L.twistAmount << "\n";
    f << p << "TwistAx = " << L.twistAxis << "\n";
    f << p << "KalMode = " << L.kaleidoMode << "\n";
    f << p << "KalOx = " << L.kaleidoOffsetX << "\n";
    f << p << "KalOy = " << L.kaleidoOffsetY << "\n";
    f << p << "KalOz = " << L.kaleidoOffsetZ << "\n";
    for (int s = 0; s < MAX_SPHERICAL_FIELDS; ++s) {
        f << p << "SF" << s << "_En = " << (L.sphericalFields[s].enabled ? 1 : 0) << "\n";
        f << p << "SF" << s << "_X = " << L.sphericalFields[s].posX << "\n";
        f << p << "SF" << s << "_Y = " << L.sphericalFields[s].posY << "\n";
        f << p << "SF" << s << "_Z = " << L.sphericalFields[s].posZ << "\n";
        f << p << "SF" << s << "_R = " << L.sphericalFields[s].radius << "\n";
        f << p << "SF" << s << "_S = " << L.sphericalFields[s].strength << "\n";
        f << p << "SF" << s << "_F = " << L.sphericalFields[s].feather << "\n";
    }
    f << p << "AudAx = " << L.audioMapAxis << "\n";
    f << p << "AudMin = " << L.audioFreqMin << "\n";
    f << p << "AudMax = " << L.audioFreqMax << "\n";
    f << p << "AudDp = " << L.audioTargetDisplace << "\n";
    f << p << "AudSz = " << L.audioTargetSize << "\n";
    f << p << "AudOp = " << L.audioTargetOpacity << "\n";
    f << p << "AudDs = " << L.audioTargetDisperse << "\n";

    f << p << "WindX = " << L.windX << "\n";
    f << p << "WindY = " << L.windY << "\n";
    f << p << "WindZ = " << L.windZ << "\n";
    f << p << "WindDs = " << L.windAffectDisperse << "\n";
    f << p << "FldEn = " << (L.fluidEnabled ? 1 : 0) << "\n";
    f << p << "FldStr = " << L.fluidStrength << "\n";
    f << p << "FldSc = " << L.fluidScale << "\n";
    f << p << "FldSpd = " << L.fluidSpeed << "\n";
    f << p << "FldSwl = " << L.fluidSwirl << "\n";

    f << p << "ColR = " << L.color[0] << "\n";
    f << p << "ColG = " << L.color[1] << "\n";
    f << p << "ColB = " << L.color[2] << "\n";
    f << p << "ColA = " << L.color[3] << "\n";
    f << p << "Hue = " << L.ptHue << "\n";
    f << p << "Sat = " << L.ptSat << "\n";
    f << p << "Val = " << L.ptVal << "\n";
    f << p << "Alp = " << L.ptAlpha << "\n";
    f << p << "RHue = " << L.reactHue << "\n";
    f << p << "RSat = " << L.reactSat << "\n";
    f << p << "RVal = " << L.reactVal << "\n";
    f << p << "RAlp = " << L.reactAlpha << "\n";
    f << p << "RGam = " << L.reactGamma << "\n";
}

inline void SerializeFormLayerBlock(std::ostringstream& f, const FormLayer& L, int idx) {
    SerializeFormLayerBlockWithPrefix(f, L, "FL_" + std::to_string(idx) + "_");
}

inline void ApplyFormLayerField(FormLayer& L, const std::string& field, const std::string& valStr, float value) {
    // Group 1: Meta, Hierarchy, Solid, Adjustment, Mask, Track Matte, Pre-Comp & Base Form
    if (field == "Id") { L.layerId = std::max(1, (int)value); return; }
    else if (field == "Type") { L.layerType = std::clamp((int)value, (int)LAYER_FORM, (int)LAYER_MEDIA); return; }
    else if (field == "ParentId") { L.parentLayerId = (int)value; return; }
    else if (field == "MedPath") { L.mediaPath = UnescapeSingleLineText(valStr); return; }
    else if (field == "MedVid") { L.mediaIsVideo = ((int)value != 0); return; }
    else if (field == "MedFit") { L.mediaFitMode = std::clamp((int)value, 0, 3); return; }
    else if (field == "MedUvMinX") { L.mediaUvMin[0] = std::clamp(value, 0.0f, 0.98f); return; }
    else if (field == "MedUvMinY") { L.mediaUvMin[1] = std::clamp(value, 0.0f, 0.98f); return; }
    else if (field == "MedUvMaxX") { L.mediaUvMax[0] = std::clamp(value, 0.02f, 1.0f); return; }
    else if (field == "MedUvMaxY") { L.mediaUvMax[1] = std::clamp(value, 0.02f, 1.0f); return; }
    else if (field == "MedOff") { L.mediaTimeOffset = std::clamp(value, -300.0f, 300.0f); return; }
    else if (field == "MedLoop") { L.mediaLoop = ((int)value != 0); return; }
    else if (field == "MedSpd") { L.mediaPlaybackSpeed = std::clamp(value, 0.05f, 8.0f); return; }
    else if (field == "MedRev") { L.mediaReverse = ((int)value != 0); return; }
    else if (field == "MedOrigDur") { L.mediaOrigDurationSec = std::max(0.0f, value); return; }
    else if (field == "TlBound") { L.hasTimelineClipBound = ((int)value != 0); return; }
    else if (field == "MaskEn") { L.maskEnabled = ((int)value != 0); return; }
    else if (field == "MaskSh") { L.maskShape = std::clamp((int)value, 0, 2); return; }
    else if (field == "MaskMd") { L.maskMode = std::clamp((int)value, 0, 1); return; }
    else if (field == "MaskFea") { L.maskFeather = std::clamp(value, 0.0f, 200.0f); return; }
    else if (field == "MaskExp") { L.maskExpansion = std::clamp(value, -100.0f, 100.0f); return; }
    else if (field == "MaskOp") { L.maskOpacity = std::clamp(value, 0.0f, 100.0f); return; }
    else if (field == "MaskPX") { L.maskPosX = std::clamp(value, -1.5f, 1.5f); return; }
    else if (field == "MaskPY") { L.maskPosY = std::clamp(value, -1.5f, 1.5f); return; }
    else if (field == "MaskSX") { L.maskScaleX = std::clamp(value, 2.0f, 300.0f); return; }
    else if (field == "MaskSY") { L.maskScaleY = std::clamp(value, 2.0f, 300.0f); return; }
    else if (field == "MaskRot") { L.maskRotation = std::clamp(value, -180.0f, 180.0f); return; }
    else if (field == "MaskBez") { L.maskSmoothBezier = ((int)value != 0); return; }
    else if (field == "MaskPts") { ParseMaskPointsStr(valStr, L.maskPoints); return; }
    else if (field == "MatteMd") { L.trackMatteMode = std::clamp((int)value, 0, 4); return; }
    else if (field == "MatteSrc") { L.trackMatteSourceLayerId = (int)value; return; }
    else if (field == "MatteHide") { L.trackMatteHideSource = ((int)value != 0); return; }
    else if (field == "PreCompId") { L.precompSourceCompId = (int)value; return; }
    else if (field == "LMPreCompId") { L.lmapPrecompId = (int)value; L.lmapSlots[0].precompId = (int)value; return; }
    else if (field == "FXCount") {
        int fc = std::clamp((int)value, 0, MAX_LAYER_EFFECTS);
        L.effects.assign(fc, LayerEffect{});
        return;
    }
    else if (field.rfind("FX_", 0) == 0 && field.size() >= 4) {
        int fi = std::atoi(field.substr(3).c_str());
        if (fi >= 0 && fi < MAX_LAYER_EFFECTS) {
            if (fi >= (int)L.effects.size()) L.effects.resize(fi + 1);
            LayerEffect& fx = L.effects[fi];
            std::istringstream iss(valStr);
            int enInt = 1;
            if (iss >> fx.effectId >> fx.type >> enInt
                >> fx.ccExposure >> fx.ccBrightness >> fx.ccContrast >> fx.ccSaturation
                >> fx.ccHueShift >> fx.ccTemperature >> fx.ccTint
                >> fx.ccBlackPoint >> fx.ccWhitePoint >> fx.ccGamma
                >> fx.blurRadius >> fx.blurEdgeMode
                >> fx.dirBlurMode >> fx.dirBlurAmount >> fx.dirBlurAngle
                >> fx.dirBlurCenterX >> fx.dirBlurCenterY >> fx.dirBlurSamples
                >> fx.glowThreshold >> fx.glowRadius >> fx.glowIntensity >> fx.glowBlendMode
                >> fx.glowTint[0] >> fx.glowTint[1] >> fx.glowTint[2]
                >> fx.chromaAmount >> fx.chromaMode >> fx.chromaAngle
                >> fx.turbAmount >> fx.turbSize >> fx.turbEvolution
                >> fx.glitchAmount >> fx.glitchScanlines
                >> fx.dmapSourceMode >> fx.dmapPrecompId >> fx.dmapChannelMode
                >> fx.dmapMaxH >> fx.dmapMaxV) {
                fx.enabled = (enInt != 0);
                fx.type = std::clamp(fx.type, 0, (int)FX_TYPE_COUNT - 1);
                fx.expanded = false;
                // 레거시 FX_GLOW 하위 호환 기본 매핑 (FXOG_ 라인이 뒤이어 나오면 덮어씀)
                if (fx.type == FX_GLOW) {
                    fx.glowOpticalMode = (fx.glowBlendMode == 1) ? 2 : 1;
                }
                g_NextEffectId = std::max(g_NextEffectId, fx.effectId + 1);
            }
        }
        return;
    }
    else if (field.rfind("FXOG_", 0) == 0 && field.size() >= 6) {
        int fi = std::atoi(field.substr(5).c_str());
        if (fi >= 0 && fi < MAX_LAYER_EFFECTS) {
            if (fi >= (int)L.effects.size()) L.effects.resize(fi + 1);
            LayerEffect& fx = L.effects[fi];
            std::istringstream iss(valStr);
            int om = 5;
            float sh = 0.0f, wh = 1.0f, ch = 5.5f;
            if (iss >> om >> sh >> wh >> ch) {
                fx.glowOpticalMode = std::clamp(om, 1, 5);
                fx.glowShadowOpacity = std::clamp(sh, 0.0f, 2.0f);
                fx.glowWhiteHotMix = std::clamp(wh, 0.1f, 2.5f);
                fx.glowChromaShift = std::clamp(ch, 1.0f, 20.0f);
            }
        }
        return;
    }
    else if (field == "Name") { L.name = UnescapeSingleLineText(valStr); return; }
    else if (field == "Visible") { L.visible = ((int)value != 0); return; }
    else if (field == "Blend") { L.blendMode = std::clamp((int)value, 0, 3); return; }
    else if (field == "AncX") { L.anchorX = value; return; }
    else if (field == "AncY") { L.anchorY = value; return; }
    else if (field == "AncZ") { L.anchorZ = value; return; }
    else if (field == "PosX") { L.layerPosX = value; return; }
    else if (field == "PosY") { L.layerPosY = value; return; }
    else if (field == "PosZ") { L.layerPosZ = value; return; }
    else if (field == "RotX") { L.layerRotX = value; return; }
    else if (field == "RotY") { L.layerRotY = value; return; }
    else if (field == "RotZ") { L.layerRotZ = value; return; }
    else if (field == "Scale") { L.layerScale = std::clamp(value, 0.05f, 10.0f); return; }
    else if (field == "ScX") { L.layerScaleX = std::clamp(value, 1.0f, 1000.0f); return; }
    else if (field == "ScY") { L.layerScaleY = std::clamp(value, 1.0f, 1000.0f); return; }
    else if (field == "ScZ") { L.layerScaleZ = std::clamp(value, 1.0f, 1000.0f); return; }
    else if (field == "Opac") { L.layerOpacity = std::clamp(value, 0.0f, 100.0f); return; }
    else if (field == "GlowW") { L.glowWeight = std::clamp(value, 0.0f, 3.0f); return; }
    else if (field == "Is3D") { L.is3DLayer = ((int)value != 0); return; }
    else if (field == "SolW") { L.solidWidth = std::clamp(value, 10.0f, 4000.0f); return; }
    else if (field == "SolH") { L.solidHeight = std::clamp(value, 10.0f, 4000.0f); return; }
    else if (field == "SolR") { L.solidColor[0] = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "SolG") { L.solidColor[1] = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "SolB") { L.solidColor[2] = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "SolA") { L.solidColor[3] = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "SolGrad") { L.solidGradEnabled = ((int)value != 0); return; }
    else if (field == "SolR2") { L.solidColor2[0] = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "SolG2") { L.solidColor2[1] = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "SolB2") { L.solidColor2[2] = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "SolA2") { L.solidColor2[3] = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "AdjBr") { L.adjBrightness = std::clamp(value, -1.0f, 1.0f); return; }
    else if (field == "AdjCt") { L.adjContrast = std::clamp(value, 0.0f, 3.0f); return; }
    else if (field == "AdjHu") { L.adjHueShift = std::clamp(value, -180.0f, 180.0f); return; }
    else if (field == "AdjSa") { L.adjSaturation = std::clamp(value, 0.0f, 3.0f); return; }
    else if (field == "AdjEx") { L.adjExposure = std::clamp(value, -3.0f, 3.0f); return; }
    else if (field == "AdjGl") { L.adjGlowBoost = std::clamp(value, -1.0f, 3.0f); return; }
    else if (field == "FormType") { L.baseFormType = std::clamp((int)value, 0, 3); return; }
    else if (field == "Px") { L.formParticlesX = std::clamp((int)value, 1, 1000); return; }
    else if (field == "Py") { L.formParticlesY = std::clamp((int)value, 1, 1000); return; }
    else if (field == "Pz") { L.formParticlesZ = std::clamp((int)value, 1, 500); return; }
    else if (field == "Sx") { L.formSizeX = value; return; }
    else if (field == "Sy") { L.formSizeY = value; return; }
    else if (field == "Sz") { L.formSizeZ = value; return; }
    else if (field == "SphRad") { L.formSphereRadius = value; return; }
    else if (field == "SphHol") { L.formSphereHollow = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "StrDen") { L.formStringsDensity = std::clamp(value, 1.0f, 16.0f); return; }
    else if (field == "StrAx") { L.formStringsAxis = std::clamp((int)value, 0, 1); return; }
    else if (field == "StrTapSz") { L.stringTaperSize = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "StrTapOp") { L.stringTaperOpacity = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "StrTapCrv") { L.stringTaperCurve = std::clamp(value, 0.5f, 4.0f); return; }
    else if (field == "ObjPath") { L.objFilePath = UnescapeSingleLineText(valStr); return; }
    else if (field == "ObjScale") { L.objScale = value; return; }
    else if (field == "ObjMode") { L.objSampleMode = std::clamp((int)value, 0, 2); return; }
    else if (field == "ObjSurfCnt") { L.objSurfaceCount = std::clamp((int)value, 1000, MAX_TOTAL_PARTICLES); return; }
    else if (field == "ObjSeqEn") { L.objSequenceEnabled = ((int)value != 0); return; }
    else if (field == "ObjSeqFps") { L.objSequenceFps = std::clamp(value, 1.0f, 120.0f); return; }
    else if (field == "ObjSeqLoop") { L.objSequenceLoop = ((int)value != 0); return; }
    else if (field == "ObjSolidEn") { L.objSolidBaseEnabled = ((int)value != 0); return; }
    else if (field == "ObjSolidThr") { L.objSolidDissolveThresh = std::clamp(value, 0.01f, 1.0f); return; }

    // Group 2: Particle & 3D Polygon & Quick Maps
    if (field == "PtSize") { L.ptSize = value; return; }
    else if (field == "CoreR") { L.coreRatio = value; return; }
    else if (field == "PtType") { L.particleType = std::clamp((int)value, 0, 6); return; }
    else if (field == "PtFea") { L.particleFeather = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "PtSzRnd") { L.particleSizeRandom = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "PtOpRnd") { L.particleOpacityRandom = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "PtRot") { L.particleRotation = value; return; }
    else if (field == "PtRotRnd") { L.particleRotRandom = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "PtRot3X") { L.ptRotX = value; return; }
    else if (field == "PtRot3Y") { L.ptRotY = value; return; }
    else if (field == "PtRot3Z") { L.ptRotZ = value; return; }
    else if (field == "PtRot3RX") { L.ptRotRandomX = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "PtRot3RY") { L.ptRotRandomY = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "PtRot3RZ") { L.ptRotRandomZ = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "PtRot3SX") { L.ptRotSpeedX = value; return; }
    else if (field == "PtRot3SY") { L.ptRotSpeedY = value; return; }
    else if (field == "PtRot3SZ") { L.ptRotSpeedZ = value; return; }
    else if (field == "PolyCam") { L.polygonOrientToCamera = ((int)value != 0); return; }
    else if (field == "PolyDbl") { L.polygonDoubleSidedLighting = ((int)value != 0); return; }
    else if (field == "SpritePath") { L.spriteFilePath = UnescapeSingleLineText(valStr); return; }
    else if (field == "SprCols") { L.spriteGridCols = std::clamp((int)value, 1, 16); return; }
    else if (field == "SprRows") { L.spriteGridRows = std::clamp((int)value, 1, 16); return; }
    else if (field == "SprFps") { L.spriteAnimFps = std::clamp(value, 0.5f, 120.0f); return; }
    else if (field == "SprTimeMd") { L.spriteTimeMode = std::clamp((int)value, 0, 3); return; }
    else if (field == "SprVid") { L.spriteIsVideo = ((int)value != 0); return; }

    if (field == "QmSzX") { ParseQuickMapCurveStr(valStr, L.quickMap.sizeCurves[0]); L.quickMap.revision++; return; }
    else if (field == "QmSzY") { ParseQuickMapCurveStr(valStr, L.quickMap.sizeCurves[1]); L.quickMap.revision++; return; }
    else if (field == "QmSzZ") { ParseQuickMapCurveStr(valStr, L.quickMap.sizeCurves[2]); L.quickMap.revision++; return; }
    else if (field == "QmOpX") { ParseQuickMapCurveStr(valStr, L.quickMap.opacityCurves[0]); L.quickMap.revision++; return; }
    else if (field == "QmOpY") { ParseQuickMapCurveStr(valStr, L.quickMap.opacityCurves[1]); L.quickMap.revision++; return; }
    else if (field == "QmOpZ") { ParseQuickMapCurveStr(valStr, L.quickMap.opacityCurves[2]); L.quickMap.revision++; return; }
    else if (field == "QmColAx") { L.quickMap.colorAxis = std::clamp((int)value, 0, 4); L.quickMap.revision++; return; }
    else if (field == "QmColStr") { L.quickMap.colorStrength = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "QmColStops") { ParseQuickMapColorStopsStr(valStr, L.quickMap.colorStops); L.quickMap.revision++; return; }

    // Group 2B: Layer Maps (3슬롯 A/B/C + Opacity Map + 레거시 Slot A 하위 호환) & Text
    if (field.rfind("LmS", 0) == 0 && field.size() >= 6 && field[3] >= '0' && field[3] <= '2' && field[4] == '_') {
        int si = field[3] - '0';
        std::string sf = field.substr(5);
        LayerMapSlot& sl = L.lmapSlots[si];
        if (sf == "Src") sl.sourceMode = std::clamp((int)value, 0, (int)LMAP_PRECOMP);
        else if (sf == "MedId") sl.mediaLayerId = (int)value;
        else if (sf == "PcId") sl.precompId = (int)value;
        else if (sf == "Path") sl.customPath = UnescapeSingleLineText(valStr);
        else if (sf == "Ax") sl.axis = std::clamp((int)value, 0, 4);
        else if (sf == "Inv") sl.invertLuma = ((int)value != 0);
        else if (sf == "UvSc") sl.uvScale = std::clamp(value, 0.05f, 10.0f);
        else if (sf == "UvOx") sl.uvOffsetX = value;
        else if (sf == "UvOy") sl.uvOffsetY = value;
        else if (sf == "Tm") sl.timeMode = std::clamp((int)value, 0, 2);
        else if (sf == "Frz") sl.freezeTime = std::clamp(value, 0.0f, 600.0f);
        if (si == 0) {
            L.lmapSourceMode = sl.sourceMode;
            L.lmapAxis = sl.axis;
            L.lmapCustomPath = sl.customPath;
            L.lmapPrecompId = sl.precompId;
            L.lmapInvertLuma = sl.invertLuma;
            L.lmapUvScale = sl.uvScale;
            L.lmapUvOffsetX = sl.uvOffsetX;
            L.lmapUvOffsetY = sl.uvOffsetY;
            L.lmapTimeMode = sl.timeMode;
            L.lmapFreezeTime = sl.freezeTime;
        }
        return;
    }
    if (field == "LmSrc") { L.lmapSourceMode = std::clamp((int)value, 0, (int)LMAP_PRECOMP); L.lmapSlots[0].sourceMode = L.lmapSourceMode; return; }
    else if (field == "LmAx") { L.lmapAxis = std::clamp((int)value, 0, 4); L.lmapSlots[0].axis = L.lmapAxis; return; }
    else if (field == "LmPath") { L.lmapCustomPath = UnescapeSingleLineText(valStr); L.lmapSlots[0].customPath = L.lmapCustomPath; return; }
    else if (field == "LmColEn") { L.lmapColorEn = ((int)value != 0); return; }
    else if (field == "LmColStr") { L.lmapColorStrength = value; return; }
    else if (field == "LmColSl") { L.lmapColorSlotIdx = std::clamp((int)value, 0, MAX_LMAP_SLOTS - 1); return; }
    else if (field == "LmOpEn") { L.lmapOpacityEn = ((int)value != 0); return; }
    else if (field == "LmOpStr") { L.lmapOpacityStrength = std::clamp(value, 0.0f, 100.0f); return; }
    else if (field == "LmOpInv") { L.lmapOpacityInvert = ((int)value != 0); return; }
    else if (field == "LmOpSl") { L.lmapOpacitySlotIdx = std::clamp((int)value, 0, MAX_LMAP_SLOTS - 1); return; }
    else if (field == "LmSzEn") { L.lmapSizeEn = ((int)value != 0); return; }
    else if (field == "LmSzStr") { L.lmapSizeStrength = value; return; }
    else if (field == "LmSzSl") { L.lmapSizeSlotIdx = std::clamp((int)value, 0, MAX_LMAP_SLOTS - 1); return; }
    else if (field == "LmDpEn") { L.lmapDispEn = ((int)value != 0); return; }
    else if (field == "LmDpBip") { L.lmapDispBipolar = ((int)value != 0); return; }
    else if (field == "LmDpX") { L.lmapDispX = value; return; }
    else if (field == "LmDpY") { L.lmapDispY = value; return; }
    else if (field == "LmDpZ") { L.lmapDispZ = value; return; }
    else if (field == "LmDpSl") { L.lmapDispSlotIdx = std::clamp((int)value, 0, MAX_LMAP_SLOTS - 1); return; }
    else if (field == "LmFrEn") { L.lmapFractalEn = ((int)value != 0); return; }
    else if (field == "LmFrStr") { L.lmapFractalStrength = value; return; }
    else if (field == "LmFrSl") { L.lmapFractalSlotIdx = std::clamp((int)value, 0, MAX_LMAP_SLOTS - 1); return; }
    else if (field == "LmDispSl") { L.lmapDisperseSlotIdx = std::clamp((int)value, 0, MAX_LMAP_SLOTS - 1); return; }
    else if (field == "LmRotEn") { L.lmapRotEn = ((int)value != 0); return; }
    else if (field == "LmRotStr") { L.lmapRotStrength = std::clamp(value, -360.0f, 360.0f); return; }
    else if (field == "LmRotSl") { L.lmapRotSlotIdx = std::clamp((int)value, 0, MAX_LMAP_SLOTS - 1); return; }
    else if (field == "LmTwEn") { L.lmapTwistEn = ((int)value != 0); return; }
    else if (field == "LmTwStr") { L.lmapTwistStrength = std::clamp(value, 0.0f, 100.0f); return; }
    else if (field == "LmTwSl") { L.lmapTwistSlotIdx = std::clamp((int)value, 0, MAX_LMAP_SLOTS - 1); return; }
    else if (field == "LmAudEn") { L.lmapAudioEn = ((int)value != 0); return; }
    else if (field == "LmAudStr") { L.lmapAudioStrength = std::clamp(value, 0.0f, 100.0f); return; }
    else if (field == "LmAudSl") { L.lmapAudioSlotIdx = std::clamp((int)value, 0, MAX_LMAP_SLOTS - 1); return; }
    else if (field == "LmTimeMode") { L.lmapTimeMode = std::clamp((int)value, 0, 2); L.lmapSlots[0].timeMode = L.lmapTimeMode; return; }
    else if (field == "LmFreezeT") { L.lmapFreezeTime = std::clamp(value, 0.0f, 600.0f); L.lmapSlots[0].freezeTime = L.lmapFreezeTime; return; }
    else if (field == "LmInv") { L.lmapInvertLuma = ((int)value != 0); L.lmapSlots[0].invertLuma = L.lmapInvertLuma; return; }
    else if (field == "LmUvSc") { L.lmapUvScale = value; L.lmapSlots[0].uvScale = L.lmapUvScale; return; }
    else if (field == "LmUvOx") { L.lmapUvOffsetX = value; L.lmapSlots[0].uvOffsetX = L.lmapUvOffsetX; return; }
    else if (field == "LmUvOy") { L.lmapUvOffsetY = value; L.lmapSlots[0].uvOffsetY = L.lmapUvOffsetY; return; }
    else if (field == "Txt") { L.textContent = UnescapeSingleLineText(valStr); return; }
    else if (field == "TxtFont") { L.textFontName = UnescapeSingleLineText(valStr); return; }
    else if (field == "TxtBold") { L.textBold = ((int)value != 0); return; }
    else if (field == "TxtSz") { L.textFontSize = value; return; }
    else if (field == "TxtLet") { L.textLetterSpacing = value; return; }
    else if (field == "TxtLine") { L.textLineSpacing = value; return; }
    else if (field == "TxtAln") { L.textAlign = std::clamp((int)value, 0, 2); return; }

    // Group 3: Fractal / Deformers / Audio / Fluid / Color
    if (field == "GenMode") { L.formGenerationMode = (int)value; return; }
    else if (field == "FracType") { L.fractalType = (int)value; return; }
    else if (field == "BaseJit") { L.baseJitter = value; return; }
    else if (field == "ReactJit") { L.reactJitter = value; return; }
    else if (field == "NoiseSc") { L.noiseScale = value; return; }
    else if (field == "FlowSpd") { L.flowSpeed = value; return; }
    else if (field == "FlowX") { L.flowX = value; return; }
    else if (field == "FlowY") { L.flowY = value; return; }
    else if (field == "FlowZ") { L.flowZ = value; return; }
    else if (field == "FracLoop") { L.fractalFlowLoop = ((int)value != 0); return; }
    else if (field == "FracLoopSec") { L.fractalLoopSeconds = std::clamp(value, 2.0f, 30.0f); return; }
    else if (field == "FracAffSz") { L.fractalAffectSize = std::clamp(value, 0.0f, 2.0f); return; }
    else if (field == "FracAffOp") { L.fractalAffectOpacity = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "FracDispMode") { L.fractalDispMode = std::clamp((int)value, 0, 1); return; }
    else if (field == "FracDp") { L.fracDisplace = value; return; }
    else if (field == "ReactFr") { L.reactFrac = value; return; }
    else if (field == "ReactSph") { L.reactSph = value; return; }
    else if (field == "MbEn") { L.motionBlurEnabled = ((int)value != 0); return; }
    else if (field == "MbShut") { L.motionBlurShutter = std::clamp(value, 0.0f, 2.0f); return; }
    else if (field == "MbSamp") { L.motionBlurSamples = std::clamp((int)value, 2, 8); return; }
    else if (field == "DispAmt") { L.disperseAmount = value; return; }
    else if (field == "DispSeed") { L.disperseSeed = value; return; }
    else if (field == "DispLm") { L.disperseLmapStrength = value; return; }
    else if (field == "TwistAmt") { L.twistAmount = value; return; }
    else if (field == "TwistAx") { L.twistAxis = std::clamp((int)value, 0, 2); return; }
    else if (field == "KalMode") { L.kaleidoMode = std::clamp((int)value, 0, 5); return; }
    else if (field == "KalOx") { L.kaleidoOffsetX = value; return; }
    else if (field == "KalOy") { L.kaleidoOffsetY = value; return; }
    else if (field == "KalOz") { L.kaleidoOffsetZ = value; return; }
    else if (field.size() >= 5 && field[0] == 'S' && field[1] == 'F' && field[3] == '_') {
        int s = field[2] - '0';
        if (s >= 0 && s < MAX_SPHERICAL_FIELDS) {
            std::string sub = field.substr(4);
            if (sub == "En") L.sphericalFields[s].enabled = ((int)value != 0);
            else if (sub == "X") L.sphericalFields[s].posX = value;
            else if (sub == "Y") L.sphericalFields[s].posY = value;
            else if (sub == "Z") L.sphericalFields[s].posZ = value;
            else if (sub == "R") L.sphericalFields[s].radius = value;
            else if (sub == "S") L.sphericalFields[s].strength = value;
            else if (sub == "F") L.sphericalFields[s].feather = value;
        }
        return;
    }

    if (field == "AudAx") { L.audioMapAxis = std::clamp((int)value, 0, 3); return; }
    else if (field == "AudMin") { L.audioFreqMin = value; return; }
    else if (field == "AudMax") { L.audioFreqMax = value; return; }
    else if (field == "AudDp") { L.audioTargetDisplace = value; return; }
    else if (field == "AudSz") { L.audioTargetSize = value; return; }
    else if (field == "AudOp") { L.audioTargetOpacity = value; return; }
    else if (field == "AudDs") { L.audioTargetDisperse = value; return; }
    else if (field == "WindX") { L.windX = value; return; }
    else if (field == "WindY") { L.windY = value; return; }
    else if (field == "WindZ") { L.windZ = value; return; }
    else if (field == "WindDs") { L.windAffectDisperse = std::clamp(value, 0.0f, 1.0f); return; }
    else if (field == "FldEn") { L.fluidEnabled = ((int)value != 0); return; }
    else if (field == "FldStr") { L.fluidStrength = value; return; }
    else if (field == "FldSc") { L.fluidScale = value; return; }
    else if (field == "FldSpd") { L.fluidSpeed = value; return; }
    else if (field == "FldSwl") { L.fluidSwirl = value; return; }
    else if (field == "ColR") { L.color[0] = value; return; }
    else if (field == "ColG") { L.color[1] = value; return; }
    else if (field == "ColB") { L.color[2] = value; return; }
    else if (field == "ColA") { L.color[3] = value; return; }
    else if (field == "Hue") { L.ptHue = value; return; }
    else if (field == "Sat") { L.ptSat = value; return; }
    else if (field == "Val") { L.ptVal = value; return; }
    else if (field == "Alp") { L.ptAlpha = value; return; }
    else if (field == "RHue") { L.reactHue = value; return; }
    else if (field == "RSat") { L.reactSat = value; return; }
    else if (field == "RVal") { L.reactVal = value; return; }
    else if (field == "RAlp") { L.reactAlpha = value; return; }
    else if (field == "RGam") { L.reactGamma = value; return; }
}

inline void RegisterAllCoreAutomatableParams() {
    auto R = [](const char* n, float* p, float mn, float mx, float def, const char* fmt) {
        RegisterAutomatableParam(n, p, mn, mx, def, fmt);
    };
    R("Persp <-> Ortho", &u_ortho_blend, 0.0f, 1.0f, 0.0f, "%.2f");
    R("Position X", &u_pos_x, -1000.0f, 1000.0f, 0.0f, "%.1f px");
    R("Position Y", &u_pos_y, -1000.0f, 1000.0f, 0.0f, "%.1f px");
    R("Scale Zoom", &u_zoom, 0.1f, 5.0f, 1.0f, "%.2f x");
    R("Rotation X", &u_rot_x, -180.0f, 180.0f, 0.0f, "%.1f deg");
    R("Rotation Y", &u_rot_y, -180.0f, 180.0f, 0.0f, "%.1f deg");
    R("Rotation Z", &u_rot_z, -180.0f, 180.0f, 0.0f, "%.1f deg");
    R("Layer Anchor X", &u_layer_anchor_x, -1200.0f, 1200.0f, 0.0f, "%.1f");
    R("Layer Anchor Y", &u_layer_anchor_y, -1200.0f, 1200.0f, 0.0f, "%.1f");
    R("Layer Anchor Z", &u_layer_anchor_z, -1200.0f, 1200.0f, 0.0f, "%.1f");
    R("Layer Pos X", &u_layer_pos_x, -1200.0f, 1200.0f, 0.0f, "%.1f");
    R("Layer Pos Y", &u_layer_pos_y, -1200.0f, 1200.0f, 0.0f, "%.1f");
    R("Layer Pos Z", &u_layer_pos_z, -1200.0f, 1200.0f, 0.0f, "%.1f");
    R("Layer Rot X", &u_layer_rot_x, -180.0f, 180.0f, 0.0f, "%.1f deg");
    R("Layer Rot Y", &u_layer_rot_y, -180.0f, 180.0f, 0.0f, "%.1f deg");
    R("Layer Rot Z", &u_layer_rot_z, -180.0f, 180.0f, 0.0f, "%.1f deg");
    R("Layer Scale", &u_layer_scale, 0.1f, 5.0f, 1.0f, "%.2f x");
    R("Layer Scale X", &u_layer_scale_x, 5.0f, 500.0f, 100.0f, "%.1f%%");
    R("Layer Scale Y", &u_layer_scale_y, 5.0f, 500.0f, 100.0f, "%.1f%%");
    R("Layer Scale Z", &u_layer_scale_z, 5.0f, 500.0f, 100.0f, "%.1f%%");
    R("Layer Opacity", &u_layer_opacity, 0.0f, 100.0f, 100.0f, "%.1f%%");
    R("Layer Glow Weight", &u_layer_glow_weight, 0.0f, 2.5f, 1.0f, "%.2f x");
    R("Solid Width", &u_solid_w, 20.0f, 2400.0f, 600.0f, "%.1f");
    R("Solid Height", &u_solid_h, 20.0f, 2400.0f, 400.0f, "%.1f");
    R("Adj Brightness", &u_adj_brightness, -1.0f, 1.0f, 0.0f, "%+.2f");
    R("Adj Contrast", &u_adj_contrast, 0.0f, 3.0f, 1.0f, "%.2f");
    R("Adj Hue Shift", &u_adj_hue_shift, -180.0f, 180.0f, 0.0f, "%+.1f deg");
    R("Adj Saturation", &u_adj_saturation, 0.0f, 3.0f, 1.0f, "%.2f");
    R("Adj Exposure", &u_adj_exposure, -3.0f, 3.0f, 0.0f, "%+.2f EV");
    R("Adj Glow Boost", &u_adj_glow_boost, -1.0f, 3.0f, 0.0f, "%+.2f");
    R("Mask Feather", &u_mask_feather, 0.0f, 200.0f, 12.0f, "%.1f px");
    R("Mask Expansion", &u_mask_expansion, -100.0f, 100.0f, 0.0f, "%+.1f px");
    R("Mask Opacity", &u_mask_opacity, 0.0f, 100.0f, 100.0f, "%.1f%%");
    R("Mask Pos X", &u_mask_pos_x, -1.0f, 1.0f, 0.0f, "%+.3f");
    R("Mask Pos Y", &u_mask_pos_y, -1.0f, 1.0f, 0.0f, "%+.3f");
    R("Mask Scale X", &u_mask_scale_x, 5.0f, 250.0f, 60.0f, "%.1f%%");
    R("Mask Scale Y", &u_mask_scale_y, 5.0f, 250.0f, 60.0f, "%.1f%%");
    R("Mask Rotation", &u_mask_rotation, -180.0f, 180.0f, 0.0f, "%.1f deg");
    R("FX Exposure", &u_fx_cc_exposure, -4.0f, 4.0f, 0.0f, "%+.2f EV");
    R("FX Brightness", &u_fx_cc_brightness, -1.0f, 1.0f, 0.0f, "%+.2f");
    R("FX Contrast", &u_fx_cc_contrast, 0.0f, 3.0f, 1.0f, "%.2f");
    R("FX Saturation", &u_fx_cc_saturation, 0.0f, 3.0f, 1.0f, "%.2f");
    R("FX Hue Shift", &u_fx_cc_hue, -180.0f, 180.0f, 0.0f, "%+.1f deg");
    R("FX Blur Radius", &u_fx_blur_radius, 0.0f, 100.0f, 12.0f, "%.1f px");
    R("FX Motion/Zoom Blur", &u_fx_dirblur_amount, 0.0f, 120.0f, 18.0f, "%.1f");
    R("FX Blur Angle", &u_fx_dirblur_angle, -180.0f, 180.0f, 0.0f, "%.1f deg");
    R("FX Glow Threshold", &u_fx_glow_threshold, 0.0f, 2.0f, 0.0f, "%.2f");
    R("FX Glow Radius", &u_fx_glow_radius, 0.0f, 120.0f, 40.0f, "%.1f px");
    R("FX Glow Intensity", &u_fx_glow_intensity, 0.0f, 10.0f, 1.5f, "%.2f");
    R("FX Glow Shadow Opacity", &u_fx_glow_shadow_op, 0.0f, 2.0f, 0.0f, "%.2f");
    R("FX Glow White-Hot", &u_fx_glow_white_hot, 0.1f, 2.5f, 1.0f, "%.2f");
    R("FX Glow Chromatic Shift", &u_fx_glow_chroma, 1.0f, 20.0f, 5.5f, "%.2f");
    R("FX Chromatic Aberration", &u_fx_chroma_amount, 0.0f, 50.0f, 8.0f, "%.1f px");
    R("FX Turbulent Amount", &u_fx_turb_amount, 0.0f, 150.0f, 24.0f, "%.1f px");
    R("FX Turbulent Evolution", &u_fx_turb_evolution, 0.0f, 3600.0f, 0.0f, "%.1f deg");
    R("FX Glitch Amount", &u_fx_glitch_amount, 0.0f, 1.0f, 0.0f, "%.2f");
    R("FX DispMap Horiz", &u_fx_dmap_h, -200.0f, 200.0f, 30.0f, "%+.1f px");
    R("FX DispMap Vert", &u_fx_dmap_v, -200.0f, 200.0f, 30.0f, "%+.1f px");
    R("Form Size X", &u_form_size_x, 50.0f, 1200.0f, 400.0f, "%.1f");
    R("Form Size Y", &u_form_size_y, 50.0f, 1200.0f, 400.0f, "%.1f");
    R("Form Size Z", &u_form_size_z, 0.0f, 1200.0f, 200.0f, "%.1f");
    R("Form Sphere Radius", &u_form_sphere_radius, 20.0f, 800.0f, 220.0f, "%.1f");
    R("Sphere Hollow", &u_form_sphere_hollow, 0.0f, 1.0f, 1.0f, "%.2f");
    R("Strings Density", &u_form_strings_density, 1.0f, 16.0f, 4.0f, "%.1f");
    R("String Taper Size", &u_string_taper_size, 0.0f, 1.0f, 0.0f, "%.2f");
    R("String Taper Opacity", &u_string_taper_opacity, 0.0f, 1.0f, 0.0f, "%.2f");
    R("String Taper Curve", &u_string_taper_curve, 0.5f, 4.0f, 1.5f, "%.2f");
    R("OBJ Model Scale", &u_obj_scale, 20.0f, 1500.0f, 260.0f, "%.1f");
    R("OBJ Sequence FPS", &u_obj_sequence_fps, 1.0f, 60.0f, 24.0f, "%.1f fps");
    R("OBJ Solid Dissolve Threshold", &u_obj_solid_dissolve_thresh, 0.01f, 1.0f, 0.12f, "%.2f");
    R("Sprite Anim FPS", &u_sprite_anim_fps, 1.0f, 60.0f, 24.0f, "%.1f fps");
    R("Particle Size", &u_pt_size, 0.5f, 40.0f, 2.0f, "%.2f px");
    R("Core Sharpness", &u_core_ratio, 0.01f, 1.0f, 0.5f, "%.2f");
    R("Particle Feather", &u_particle_feather, 0.0f, 1.0f, 0.5f, "%.2f");
    R("Size Random", &u_particle_size_random, 0.0f, 1.0f, 0.0f, "%.2f");
    R("Opacity Random", &u_particle_opacity_random, 0.0f, 1.0f, 0.0f, "%.2f");
    R("Particle Rotation", &u_particle_rotation, -360.0f, 360.0f, 0.0f, "%.1f deg");
    R("Rotation Random", &u_particle_rot_random, 0.0f, 1.0f, 0.0f, "%.2f");
    R("3D Rot X", &u_pt_rot_x, -360.0f, 360.0f, 0.0f, "%.1f deg");
    R("3D Rot Y", &u_pt_rot_y, -360.0f, 360.0f, 0.0f, "%.1f deg");
    R("3D Rot Z", &u_pt_rot_z, -360.0f, 360.0f, 0.0f, "%.1f deg");
    R("3D Rot Rand X", &u_pt_rot_random_x, 0.0f, 1.0f, 0.0f, "%.2f");
    R("3D Rot Rand Y", &u_pt_rot_random_y, 0.0f, 1.0f, 0.0f, "%.2f");
    R("3D Rot Rand Z", &u_pt_rot_random_z, 0.0f, 1.0f, 0.0f, "%.2f");
    R("3D Rot Speed X", &u_pt_rot_speed_x, -360.0f, 360.0f, 0.0f, "%.1f deg/s");
    R("3D Rot Speed Y", &u_pt_rot_speed_y, -360.0f, 360.0f, 0.0f, "%.1f deg/s");
    R("3D Rot Speed Z", &u_pt_rot_speed_z, -360.0f, 360.0f, 0.0f, "%.1f deg/s");
    R("Quick Map Color Mix", &u_qmap_color_strength, 0.0f, 1.0f, 1.0f, "%.2f");
    R("Map Color Strength", &u_lmap_color_strength, 0.0f, 100.0f, 100.0f, "%.0f%%");
    R("Map Opacity Strength", &u_lmap_opacity_strength, 0.0f, 100.0f, 100.0f, "%.0f%%");
    R("Map Size Strength", &u_lmap_size_strength, 0.0f, 200.0f, 100.0f, "%.0f%%");
    R("Map Displace X", &u_lmap_disp_x, -500.0f, 500.0f, 0.0f, "%.1f");
    R("Map Displace Y", &u_lmap_disp_y, -500.0f, 500.0f, 0.0f, "%.1f");
    R("Map Displace Z", &u_lmap_disp_z, -500.0f, 500.0f, 120.0f, "%.1f");
    R("Map Fractal Strength", &u_lmap_fractal_strength, 0.0f, 100.0f, 100.0f, "%.0f%%");
    R("Disperse Layer Map", &u_disperse_lmap_strength, 0.0f, 2.0f, 0.0f, "%.2f");
    R("Map Rotation Strength", &u_lmap_rot_strength, -360.0f, 360.0f, 180.0f, "%.1f deg");
    R("Map Twist Strength", &u_lmap_twist_strength, 0.0f, 100.0f, 100.0f, "%.0f%%");
    R("Map Audio Strength", &u_lmap_audio_strength, 0.0f, 100.0f, 100.0f, "%.0f%%");
    R("Layer Map UV Scale", &u_lmap_uv_scale, 0.1f, 5.0f, 1.0f, "%.2f");
    R("Layer Map UV Offset X", &u_lmap_uv_offset_x, -2.0f, 2.0f, 0.0f, "%.2f");
    R("Layer Map UV Offset Y", &u_lmap_uv_offset_y, -2.0f, 2.0f, 0.0f, "%.2f");
    R("Map B UV Scale", &u_lmap_slots[1].uvScale, 0.1f, 5.0f, 1.0f, "%.2f");
    R("Map B UV Offset X", &u_lmap_slots[1].uvOffsetX, -2.0f, 2.0f, 0.0f, "%.2f");
    R("Map B UV Offset Y", &u_lmap_slots[1].uvOffsetY, -2.0f, 2.0f, 0.0f, "%.2f");
    R("Map C UV Scale", &u_lmap_slots[2].uvScale, 0.1f, 5.0f, 1.0f, "%.2f");
    R("Map C UV Offset X", &u_lmap_slots[2].uvOffsetX, -2.0f, 2.0f, 0.0f, "%.2f");
    R("Map C UV Offset Y", &u_lmap_slots[2].uvOffsetY, -2.0f, 2.0f, 0.0f, "%.2f");
    R("Map Freeze Time", &u_lmap_freeze_time, 0.0f, 300.0f, 0.0f, "%.2f s");
    R("Map B Freeze Time", &u_lmap_slots[1].freezeTime, 0.0f, 300.0f, 0.0f, "%.2f s");
    R("Map C Freeze Time", &u_lmap_slots[2].freezeTime, 0.0f, 300.0f, 0.0f, "%.2f s");
    R("Media Playback Speed", &u_media_playback_speed, 0.1f, 8.0f, 1.0f, "%.2fx");
    R("Media Time Offset", &u_media_time_offset, -120.0f, 120.0f, 0.0f, "%.2f s");
    R("Gravity Speed", &u_gravity_speed, -10.0f, 10.0f, 10.0f, "%.2f");
    R("Fractal Flow", &u_flow_speed, 0.0f, 20.0f, 3.0f, "%.2f");
    R("Flow Dir X", &u_flow_x, -10.0f, 10.0f, 0.0f, "%.2f");
    R("Flow Dir Y", &u_flow_y, -10.0f, 10.0f, -1.0f, "%.2f");
    R("Flow Dir Z", &u_flow_z, -10.0f, 10.0f, 0.0f, "%.2f");
    R("Fractal Loop Seconds", &u_fractal_loop_seconds, 2.0f, 30.0f, 8.0f, "%.1f s");
    R("Fractal Affect Size", &u_fractal_affect_size, 0.0f, 2.0f, 0.0f, "%.2f");
    R("Fractal Affect Opacity", &u_fractal_affect_opacity, 0.0f, 1.0f, 0.0f, "%.2f");
    R("Motion Blur Shutter", &u_motion_blur_shutter, 0.0f, 2.0f, 1.0f, "%.2f");
    R("Noise Scale", &u_noise_scale, 0.0001f, 0.01f, 0.006f, "%.4f");
    R("Base Displace", &u_frac_displace, 0.0f, 300.0f, 0.0f, "%.1f");
    R("React: Fractal", &u_react_frac, 0.0f, 200.0f, 0.0f, "%.1f");
    R("Base Jitter (Static)", &u_base_jitter, 0.0f, 20.0f, 0.0f, "%.2f");
    R("React: Jitter (Audio)", &u_react_jitter, 0.0f, 60.0f, 0.0f, "%.2f");
    R("Disperse Amount", &u_disperse_amount, 0.0f, 500.0f, 0.0f, "%.1f");
    R("Twist Amount", &u_twist_amount, -360.0f, 360.0f, 0.0f, "%.1f deg");
    R("Wind X", &u_wind_x, -500.0f, 500.0f, 0.0f, "%.1f /s");
    R("Wind Y", &u_wind_y, -500.0f, 500.0f, 0.0f, "%.1f /s");
    R("Wind Z", &u_wind_z, -500.0f, 500.0f, 0.0f, "%.1f /s");
    R("Fluid Strength", &u_fluid_strength, 0.0f, 400.0f, 60.0f, "%.1f");
    R("Fluid Swirl", &u_fluid_swirl, 0.0f, 3.0f, 1.0f, "%.2f");
    R("Sphere Radius", &u_sph_radius, 0.0f, 600.0f, 290.0f, "%.1f");
    R("Sphere Feather", &u_sph_feather, 1.0f, 300.0f, 150.0f, "%.1f");
    R("React: Sphere", &u_react_sph, 0.0f, 150.0f, 0.0f, "%.1f");
    R("Audio Sense", &u_audio_sense, 0.1f, 5.0f, 2.0f, "%.2f");
    R("Camera Pos X", &u_cam_pos_x, -3000.0f, 3000.0f, 0.0f, "%.1f");
    R("Camera Pos Y", &u_cam_pos_y, -3000.0f, 3000.0f, 0.0f, "%.1f");
    R("Camera Pos Z", &u_cam_pos_z, -3000.0f, 3000.0f, DEFAULT_CAM_POS_Z, "%.1f");
    R("Camera FOV", &u_cam_fov, 10.0f, 120.0f, 45.0f, "%.1f deg");
    R("Camera Roll", &u_cam_roll, -180.0f, 180.0f, 0.0f, "%.1f deg");
    R("DOF Focus Distance", &u_cam_focus_dist, 10.0f, 4000.0f, DEFAULT_CAM_POS_Z, "%.1f");
    R("DOF Aperture", &u_cam_aperture, 0.0f, 100.0f, 15.0f, "%.1f");
    R("Vis Near Vanish", &u_vis_near_vanish, 0.0f, 2000.0f, 20.0f, "%.1f");
    R("Vis Near Fade", &u_vis_near_fade, 0.0f, 3000.0f, 100.0f, "%.1f");
    R("Vis Far Fade", &u_vis_far_fade, 50.0f, 8000.0f, 1500.0f, "%.1f");
    R("Vis Far Vanish", &u_vis_far_vanish, 100.0f, 10000.0f, 3000.0f, "%.1f");
    R("Light 1 Intensity", &g_SceneLights[0].intensity, 0.0f, 5.0f, 1.8f, "%.2f");
    R("Ambient Intensity", &u_ambient_intensity, 0.0f, 2.0f, 0.18f, "%.2f");
    R("Color Hue (H)", &u_pt_hue, 0.0f, 360.0f, 0.0f, "%.1f deg");
    R("Color Saturation (S)", &u_pt_sat, 0.0f, 100.0f, 0.0f, "%.1f%%");
    R("Color Brightness (V)", &u_pt_val, 0.0f, 100.0f, 100.0f, "%.1f%%");
    R("Color Alpha (A)", &u_pt_alpha, 0.0f, 100.0f, 100.0f, "%.1f%%");
    R("Master Gamma", &u_gamma, 0.1f, 3.0f, 1.0f, "%.2f");
    R("Glow Intensity", &u_glow_int, 0.0f, 10.0f, 0.0f, "%.2f");
    R("Shadow Opacity", &u_shadow_opacity, 0.0f, 2.0f, 0.0f, "%.2f");
    R("Chromatic Shift (1=None, 20=Max)", &u_chroma_shift, 1.0f, 20.0f, 5.5f, "%.2f");
    R("Media Opacity", &u_bg_img_alpha, 0.0f, 1.0f, 1.0f, "%.2f");
}

inline std::string SerializeCurrentStateToString() {
    EnsureActiveFormLayerValid();
    SyncGlobalsToFormLayer(g_FormLayers[active_form_layer_idx]);
    std::ostringstream f;
    f << "Audio_Path = " << loadedAudioPath << "\n";
    f << "Bg_Image_Path = " << loadedBgPath << "\n";
    f << "Bg_Video_Path = " << loadedBgVideoPath << "\n";
    f << "Obj_File_Path = " << u_obj_file_path << "\n";
    f << "LMap_Custom_Path = " << u_lmap_custom_path << "\n";
    f << "Sprite_File_Path = " << u_sprite_file_path << "\n";
    f << "Text_Content = " << EscapeSingleLineText(u_text_content) << "\n";
    f << "Text_Font_Name = " << EscapeSingleLineText(u_text_font_name) << "\n";
    f << "Text_Bold = " << (u_text_bold ? 1 : 0) << "\n";
    f << "Text_Font_Size = " << u_text_font_size << "\n";
    f << "Text_Letter_Spacing = " << u_text_letter_spacing << "\n";
    f << "Text_Line_Spacing = " << u_text_line_spacing << "\n";
    f << "Text_Align = " << u_text_align << "\n";
    f << "Bg_UV_Min_X = " << u_bg_uv_min[0] << "\n"; f << "Bg_UV_Min_Y = " << u_bg_uv_min[1] << "\n";
    f << "Bg_UV_Max_X = " << u_bg_uv_max[0] << "\n"; f << "Bg_UV_Max_Y = " << u_bg_uv_max[1] << "\n";
    f << "Bg_Fit_Mode = " << u_bg_fit_mode << "\n"; f << "Time_Format = " << u_time_format_idx << "\n";
    f << "BPM = " << u_bpm << "\n";
    f << "Timeline_Grid_Mode = " << u_timeline_grid_mode << "\n";
    f << "Snap_Enabled = " << (u_snap_enabled ? 1 : 0) << "\n";
    f << "Snap_Mode_Idx = " << u_snap_mode_idx << "\n";
    f << "Loop_Enabled = " << (u_loop_enabled ? 1 : 0) << "\n";
    f << "Loop_Start = " << u_loop_start_sec << "\n";
    f << "Loop_End = " << u_loop_end_sec << "\n";
    f << "App_Theme = " << u_app_theme << "\n";
    f << "App_Language = " << u_app_language << "\n";
    f << "Spacebar_Behavior = " << u_spacebar_behavior << "\n";
    f << "Gpu_Perf_Profile = " << u_gpu_perf_profile << "\n";
    f << "Preview_Res_Scale = " << u_preview_res_scale << "\n";
    f << "Adaptive_Res = " << (u_adaptive_res ? 1 : 0) << "\n";
    f << "Preview_Glow_Scale = " << u_preview_glow_scale << "\n";
    f << "Preview_Particle_Density = " << u_preview_particle_density << "\n";
    f << "Preview_Fps_Limit = " << u_preview_fps_limit << "\n";
    f << "Vsync_Enabled = " << (u_vsync_enabled ? 1 : 0) << "\n";
    f << "Idle_Throttle = " << (u_idle_throttle ? 1 : 0) << "\n";
    f << "Cpu_Core_Limit = " << u_cpu_core_limit_idx << "\n";
    f << "Process_Priority = " << u_process_priority_idx << "\n";
    f << "Show_Perf_Hud = " << (u_show_perf_hud ? 1 : 0) << "\n";
    f << "Render_Backend = " << u_render_backend_idx << "\n";
    f << "Render_Chroma = " << u_render_chroma_idx << "\n";
    f << "Render_Aspect = " << u_render_aspect_idx << "\n";
    f << "Render_Custom_W = " << u_render_custom_w << "\n";
    f << "Render_Custom_H = " << u_render_custom_h << "\n";
    f << "Render_W = " << target_render_w << "\n"; f << "Render_FPS = " << target_render_fps << "\n";
    f << "Render_Format = " << u_render_format_idx << "\n"; f << "Ortho_Blend = " << u_ortho_blend << "\n";
    f << "Aspect_Ratio = " << u_aspect_ratio_idx << "\n";
    f << "Custom_Aspect_W = " << u_custom_aspect_w << "\n";
    f << "Custom_Aspect_H = " << u_custom_aspect_h << "\n";
    f << "Base_Form_Type = " << u_base_form_type << "\n";
    f << "Particles_X = " << u_form_particles_x << "\n";
    f << "Particles_Y = " << u_form_particles_y << "\n";
    f << "Particles_Z = " << u_form_particles_z << "\n";
    f << "Size_X = " << u_form_size_x << "\n";
    f << "Size_Y = " << u_form_size_y << "\n";
    f << "Size_Z = " << u_form_size_z << "\n";
    f << "Form_Sphere_Radius = " << u_form_sphere_radius << "\n";
    f << "Form_Sphere_Hollow = " << u_form_sphere_hollow << "\n";
    f << "Form_Strings_Density = " << u_form_strings_density << "\n";
    f << "Form_Strings_Axis = " << u_form_strings_axis << "\n";
    f << "Obj_Scale = " << u_obj_scale << "\n";
    f << "LMap_Source_Mode = " << u_lmap_source_mode << "\n";
    f << "LMap_Axis = " << u_lmap_axis << "\n";
    f << "LMap_Color_En = " << (u_lmap_color_en ? 1 : 0) << "\n";
    f << "LMap_Color_Strength = " << u_lmap_color_strength << "\n";
    f << "LMap_Size_En = " << (u_lmap_size_en ? 1 : 0) << "\n";
    f << "LMap_Size_Strength = " << u_lmap_size_strength << "\n";
    f << "LMap_Disp_En = " << (u_lmap_disp_en ? 1 : 0) << "\n";
    f << "LMap_Disp_Bipolar = " << (u_lmap_disp_bipolar ? 1 : 0) << "\n";
    f << "LMap_Disp_X = " << u_lmap_disp_x << "\n";
    f << "LMap_Disp_Y = " << u_lmap_disp_y << "\n";
    f << "LMap_Disp_Z = " << u_lmap_disp_z << "\n";
    f << "LMap_Fractal_En = " << (u_lmap_fractal_en ? 1 : 0) << "\n";
    f << "LMap_Fractal_Strength = " << u_lmap_fractal_strength << "\n";
    f << "LMap_Invert_Luma = " << (u_lmap_invert_luma ? 1 : 0) << "\n";
    f << "LMap_UV_Scale = " << u_lmap_uv_scale << "\n";
    f << "LMap_UV_Offset_X = " << u_lmap_uv_offset_x << "\n";
    f << "LMap_UV_Offset_Y = " << u_lmap_uv_offset_y << "\n";
    f << "Pos_X = " << u_pos_x << "\n"; f << "Pos_Y = " << u_pos_y << "\n"; f << "Zoom = " << u_zoom << "\n";
    f << "Rot_X = " << u_rot_x << "\n"; f << "Rot_Y = " << u_rot_y << "\n"; f << "Rot_Z = " << u_rot_z << "\n";
    f << "Cam_Pos_X = " << u_cam_pos_x << "\n"; f << "Cam_Pos_Y = " << u_cam_pos_y << "\n"; f << "Cam_Pos_Z = " << u_cam_pos_z << "\n";
    f << "Cam_Target_X = " << u_cam_target_x << "\n"; f << "Cam_Target_Y = " << u_cam_target_y << "\n"; f << "Cam_Target_Z = " << u_cam_target_z << "\n";
    f << "Cam_FOV = " << u_cam_fov << "\n"; f << "Cam_Roll = " << u_cam_roll << "\n";
    f << "Cam_Near = " << u_cam_near << "\n"; f << "Cam_Far = " << u_cam_far << "\n";
    f << "Cam_DOF_Enabled = " << (u_cam_dof_enabled ? 1 : 0) << "\n";
    f << "Cam_Focus_Dist = " << u_cam_focus_dist << "\n";
    f << "Cam_Aperture = " << u_cam_aperture << "\n";
    f << "Cam_DOF_Blur_Scale = " << u_cam_dof_blur_scale << "\n";
    f << "Cam_Parent_Layer_Id = " << u_cam_parent_layer_id << "\n";
    f << "Pt_Size = " << u_pt_size << "\n"; f << "Core_Ratio = " << u_core_ratio << "\n";
    f << "Particle_Type = " << u_particle_type << "\n";
    f << "Particle_Feather = " << u_particle_feather << "\n";
    f << "Particle_Size_Rand = " << u_particle_size_random << "\n";
    f << "Particle_Opac_Rand = " << u_particle_opacity_random << "\n";
    f << "Particle_Rotation = " << u_particle_rotation << "\n";
    f << "Particle_Rot_Rand = " << u_particle_rot_random << "\n";
    f << "Glow_Mode = " << u_glow_mode << "\n"; f << "Glow_Rad = " << u_glow_rad << "\n";
    f << "Glow_Int = " << u_glow_int << "\n"; f << "Shadow_Opacity = " << u_shadow_opacity << "\n";
    f << "White_Hot_Mix = " << u_white_hot_mix << "\n"; f << "Chroma_Shift = " << u_chroma_shift << "\n";
    f << "Form_Generation_Mode = " << u_form_generation_mode << "\n"; f << "Fractal_Type = " << u_fractal_type << "\n";
    f << "Base_Jitter = " << u_base_jitter << "\n";
    f << "React_Jitter = " << u_react_jitter << "\n";
    f << "Noise_Scale = " << u_noise_scale << "\n";
    f << "Flow_Speed = " << u_flow_speed << "\n"; f << "Flow_X = " << u_flow_x << "\n";
    f << "Flow_Y = " << u_flow_y << "\n"; f << "Flow_Z = " << u_flow_z << "\n";
    f << "Sph_Radius = " << u_sph_radius << "\n"; f << "Sph_Feather = " << u_sph_feather << "\n";
    f << "Frac_Displace = " << u_frac_displace << "\n"; f << "React_Frac = " << u_react_frac << "\n";
    f << "React_Sph = " << u_react_sph << "\n";
    f << "Disperse_Amount = " << u_disperse_amount << "\n";
    f << "Disperse_Seed = " << u_disperse_seed << "\n";
    f << "Disperse_LMap_Str = " << u_disperse_lmap_strength << "\n";
    f << "Twist_Amount = " << u_twist_amount << "\n";
    f << "Twist_Axis = " << u_twist_axis << "\n";
    f << "Kaleido_Mode = " << u_kaleido_mode << "\n";
    f << "Kaleido_Off_X = " << u_kaleido_offset_x << "\n";
    f << "Kaleido_Off_Y = " << u_kaleido_offset_y << "\n";
    f << "Kaleido_Off_Z = " << u_kaleido_offset_z << "\n";
    for (int s = 0; s < MAX_SPHERICAL_FIELDS; ++s) {
        f << "SF_" << s << "_En = " << (g_SphericalFields[s].enabled ? 1 : 0) << "\n";
        f << "SF_" << s << "_X = " << g_SphericalFields[s].posX << "\n";
        f << "SF_" << s << "_Y = " << g_SphericalFields[s].posY << "\n";
        f << "SF_" << s << "_Z = " << g_SphericalFields[s].posZ << "\n";
        f << "SF_" << s << "_Rad = " << g_SphericalFields[s].radius << "\n";
        f << "SF_" << s << "_Str = " << g_SphericalFields[s].strength << "\n";
        f << "SF_" << s << "_Fea = " << g_SphericalFields[s].feather << "\n";
    }
    f << "Audio_Map_Axis = " << u_audio_map_axis << "\n";
    f << "Audio_Freq_Min = " << u_audio_freq_min << "\n";
    f << "Audio_Freq_Max = " << u_audio_freq_max << "\n";
    f << "Audio_Tgt_Disp = " << u_audio_target_displace << "\n";
    f << "Audio_Tgt_Size = " << u_audio_target_size << "\n";
    f << "Audio_Tgt_Opac = " << u_audio_target_opacity << "\n";
    f << "Audio_Tgt_Disperse = " << u_audio_target_disperse << "\n";
    f << "Wind_X = " << u_wind_x << "\n";
    f << "Wind_Y = " << u_wind_y << "\n";
    f << "Wind_Z = " << u_wind_z << "\n";
    f << "Wind_Affect_Disperse = " << u_wind_affect_disperse << "\n";
    f << "Fluid_Enabled = " << (u_fluid_enabled ? 1 : 0) << "\n";
    f << "Fluid_Strength = " << u_fluid_strength << "\n";
    f << "Fluid_Scale = " << u_fluid_scale << "\n";
    f << "Fluid_Speed = " << u_fluid_speed << "\n";
    f << "Fluid_Swirl = " << u_fluid_swirl << "\n";
    f << "Layer_Pos_X = " << u_layer_pos_x << "\n";
    f << "Layer_Pos_Y = " << u_layer_pos_y << "\n";
    f << "Layer_Pos_Z = " << u_layer_pos_z << "\n";
    f << "Layer_Rot_X = " << u_layer_rot_x << "\n";
    f << "Layer_Rot_Y = " << u_layer_rot_y << "\n";
    f << "Layer_Rot_Z = " << u_layer_rot_z << "\n";
    f << "Layer_Scale = " << u_layer_scale << "\n";
    f << "Layer_Glow_Weight = " << u_layer_glow_weight << "\n";
    f << "Ambient_Int = " << u_ambient_intensity << "\n";
    f << "Ambient_R = " << u_ambient_color[0] << "\n";
    f << "Ambient_G = " << u_ambient_color[1] << "\n";
    f << "Ambient_B = " << u_ambient_color[2] << "\n";
    f << "Shadowlets_En = " << (u_shadowlets_enabled ? 1 : 0) << "\n";
    f << "Shadowlets_Op = " << u_shadowlets_opacity << "\n";
    f << "Shadowlets_Rad = " << u_shadowlets_radius << "\n";
    f << "Shadowlets_R = " << u_shadowlets_color[0] << "\n";
    f << "Shadowlets_G = " << u_shadowlets_color[1] << "\n";
    f << "Shadowlets_B = " << u_shadowlets_color[2] << "\n";
    f << "Vis_Enabled = " << (u_vis_enabled ? 1 : 0) << "\n";
    f << "Vis_Near_Vanish = " << u_vis_near_vanish << "\n";
    f << "Vis_Near_Fade = " << u_vis_near_fade << "\n";
    f << "Vis_Far_Fade = " << u_vis_far_fade << "\n";
    f << "Vis_Far_Vanish = " << u_vis_far_vanish << "\n";
    f << "Vis_Far_Fog = " << (u_vis_far_color_fog ? 1 : 0) << "\n";
    f << "Vis_Fog_R = " << u_vis_fog_color[0] << "\n";
    f << "Vis_Fog_G = " << u_vis_fog_color[1] << "\n";
    f << "Vis_Fog_B = " << u_vis_fog_color[2] << "\n";
    for (int l = 0; l < MAX_SCENE_LIGHTS; ++l) {
        const auto& lt = g_SceneLights[l];
        f << "Light_" << l << "_En = " << (lt.enabled ? 1 : 0) << "\n";
        f << "Light_" << l << "_Type = " << lt.type << "\n";
        f << "Light_" << l << "_X = " << lt.posX << "\n";
        f << "Light_" << l << "_Y = " << lt.posY << "\n";
        f << "Light_" << l << "_Z = " << lt.posZ << "\n";
        f << "Light_" << l << "_TX = " << lt.targetX << "\n";
        f << "Light_" << l << "_TY = " << lt.targetY << "\n";
        f << "Light_" << l << "_TZ = " << lt.targetZ << "\n";
        f << "Light_" << l << "_R = " << lt.color[0] << "\n";
        f << "Light_" << l << "_G = " << lt.color[1] << "\n";
        f << "Light_" << l << "_B = " << lt.color[2] << "\n";
        f << "Light_" << l << "_Int = " << lt.intensity << "\n";
        f << "Light_" << l << "_Fall = " << lt.falloffDist << "\n";
        f << "Light_" << l << "_Cone = " << lt.spotConeAngle << "\n";
        f << "Light_" << l << "_Fea = " << lt.spotFeather << "\n";
    }
    SyncActiveCompFromGlobals();
    const auto& mainLayers = g_Compositions[0].layers;
    f << "FormLayer_Count = " << mainLayers.size() << "\n";
    f << "Active_FormLayer = " << g_Compositions[0].activeLayerIdx << "\n";
    for (size_t li = 0; li < mainLayers.size(); ++li) {
        SerializeFormLayerBlock(f, mainLayers[li], (int)li);
    }
    f << "Comp_Count = " << g_Compositions.size() << "\n";
    f << "Active_Comp = " << g_ActiveCompIdx << "\n";
    for (size_t ci = 1; ci < g_Compositions.size(); ++ci) {
        const auto& pc = g_Compositions[ci];
        std::string cp = "PC_" + std::to_string(ci) + "_";
        f << cp << "Id = " << pc.compId << "\n";
        f << cp << "Name = " << EscapeSingleLineText(pc.name) << "\n";
        f << cp << "ActiveL = " << pc.activeLayerIdx << "\n";
        f << cp << "LCount = " << pc.layers.size() << "\n";
        for (size_t li = 0; li < pc.layers.size(); ++li) {
            SerializeFormLayerBlockWithPrefix(f, pc.layers[li], cp + "L_" + std::to_string(li) + "_");
        }
    }
    f << "Color_R = " << u_color[0] << "\n"; f << "Color_G = " << u_color[1] << "\n";
    f << "Color_B = " << u_color[2] << "\n"; f << "Color_A = " << u_color[3] << "\n";
    f << "Pt_Hue = " << u_pt_hue << "\n"; f << "Pt_Sat = " << u_pt_sat << "\n";
    f << "Pt_Val = " << u_pt_val << "\n"; f << "Pt_Alpha = " << u_pt_alpha << "\n";
    f << "React_Hue = " << u_react_hue << "\n"; f << "React_Sat = " << u_react_sat << "\n";
    f << "React_Val = " << u_react_val << "\n"; f << "React_Alpha = " << u_react_alpha << "\n";
    f << "React_Gamma = " << u_react_gamma << "\n";
    f << "Gamma = " << u_gamma << "\n";
    f << "Bg_Color_R = " << u_bg_color[0] << "\n"; f << "Bg_Color_G = " << u_bg_color[1] << "\n";
    f << "Bg_Color_B = " << u_bg_color[2] << "\n"; f << "Bg_Color_A = " << u_bg_color[3] << "\n";
    f << "Bg_Gamma = " << u_bg_gamma << "\n"; f << "Bg_Image_Alpha = " << u_bg_img_alpha << "\n";
    f << "Bg_Blend_Mode = " << u_bg_blend_mode << "\n";
    f << "ModRoute_Count = " << g_ModulationRoutes.size() << "\n";
    for (size_t r = 0; r < g_ModulationRoutes.size(); ++r) {
        const auto& mr = g_ModulationRoutes[r];
        f << "ModRoute_" << r << "_Src = " << mr.source << "\n";
        f << "ModRoute_" << r << "_Tgt = " << EscapeSingleLineText(mr.targetParamId) << "\n";
        f << "ModRoute_" << r << "_Amt = " << mr.amount << "\n";
        f << "ModRoute_" << r << "_Bip = " << (mr.bipolar ? 1 : 0) << "\n";
        f << "ModRoute_" << r << "_Sm = " << mr.smoothing << "\n";
        f << "ModRoute_" << r << "_En = " << (mr.enabled ? 1 : 0) << "\n";
    }
    f << "Expr_Count = " << g_ParamExpressions.size() << "\n";
    for (size_t e = 0; e < g_ParamExpressions.size(); ++e) {
        const auto& ex = g_ParamExpressions[e];
        f << "Expr_" << e << "_Param = " << EscapeSingleLineText(ex.paramName) << "\n";
        f << "Expr_" << e << "_En = " << (ex.enabled ? 1 : 0) << "\n";
        f << "Expr_" << e << "_Code = " << EscapeSingleLineText(ex.code) << "\n";
    }
    f << "Audio_Sense = " << u_audio_sense << "\n";
    f << "Audio_Detect_Mode = " << u_audio_detect_mode << "\n";
    f << "Gravity_Speed = " << u_gravity_speed << "\n";
    f << "Monitor_Vst_Audio = " << (u_monitor_vst_audio ? 1 : 0) << "\n";
    f << "Flt_Type = " << u_flt_type << "\n"; f << "Flt_Slope = " << u_flt_slope << "\n";
    f << "Flt_Cutoff = " << u_eq_fc << "\n"; f << "Flt_Q = " << u_eq_q << "\n"; f << "Flt_Drive = " << u_flt_drive_db << "\n";
    for (int s = 0; s < MAX_VST_SLOTS; ++s) {
        f << "VST_Slot_" << s << "_Path = " << g_VstSlots[s].path << "\n";
        f << "VST_Slot_" << s << "_Mix = " << g_VstSlots[s].mix << "\n";
        f << "VST_Slot_" << s << "_On = " << (g_VstSlots[s].enabled ? 1 : 0) << "\n";
    }
    f << "Dyn_Mode = " << u_dyn_mode << "\n"; f << "Dyn_Gain = " << u_dyn_gain_db << "\n";
    f << "Dyn_Sat = " << u_dyn_sat_db << "\n"; f << "Lim_Ceil = " << u_lim_ceiling_db << "\n";
    f << "Dyn_Thres = " << u_dyn_thres_db << "\n"; f << "Dyn_Knee = " << u_dyn_knee << "\n";
    f << "Dyn_Ratio = " << u_dyn_ratio << "\n"; f << "Lim_Att = " << u_lim_attack_ms << "\n";
    f << "Lim_Rel = " << u_lim_release_ms << "\n"; f << "Dyn_Sustain = " << u_dyn_sustain_ms << "\n";
    f << "Dyn_Curve = " << u_dyn_curve << "\n"; f << "Dyn_Gate_Rel = " << u_dyn_gate_rel_ms << "\n";
    f << "Dyn_Gate_Gain = " << u_dyn_gate_gain_db << "\n"; f << "Dyn_Gate_Thres = " << u_dyn_gate_thres_db << "\n";
    return f.str();
}

inline std::string SerializeTimelineStateToString() {
    std::ostringstream f;
    f << "Timeline_Track_Count = " << g_PlaylistTracks.size() << "\n";
    for (size_t i = 0; i < g_PlaylistTracks.size(); ++i) {
        const auto& tr = g_PlaylistTracks[i];
        f << "TL_Track_" << i << "_Name = " << tr.name << "\n";
        f << "TL_Track_" << i << "_Mute = " << (tr.muted ? 1 : 0) << "\n";
        f << "TL_Track_" << i << "_Solo = " << (tr.solo ? 1 : 0) << "\n";
        f << "TL_Track_" << i << "_Disabled = " << (tr.disabled ? 1 : 0) << "\n";
        f << "TL_Track_" << i << "_Height = " << tr.height << "\n";
        f << "TL_Track_" << i << "_Grouped = " << (tr.groupedWithAbove ? 1 : 0) << "\n";
        f << "TL_Track_" << i << "_Collapsed = " << (tr.groupCollapsed ? 1 : 0) << "\n";
        f << "TL_Track_" << i << "_CustomName = " << (tr.hasCustomName ? 1 : 0) << "\n";
    }
    f << "Timeline_Clip_Count = " << g_PlaylistClips.size() << "\n";
    for (size_t i = 0; i < g_PlaylistClips.size(); ++i) {
        const auto& c = g_PlaylistClips[i];
        f << "TL_Clip_" << i << "_Track = " << c.trackIdx << "\n";
        f << "TL_Clip_" << i << "_Type = " << c.clipType << "\n";
        f << "TL_Clip_" << i << "_Name = " << c.name << "\n";
        f << "TL_Clip_" << i << "_Media = " << c.mediaPath << "\n";
        f << "TL_Clip_" << i << "_Start = " << c.startTimeSec << "\n";
        f << "TL_Clip_" << i << "_Dur = " << c.durationSec << "\n";
        f << "TL_Clip_" << i << "_Offset = " << c.sourceOffsetSec << "\n";
        if (c.origMediaDurationSec > 0.01f) {
            f << "TL_Clip_" << i << "_OrigDur = " << c.origMediaDurationSec << "\n";
        }
        f << "TL_Clip_" << i << "_Gain = " << c.gain << "\n";
        f << "TL_Clip_" << i << "_Mute = " << (c.muted ? 1 : 0) << "\n";
        f << "TL_Clip_" << i << "_Color = " << (unsigned int)c.color << "\n";
        if (c.linkedLayerId > 0) {
            f << "TL_Clip_" << i << "_LayerId = " << c.linkedLayerId << "\n";
            f << "TL_Clip_" << i << "_CompId = " << c.linkedCompId << "\n";
        }
        if (c.clipType == CLIP_AUTOMATION) {
            f << "TL_Clip_" << i << "_Param = " << c.targetParamName << "\n";
            f << "TL_Clip_" << i << "_Min = " << c.paramMin << "\n";
            f << "TL_Clip_" << i << "_Max = " << c.paramMax << "\n";
            f << "TL_Clip_" << i << "_AutoGrp = " << c.autoGroupId << "\n";
            f << "TL_Clip_" << i << "_OutMin = " << c.autoMinNorm << "\n";
            f << "TL_Clip_" << i << "_OutMax = " << c.autoMaxNorm << "\n";
            f << "TL_Clip_" << i << "_PtCount = " << c.points.size() << "\n";
            for (size_t p = 0; p < c.points.size(); ++p) {
                const auto& pt = c.points[p];
                f << "TL_Clip_" << i << "_Pt_" << p << " = " << pt.timeOffsetSec << " " << pt.valueNorm << " " << pt.tension << " " << pt.mode << "\n";
            }
        }
    }
    return f.str();
}

// ====================================================================================
// --- [핵심 수정: struct 띄어쓰기 복구] Ctrl+Z / Ctrl+Y 통합 Undo / Redo 히스토리 엔진 ---
// ====================================================================================
struct UndoStateSnapshot {
    std::string paramState;
    std::vector<PlaylistTrack> tracks;
    std::vector<PlaylistClip> clips;
};

inline std::vector<UndoStateSnapshot> g_UndoStack;
inline std::vector<UndoStateSnapshot> g_RedoStack;

inline UndoStateSnapshot CaptureUndoSnapshot() {
    return { SerializeCurrentStateToString(), g_PlaylistTracks, g_PlaylistClips };
}

inline bool IsSameUndoSnapshot(const UndoStateSnapshot& a, const UndoStateSnapshot& b) {
    if (a.paramState != b.paramState) return false;
    if (a.tracks.size() != b.tracks.size() || a.clips.size() != b.clips.size()) return false;
    for (size_t i = 0; i < a.tracks.size(); ++i) {
        if (a.tracks[i].name != b.tracks[i].name || a.tracks[i].muted != b.tracks[i].muted ||
            a.tracks[i].solo != b.tracks[i].solo || a.tracks[i].disabled != b.tracks[i].disabled ||
            a.tracks[i].groupedWithAbove != b.tracks[i].groupedWithAbove ||
            a.tracks[i].groupCollapsed != b.tracks[i].groupCollapsed ||
            a.tracks[i].hasCustomName != b.tracks[i].hasCustomName) return false;
    }
    for (size_t i = 0; i < a.clips.size(); ++i) {
        const auto& ca = a.clips[i];
        const auto& cb = b.clips[i];
        if (ca.id != cb.id || ca.trackIdx != cb.trackIdx || ca.muted != cb.muted ||
            ca.linkedLayerId != cb.linkedLayerId || ca.linkedCompId != cb.linkedCompId ||
            ca.mediaPath != cb.mediaPath || std::abs(ca.gain - cb.gain) > 1e-4f ||
            std::abs(ca.startTimeSec - cb.startTimeSec) > 1e-4f ||
            std::abs(ca.durationSec - cb.durationSec) > 1e-4f ||
            std::abs(ca.sourceOffsetSec - cb.sourceOffsetSec) > 1e-4f ||
            ca.points.size() != cb.points.size()) return false;
        for (size_t p = 0; p < ca.points.size(); ++p) {
            if (std::abs(ca.points[p].timeOffsetSec - cb.points[p].timeOffsetSec) > 1e-4f ||
                std::abs(ca.points[p].valueNorm - cb.points[p].valueNorm) > 1e-4f ||
                std::abs(ca.points[p].tension - cb.points[p].tension) > 1e-4f ||
                ca.points[p].mode != cb.points[p].mode) return false;
        }
    }
    return true;
}

inline void ApplyParamStringInMemory(const std::string& stateText) {
    std::istringstream f(stateText);
    std::string line;
    int prevPx = u_form_particles_x, prevPy = u_form_particles_y, prevPz = u_form_particles_z;
    int prevFormType = u_base_form_type;
    float prevSx = u_form_size_x, prevSy = u_form_size_y;
    bool loadedHSVA = false;
    bool loadedMonitorVst = false;
    bool loadedFltType = false;
    bool loadedCamParams = false;
    bool loadedBaseForm = false;
    bool loadedLayerMap = false;
    bool loadedStage4Fields = false;
    bool loadedSphericalArray = false;
    bool loadedStage5Particles = false;
    bool loadedBuiltInText = false;
    bool loadedStage6Lights = false;
    bool loadedStage6Fluid = false;
    bool loadedMultiFormLayers = false;
    bool loadedModRoutes = false;
    bool loadedExpressions = false;
    bool loadedCompositions = false;
    int  parsedActiveLayerIdx = 0;
    int  parsedActiveCompIdx = 0;
    std::vector<FormLayer> parsedFormLayers;
    std::vector<SceneComposition> parsedPreComps;
    std::vector<ModulationRoute> parsedModRoutes;
    std::vector<ParamExpression> parsedExpressions;

    while (std::getline(f, line)) {
        size_t eqPos = line.find(" = ");
        if (eqPos == std::string::npos) continue;
        std::string key = line.substr(0, eqPos), valStr = line.substr(eqPos + 3);
        float value = (float)std::atof(valStr.c_str());

        // 1) UI / 앱 환경 / 성능 / 렌더링 설정
        if (key == "Bg_UV_Min_X") { u_bg_uv_min[0] = value; continue; }
        else if (key == "Bg_UV_Min_Y") { u_bg_uv_min[1] = value; continue; }
        else if (key == "Bg_UV_Max_X") { u_bg_uv_max[0] = value; continue; }
        else if (key == "Bg_UV_Max_Y") { u_bg_uv_max[1] = value; continue; }
        else if (key == "Bg_Fit_Mode") { u_bg_fit_mode = (int)value; continue; }
        else if (key == "Time_Format") { u_time_format_idx = (int)value; continue; }
        else if (key == "BPM") { u_bpm = std::clamp(value, 20.0f, 999.0f); continue; }
        else if (key == "Timeline_Grid_Mode") { u_timeline_grid_mode = (int)value; continue; }
        else if (key == "Snap_Enabled") { u_snap_enabled = ((int)value != 0); continue; }
        else if (key == "Snap_Mode_Idx") { u_snap_mode_idx = std::clamp((int)value, 0, 14); continue; }
        else if (key == "Loop_Enabled") { u_loop_enabled = ((int)value != 0); continue; }
        else if (key == "Loop_Start") { u_loop_start_sec = std::max(0.0f, value); continue; }
        else if (key == "Loop_End") { u_loop_end_sec = std::max(0.0f, value); continue; }
        else if (key == "App_Theme") { u_app_theme = std::clamp((int)value, 0, 1); ApplyStudioTheme(); continue; }
        else if (key == "App_Language") { u_app_language = std::clamp((int)value, 0, 1); continue; }
        else if (key == "Spacebar_Behavior") { u_spacebar_behavior = std::clamp((int)value, 0, 1); continue; }
        else if (key == "Gpu_Perf_Profile") { u_gpu_perf_profile = std::clamp((int)value, 0, 3); continue; }
        else if (key == "Preview_Res_Scale") { u_preview_res_scale = std::clamp((int)value, 0, 3); g_ActivePreviewScaleIdx = u_preview_res_scale; continue; }
        else if (key == "Adaptive_Res") { u_adaptive_res = ((int)value != 0); continue; }
        else if (key == "Preview_Glow_Scale") { u_preview_glow_scale = std::clamp((int)value, 0, 2); continue; }
        else if (key == "Preview_Particle_Density") { u_preview_particle_density = std::clamp((int)value, 0, 2); continue; }
        else if (key == "Preview_Fps_Limit") { u_preview_fps_limit = std::clamp((int)value, 0, 3); continue; }
        else if (key == "Vsync_Enabled") { u_vsync_enabled = ((int)value != 0); ApplyVsyncSetting(); continue; }
        else if (key == "Idle_Throttle") { u_idle_throttle = ((int)value != 0); continue; }
        else if (key == "Cpu_Core_Limit") { u_cpu_core_limit_idx = std::clamp((int)value, 0, 3); ApplyCpuResourceSettings(); continue; }
        else if (key == "Process_Priority") { u_process_priority_idx = std::clamp((int)value, 0, 2); ApplyCpuResourceSettings(); continue; }
        else if (key == "Show_Perf_Hud") { u_show_perf_hud = ((int)value != 0); continue; }
        else if (key == "Render_Backend") { u_render_backend_idx = std::clamp((int)value, 0, 1); if (u_render_backend_idx == 0) u_render_format_idx = 0; continue; }
        else if (key == "Render_Chroma") { u_render_chroma_idx = std::clamp((int)value, 0, 1); continue; }
        else if (key == "Render_Aspect") { u_render_aspect_idx = std::clamp((int)value, 0, 4); continue; }
        else if (key == "Render_Custom_W") { u_render_custom_w = std::clamp((int)value, MIN_CUSTOM_RES, MAX_CUSTOM_RES); continue; }
        else if (key == "Render_Custom_H") { u_render_custom_h = std::clamp((int)value, MIN_CUSTOM_RES, MAX_CUSTOM_RES); continue; }
        else if (key == "Ortho_Blend") { u_ortho_blend = value; continue; }
        else if (key == "Aspect_Ratio") { u_aspect_ratio_idx = (int)value; continue; }
        else if (key == "Custom_Aspect_W") { u_custom_aspect_w = std::clamp((int)value, MIN_CUSTOM_RES, MAX_CUSTOM_RES); continue; }
        else if (key == "Custom_Aspect_H") { u_custom_aspect_h = std::clamp((int)value, MIN_CUSTOM_RES, MAX_CUSTOM_RES); continue; }

        // 2) Base Form / Transform / 3D Camera & DOF
        if (key == "Base_Form_Type") { u_base_form_type = std::clamp((int)value, (int)FORM_BOX_GRID, (int)FORM_OBJ_MODEL); loadedBaseForm = true; continue; }
        else if (key == "Particles_X") { u_form_particles_x = std::clamp((int)value, 1, 1000); continue; }
        else if (key == "Particles_Y") { u_form_particles_y = std::clamp((int)value, 1, 1000); continue; }
        else if (key == "Particles_Z") { u_form_particles_z = std::clamp((int)value, 1, 500); continue; }
        else if (key == "Size_X" || key == "Form_Size_X") { u_form_size_x = value; continue; }
        else if (key == "Size_Y" || key == "Form_Size_Y") { u_form_size_y = value; continue; }
        else if (key == "Size_Z" || key == "Form_Size_Z") { u_form_size_z = value; continue; }
        else if (key == "Form_Sphere_Radius") { u_form_sphere_radius = std::clamp(value, 10.0f, 2000.0f); continue; }
        else if (key == "Form_Sphere_Hollow") { u_form_sphere_hollow = std::clamp(value, 0.0f, 1.0f); continue; }
        else if (key == "Form_Strings_Density") { u_form_strings_density = std::clamp(value, 1.0f, 16.0f); continue; }
        else if (key == "Form_Strings_Axis") { u_form_strings_axis = std::clamp((int)value, 0, 1); continue; }
        else if (key == "Obj_Scale") { u_obj_scale = std::clamp(value, 10.0f, 3000.0f); continue; }
        else if (key == "Pos_X") { u_pos_x = value; continue; }
        else if (key == "Pos_Y") { u_pos_y = value; continue; }
        else if (key == "Zoom") { u_zoom = value; continue; }
        else if (key == "Rot_X") { u_rot_x = value; continue; }
        else if (key == "Rot_Y") { u_rot_y = value; continue; }
        else if (key == "Rot_Z") { u_rot_z = value; continue; }
        else if (key == "Cam_Pos_X") { u_cam_pos_x = value; loadedCamParams = true; continue; }
        else if (key == "Cam_Pos_Y") { u_cam_pos_y = value; loadedCamParams = true; continue; }
        else if (key == "Cam_Pos_Z") { u_cam_pos_z = value; loadedCamParams = true; continue; }
        else if (key == "Cam_Target_X") { u_cam_target_x = value; loadedCamParams = true; continue; }
        else if (key == "Cam_Target_Y") { u_cam_target_y = value; loadedCamParams = true; continue; }
        else if (key == "Cam_Target_Z") { u_cam_target_z = value; loadedCamParams = true; continue; }
        else if (key == "Cam_FOV") { u_cam_fov = std::clamp(value, 10.0f, 120.0f); loadedCamParams = true; continue; }
        else if (key == "Cam_Roll") { u_cam_roll = std::clamp(value, -180.0f, 180.0f); loadedCamParams = true; continue; }
        else if (key == "Cam_Near") { u_cam_near = std::clamp(value, 0.1f, 500.0f); loadedCamParams = true; continue; }
        else if (key == "Cam_Far") { u_cam_far = std::clamp(value, 100.0f, 20000.0f); loadedCamParams = true; continue; }
        else if (key == "Cam_DOF_Enabled") { u_cam_dof_enabled = ((int)value != 0); loadedCamParams = true; continue; }
        else if (key == "Cam_Focus_Dist") { u_cam_focus_dist = std::clamp(value, 1.0f, 10000.0f); loadedCamParams = true; continue; }
        else if (key == "Cam_Aperture") { u_cam_aperture = std::clamp(value, 0.0f, 100.0f); loadedCamParams = true; continue; }
        else if (key == "Cam_DOF_Blur_Scale") { u_cam_dof_blur_scale = std::clamp(value, 0.1f, 4.0f); loadedCamParams = true; continue; }
        else if (key == "Cam_Parent_Layer_Id") { u_cam_parent_layer_id = (int)value; loadedCamParams = true; continue; }

        // 2.5) Layer Maps & Built-in Text
        if (key == "LMap_Source_Mode") { u_lmap_source_mode = std::clamp((int)value, (int)LMAP_NONE, (int)LMAP_PRECOMP); loadedLayerMap = true; continue; }
        else if (key == "LMap_Axis") { u_lmap_axis = std::clamp((int)value, (int)LMAP_AXIS_XY, (int)LMAP_AXIS_YZ); loadedLayerMap = true; continue; }
        else if (key == "LMap_Color_En") { u_lmap_color_en = ((int)value != 0); loadedLayerMap = true; continue; }
        else if (key == "LMap_Color_Strength") { u_lmap_color_strength = std::clamp(value, 0.0f, 100.0f); loadedLayerMap = true; continue; }
        else if (key == "LMap_Size_En") { u_lmap_size_en = ((int)value != 0); loadedLayerMap = true; continue; }
        else if (key == "LMap_Size_Strength") { u_lmap_size_strength = std::clamp(value, 0.0f, 200.0f); loadedLayerMap = true; continue; }
        else if (key == "LMap_Disp_En") { u_lmap_disp_en = ((int)value != 0); loadedLayerMap = true; continue; }
        else if (key == "LMap_Disp_Bipolar") { u_lmap_disp_bipolar = ((int)value != 0); loadedLayerMap = true; continue; }
        else if (key == "LMap_Disp_X") { u_lmap_disp_x = std::clamp(value, -500.0f, 500.0f); loadedLayerMap = true; continue; }
        else if (key == "LMap_Disp_Y") { u_lmap_disp_y = std::clamp(value, -500.0f, 500.0f); loadedLayerMap = true; continue; }
        else if (key == "LMap_Disp_Z") { u_lmap_disp_z = std::clamp(value, -500.0f, 500.0f); loadedLayerMap = true; continue; }
        else if (key == "LMap_Fractal_En") { u_lmap_fractal_en = ((int)value != 0); loadedLayerMap = true; continue; }
        else if (key == "LMap_Fractal_Strength") { u_lmap_fractal_strength = std::clamp(value, 0.0f, 100.0f); loadedLayerMap = true; continue; }
        else if (key == "LMap_Invert_Luma") { u_lmap_invert_luma = ((int)value != 0); loadedLayerMap = true; continue; }
        else if (key == "LMap_UV_Scale") { u_lmap_uv_scale = std::clamp(value, 0.1f, 5.0f); loadedLayerMap = true; continue; }
        else if (key == "LMap_UV_Offset_X") { u_lmap_uv_offset_x = std::clamp(value, -2.0f, 2.0f); loadedLayerMap = true; continue; }
        else if (key == "LMap_UV_Offset_Y") { u_lmap_uv_offset_y = std::clamp(value, -2.0f, 2.0f); loadedLayerMap = true; continue; }

        // 2.6) 5단계 Particle Type & Built-in Text Generator
        if (key == "Particle_Type") { u_particle_type = std::clamp((int)value, (int)PARTICLE_SPHERE, (int)PARTICLE_CUSTOM_SPRITE); loadedStage5Particles = true; continue; }
        else if (key == "Particle_Feather") { u_particle_feather = std::clamp(value, 0.0f, 1.0f); loadedStage5Particles = true; continue; }
        else if (key == "Particle_Size_Rand") { u_particle_size_random = std::clamp(value, 0.0f, 1.0f); loadedStage5Particles = true; continue; }
        else if (key == "Particle_Opac_Rand") { u_particle_opacity_random = std::clamp(value, 0.0f, 1.0f); loadedStage5Particles = true; continue; }
        else if (key == "Particle_Rotation") { u_particle_rotation = std::clamp(value, -360.0f, 360.0f); loadedStage5Particles = true; continue; }
        else if (key == "Particle_Rot_Rand") { u_particle_rot_random = std::clamp(value, 0.0f, 1.0f); loadedStage5Particles = true; continue; }
        else if (key == "Text_Content") { u_text_content = UnescapeSingleLineText(valStr); g_TextMapDirty = true; loadedBuiltInText = true; continue; }
        else if (key == "Text_Font_Name") { u_text_font_name = UnescapeSingleLineText(valStr); g_TextMapDirty = true; loadedBuiltInText = true; continue; }
        else if (key == "Text_Bold") { u_text_bold = ((int)value != 0); g_TextMapDirty = true; loadedBuiltInText = true; continue; }
        else if (key == "Text_Font_Size") { u_text_font_size = std::clamp(value, 24.0f, 560.0f); g_TextMapDirty = true; loadedBuiltInText = true; continue; }
        else if (key == "Text_Letter_Spacing") { u_text_letter_spacing = std::clamp(value, -40.0f, 120.0f); g_TextMapDirty = true; loadedBuiltInText = true; continue; }
        else if (key == "Text_Line_Spacing") { u_text_line_spacing = std::clamp(value, 0.6f, 2.5f); g_TextMapDirty = true; loadedBuiltInText = true; continue; }
        else if (key == "Text_Align") { u_text_align = std::clamp((int)value, 0, 2); g_TextMapDirty = true; loadedBuiltInText = true; continue; }

        // 2.75) 4단계 변형 필드 (Disperse / Twist / Kaleidospace / Multi-Spherical / Spectrum Audio React)
        if (key == "Disperse_Amount") { u_disperse_amount = std::clamp(value, 0.0f, 500.0f); loadedStage4Fields = true; continue; }
        else if (key == "Disperse_Seed") { u_disperse_seed = std::clamp(value, 0.0f, 1000.0f); loadedStage4Fields = true; continue; }
        else if (key == "Disperse_LMap_Str") { u_disperse_lmap_strength = std::clamp(value, 0.0f, 1.0f); loadedStage4Fields = true; continue; }
        else if (key == "Twist_Amount") { u_twist_amount = std::clamp(value, -360.0f, 360.0f); loadedStage4Fields = true; continue; }
        else if (key == "Twist_Axis") { u_twist_axis = std::clamp((int)value, 0, 2); loadedStage4Fields = true; continue; }
        else if (key == "Kaleido_Mode") { u_kaleido_mode = std::clamp((int)value, (int)KALEIDO_OFF, (int)KALEIDO_RADIAL_8); loadedStage4Fields = true; continue; }
        else if (key == "Kaleido_Off_X") { u_kaleido_offset_x = std::clamp(value, -500.0f, 500.0f); loadedStage4Fields = true; continue; }
        else if (key == "Kaleido_Off_Y") { u_kaleido_offset_y = std::clamp(value, -500.0f, 500.0f); loadedStage4Fields = true; continue; }
        else if (key == "Kaleido_Off_Z") { u_kaleido_offset_z = std::clamp(value, -500.0f, 500.0f); loadedStage4Fields = true; continue; }
        else if (key == "Audio_Map_Axis") { u_audio_map_axis = std::clamp((int)value, (int)AUDIO_AXIS_X, (int)AUDIO_AXIS_RADIAL); loadedStage4Fields = true; continue; }
        else if (key == "Audio_Freq_Min") { u_audio_freq_min = std::clamp(value, 0.0f, 1.0f); loadedStage4Fields = true; continue; }
        else if (key == "Audio_Freq_Max") { u_audio_freq_max = std::clamp(value, 0.0f, 1.0f); loadedStage4Fields = true; continue; }
        else if (key == "Audio_Tgt_Disp") { u_audio_target_displace = std::clamp(value, 0.0f, 300.0f); loadedStage4Fields = true; continue; }
        else if (key == "Audio_Tgt_Size") { u_audio_target_size = std::clamp(value, 0.0f, 300.0f); loadedStage4Fields = true; continue; }
        else if (key == "Audio_Tgt_Opac") { u_audio_target_opacity = std::clamp(value, 0.0f, 100.0f); loadedStage4Fields = true; continue; }
        else if (key == "Audio_Tgt_Disperse") { u_audio_target_disperse = std::clamp(value, 0.0f, 300.0f); loadedStage4Fields = true; continue; }
        else if (key.rfind("SF_", 0) == 0 && key.size() >= 6) {
            int sIdx = key[3] - '0';
            if (sIdx >= 0 && sIdx < MAX_SPHERICAL_FIELDS && key[4] == '_') {
                std::string field = key.substr(5);
                loadedSphericalArray = true;
                if (field == "En") g_SphericalFields[sIdx].enabled = ((int)value != 0);
                else if (field == "X") g_SphericalFields[sIdx].posX = value;
                else if (field == "Y") g_SphericalFields[sIdx].posY = value;
                else if (field == "Z") g_SphericalFields[sIdx].posZ = value;
                else if (field == "Rad") g_SphericalFields[sIdx].radius = std::clamp(value, 0.0f, 1000.0f);
                else if (field == "Str") g_SphericalFields[sIdx].strength = std::clamp(value, -3.0f, 3.0f);
                else if (field == "Fea") g_SphericalFields[sIdx].feather = std::clamp(value, 1.0f, 500.0f);
                continue;
            }
        }

        // 2.8) 6단계 3D Lights & Shadowlets / Fluid & Wind / Multi FormLayer
        if (key == "Wind_X") { u_wind_x = value; loadedStage6Fluid = true; continue; }
        else if (key == "Wind_Y") { u_wind_y = value; loadedStage6Fluid = true; continue; }
        else if (key == "Wind_Z") { u_wind_z = value; loadedStage6Fluid = true; continue; }
        else if (key == "Wind_Affect_Disperse") { u_wind_affect_disperse = std::clamp(value, 0.0f, 1.0f); loadedStage6Fluid = true; continue; }
        else if (key == "Fluid_Enabled") { u_fluid_enabled = ((int)value != 0); loadedStage6Fluid = true; continue; }
        else if (key == "Fluid_Strength") { u_fluid_strength = std::clamp(value, 0.0f, 400.0f); loadedStage6Fluid = true; continue; }
        else if (key == "Fluid_Scale") { u_fluid_scale = std::clamp(value, 0.0005f, 0.03f); loadedStage6Fluid = true; continue; }
        else if (key == "Fluid_Speed") { u_fluid_speed = std::clamp(value, 0.0f, 10.0f); loadedStage6Fluid = true; continue; }
        else if (key == "Fluid_Swirl") { u_fluid_swirl = std::clamp(value, 0.0f, 3.0f); loadedStage6Fluid = true; continue; }
        else if (key == "Layer_Pos_X") { u_layer_pos_x = value; continue; }
        else if (key == "Layer_Pos_Y") { u_layer_pos_y = value; continue; }
        else if (key == "Layer_Pos_Z") { u_layer_pos_z = value; continue; }
        else if (key == "Layer_Rot_X") { u_layer_rot_x = value; continue; }
        else if (key == "Layer_Rot_Y") { u_layer_rot_y = value; continue; }
        else if (key == "Layer_Rot_Z") { u_layer_rot_z = value; continue; }
        else if (key == "Layer_Scale") { u_layer_scale = std::clamp(value, 0.05f, 10.0f); continue; }
        else if (key == "Layer_Glow_Weight") { u_layer_glow_weight = std::clamp(value, 0.0f, 3.0f); continue; }
        else if (key == "Ambient_Int") { u_ambient_intensity = std::clamp(value, 0.0f, 2.0f); loadedStage6Lights = true; continue; }
        else if (key == "Ambient_R") { u_ambient_color[0] = std::clamp(value, 0.0f, 1.0f); loadedStage6Lights = true; continue; }
        else if (key == "Ambient_G") { u_ambient_color[1] = std::clamp(value, 0.0f, 1.0f); loadedStage6Lights = true; continue; }
        else if (key == "Ambient_B") { u_ambient_color[2] = std::clamp(value, 0.0f, 1.0f); loadedStage6Lights = true; continue; }
        else if (key == "Shadowlets_En") { u_shadowlets_enabled = ((int)value != 0); loadedStage6Lights = true; continue; }
        else if (key == "Shadowlets_Op") { u_shadowlets_opacity = std::clamp(value, 0.0f, 1.0f); loadedStage6Lights = true; continue; }
        else if (key == "Shadowlets_Rad") { u_shadowlets_radius = std::clamp(value, 20.0f, 1500.0f); loadedStage6Lights = true; continue; }
        else if (key == "Shadowlets_R") { u_shadowlets_color[0] = std::clamp(value, 0.0f, 1.0f); loadedStage6Lights = true; continue; }
        else if (key == "Shadowlets_G") { u_shadowlets_color[1] = std::clamp(value, 0.0f, 1.0f); loadedStage6Lights = true; continue; }
        else if (key == "Shadowlets_B") { u_shadowlets_color[2] = std::clamp(value, 0.0f, 1.0f); loadedStage6Lights = true; continue; }
        else if (key.rfind("Light_", 0) == 0 && key.size() >= 9 && key[7] == '_') {
            int lIdx = key[6] - '0';
            if (lIdx >= 0 && lIdx < MAX_SCENE_LIGHTS) {
                loadedStage6Lights = true;
                std::string lf = key.substr(8);
                auto& lt = g_SceneLights[lIdx];
                if (lf == "En") lt.enabled = ((int)value != 0);
                else if (lf == "Type") lt.type = std::clamp((int)value, 0, 1);
                else if (lf == "X") lt.posX = value;
                else if (lf == "Y") lt.posY = value;
                else if (lf == "Z") lt.posZ = value;
                else if (lf == "TX") lt.targetX = value;
                else if (lf == "TY") lt.targetY = value;
                else if (lf == "TZ") lt.targetZ = value;
                else if (lf == "R") lt.color[0] = std::clamp(value, 0.0f, 1.0f);
                else if (lf == "G") lt.color[1] = std::clamp(value, 0.0f, 1.0f);
                else if (lf == "B") lt.color[2] = std::clamp(value, 0.0f, 1.0f);
                else if (lf == "Int") lt.intensity = std::clamp(value, 0.0f, 5.0f);
                else if (lf == "Fall") lt.falloffDist = std::clamp(value, 50.0f, 4000.0f);
                else if (lf == "Cone") lt.spotConeAngle = std::clamp(value, 5.0f, 120.0f);
                else if (lf == "Fea") lt.spotFeather = std::clamp(value, 0.01f, 1.0f);
                continue;
            }
        }
        else if (key == "FormLayer_Count") {
            int cnt = std::clamp((int)value, 1, MAX_FORM_LAYERS);
            parsedFormLayers.assign(cnt, FormLayer{});
            loadedMultiFormLayers = true;
            continue;
        }
        else if (key == "Active_FormLayer") {
            parsedActiveLayerIdx = std::clamp((int)value, 0, MAX_FORM_LAYERS - 1);
            continue;
        }
        else if (key == "Vis_Enabled") { u_vis_enabled = ((int)value != 0); continue; }
        else if (key == "Vis_Near_Vanish") { u_vis_near_vanish = std::clamp(value, 0.0f, 5000.0f); continue; }
        else if (key == "Vis_Near_Fade") { u_vis_near_fade = std::clamp(value, 0.0f, 6000.0f); continue; }
        else if (key == "Vis_Far_Fade") { u_vis_far_fade = std::clamp(value, 10.0f, 15000.0f); continue; }
        else if (key == "Vis_Far_Vanish") { u_vis_far_vanish = std::clamp(value, 20.0f, 20000.0f); continue; }
        else if (key == "Vis_Far_Fog") { u_vis_far_color_fog = ((int)value != 0); continue; }
        else if (key == "Vis_Fog_R") { u_vis_fog_color[0] = std::clamp(value, 0.0f, 1.0f); continue; }
        else if (key == "Vis_Fog_G") { u_vis_fog_color[1] = std::clamp(value, 0.0f, 1.0f); continue; }
        else if (key == "Vis_Fog_B") { u_vis_fog_color[2] = std::clamp(value, 0.0f, 1.0f); continue; }
        else if (key == "Comp_Count") {
            int cc = std::clamp((int)value, 1, MAX_COMPOSITIONS);
            if (cc > 1) parsedPreComps.resize(cc - 1);
            loadedCompositions = true;
            continue;
        }
        else if (key == "Active_Comp") {
            parsedActiveCompIdx = std::clamp((int)value, 0, MAX_COMPOSITIONS - 1);
            continue;
        }
        else if (key.rfind("PC_", 0) == 0 && key.size() >= 6) {
            size_t u1 = key.find('_', 3);
            if (u1 != std::string::npos && u1 > 3) {
                int cIdx = std::atoi(key.substr(3, u1 - 3).c_str());
                if (cIdx >= 1 && cIdx < MAX_COMPOSITIONS) {
                    if ((size_t)cIdx > parsedPreComps.size()) parsedPreComps.resize(cIdx);
                    SceneComposition& pc = parsedPreComps[cIdx - 1];
                    loadedCompositions = true;
                    std::string rest = key.substr(u1 + 1);
                    if (rest == "Id") { pc.compId = std::max(2, (int)value); continue; }
                    else if (rest == "Name") { pc.name = UnescapeSingleLineText(valStr); continue; }
                    else if (rest == "ActiveL") { pc.activeLayerIdx = std::max(0, (int)value); continue; }
                    else if (rest == "LCount") {
                        int lc = std::clamp((int)value, 1, MAX_FORM_LAYERS);
                        pc.layers.assign(lc, FormLayer{});
                        continue;
                    }
                    else if (rest.rfind("L_", 0) == 0 && rest.size() >= 4) {
                        size_t u2 = rest.find('_', 2);
                        if (u2 != std::string::npos && u2 > 2) {
                            int lIdx = std::atoi(rest.substr(2, u2 - 2).c_str());
                            if (lIdx >= 0 && lIdx < MAX_FORM_LAYERS) {
                                if (lIdx >= (int)pc.layers.size()) pc.layers.resize(lIdx + 1);
                                ApplyFormLayerField(pc.layers[lIdx], rest.substr(u2 + 1), valStr, value);
                                continue;
                            }
                        }
                    }
                }
            }
        }
        else if (key.rfind("FL_", 0) == 0 && key.size() >= 6) {
            size_t uPos = key.find('_', 3);
            if (uPos != std::string::npos && uPos > 3) {
                int lIdx = std::atoi(key.substr(3, uPos - 3).c_str());
                if (lIdx >= 0 && lIdx < MAX_FORM_LAYERS) {
                    if (lIdx >= (int)parsedFormLayers.size()) parsedFormLayers.resize(lIdx + 1);
                    loadedMultiFormLayers = true;
                    ApplyFormLayerField(parsedFormLayers[lIdx], key.substr(uPos + 1), valStr, value);
                    continue;
                }
            }
        }

        // 3) Particle / Glow / Fractal / Color / Background
        if (key == "Pt_Size") { u_pt_size = value; continue; }
        else if (key == "Core_Ratio") { u_core_ratio = value; continue; }
        else if (key == "Glow_Mode") { u_glow_mode = std::clamp((int)value, 1, 5); continue; }
        else if (key == "Glow_Rad") { u_glow_rad = (int)value; continue; }
        else if (key == "Glow_Int") { u_glow_int = value; continue; }
        else if (key == "Shadow_Opacity") { u_shadow_opacity = value; continue; }
        else if (key == "White_Hot_Mix") { u_white_hot_mix = value; continue; }
        else if (key == "Chroma_Shift") { u_chroma_shift = std::clamp(value, 1.0f, 20.0f); continue; }
        else if (key == "Form_Generation_Mode") { u_form_generation_mode = (int)value; continue; }
        else if (key == "Fractal_Type") { u_fractal_type = (int)value; continue; }
        else if (key == "Base_Jitter") { u_base_jitter = value; continue; }
        else if (key == "React_Jitter") { u_react_jitter = value; continue; }
        else if (key == "Noise_Scale") { u_noise_scale = value; continue; }
        else if (key == "Flow_Speed") { u_flow_speed = value; continue; }
        else if (key == "Flow_X") { u_flow_x = value; continue; }
        else if (key == "Flow_Y") { u_flow_y = value; continue; }
        else if (key == "Flow_Z") { u_flow_z = value; continue; }
        else if (key == "Sph_Radius") { u_sph_radius = value; continue; }
        else if (key == "Sph_Feather") { u_sph_feather = value; continue; }
        else if (key == "Frac_Displace") { u_frac_displace = value; continue; }
        else if (key == "React_Frac") { u_react_frac = value; continue; }
        else if (key == "React_Sph") { u_react_sph = value; continue; }
        else if (key == "Color_R") { u_color[0] = value; continue; }
        else if (key == "Color_G") { u_color[1] = value; continue; }
        else if (key == "Color_B") { u_color[2] = value; continue; }
        else if (key == "Color_A") { u_color[3] = value; continue; }
        else if (key == "Pt_Hue") { u_pt_hue = value; loadedHSVA = true; continue; }
        else if (key == "Pt_Sat") { u_pt_sat = value; loadedHSVA = true; continue; }
        else if (key == "Pt_Val") { u_pt_val = value; loadedHSVA = true; continue; }
        else if (key == "Pt_Alpha") { u_pt_alpha = value; loadedHSVA = true; continue; }
        else if (key == "React_Hue") { u_react_hue = value; continue; }
        else if (key == "React_Sat") { u_react_sat = value; continue; }
        else if (key == "React_Val") { u_react_val = value; continue; }
        else if (key == "React_Alpha") { u_react_alpha = value; continue; }
        else if (key == "React_Gamma") { u_react_gamma = value; continue; }
        else if (key == "Gamma") { u_gamma = value; continue; }
        else if (key == "Bg_Color_R") { u_bg_color[0] = value; continue; }
        else if (key == "Bg_Color_G") { u_bg_color[1] = value; continue; }
        else if (key == "Bg_Color_B") { u_bg_color[2] = value; continue; }
        else if (key == "Bg_Color_A") { u_bg_color[3] = value; continue; }
        else if (key == "Bg_Gamma") { u_bg_gamma = value; continue; }
        else if (key == "Bg_Image_Alpha") { u_bg_img_alpha = value; continue; }
        else if (key == "Bg_Blend_Mode") { u_bg_blend_mode = std::clamp((int)value, 0, 3); continue; }
        else if (key.rfind("Mod_LFO_", 0) == 0) { continue; } // 구버전 LFO 키 안전 무시
        else if (key == "ModRoute_Count") {
            int cnt = std::clamp((int)value, 0, 128);
            parsedModRoutes.assign(cnt, ModulationRoute{});
            loadedModRoutes = true;
            continue;
        }
        else if (key.rfind("ModRoute_", 0) == 0) {
            size_t restPos = 9;
            size_t uPos = key.find('_', restPos);
            if (uPos != std::string::npos) {
                int rIdx = std::atoi(key.substr(restPos, uPos - restPos).c_str());
                std::string rf = key.substr(uPos + 1);
                if (rIdx >= 0 && rIdx < 128) {
                    if (rIdx >= (int)parsedModRoutes.size()) parsedModRoutes.resize(rIdx + 1);
                    loadedModRoutes = true;
                    auto& mr = parsedModRoutes[rIdx];
                    // 구버전 LFO 소스(>= MOD_SOURCE_COUNT)는 -1로 표기해 로드 후 크래시 없이 안전 필터링
                    if (rf == "Src") mr.source = ((int)value >= 0 && (int)value < (int)MOD_SOURCE_COUNT) ? (int)value : -1;
                    else if (rf == "Tgt") mr.targetParamId = UnescapeSingleLineText(valStr);
                    else if (rf == "Amt") mr.amount = std::clamp(value, -1.0f, 1.0f);
                    else if (rf == "Bip") mr.bipolar = ((int)value != 0);
                    else if (rf == "Sm") mr.smoothing = std::clamp(value, 0.0f, 0.98f);
                    else if (rf == "En") mr.enabled = ((int)value != 0);
                }
            }
            continue;
        }
        else if (key == "Expr_Count") {
            int cnt = std::clamp((int)value, 0, 128);
            parsedExpressions.assign(cnt, ParamExpression{});
            loadedExpressions = true;
            continue;
        }
        else if (key.rfind("Expr_", 0) == 0) {
            size_t restPos = 5;
            size_t uPos = key.find('_', restPos);
            if (uPos != std::string::npos) {
                int eIdx = std::atoi(key.substr(restPos, uPos - restPos).c_str());
                std::string ef = key.substr(uPos + 1);
                if (eIdx >= 0 && eIdx < 128) {
                    if (eIdx >= (int)parsedExpressions.size()) parsedExpressions.resize(eIdx + 1);
                    loadedExpressions = true;
                    auto& ex = parsedExpressions[eIdx];
                    if (ef == "Param") ex.paramName = UnescapeSingleLineText(valStr);
                    else if (ef == "En") ex.enabled = ((int)value != 0);
                    else if (ef == "Code") ex.code = UnescapeSingleLineText(valStr);
                }
            }
            continue;
        }

        // 4) Audio DSP (Core Filter / Dynamics Limiter / VST3 Monitor)
        if (key == "Audio_Sense") u_audio_sense = value;
        else if (key == "Audio_Detect_Mode") u_audio_detect_mode = std::clamp((int)value, 0, 1);
        else if (key == "Gravity_Speed") u_gravity_speed = value;
        else if (key == "Monitor_Vst_Audio") { u_monitor_vst_audio = ((int)value != 0); loadedMonitorVst = true; }
        else if (key == "Flt_Type") { u_flt_type = std::clamp((int)value, (int)FLT_BYPASS, (int)FLT_NOTCH); loadedFltType = true; }
        else if (key == "Flt_Slope") u_flt_slope = (int)value;
        else if (key == "Flt_Cutoff") u_eq_fc = value;
        else if (key == "Flt_Q") u_eq_q = value;
        else if (key == "Flt_Drive") u_flt_drive_db = value;
        else if (key == "Dyn_Mode") u_dyn_mode = (int)value;
        else if (key == "Dyn_Gain") u_dyn_gain_db = value;
        else if (key == "Dyn_Sat") u_dyn_sat_db = value;
        else if (key == "Lim_Ceil") u_lim_ceiling_db = value;
        else if (key == "Dyn_Thres") u_dyn_thres_db = value;
        else if (key == "Dyn_Knee") u_dyn_knee = value;
        else if (key == "Dyn_Ratio") u_dyn_ratio = value;
        else if (key == "Lim_Att") u_lim_attack_ms = value;
        else if (key == "Lim_Rel") u_lim_release_ms = value;
        else if (key == "Dyn_Sustain") u_dyn_sustain_ms = value;
        else if (key == "Dyn_Curve") u_dyn_curve = (int)value;
        else if (key == "Dyn_Gate_Rel") u_dyn_gate_rel_ms = value;
        else if (key == "Dyn_Gate_Gain") u_dyn_gate_gain_db = value;
        else if (key == "Dyn_Gate_Thres") u_dyn_gate_thres_db = value;
    }
    if (!loadedMonitorVst) u_monitor_vst_audio = false;
    if (!loadedFltType) u_flt_type = FLT_BYPASS;
    if (!loadedCamParams) { Reset3DCameraToDefault(); u_cam_dof_enabled = false; u_cam_aperture = 15.0f; u_cam_dof_blur_scale = 1.0f; }
    if (!loadedBaseForm) u_base_form_type = FORM_BOX_GRID;
    if (!loadedLayerMap) { u_lmap_source_mode = LMAP_NONE; u_lmap_color_en = false; u_lmap_opacity_en = false; u_lmap_size_en = false; u_lmap_disp_en = false; u_lmap_fractal_en = false; }
    if (!loadedMultiFormLayers) {
        for (int s = 0; s < MAX_LMAP_SLOTS; ++s) u_lmap_slots[s] = LayerMapSlot{};
        u_lmap_slots[0].sourceMode = u_lmap_source_mode;
        u_lmap_slots[0].axis = u_lmap_axis;
        u_lmap_slots[0].customPath = u_lmap_custom_path;
        u_lmap_slots[0].precompId = u_lmap_precomp_id;
        u_lmap_slots[0].invertLuma = u_lmap_invert_luma;
        u_lmap_slots[0].uvScale = u_lmap_uv_scale;
        u_lmap_slots[0].uvOffsetX = u_lmap_uv_offset_x;
        u_lmap_slots[0].uvOffsetY = u_lmap_uv_offset_y;
        u_lmap_slots[0].timeMode = u_lmap_time_mode;
        u_lmap_slots[0].freezeTime = u_lmap_freeze_time;
        u_lmap_color_slot = u_lmap_opacity_slot = u_lmap_size_slot = u_lmap_disp_slot = 0;
        u_lmap_fractal_slot = u_lmap_disperse_slot = u_lmap_rot_slot = u_lmap_twist_slot = u_lmap_audio_slot = 0;
    }
    if (!loadedStage4Fields) {
        u_disperse_amount = 0.0f; u_disperse_seed = 1.0f; u_disperse_lmap_strength = 0.0f;
        u_twist_amount = 0.0f; u_twist_axis = 1;
        u_kaleido_mode = KALEIDO_OFF; u_kaleido_offset_x = u_kaleido_offset_y = u_kaleido_offset_z = 0.0f;
        u_audio_map_axis = AUDIO_AXIS_X; u_audio_freq_min = 0.0f; u_audio_freq_max = 1.0f;
        u_audio_target_displace = u_audio_target_size = u_audio_target_opacity = u_audio_target_disperse = 0.0f;
    }
    if (!loadedStage5Particles) {
        u_particle_type = PARTICLE_SPHERE;
        u_particle_feather = 0.5f;
        u_particle_size_random = 0.0f;
        u_particle_opacity_random = 0.0f;
        u_particle_rotation = 0.0f;
        u_particle_rot_random = 0.0f;
    }
    if (!loadedBuiltInText) {
        u_text_content = "AETHER\nVISION";
        u_text_font_name = "Malgun Gothic";
        u_text_bold = true;
        u_text_font_size = 240.0f;
        u_text_letter_spacing = 0.0f;
        u_text_line_spacing = 1.15f;
        u_text_align = 1;
        g_TextMapDirty = true;
    }
    if (!loadedSphericalArray) {
        // 구버전 .avproj 하위 호환: 기존 단일 Sph_Radius/Sph_Feather 값을 0번 슬롯에 유지하고 나머지 1~3번은 비활성 기본값
        float savedR0 = g_SphericalFields[0].radius;
        float savedF0 = g_SphericalFields[0].feather;
        ResetSphericalFieldsToDefault();
        g_SphericalFields[0].radius = savedR0;
        g_SphericalFields[0].feather = savedF0;
    }
    if (!loadedStage6Lights) {
        ResetSceneLightsToDefault();
    }
    if (!loadedStage6Fluid) {
        u_wind_x = u_wind_y = u_wind_z = 0.0f;
        u_wind_affect_disperse = 0.70f;
        u_fluid_enabled = false;
        u_fluid_strength = 60.0f;
        u_fluid_scale = 0.006f;
        u_fluid_speed = 1.2f;
        u_fluid_swirl = 1.0f;
    }
    if (loadedModRoutes) {
        g_ModulationRoutes.clear();
        for (auto r : parsedModRoutes) {
            if (r.source >= 0 && r.source < (int)MOD_SOURCE_COUNT && !r.targetParamId.empty()) {
                int lid = -1; std::string bn;
                ParseScopedParamKey(r.targetParamId, lid, bn);
                r.targetLayerId = lid;
                g_ModulationRoutes.push_back(r);
            }
        }
    }
    else {
        g_ModulationRoutes.clear();
        // 구버전 .avproj 하위 호환: 레거시 Color/Gamma 오디오 반응 값이 설정된 경우 통합 Audio Modulation Matrix(Bass)로 자동 매핑
        auto migrateLegacyReact = [&](float& legacyReactPct, const char* targetParam, float scaleFactor) {
            if (legacyReactPct > 0.01f) {
                ModulationRoute mr;
                mr.source = MOD_AUDIO_BASS;
                mr.targetParamId = targetParam;
                mr.amount = std::clamp((legacyReactPct / 100.0f) * scaleFactor, -1.0f, 1.0f);
                mr.bipolar = false;
                mr.smoothing = 0.18f;
                mr.enabled = true;
                g_ModulationRoutes.push_back(mr);
                legacyReactPct = 0.0f;
            }
        };
        migrateLegacyReact(u_react_hue, "Color Hue (H)", 0.5f);
        migrateLegacyReact(u_react_sat, "Color Saturation (S)", 1.0f);
        migrateLegacyReact(u_react_val, "Color Brightness (V)", 1.0f);
        migrateLegacyReact(u_react_alpha, "Color Alpha (A)", 1.0f);
        migrateLegacyReact(u_react_gamma, "Master Gamma", 0.5f);
    }
    if (loadedExpressions) {
        g_ParamExpressions.clear();
        for (auto& ex : parsedExpressions) {
            if (!ex.paramName.empty()) {
                int lid = -1; std::string bn;
                ParseScopedParamKey(ex.paramName, lid, bn);
                ex.targetLayerId = lid;
                CompileParamExpression(ex);
                g_ParamExpressions.push_back(ex);
            }
        }
    }
    else {
        g_ParamExpressions.clear();
    }
    if (loadedHSVA) SyncHSVAToRGB();
    else SyncRGBToHSVA();

    if (loadedMultiFormLayers && !parsedFormLayers.empty()) {
        g_FormLayers = parsedFormLayers;
        EnsureSceneLayerIdsValid();
        active_form_layer_idx = std::clamp(parsedActiveLayerIdx, 0, (int)g_FormLayers.size() - 1);
        SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    }
    else {
        // 기존 단일 Form .avproj 하위 호환: 0번 레이어로 무손실 자동 매핑
        u_layer_anchor_x = u_layer_anchor_y = u_layer_anchor_z = 0.0f;
        u_layer_pos_x = u_layer_pos_y = u_layer_pos_z = 0.0f;
        u_layer_rot_x = u_layer_rot_y = u_layer_rot_z = 0.0f;
        u_layer_scale = 1.0f;
        u_layer_scale_x = u_layer_scale_y = u_layer_scale_z = 100.0f;
        u_layer_opacity = 100.0f;
        u_layer_glow_weight = 1.0f;
        g_FormLayers.assign(1, FormLayer{});
        g_FormLayers[0].layerId = 1;
        g_FormLayers[0].layerType = LAYER_FORM;
        g_FormLayers[0].name = "Form Layer 1";
        EnsureSceneLayerIdsValid();
        active_form_layer_idx = 0;
        SyncGlobalsToFormLayer(g_FormLayers[0]);
    }

    // Part A-2: 구형 .avproj의 전역 Scene Transform 값이 있으면 최상위 레이어 3D Transform으로 안전 이관 후 항등 초기화
    if (std::abs(u_pos_x) > 1e-4f || std::abs(u_pos_y) > 1e-4f || std::abs(u_zoom - 1.0f) > 1e-4f ||
        std::abs(u_rot_x) > 1e-4f || std::abs(u_rot_y) > 1e-4f || std::abs(u_rot_z) > 1e-4f) {
        for (auto& L : g_FormLayers) {
            if (L.parentLayerId <= 0) {
                L.layerPosX += u_pos_x;
                L.layerPosY += u_pos_y;
                L.layerRotX += u_rot_x;
                L.layerRotY += u_rot_y;
                L.layerRotZ += u_rot_z;
                L.layerScale = std::clamp(L.layerScale * std::max(0.05f, u_zoom), 0.05f, 10.0f);
            }
        }
        u_pos_x = u_pos_y = 0.0f;
        u_rot_x = u_rot_y = u_rot_z = 0.0f;
        u_zoom = 1.0f;
        SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
    }

    // Part B-1: 구형 .avproj의 전역 Optical Glow 값이 활성화되어 있고 레이어에 FX_GLOW가 없으면 1번 Form 레이어로 자동 마이그레이션
    if (u_glow_int > 0.001f || u_shadow_opacity > 0.001f) {
        bool anyLayerHasGlow = false;
        for (const auto& L : g_FormLayers) {
            for (const auto& fx : L.effects) {
                if (fx.type == FX_GLOW) { anyLayerHasGlow = true; break; }
            }
            if (anyLayerHasGlow) break;
        }
        if (!anyLayerHasGlow && !g_FormLayers.empty()) {
            int targetIdx = 0;
            for (int i = 0; i < (int)g_FormLayers.size(); ++i) {
                if (g_FormLayers[i].layerType == LAYER_FORM) { targetIdx = i; break; }
            }
            if ((int)g_FormLayers[targetIdx].effects.size() < MAX_LAYER_EFFECTS) {
                LayerEffect og;
                og.effectId = g_NextEffectId++;
                og.type = FX_GLOW;
                og.enabled = true;
                og.expanded = false;
                og.glowOpticalMode = std::clamp(u_glow_mode, 1, 5);
                og.glowThreshold = 0.0f;
                og.glowRadius = (float)std::clamp(u_glow_rad, 0, 120);
                og.glowIntensity = std::clamp(u_glow_int, 0.0f, 10.0f);
                og.glowShadowOpacity = std::clamp(u_shadow_opacity, 0.0f, 2.0f);
                og.glowWhiteHotMix = std::clamp(u_white_hot_mix, 0.1f, 2.5f);
                og.glowChromaShift = std::clamp(u_chroma_shift, 1.0f, 20.0f);
                g_FormLayers[targetIdx].effects.push_back(og);
                g_FormLayers[targetIdx].selectedEffectIdx = (int)g_FormLayers[targetIdx].effects.size() - 1;
            }
            u_glow_int = 0.0f;
            u_shadow_opacity = 0.0f;
            SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);
        }
    }

    // 10단계: Main Comp + Pre-Compositions 복원 (기존 단일 컴프 .avproj 100% 하위 호환)
    for (auto& oldC : g_Compositions) CleanupCompositionFBO(oldC);
    g_Compositions.clear();
    {
        SceneComposition mainC;
        mainC.compId = 1;
        mainC.name = "Main Comp";
        mainC.layers = g_FormLayers;
        mainC.activeLayerIdx = active_form_layer_idx;
        g_Compositions.push_back(mainC);
    }
    int maxCompId = 1;
    if (loadedCompositions && !parsedPreComps.empty()) {
        for (size_t i = 0; i < parsedPreComps.size() && (int)g_Compositions.size() < MAX_COMPOSITIONS; ++i) {
            SceneComposition pc = parsedPreComps[i];
            if (pc.compId <= 1) pc.compId = ++maxCompId;
            if (pc.compId > maxCompId) maxCompId = pc.compId;
            if (pc.name.empty()) pc.name = "Pre-Comp " + std::to_string(i + 1);
            if (pc.layers.empty()) pc.layers.push_back(FormLayer{});
            EnsureSceneLayerIdsValidForList(pc.layers);
            pc.activeLayerIdx = std::clamp(pc.activeLayerIdx, 0, (int)pc.layers.size() - 1);
            g_Compositions.push_back(pc);
        }
    }
    g_NextCompId = std::max(2, maxCompId + 1);
    g_ActiveCompIdx = std::clamp(loadedCompositions ? parsedActiveCompIdx : 0, 0, (int)g_Compositions.size() - 1);
    g_FormLayers = g_Compositions[g_ActiveCompIdx].layers;
    EnsureSceneLayerIdsValid();
    active_form_layer_idx = std::clamp(g_Compositions[g_ActiveCompIdx].activeLayerIdx, 0, (int)g_FormLayers.size() - 1);
    SyncFormLayerToGlobals(g_FormLayers[active_form_layer_idx]);

    if (u_form_particles_x != prevPx || u_form_particles_y != prevPy || u_form_particles_z != prevPz
        || u_base_form_type != prevFormType || u_form_size_x != prevSx || u_form_size_y != prevSy || loadedMultiFormLayers || loadedCompositions) {
        RebuildParticleBuffer();
    }
}

inline void ApplyTimelineStringInMemory(const std::string& stateText) {
    std::istringstream f(stateText);
    std::string line;
    int trackCount = -1;
    int clipCount = -1;
    std::vector<PlaylistTrack> parsedTracks;
    std::vector<PlaylistClip> parsedClips;

    while (std::getline(f, line)) {
        size_t eqPos = line.find(" = ");
        if (eqPos == std::string::npos) continue;
        std::string key = line.substr(0, eqPos), valStr = line.substr(eqPos + 3);

        if (key == "Timeline_Track_Count") {
            trackCount = std::clamp(std::atoi(valStr.c_str()), 0, 128);
            parsedTracks.assign(trackCount, PlaylistTrack{});
        }
        else if (key.rfind("TL_Track_", 0) == 0) {
            size_t restPos = 9;
            size_t uPos = key.find('_', restPos);
            if (uPos != std::string::npos) {
                int idx = std::atoi(key.substr(restPos, uPos - restPos).c_str());
                std::string field = key.substr(uPos + 1);
                if (idx >= 0 && idx < (int)parsedTracks.size()) {
                    if (field == "Name") parsedTracks[idx].name = valStr;
                    else if (field == "Mute") parsedTracks[idx].muted = (std::atoi(valStr.c_str()) != 0);
                    else if (field == "Solo") parsedTracks[idx].solo = (std::atoi(valStr.c_str()) != 0);
                    else if (field == "Disabled") parsedTracks[idx].disabled = (std::atoi(valStr.c_str()) != 0);
                    else if (field == "Height") parsedTracks[idx].height = std::clamp((float)std::atof(valStr.c_str()), 36.0f, 200.0f);
                    else if (field == "Grouped") parsedTracks[idx].groupedWithAbove = (std::atoi(valStr.c_str()) != 0);
                    else if (field == "Collapsed") parsedTracks[idx].groupCollapsed = (std::atoi(valStr.c_str()) != 0);
                    else if (field == "CustomName") parsedTracks[idx].hasCustomName = (std::atoi(valStr.c_str()) != 0);
                }
            }
        }
        else if (key == "Timeline_Clip_Count") {
            clipCount = std::clamp(std::atoi(valStr.c_str()), 0, 1024);
            parsedClips.assign(clipCount, PlaylistClip{});
            for (int i = 0; i < clipCount; ++i) parsedClips[i].id = g_NextClipId++;
        }
        else if (key.rfind("TL_Clip_", 0) == 0) {
            size_t restPos = 8;
            size_t uPos = key.find('_', restPos);
            if (uPos != std::string::npos) {
                int idx = std::atoi(key.substr(restPos, uPos - restPos).c_str());
                std::string field = key.substr(uPos + 1);
                if (idx >= 0 && idx < (int)parsedClips.size()) {
                    auto& c = parsedClips[idx];
                    if (field == "Track") c.trackIdx = std::atoi(valStr.c_str());
                    else if (field == "Type") c.clipType = std::atoi(valStr.c_str());
                    else if (field == "Name") c.name = valStr;
                    else if (field == "Media") c.mediaPath = valStr;
                    else if (field == "Start") c.startTimeSec = std::max(0.0f, (float)std::atof(valStr.c_str()));
                    else if (field == "Dur") c.durationSec = std::max(0.1f, (float)std::atof(valStr.c_str()));
                    else if (field == "Offset") c.sourceOffsetSec = std::max(0.0f, (float)std::atof(valStr.c_str()));
                    else if (field == "OrigDur") c.origMediaDurationSec = std::max(0.0f, (float)std::atof(valStr.c_str()));
                    else if (field == "Gain") c.gain = std::clamp((float)std::atof(valStr.c_str()), 0.0f, 4.0f);
                    else if (field == "Mute") c.muted = (std::atoi(valStr.c_str()) != 0);
                    else if (field == "Color") c.color = (ImU32)std::strtoul(valStr.c_str(), nullptr, 10);
                    else if (field == "LayerId") c.linkedLayerId = std::atoi(valStr.c_str());
                    else if (field == "CompId") c.linkedCompId = std::atoi(valStr.c_str());
                    else if (field == "Param") {
                        c.targetParamName = valStr;
                        if (auto* desc = FindAutomatableParamByName(c.targetParamName)) {
                            c.targetParamPtr = desc->ptr;
                        }
                    }
                    else if (field == "Min") c.paramMin = (float)std::atof(valStr.c_str());
                    else if (field == "Max") c.paramMax = (float)std::atof(valStr.c_str());
                    else if (field == "AutoGrp") {
                        c.autoGroupId = std::max(0, std::atoi(valStr.c_str()));
                        if (c.autoGroupId >= g_NextAutoGroupId) g_NextAutoGroupId = c.autoGroupId + 1;
                    }
                    else if (field == "OutMin") c.autoMinNorm = std::clamp((float)std::atof(valStr.c_str()), 0.0f, 1.0f);
                    else if (field == "OutMax") c.autoMaxNorm = std::clamp((float)std::atof(valStr.c_str()), 0.0f, 1.0f);
                    else if (field == "PtCount") {
                        int pc = std::clamp(std::atoi(valStr.c_str()), 0, 2048);
                        c.points.reserve(pc);
                    }
                    else if (field.rfind("Pt_", 0) == 0) {
                        AutomationPoint pt;
                        std::istringstream pss(valStr);
                        if (pss >> pt.timeOffsetSec >> pt.valueNorm >> pt.tension >> pt.mode) {
                            pt.valueNorm = std::clamp(pt.valueNorm, 0.0f, 1.0f);
                            pt.tension = std::clamp(pt.tension, -1.0f, 1.0f);
                            c.points.push_back(pt);
                        }
                    }
                }
            }
        }
    }

    if (trackCount > 0) {
        g_PlaylistTracks = parsedTracks;
        SanitizeTrackGroupFlags();
    }
    if (clipCount >= 0) {
        for (auto& c : parsedClips) {
            if (!g_PlaylistTracks.empty()) {
                c.trackIdx = std::clamp(c.trackIdx, 0, (int)g_PlaylistTracks.size() - 1);
            }
            if (c.clipType == CLIP_AUTOMATION) {
                if (c.autoGroupId <= 0) c.autoGroupId = g_NextAutoGroupId++;
                if (!c.points.empty()) {
                    std::sort(c.points.begin(), c.points.end(), [](const AutomationPoint& a, const AutomationPoint& b) {
                        return a.timeOffsetSec < b.timeOffsetSec;
                    });
                }
            }
        }
        g_PlaylistClips = parsedClips;
    }
    // 로드된 CLIP_LAYER가 있는 레이어는 타임라인 바인딩 플래그 동기화 (구버전 .avproj는 미바인딩 상시 표시 유지)
    for (const auto& c : g_PlaylistClips) {
        if (c.clipType != CLIP_LAYER || c.linkedLayerId <= 0) continue;
        int cIdx = FindCompositionIndexById(c.linkedCompId);
        if (cIdx >= 0 && cIdx < (int)g_Compositions.size()) {
            for (auto& L : g_Compositions[cIdx].layers) {
                if (L.layerId == c.linkedLayerId) L.hasTimelineClipBound = true;
            }
            if (cIdx == g_ActiveCompIdx) {
                for (auto& L : g_FormLayers) {
                    if (L.layerId == c.linkedLayerId) L.hasTimelineClipBound = true;
                }
            }
        }
    }
}

inline void RecordUndoHistoryIfChanged() {
    UndoStateSnapshot cur = CaptureUndoSnapshot();
    if (g_UndoStack.empty()) {
        g_UndoStack.push_back(cur);
        return;
    }
    if (!IsSameUndoSnapshot(g_UndoStack.back(), cur)) {
        g_UndoStack.push_back(cur);
        if (g_UndoStack.size() > 64) g_UndoStack.erase(g_UndoStack.begin());
        g_RedoStack.clear();
    }
}

inline void PerformUndo() {
    if (g_UndoStack.size() <= 1) return;
    g_RedoStack.push_back(g_UndoStack.back());
    g_UndoStack.pop_back();
    const auto& snap = g_UndoStack.back();
    ApplyParamStringInMemory(snap.paramState);
    g_PlaylistTracks = snap.tracks;
    g_PlaylistClips = snap.clips;
    SyncAudioPlaybackSpans();
    {
        std::lock_guard<std::mutex> lk(audioMutex);
        g_PlaybackDeclick.reset();
    }
    g_SaveStatusText = "Undo Performed";
    g_SaveStatusTimer = 1.8f;
}

inline void PerformRedo() {
    if (g_RedoStack.empty()) return;
    UndoStateSnapshot snap = g_RedoStack.back();
    g_RedoStack.pop_back();
    g_UndoStack.push_back(snap);
    ApplyParamStringInMemory(snap.paramState);
    g_PlaylistTracks = snap.tracks;
    g_PlaylistClips = snap.clips;
    SyncAudioPlaybackSpans();
    {
        std::lock_guard<std::mutex> lk(audioMutex);
        g_PlaybackDeclick.reset();
    }
    g_SaveStatusText = "Redo Performed";
    g_SaveStatusTimer = 1.8f;
}

inline bool HasUnsavedProjectChanges() {
    if (g_LastSavedStateSnapshot.empty()) return false;
    return (SerializeCurrentStateToString() + SerializeTimelineStateToString()) != g_LastSavedStateSnapshot;
}

inline void SaveProjectToPath(std::string path) {
    if (path.empty()) return;
    currentProjectPath = path;
    std::string oldCurrentBlock = "";
    {
        std::ifstream in(path);
        if (in.is_open()) {
            std::string line; bool inCurrent = false; std::ostringstream oss;
            while (std::getline(in, line)) {
                std::string trimmed = line;
                while (!trimmed.empty() && (trimmed.back() == '\r' || trimmed.back() == '\n')) trimmed.pop_back();
                if (trimmed == "[CURRENT_VERSION]") { inCurrent = true; continue; }
                if (trimmed == "[PREVIOUS_VERSION]") { break; }
                if (trimmed.find("[AETHER_VISION_PROJECT") != std::string::npos || trimmed.find("[NCS_STUDIO_PROJECT") != std::string::npos) continue;
                if (inCurrent || !trimmed.empty()) oss << trimmed << "\n";
            }
            oldCurrentBlock = oss.str();
        }
    }
    std::string curState = SerializeCurrentStateToString() + SerializeTimelineStateToString();
    std::ofstream out(path, std::ios::trunc);
    out << "[AETHER_VISION_PROJECT_V3]\n[CURRENT_VERSION]\n" << curState;
    if (!oldCurrentBlock.empty()) { out << "[PREVIOUS_VERSION]\n" << oldCurrentBlock; g_HasPreviousVersionInProject = true; }
    else g_HasPreviousVersionInProject = false;
    out.close();

    g_LastSavedStateSnapshot = curState;
    g_SaveStatusText = "Saved: " + path;
    g_SaveStatusTimer = 3.0f;
}

inline void TriggerQuickSaveProject() {
    if (!currentProjectPath.empty()) {
        SaveProjectToPath(currentProjectPath);
    }
    else if (!isDialogOpen) {
        RequestSaveFileAsync(7, "AetherVision Project (*.avproj)\0*.avproj\0All Files\0*.*\0", "avproj");
    }
}

inline void LoadProjectSectionFromPath(std::string path, bool loadPreviousVersion) {
    if (path.empty()) return;
    std::ifstream f(path); if (!f.is_open()) return;
    currentProjectPath = path;
    std::string newAudioPath = "", newBgImgPath = "", newBgVidPath = "", newObjPath = "", newLMapPath = "", newSpritePath = "";
    std::string vstPaths[MAX_VST_SLOTS];
    float vstMix[MAX_VST_SLOTS] = { 1.0f, 1.0f, 1.0f, 1.0f };
    bool vstOn[MAX_VST_SLOTS] = { true, true, true, true };
    float uvMinX = 0.0f, uvMinY = 0.0f, uvMaxX = 1.0f, uvMaxY = 1.0f;
    bool hasPrevSection = false; int currentSection = 0;

    u_react_jitter = 0.0f;
    u_react_hue = u_react_sat = u_react_val = u_react_alpha = u_react_gamma = 0.0f;

    std::ostringstream stateText;
    std::string line;
    while (std::getline(f, line)) {
        std::string trimmed = line;
        while (!trimmed.empty() && (trimmed.back() == '\r' || trimmed.back() == '\n')) trimmed.pop_back();
        if (trimmed == "[CURRENT_VERSION]") { currentSection = 1; continue; }
        if (trimmed == "[PREVIOUS_VERSION]") { currentSection = 2; hasPrevSection = true; continue; }

        bool shouldParse = (!loadPreviousVersion && (currentSection == 0 || currentSection == 1)) || (loadPreviousVersion && currentSection == 2);
        if (!shouldParse) continue;

        size_t eqPos = trimmed.find(" = ");
        if (eqPos == std::string::npos) continue;
        std::string key = trimmed.substr(0, eqPos), valStr = trimmed.substr(eqPos + 3);

        if (key == "Audio_Path") { newAudioPath = valStr; continue; }
        if (key == "Bg_Image_Path") { newBgImgPath = valStr; continue; }
        if (key == "Bg_Video_Path") { newBgVidPath = valStr; continue; }
        if (key == "Obj_File_Path") { newObjPath = valStr; continue; }
        if (key == "LMap_Custom_Path") { newLMapPath = valStr; continue; }
        if (key == "Sprite_File_Path") { newSpritePath = valStr; continue; }
        for (int s = 0; s < MAX_VST_SLOTS; ++s) {
            std::string prefix = "VST_Slot_" + std::to_string(s) + "_";
            if (key == prefix + "Path") vstPaths[s] = valStr;
            else if (key == prefix + "Mix") vstMix[s] = std::clamp((float)std::atof(valStr.c_str()), 0.0f, 1.0f);
            else if (key == prefix + "On") vstOn[s] = (std::atoi(valStr.c_str()) != 0);
        }
        if (key == "Bg_UV_Min_X") uvMinX = (float)std::atof(valStr.c_str());
        else if (key == "Bg_UV_Min_Y") uvMinY = (float)std::atof(valStr.c_str());
        else if (key == "Bg_UV_Max_X") uvMaxX = (float)std::atof(valStr.c_str());
        else if (key == "Bg_UV_Max_Y") uvMaxY = (float)std::atof(valStr.c_str());

        stateText << trimmed << "\n";
    }
    f.close();
    g_HasPreviousVersionInProject = hasPrevSection;

    std::string parsedStr = stateText.str();
    ApplyParamStringInMemory(parsedStr);
    if (!newObjPath.empty()) {
        LoadObjModelFromPath(newObjPath, false);
    }
    if (!newLMapPath.empty()) {
        LoadLayerMapImage(newLMapPath, false);
    }
    if (!newSpritePath.empty()) {
        LoadCustomSpriteImage(newSpritePath, false);
    }
    if (u_lmap_source_mode == LMAP_BUILTIN_TEXT) {
        g_TextMapDirty = true;
    }
    RebuildParticleBuffer();

    bool hasAnyMediaLayerLoaded = false;
    for (const auto& comp : g_Compositions) {
        for (const auto& ly : comp.layers) {
            if (ly.layerType == LAYER_MEDIA && !ly.mediaPath.empty()) { hasAnyMediaLayerLoaded = true; break; }
        }
        if (hasAnyMediaLayerLoaded) break;
    }
    if (!hasAnyMediaLayerLoaded) {
        if (!newBgVidPath.empty()) {
            int newMid = CreateMediaSceneLayerFromPath(newBgVidPath, true, -1, true);
            int idx = FindSceneLayerIndexById(newMid);
            if (idx >= 0) {
                g_FormLayers[idx].mediaUvMin[0] = uvMinX; g_FormLayers[idx].mediaUvMin[1] = uvMinY;
                g_FormLayers[idx].mediaUvMax[0] = uvMaxX; g_FormLayers[idx].mediaUvMax[1] = uvMaxY;
                g_FormLayers[idx].mediaFitMode = std::clamp(u_bg_fit_mode, 0, 3);
                g_FormLayers[idx].layerOpacity = std::clamp(u_bg_img_alpha * 100.0f, 0.0f, 100.0f);
                g_FormLayers[idx].blendMode = std::clamp(u_bg_blend_mode, 0, 3);
                SyncActiveCompFromGlobals();
            }
        }
        else if (!newBgImgPath.empty()) {
            int newMid = CreateMediaSceneLayerFromPath(newBgImgPath, false, -1, true);
            int idx = FindSceneLayerIndexById(newMid);
            if (idx >= 0) {
                g_FormLayers[idx].mediaUvMin[0] = uvMinX; g_FormLayers[idx].mediaUvMin[1] = uvMinY;
                g_FormLayers[idx].mediaUvMax[0] = uvMaxX; g_FormLayers[idx].mediaUvMax[1] = uvMaxY;
                g_FormLayers[idx].mediaFitMode = std::clamp(u_bg_fit_mode, 0, 3);
                g_FormLayers[idx].layerOpacity = std::clamp(u_bg_img_alpha * 100.0f, 0.0f, 100.0f);
                g_FormLayers[idx].blendMode = std::clamp(u_bg_blend_mode, 0, 3);
                SyncActiveCompFromGlobals();
            }
        }
    }

    ApplyTimelineStringInMemory(parsedStr);
    // 다중 오디오 클립 에셋 일괄 로드; 구버전 프로젝트에 오디오 클립이 없으면 레거시 Audio_Path 폴백 로드
    bool hadAudioInTimeline = HasAnyAudioClipOnTimeline();
    if (!hadAudioInTimeline && !newAudioPath.empty()) {
        LoadMediaFile(newAudioPath);
    }
    SyncAudioPlaybackSpans();

    for (int s = 0; s < MAX_VST_SLOTS; ++s) {
        if (!vstPaths[s].empty()) {
            LoadVst3PluginToSlot(s, vstPaths[s], (float)audioSampleRate);
            g_VstSlots[s].mix = vstMix[s];
            g_VstSlots[s].enabled = vstOn[s];
        }
    }
    u_bg_uv_min[0] = uvMinX; u_bg_uv_min[1] = uvMinY;
    u_bg_uv_max[0] = uvMaxX; u_bg_uv_max[1] = uvMaxY;

    g_LastSavedStateSnapshot = SerializeCurrentStateToString() + SerializeTimelineStateToString();
    g_UndoStack.clear();
    g_RedoStack.clear();
    RecordUndoHistoryIfChanged();
}

inline void HandleDroppedFilePath(const std::string& path, int targetTrackIdx = -1) {
    if (path.empty()) return;
    size_t dotPos = path.find_last_of('.');
    if (dotPos == std::string::npos) return;
    std::string ext = path.substr(dotPos);
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    if (ext == ".mp3" || ext == ".wav" || ext == ".flac" || ext == ".m4a" || ext == ".ogg" || ext == ".aac") {
        LoadMediaFile(path, targetTrackIdx);
        g_SaveStatusText = "Loaded Audio to Timeline: " + GetShortFileName(path); g_SaveStatusTimer = 3.0f;
    }
    else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".webp") {
        LoadBackgroundImage(path, targetTrackIdx);
        g_SaveStatusText = "Loaded Image to Timeline: " + GetShortFileName(path); g_SaveStatusTimer = 3.0f;
    }
    else if (ext == ".mp4" || ext == ".mov" || ext == ".avi" || ext == ".mkv" || ext == ".webm") {
        LoadBackgroundVideo(path, targetTrackIdx);
        g_SaveStatusText = "Loaded Video to Timeline: " + GetShortFileName(path); g_SaveStatusTimer = 3.0f;
    }
    else if (ext == ".avproj" || ext == ".ncsproj") {
        LoadProjectSectionFromPath(path, false);
        g_SaveStatusText = "Loaded Project: " + GetShortFileName(path); g_SaveStatusTimer = 3.0f;
    }
    else if (ext == ".avpreset" || ext == ".txt") {
        LoadPresetFromPath(path);
        g_SaveStatusText = "Loaded Preset: " + GetShortFileName(path); g_SaveStatusTimer = 3.0f;
    }
    else if (ext == ".obj") {
        LoadObjModelFromPath(path, true);
    }
    else if (ext == ".vst3") {
        int targetSlot = 0;
        for (int s = 0; s < MAX_VST_SLOTS; ++s) {
            if (!g_VstSlots[s].loaded) { targetSlot = s; break; }
        }
        LoadVst3PluginToSlot(targetSlot, path, (float)audioSampleRate);
        show_vst_rack_window = true;
    }
    RecordUndoHistoryIfChanged();
}