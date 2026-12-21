#pragma once
#pragma warning(disable: 4819)
#define NOMINMAX
#define GLFW_INCLUDE_NONE
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <objbase.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <codecapi.h>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <sstream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <cmath>
#include <algorithm>
#include <functional>
#include <memory>
#include <unordered_map>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <atomic>
#include <fcntl.h>
#include <io.h>

#pragma comment(linker, "/SUBSYSTEM:windows /ENTRY:mainCRTStartup")
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Gdi32.lib")
#pragma comment(lib, "Dwmapi.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Comdlg32.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#define PI_F 3.14159265358979f

enum AppMode { MODE_REALTIME, MODE_MEDIA, MODE_RENDER };
inline AppMode currentMode = MODE_MEDIA;

inline std::mutex audioMutex;
inline std::atomic<bool> isAppRunning{ true };
inline std::atomic<float> current_bass{ 0.0f };
inline bool u_monitor_vst_audio = false; // 기본값: 해제 (필요 시 사용자가 활성화)
inline bool u_monitor_dsp_audio = false;

inline std::string g_HoverHintText = "Ready. Right-click any slider or knob to create an Automation Clip. Hold Right-Shift + Drag in Timeline to Slice.";

inline void SetHoverHint(const char* hint) {
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
		g_HoverHintText = hint;
	}
}

inline bool isMonitorFullscreen = false;
inline bool isPreviewFullscreen = false;
// 0: 16:9, 1: 4:3, 2: 1:1, 3: User (Free), 4: Custom (Pixels)
inline int u_aspect_ratio_idx = 0;
inline int u_custom_aspect_w = 1920;
inline int u_custom_aspect_h = 1080;
inline const int MIN_CUSTOM_RES = 64;
inline const int MAX_CUSTOM_RES = 7680;
inline float u_ortho_blend = 0.0f;

inline std::string g_ErrorMessage = "";
inline bool g_ShowError = false;

inline std::atomic<ma_uint64> timeline_pos{ 0 };
inline float mediaDurationSec = 180.0f;
inline int u_time_format_idx = 0;

inline float u_audio_sense = 2.0f;
inline int   u_audio_detect_mode = 1; // 0: Peak (트랜지언트/어택 중심), 1: RMS (평균 에너지 중심)
inline float u_gravity_speed = 10.0f;

// ====================================================================================
// --- 2단계: Base Form 3D 지오메트리 확장 & Wavefront .OBJ 모델 로드 ---
// ====================================================================================
enum BaseFormType {
	FORM_BOX_GRID = 0,
	FORM_BOX_STRINGS = 1,
	FORM_SPHERE = 2,
	FORM_OBJ_MODEL = 3
};

inline constexpr int MAX_TOTAL_PARTICLES = 300000;
inline int u_base_form_type = FORM_BOX_GRID;

inline float u_form_size_x = 400.0f;
inline float u_form_size_y = 400.0f;
inline float u_form_size_z = 200.0f;
inline int u_form_particles_x = 100;
inline int u_form_particles_y = 100;
inline int u_form_particles_z = 3;
inline float u_form_sphere_radius = 220.0f;
inline float u_form_sphere_hollow = 1.0f;    // 0.0 = 속이 찬 볼륨 구체 ~ 1.0 = 표면 껍질
inline float u_form_strings_density = 4.0f;  // 1.0 ~ 16.0 (스트링 축 방향 밀집도)
inline int u_form_strings_axis = 0;          // 0: X축 스트링, 1: Z축 스트링
enum ObjSampleMode {
	OBJ_SAMPLE_VERTICES = 0,
	OBJ_SAMPLE_EDGES = 1,
	OBJ_SAMPLE_SURFACE = 2
};

inline std::string u_obj_file_path = "";
inline float u_obj_scale = 260.0f;           // 정규화된 .obj 모델 크기 배율
inline int   u_obj_sample_mode = OBJ_SAMPLE_VERTICES;
inline int   u_obj_surface_count = 30000;
inline bool  u_obj_sequence_enabled = false;
inline float u_obj_sequence_fps = 24.0f;
inline bool  u_obj_sequence_loop = true;
inline bool  u_obj_solid_base_enabled = false;
inline float u_obj_solid_dissolve_thresh = 0.12f;
inline int   g_ObjSequenceCount = 0;
inline int   g_ObjSequenceCurFrame = 0;

// 기존 Transform & Space 식별자와의 1:1 호환 참조 (오토메이션·직렬화 주소 통일)
inline int& particles_x = u_form_particles_x;
inline int& particles_y = u_form_particles_y;
inline int& particles_z = u_form_particles_z;
inline float& u_size_x = u_form_size_x;
inline float& u_size_y = u_form_size_y;
inline float& u_size_z = u_form_size_z;
inline int g_SafeGridX = 100;
inline int g_SafeGridY = 100;
inline int g_SafeGridZ = 3;
inline int total_particles = 100 * 100 * 3;
inline GLuint objVertexSSBO = 0;
inline int g_ObjVertexCount = 0;
inline std::vector<float> g_ObjNormalizedVerts;

inline void ComputeSafeParticleGridDims(int reqX, int reqY, int reqZ, int& outX, int& outY, int& outZ, int& outTotal) {
	outX = std::clamp(reqX, 1, 1000);
	outY = std::clamp(reqY, 1, 1000);
	outZ = std::clamp(reqZ, 1, 500);
	long long prod = (long long)outX * (long long)outY * (long long)outZ;
	if (prod > MAX_TOTAL_PARTICLES) {
		if (outZ == 1) {
			double s2 = std::sqrt((double)MAX_TOTAL_PARTICLES / (double)prod);
			outX = std::max(1, (int)std::floor(outX * s2));
			outY = std::max(1, (int)std::floor(outY * s2));
		}
		else {
			double s3 = std::cbrt((double)MAX_TOTAL_PARTICLES / (double)prod);
			outX = std::max(1, (int)std::floor(outX * s3));
			outY = std::max(1, (int)std::floor(outY * s3));
			outZ = std::max(1, (int)std::floor(outZ * s3));
		}
		while ((long long)outX * (long long)outY * (long long)outZ > MAX_TOTAL_PARTICLES) {
			if (outX >= outY && outX >= outZ && outX > 1) --outX;
			else if (outY >= outZ && outY > 1) --outY;
			else if (outZ > 1) --outZ;
			else break;
		}
	}
	outTotal = std::max(1, outX * outY * outZ);
}
inline float u_pos_x = 0.0f;
inline float u_pos_y = 0.0f;
inline float u_zoom = 1.0f;
inline float u_rot_x = 0.0f;
inline float u_rot_y = 0.0f;
inline float u_rot_z = 0.0f;

// ====================================================================================
// --- 3D 공간 카메라 & 실시간 피사계 심도(DOF) 파라미터 (오토메이션·저장·Undo 지원) ---
// ====================================================================================
inline constexpr float DEFAULT_CAM_POS_Z = 1490.0f; // FOV 45deg 기준 기존 기본 구도(halfH=617.14)와 동일 프레임 정합
inline float u_cam_pos_x = 0.0f;
inline float u_cam_pos_y = 0.0f;
inline float u_cam_pos_z = DEFAULT_CAM_POS_Z;

inline float u_cam_target_x = 0.0f;
inline float u_cam_target_y = 0.0f;
inline float u_cam_target_z = 0.0f;

inline float u_cam_fov = 45.0f;              // 10.0 ~ 120.0 deg
inline float u_cam_roll = 0.0f;              // -180.0 ~ 180.0 deg
inline float u_cam_near = 1.0f;
inline float u_cam_far = 5000.0f;

inline bool  u_cam_dof_enabled = false;
inline float u_cam_focus_dist = DEFAULT_CAM_POS_Z;
inline float u_cam_aperture = 15.0f;         // 0.0 ~ 100.0
inline float u_cam_dof_blur_scale = 1.0f;    // 0.1 ~ 4.0
inline int   u_cam_parent_layer_id = -1;     // -1: None, >0: SceneLayer::layerId (예: Null Object 페어런팅)

// ====================================================================================
// --- 7단계-D: 카메라 거리 기반 가시성 제어 (Visibility: Near/Far Fade, Vanish & Depth Fog) ---
// ====================================================================================
inline bool  u_vis_enabled = false;
inline float u_vis_near_vanish = 20.0f;
inline float u_vis_near_fade = 100.0f;
inline float u_vis_far_fade = 1500.0f;
inline float u_vis_far_vanish = 3000.0f;
inline bool  u_vis_far_color_fog = false;
inline float u_vis_fog_color[3] = { 0.04f, 0.05f, 0.07f };

struct Vec3f {
	float x = 0.0f, y = 0.0f, z = 0.0f;
	Vec3f operator+(const Vec3f& o) const { return { x + o.x, y + o.y, z + o.z }; }
	Vec3f operator-(const Vec3f& o) const { return { x - o.x, y - o.y, z - o.z }; }
	Vec3f operator*(float s) const { return { x * s, y * s, z * s }; }
};

inline float Vec3Dot(const Vec3f& a, const Vec3f& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3f Vec3Cross(const Vec3f& a, const Vec3f& b) {
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
inline float Vec3Length(const Vec3f& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
inline Vec3f Vec3Normalize(const Vec3f& v, Vec3f fallback = { 0.0f, 0.0f, -1.0f }) {
	float len = Vec3Length(v);
	if (len < 1e-5f) return fallback;
	return { v.x / len, v.y / len, v.z / len };
}

// Column-major 4x4 행렬 (OpenGL uniform mat4 직접 전달용, 외부 수학 라이브러리 미의존)
struct Mat4f {
	float m[16] = {
		1,0,0,0,
		0,1,0,0,
		0,0,1,0,
		0,0,0,1
	};
};

inline void ComputeCameraBasis(Vec3f& outRight, Vec3f& outUp, Vec3f& outForward) {
	Vec3f eye = { u_cam_pos_x, u_cam_pos_y, u_cam_pos_z };
	Vec3f tgt = { u_cam_target_x, u_cam_target_y, u_cam_target_z };
	outForward = Vec3Normalize(tgt - eye, { 0.0f, 0.0f, -1.0f });
	Vec3f worldUp = { 0.0f, 1.0f, 0.0f };
	if (std::abs(Vec3Dot(outForward, worldUp)) > 0.999f) {
		worldUp = { 0.0f, 0.0f, (outForward.y > 0.0f) ? 1.0f : -1.0f };
	}
	Vec3f r0 = Vec3Normalize(Vec3Cross(outForward, worldUp), { 1.0f, 0.0f, 0.0f });
	Vec3f u0 = Vec3Cross(r0, outForward);
	float rollRad = u_cam_roll * (PI_F / 180.0f);
	float c = std::cos(rollRad);
	float s = std::sin(rollRad);
	outRight = r0 * c + u0 * s;
	outUp = r0 * (-s) + u0 * c;
}

inline Mat4f MakeCameraViewMatrix() {
	Vec3f eye = { u_cam_pos_x, u_cam_pos_y, u_cam_pos_z };
	Vec3f r, u, f;
	ComputeCameraBasis(r, u, f);
	Mat4f out;
	out.m[0] = r.x;  out.m[4] = r.y;  out.m[8]  = r.z;  out.m[12] = -Vec3Dot(r, eye);
	out.m[1] = u.x;  out.m[5] = u.y;  out.m[9]  = u.z;  out.m[13] = -Vec3Dot(u, eye);
	out.m[2] = -f.x; out.m[6] = -f.y; out.m[10] = -f.z; out.m[14] =  Vec3Dot(f, eye);
	out.m[3] = 0.0f; out.m[7] = 0.0f; out.m[11] = 0.0f; out.m[15] =  1.0f;
	return out;
}

inline Mat4f MakePerspectiveMatrix(float fovDeg, float aspect, float nearZ, float farZ) {
	float safeFov = std::clamp(fovDeg, 10.0f, 120.0f);
	float safeAspect = std::max(0.05f, aspect);
	float safeNear = std::max(0.1f, nearZ);
	float safeFar = std::max(safeNear + 10.0f, farZ);
	float f = 1.0f / std::tan(safeFov * 0.5f * (PI_F / 180.0f));
	Mat4f out;
	for (int i = 0; i < 16; ++i) out.m[i] = 0.0f;
	out.m[0]  = f / safeAspect;
	out.m[5]  = f;
	out.m[10] = (safeFar + safeNear) / (safeNear - safeFar);
	out.m[11] = -1.0f;
	out.m[14] = (2.0f * safeFar * safeNear) / (safeNear - safeFar);
	return out;
}

inline Mat4f MakeOrthoMatrix(float halfW, float halfH, float nearZ, float farZ) {
	float w = std::max(1.0f, halfW);
	float h = std::max(1.0f, halfH);
	float safeNear = std::max(0.1f, nearZ);
	float safeFar = std::max(safeNear + 10.0f, farZ);
	Mat4f out;
	for (int i = 0; i < 16; ++i) out.m[i] = 0.0f;
	out.m[0]  = 1.0f / w;
	out.m[5]  = 1.0f / h;
	out.m[10] = -2.0f / (safeFar - safeNear);
	out.m[14] = -(safeFar + safeNear) / (safeFar - safeNear);
	out.m[15] = 1.0f;
	return out;
}

inline Mat4f MakeLookAtMatrix(Vec3f eye, Vec3f target) {
	Vec3f f = Vec3Normalize(target - eye);
	if (Vec3Length(f) < 1e-5f) f = { 0.0f, 0.0f, -1.0f };
	Vec3f worldUp = (std::abs(f.y) > 0.985f) ? Vec3f{ 0.0f, 0.0f, 1.0f } : Vec3f{ 0.0f, 1.0f, 0.0f };
	Vec3f r = Vec3Normalize(Vec3Cross(f, worldUp));
	Vec3f u = Vec3Cross(r, f);
	Mat4f out;
	out.m[0] = r.x;  out.m[4] = r.y;  out.m[8]  = r.z;  out.m[12] = -Vec3Dot(r, eye);
	out.m[1] = u.x;  out.m[5] = u.y;  out.m[9]  = u.z;  out.m[13] = -Vec3Dot(u, eye);
	out.m[2] = -f.x; out.m[6] = -f.y; out.m[10] = -f.z; out.m[14] =  Vec3Dot(f, eye);
	out.m[3] = 0.0f; out.m[7] = 0.0f; out.m[11] = 0.0f; out.m[15] =  1.0f;
	return out;
}

inline Mat4f Mat4Mul(const Mat4f& A, const Mat4f& B) {
	Mat4f C;
	for (int col = 0; col < 4; ++col) {
		for (int row = 0; row < 4; ++row) {
			float sum = 0.0f;
			for (int k = 0; k < 4; ++k) {
				sum += A.m[k * 4 + row] * B.m[col * 4 + k];
			}
			C.m[col * 4 + row] = sum;
		}
	}
	return C;
}

inline Mat4f MakeTranslateMatrix(float tx, float ty, float tz) {
	Mat4f M;
	M.m[12] = tx; M.m[13] = ty; M.m[14] = tz;
	return M;
}

inline Mat4f MakeScaleMatrix(float sx, float sy, float sz) {
	Mat4f M;
	M.m[0] = sx; M.m[5] = sy; M.m[10] = sz;
	return M;
}

inline Mat4f MakeRotateXMatrix(float deg) {
	float r = deg * (PI_F / 180.0f);
	float c = std::cos(r), s = std::sin(r);
	Mat4f M;
	M.m[5] = c;  M.m[9]  = -s;
	M.m[6] = s;  M.m[10] =  c;
	return M;
}

inline Mat4f MakeRotateYMatrix(float deg) {
	float r = deg * (PI_F / 180.0f);
	float c = std::cos(r), s = std::sin(r);
	Mat4f M;
	M.m[0] =  c; M.m[8]  = s;
	M.m[2] = -s; M.m[10] = c;
	return M;
}

inline Mat4f MakeRotateZMatrix(float deg) {
	float r = deg * (PI_F / 180.0f);
	float c = std::cos(r), s = std::sin(r);
	Mat4f M;
	M.m[0] = c; M.m[4] = -s;
	M.m[1] = s; M.m[5] =  c;
	return M;
}

inline Vec3f TransformPoint3(const Mat4f& M, Vec3f p) {
	return {
		M.m[0] * p.x + M.m[4] * p.y + M.m[8]  * p.z + M.m[12],
		M.m[1] * p.x + M.m[5] * p.y + M.m[9]  * p.z + M.m[13],
		M.m[2] * p.x + M.m[6] * p.y + M.m[10] * p.z + M.m[14]
	};
}

inline Vec3f TransformDir3(const Mat4f& M, Vec3f d) {
	return {
		M.m[0] * d.x + M.m[4] * d.y + M.m[8]  * d.z,
		M.m[1] * d.x + M.m[5] * d.y + M.m[9]  * d.z,
		M.m[2] * d.x + M.m[6] * d.y + M.m[10] * d.z
	};
}

inline Mat4f MakeCameraViewMatrixFromVectors(Vec3f eye, Vec3f tgt, Vec3f baseUp, float rollDeg, Vec3f& outRight, Vec3f& outUp, Vec3f& outForward) {
	outForward = Vec3Normalize(tgt - eye, { 0.0f, 0.0f, -1.0f });
	Vec3f worldUp = Vec3Normalize(baseUp, { 0.0f, 1.0f, 0.0f });
	if (std::abs(Vec3Dot(outForward, worldUp)) > 0.999f) {
		worldUp = { 0.0f, 0.0f, (outForward.y > 0.0f) ? 1.0f : -1.0f };
	}
	Vec3f r0 = Vec3Normalize(Vec3Cross(outForward, worldUp), { 1.0f, 0.0f, 0.0f });
	Vec3f u0 = Vec3Cross(r0, outForward);
	float rollRad = rollDeg * (PI_F / 180.0f);
	float c = std::cos(rollRad);
	float s = std::sin(rollRad);
	outRight = r0 * c + u0 * s;
	outUp = r0 * (-s) + u0 * c;
	Mat4f out;
	out.m[0] = outRight.x;   out.m[4] = outRight.y;   out.m[8]  = outRight.z;   out.m[12] = -Vec3Dot(outRight, eye);
	out.m[1] = outUp.x;      out.m[5] = outUp.y;      out.m[9]  = outUp.z;      out.m[13] = -Vec3Dot(outUp, eye);
	out.m[2] = -outForward.x;out.m[6] = -outForward.y;out.m[10] = -outForward.z;out.m[14] =  Vec3Dot(outForward, eye);
	out.m[3] = 0.0f;         out.m[7] = 0.0f;         out.m[11] = 0.0f;         out.m[15] =  1.0f;
	return out;
}

inline void Reset3DCameraToDefault() {
	u_cam_pos_x = 0.0f;
	u_cam_pos_y = 0.0f;
	u_cam_pos_z = DEFAULT_CAM_POS_Z;
	u_cam_target_x = 0.0f;
	u_cam_target_y = 0.0f;
	u_cam_target_z = 0.0f;
	u_cam_fov = 45.0f;
	u_cam_roll = 0.0f;
	u_cam_near = 1.0f;
	u_cam_far = 5000.0f;
	u_cam_focus_dist = DEFAULT_CAM_POS_Z;
	u_cam_parent_layer_id = -1;
}

inline float u_pt_size = 2.0f;

// ====================================================================================
// --- 5단계: Particle Type 확장 및 입자 속성 고도화 (6종 타입 · 무작위 편차 · 커스텀 스프라이트) ---
// ====================================================================================
enum ParticleType {
	PARTICLE_SPHERE = 0,
	PARTICLE_GLOW_SPHERE = 1,
	PARTICLE_STAR = 2,
	PARTICLE_CLOUDLET = 3,
	PARTICLE_POLYGON = 4,
	PARTICLE_CUSTOM_SPRITE = 5,
	PARTICLE_TEXTURED_POLYGON_3D = 6
};
inline int   u_particle_type = PARTICLE_SPHERE;
inline float u_particle_feather = 0.5f;         // 0.0 ~ 1.0
inline float u_particle_size_random = 0.0f;     // 0.0 ~ 1.0
inline float u_particle_opacity_random = 0.0f;  // 0.0 ~ 1.0
inline float u_particle_rotation = 0.0f;        // -360.0 ~ 360.0 deg
inline float u_particle_rot_random = 0.0f;      // 0.0 ~ 1.0
enum SpriteTimeMode {
	SPRITE_TIME_LOOP = 0,
	SPRITE_TIME_ONCE = 1,
	SPRITE_TIME_RANDOM_STILL = 2,
	SPRITE_TIME_RANDOM_LOOP = 3
};

inline std::string u_sprite_file_path = "";
inline GLuint customSpriteTexture = 0;
inline int   customSpriteTexW = 0, customSpriteTexH = 0;
inline int   u_sprite_grid_cols = 1;            // 1 ~ 16
inline int   u_sprite_grid_rows = 1;            // 1 ~ 16
inline float u_sprite_anim_fps = 24.0f;         // 1.0 ~ 60.0
inline int   u_sprite_time_mode = SPRITE_TIME_LOOP;
inline bool  u_sprite_is_video = false;

// 7단계-A: 3D 회전 Textured Polygon (Instanced Quad) 전용 3축 회전/자전/조명 파라미터
inline float u_pt_rot_x = 0.0f;                 // -360.0 ~ 360.0 deg
inline float u_pt_rot_y = 0.0f;
inline float u_pt_rot_z = 0.0f;
inline float u_pt_rot_random_x = 0.0f;          // 0.0 ~ 1.0
inline float u_pt_rot_random_y = 0.0f;
inline float u_pt_rot_random_z = 0.0f;
inline float u_pt_rot_speed_x = 0.0f;           // -360.0 ~ 360.0 deg/sec
inline float u_pt_rot_speed_y = 0.0f;
inline float u_pt_rot_speed_z = 0.0f;
inline bool  u_polygon_orient_to_camera = false;
inline bool  u_polygon_double_sided_lighting = true;

// 7단계-C: String Taper (Box Strings 가닥 양 끝 크기/투명도 감쇠)
inline float u_string_taper_size = 0.0f;        // 0.0 ~ 1.0
inline float u_string_taper_opacity = 0.0f;     // 0.0 ~ 1.0
inline float u_string_taper_curve = 1.5f;       // 0.5 ~ 4.0

// 7단계-B: Quick Maps (Size / Opacity / Color over X, Y, Z) 데이터 구조
struct QuickMapCurvePoint {
	float t = 0.0f; // 0.0 ~ 1.0
	float v = 1.0f; // 0.0 ~ 1.0
};

struct QuickMapAxisCurve {
	bool enabled = false;
	std::vector<QuickMapCurvePoint> points = { { 0.0f, 1.0f }, { 1.0f, 1.0f } };
};

struct QuickMapColorStop {
	float t = 0.0f;
	float rgba[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
};

enum QuickMapColorAxis {
	QMAP_COL_OFF = 0,
	QMAP_COL_X = 1,
	QMAP_COL_Y = 2,
	QMAP_COL_Z = 3,
	QMAP_COL_RADIAL = 4
};

struct QuickMapState {
	QuickMapAxisCurve sizeCurves[3];
	QuickMapAxisCurve opacityCurves[3];
	int colorAxis = QMAP_COL_OFF;
	float colorStrength = 1.0f;
	std::vector<QuickMapColorStop> colorStops = {
		{ 0.0f, { 0.35f, 0.72f, 1.0f, 1.0f } },
		{ 1.0f, { 1.0f, 0.52f, 0.32f, 1.0f } }
	};
	uint64_t revision = 1;

	bool isAnyActive() const {
		if (colorAxis != QMAP_COL_OFF && colorStrength > 0.001f) return true;
		for (int a = 0; a < 3; ++a) {
			if (sizeCurves[a].enabled || opacityCurves[a].enabled) return true;
		}
		return false;
	}
};

inline QuickMapState g_QuickMap;
inline float u_qmap_color_strength = 1.0f;      // 0.0 ~ 1.0 (오토메이션/모듈레이션 연동)

inline int u_glow_rad = 40;
inline float u_glow_int = 0.0f;
inline float u_noise_scale = 0.006f;
inline float u_flow_speed = 3.0f;
inline float u_flow_x = 0.0f;
inline float u_flow_y = -1.0f;
inline float u_flow_z = 0.0f;
inline float& u_fractal_flow_x = u_flow_x;
inline float& u_fractal_flow_y = u_flow_y;
inline float& u_fractal_flow_z = u_flow_z;

// 8단계-A1: Fractal Field 고도화 (Seamless Loop, Affect Size/Opacity, Radial 변위)
enum FractalDispMode {
	FRAC_DISP_XYZ = 0,
	FRAC_DISP_RADIAL = 1
};
inline bool  u_fractal_flow_loop = false;
inline float u_fractal_loop_seconds = 8.0f;     // 2.0 ~ 30.0 sec
inline float u_fractal_affect_size = 0.0f;      // 0.0 ~ 2.0
inline float u_fractal_affect_opacity = 0.0f;   // 0.0 ~ 1.0
inline int   u_fractal_disp_mode = FRAC_DISP_XYZ;

// 8단계-A3: 속도 벡터 기반 실시간 모션 블러 (Velocity Motion Blur / Streaklet)
inline bool  u_motion_blur_enabled = false;
inline float u_motion_blur_shutter = 1.0f;      // 0.0 ~ 2.0
inline int   u_motion_blur_samples = 5;         // 2 ~ 8
// ====================================================================================
// --- 4단계: 고급 변형 필드 (Disperse / Twist / Kaleidospace / Multi-Spherical / 1D FFT Audio React) ---
// ====================================================================================
inline float u_disperse_amount = 0.0f;         // 0.0 ~ 500.0
inline float u_disperse_seed = 1.0f;           // 0.0 ~ 1000.0
inline float u_disperse_lmap_strength = 0.0f;  // 0.0 ~ 1.0 (Layer Map 밝기 마스킹 비율)

inline float u_twist_amount = 0.0f;            // -360.0 ~ 360.0 deg
inline int   u_twist_axis = 1;                 // 0: X, 1: Y, 2: Z

enum KaleidoMode {
	KALEIDO_OFF = 0,
	KALEIDO_MIRROR_X = 1,
	KALEIDO_MIRROR_XY = 2,
	KALEIDO_MIRROR_XYZ = 3,
	KALEIDO_RADIAL_6 = 4,
	KALEIDO_RADIAL_8 = 5
};
inline int   u_kaleido_mode = KALEIDO_OFF;
inline float u_kaleido_offset_x = 0.0f;        // -500.0 ~ 500.0
inline float u_kaleido_offset_y = 0.0f;        // -500.0 ~ 500.0
inline float u_kaleido_offset_z = 0.0f;        // -500.0 ~ 500.0

inline constexpr int MAX_SPHERICAL_FIELDS = 4;
struct SphericalFieldSlot {
	bool  enabled = false;
	float posX = 0.0f;
	float posY = 0.0f;
	float posZ = 0.0f;
	float radius = 180.0f;
	float strength = 1.0f; // > 0: 밀어내기(Repel), < 0: 끌어당기기(Attract)
	float feather = 120.0f;
};
inline SphericalFieldSlot g_SphericalFields[MAX_SPHERICAL_FIELDS];

inline void ResetSphericalFieldsToDefault() {
	g_SphericalFields[0] = { false,  0.0f,   0.0f, 0.0f, 290.0f,  1.0f, 150.0f };
	g_SphericalFields[1] = { false, -180.0f, 0.0f, 0.0f, 180.0f,  1.0f, 100.0f };
	g_SphericalFields[2] = { false,  180.0f, 0.0f, 0.0f, 180.0f,  1.0f, 100.0f };
	g_SphericalFields[3] = { false,  0.0f,  180.0f, 0.0f, 180.0f, -1.0f, 100.0f };
}

// 기존 단일 구형 필드 파라미터는 0번 슬롯과 1:1 호환 참조 (구버전 .avproj 및 오토메이션 유지)
inline float& u_sph_radius = g_SphericalFields[0].radius;
inline float& u_sph_feather = g_SphericalFields[0].feather;
inline float u_frac_displace = 0.0f;
inline float u_react_frac = 0.0f;
inline float u_react_sph = 0.0f;

// 1D FFT 스펙트럼 텍스처 기반 정밀 Audio React
enum AudioSpectrumAxis {
	AUDIO_AXIS_X = 0,
	AUDIO_AXIS_Y = 1,
	AUDIO_AXIS_Z = 2,
	AUDIO_AXIS_RADIAL = 3
};
inline constexpr int AUDIO_FFT_TEX_BINS = 256;
inline GLuint audioFftTex1D = 0;
inline float g_AudioFftGpuData[AUDIO_FFT_TEX_BINS] = { 0.0f };

inline int   u_audio_map_axis = AUDIO_AXIS_X;
inline float u_audio_freq_min = 0.0f;            // 0.0 ~ 1.0
inline float u_audio_freq_max = 1.0f;            // 0.0 ~ 1.0
inline float u_audio_target_displace = 0.0f;     // 0.0 ~ 300.0
inline float u_audio_target_size = 0.0f;         // 0.0 ~ 300.0 %
inline float u_audio_target_opacity = 0.0f;      // 0.0 ~ 100.0 %
inline float u_audio_target_disperse = 0.0f;     // 0.0 ~ 300.0

// ====================================================================================
// --- 6단계: 3D 조명(Point/Spot) & Shadowlets / 유체·바람 물리 / 멀티 Form 레이어 ---
// ====================================================================================
enum SceneLightType {
	LIGHT_POINT = 0,
	LIGHT_SPOT = 1
};
inline constexpr int MAX_SCENE_LIGHTS = 4;
struct SceneLight {
	bool  enabled = false;
	int   type = LIGHT_POINT;
	float posX = 0.0f, posY = 240.0f, posZ = 420.0f;
	float targetX = 0.0f, targetY = 0.0f, targetZ = 0.0f;
	float color[3] = { 1.0f, 0.96f, 0.90f };
	float intensity = 1.6f;          // 0.0 ~ 5.0
	float falloffDist = 900.0f;      // 50.0 ~ 4000.0
	float spotConeAngle = 42.0f;     // 5.0 ~ 120.0 deg
	float spotFeather = 0.35f;       // 0.01 ~ 1.0
};
inline SceneLight g_SceneLights[MAX_SCENE_LIGHTS];
inline float u_ambient_intensity = 0.18f;        // 0.0 ~ 2.0
inline float u_ambient_color[3] = { 0.72f, 0.80f, 0.95f };

inline bool  u_shadowlets_enabled = false;
inline float u_shadowlets_opacity = 0.65f;       // 0.0 ~ 1.0
inline float u_shadowlets_radius = 240.0f;       // 20.0 ~ 1500.0
inline float u_shadowlets_color[3] = { 0.05f, 0.07f, 0.14f };

inline void ResetSceneLightsToDefault() {
	g_SceneLights[0] = { false, LIGHT_POINT, -260.0f,  260.0f, 480.0f,  0.0f, 0.0f, 0.0f, { 1.00f, 0.94f, 0.85f }, 1.8f, 1100.0f, 42.0f, 0.35f };
	g_SceneLights[1] = { false, LIGHT_POINT,  320.0f,  140.0f, 240.0f,  0.0f, 0.0f, 0.0f, { 0.45f, 0.78f, 1.00f }, 1.4f, 1000.0f, 45.0f, 0.35f };
	g_SceneLights[2] = { false, LIGHT_SPOT,     0.0f,  420.0f, 220.0f,  0.0f, 0.0f, 0.0f, { 0.95f, 0.55f, 1.00f }, 1.6f, 1200.0f, 40.0f, 0.40f };
	g_SceneLights[3] = { false, LIGHT_POINT,    0.0f, -280.0f, 360.0f,  0.0f, 0.0f, 0.0f, { 0.35f, 0.95f, 0.80f }, 1.1f, 1000.0f, 50.0f, 0.35f };
	u_ambient_intensity = 0.18f;
	u_ambient_color[0] = 0.72f; u_ambient_color[1] = 0.80f; u_ambient_color[2] = 0.95f;
	u_shadowlets_enabled = false;
	u_shadowlets_opacity = 0.65f;
	u_shadowlets_radius = 240.0f;
	u_shadowlets_color[0] = 0.05f; u_shadowlets_color[1] = 0.07f; u_shadowlets_color[2] = 0.14f;
}

// 6단계-B: 유체/바람 물리 (Directional Wind + 3D Curl Noise Fluid Turbulence)
inline float u_wind_x = 0.0f;                    // -500.0 ~ 500.0
inline float u_wind_y = 0.0f;                    // -500.0 ~ 500.0
inline float u_wind_z = 0.0f;                    // -500.0 ~ 500.0
inline float u_wind_affect_disperse = 0.70f;     // 0.0 ~ 1.0

inline bool  u_fluid_enabled = false;
inline float u_fluid_strength = 60.0f;           // 0.0 ~ 400.0
inline float u_fluid_scale = 0.006f;             // 0.0005 ~ 0.03
inline float u_fluid_speed = 1.2f;               // 0.0 ~ 10.0
inline float u_fluid_swirl = 1.0f;               // 0.0 ~ 3.0

enum LayerMapSourceMode {
	LMAP_NONE = 0,
	LMAP_TIMELINE_MEDIA = 1,
	LMAP_CUSTOM_IMAGE = 2,
	LMAP_BUILTIN_TEXT = 3,
	LMAP_PRECOMP = 4
};
enum LayerMapAxis {
	LMAP_AXIS_XY = 0,
	LMAP_AXIS_XZ = 1,
	LMAP_AXIS_YZ = 2,
	LMAP_AXIS_SPHERICAL = 3,
	LMAP_AXIS_CYLINDRICAL = 4
};
enum LayerMapTimeMode {
	LMAP_TIME_CURRENT = 0,
	LMAP_TIME_LOOP = 1,
	LMAP_TIME_FREEZE = 2
};

inline constexpr int MAX_LMAP_SLOTS = 3; // Slot A (0), Slot B (1), Slot C (2)

struct LayerMapSlot {
	int   sourceMode = LMAP_NONE;
	int   mediaLayerId = -1;            // LMAP_TIMELINE_MEDIA: -1 = 자동(첫 활성 미디어 레이어), >0 = 지정 LAYER_MEDIA ID
	int   precompId = -1;               // LMAP_PRECOMP: 대상 Pre-Comp ID
	std::string customPath = "";        // LMAP_CUSTOM_IMAGE: 커스텀 이미지 경로
	int   axis = LMAP_AXIS_XY;          // XY / XZ / YZ / Spherical / Cylindrical
	bool  invertLuma = false;
	float uvScale = 1.0f;               // 0.1 ~ 5.0
	float uvOffsetX = 0.0f;             // -2.0 ~ 2.0
	float uvOffsetY = 0.0f;             // -2.0 ~ 2.0
	int   timeMode = LMAP_TIME_CURRENT; // Current / Loop / Freeze
	float freezeTime = 0.0f;            // 0.0 ~ 300.0 sec
};

// 범용 3D 씬 레이어 스택 (Form / Solid / Null / Adjustment / Pre-Comp / Media)
enum SceneLayerType {
	LAYER_FORM = 0,
	LAYER_SOLID = 1,
	LAYER_NULL = 2,
	LAYER_ADJUSTMENT = 3,
	LAYER_PRECOMP = 4,
	LAYER_MEDIA = 5
};

enum MediaFitMode {
	MEDIA_FIT_COVER = 0,
	MEDIA_FIT_CONTAIN = 1,
	MEDIA_FIT_STRETCH = 2,
	MEDIA_FIT_NATIVE = 3
};

enum LayerMaskShape {
	MASK_RECT = 0,
	MASK_ELLIPSE = 1,
	MASK_POLYGON = 2
};

enum LayerMaskMode {
	MASK_ADD = 0,
	MASK_SUBTRACT = 1
};

enum TrackMatteMode {
	MATTE_NONE = 0,
	MATTE_ALPHA = 1,
	MATTE_ALPHA_INV = 2,
	MATTE_LUMA = 3,
	MATTE_LUMA_INV = 4
};

struct Vec2f {
	float x = 0.0f;
	float y = 0.0f;
};

inline constexpr int MAX_MASK_POINTS = 16;
inline constexpr int MAX_MASK_GPU_VERTS = 32;
inline constexpr int MAX_COMPOSITIONS = 8;

enum GizmoMode {
	GIZMO_NONE = 0,
	GIZMO_MOVE = 1,
	GIZMO_ROTATE = 2,
	GIZMO_SCALE = 3
};

enum FormLayerBlendMode {
	LAYER_BLEND_ADDITIVE = 0,
	LAYER_BLEND_ALPHA = 1,
	LAYER_BLEND_SCREEN = 2,
	LAYER_BLEND_MULTIPLY = 3
};
inline constexpr int MAX_FORM_LAYERS = 12;
inline constexpr int MAX_SCENE_LAYERS = MAX_FORM_LAYERS;
inline int g_NextLayerId = 2;
inline int u_gizmo_mode = GIZMO_NONE;
inline bool u_show_gizmo = true;
inline bool u_mask_edit_mode = false;

// 뷰포트 3D 기즈모 투영용 최근 렌더 프레임 행렬 캐시
inline Mat4f g_LastFrameCamViewMat;
inline Mat4f g_LastFrameCamProjMat;
inline Mat4f g_LastFrameSceneBaseMat;
inline bool  g_HasLastFrameCameraMats = false;

// ====================================================================================
// --- 12단계-B2: 멀티 카메라 뷰 & 3D 분할 뷰포트 (1 / 2 / 4 Views) ---
// ====================================================================================
enum ViewportLayoutMode {
	VIEW_LAYOUT_1 = 0, // 기본값: 단일 Active Camera 뷰 (추가 렌더 비용 0)
	VIEW_LAYOUT_2 = 1, // 2분할 좌/우 뷰
	VIEW_LAYOUT_4 = 2  // 4분할 2x2 뷰
};

enum ViewportCameraType {
	VCAM_ACTIVE = 0,
	VCAM_FRONT = 1,
	VCAM_TOP = 2,
	VCAM_LEFT = 3,
	VCAM_RIGHT = 4,
	VCAM_CUSTOM_3D = 5,
	VCAM_TYPE_COUNT = 6
};

struct CameraRenderOverride {
	bool  enabled = false;
	bool  isOrtho = false;
	Mat4f viewMat;
	Mat4f projMat;
	Mat4f orthoMat;
	Vec3f eyePos = { 0.0f, 0.0f, 600.0f };
	Vec3f camRight = { 1.0f, 0.0f, 0.0f };
	Vec3f camUp = { 0.0f, 1.0f, 0.0f };
	Vec3f camFwd = { 0.0f, 0.0f, -1.0f };
	float camDist = 600.0f;
	float tanHalfFov = 0.41421356f;
	float camNear = 1.0f;
	float camFar = 12000.0f;
};

struct ViewportPaneState {
	int   camType = VCAM_ACTIVE;
	// Custom 3D 자유 탐색 카메라 상태 (Active Camera 독립)
	float customYawDeg = 35.0f;
	float customPitchDeg = 22.0f;
	float customDist = 920.0f;
	float customTargetX = 0.0f;
	float customTargetY = 0.0f;
	float customTargetZ = 0.0f;
	// 직교 뷰(Front / Top / Left / Right) 독립 팬/줌 상태
	float orthoPanX = 0.0f;
	float orthoPanY = 0.0f;
	float orthoZoom = 1.0f;
	// 보조 뷰 전용 오프스크린 렌더링 리소스
	GLuint hdrFbo = 0;
	GLuint hdrColorTex[2] = { 0, 0 };
	GLuint hdrDepthRbo = 0;
	GLuint outFbo = 0;
	GLuint outTex = 0;
	int    fboW = 0;
	int    fboH = 0;
	// 3D 가이드 와이어프레임 투영용 캐시
	Mat4f  lastViewMat;
	Mat4f  lastProjMat;
	bool   hasLastMats = false;
};

inline int u_viewport_layout = VIEW_LAYOUT_1;
inline int u_active_viewport_pane = 0;
inline ViewportPaneState g_ViewportPanes[4];
inline bool g_ShowViewportGuides = true;

inline void ResetViewportPaneCamera(ViewportPaneState& pane) {
	pane.customYawDeg = 35.0f;
	pane.customPitchDeg = 22.0f;
	pane.customDist = 920.0f;
	pane.customTargetX = 0.0f;
	pane.customTargetY = 0.0f;
	pane.customTargetZ = 0.0f;
	pane.orthoPanX = 0.0f;
	pane.orthoPanY = 0.0f;
	pane.orthoZoom = 1.0f;
}

inline void InitDefaultViewportPanes() {
	g_ViewportPanes[0].camType = VCAM_ACTIVE;
	g_ViewportPanes[1].camType = VCAM_TOP;
	g_ViewportPanes[2].camType = VCAM_FRONT;
	g_ViewportPanes[3].camType = VCAM_CUSTOM_3D;
	for (int i = 0; i < 4; ++i) ResetViewportPaneCamera(g_ViewportPanes[i]);
}

// 활성 레이어 메타 편집용 전역 미러 (오토메이션·Modulation Matrix·Alt+클릭 리셋·UI 공유)
inline float u_layer_anchor_x = 0.0f;
inline float u_layer_anchor_y = 0.0f;
inline float u_layer_anchor_z = 0.0f;
inline float u_layer_pos_x = 0.0f;
inline float u_layer_pos_y = 0.0f;
inline float u_layer_pos_z = 0.0f;
inline float u_layer_rot_x = 0.0f;
inline float u_layer_rot_y = 0.0f;
inline float u_layer_rot_z = 0.0f;
inline float u_layer_scale = 1.0f;       // 레거시 단일 배율 (.avproj 하위 호환)
inline float u_layer_scale_x = 100.0f;   // 3축 개별 스케일 (%)
inline float u_layer_scale_y = 100.0f;
inline float u_layer_scale_z = 100.0f;
inline float u_layer_opacity = 100.0f;   // 0 ~ 100 %
inline float u_layer_glow_weight = 1.0f;

// Solid Layer 활성 편집 미러
inline float u_solid_w = 500.0f;
inline float u_solid_h = 500.0f;
inline float u_solid_color[4] = { 0.16f, 0.24f, 0.38f, 1.0f };
inline bool  u_solid_grad_en = false;
inline float u_solid_color2[4] = { 0.04f, 0.06f, 0.10f, 1.0f };

// Adjustment Layer 활성 편집 미러
inline float u_adj_brightness = 0.0f;    // -1.0 ~ 1.0
inline float u_adj_contrast = 1.0f;      // 0.0 ~ 3.0
inline float u_adj_hue_shift = 0.0f;     // -180.0 ~ 180.0 deg
inline float u_adj_saturation = 1.0f;    // 0.0 ~ 3.0
inline float u_adj_exposure = 0.0f;      // -3.0 ~ 3.0 EV
inline float u_adj_glow_boost = 0.0f;    // -1.0 ~ 3.0

// 10단계: Layer Mask · Track Matte · Pre-Composition 활성 편집 미러
inline bool  u_mask_enabled = false;
inline int   u_mask_shape = MASK_RECT;
inline int   u_mask_mode = MASK_ADD;
inline float u_mask_feather = 12.0f;     // 0.0 ~ 200.0 px
inline float u_mask_expansion = 0.0f;    // -100.0 ~ 100.0 px
inline float u_mask_opacity = 100.0f;    // 0.0 ~ 100.0 %
inline float u_mask_pos_x = 0.0f;        // -1.0 ~ 1.0 (정규화 뷰포트 오프셋)
inline float u_mask_pos_y = 0.0f;        // -1.0 ~ 1.0
inline float u_mask_scale_x = 60.0f;     // 5.0 ~ 250.0 %
inline float u_mask_scale_y = 60.0f;     // 5.0 ~ 250.0 %
inline float u_mask_rotation = 0.0f;     // -180.0 ~ 180.0 deg
inline bool  u_mask_smooth_bezier = true;

inline int   u_track_matte_mode = MATTE_NONE;
inline int   u_track_matte_source_id = -1; // -1: 바로 위 레이어 자동 사용
inline bool  u_track_matte_hide_source = true;

inline int   u_precomp_source_id = -1;     // LAYER_PRECOMP 참조 대상 Comp ID
inline int   u_lmap_precomp_id = -1;       // Form Layer Map (LMAP_PRECOMP) 참조 대상 Comp ID

// 다중 독립 3D 미디어 레이어(LAYER_MEDIA) 활성 편집 미러
inline std::string u_media_path = "";
inline bool  u_media_is_video = false;
inline int   u_media_fit_mode = MEDIA_FIT_CONTAIN;
inline float u_media_uv_min[2] = { 0.0f, 0.0f };
inline float u_media_uv_max[2] = { 1.0f, 1.0f };
inline float u_media_time_offset = 0.0f;
inline bool  u_media_loop = true;
inline float u_media_playback_speed = 1.0f;
inline bool  u_media_reverse = false;
inline float u_media_orig_duration_sec = 0.0f;

// 고급 모드 (파라미터 입력 최솟값/최댓값 제한 해제 — 기본값 false, 첫 활성화 시 경고 모달 표시)
inline bool  u_advanced_mode = false;
inline bool  g_ShowAdvancedModeConfirmModal = false;

// ====================================================================================
// --- 11단계: 레이어별 모듈형 이펙트 파이프라인 (Modular Per-Layer Effect Stack) ---
// ====================================================================================
enum LayerEffectType {
	FX_COLOR_CORRECTION = 0,
	FX_GAUSSIAN_BLUR = 1,
	FX_DIR_RADIAL_BLUR = 2,
	FX_GLOW = 3,
	FX_CHROMATIC_ABERRATION = 4,
	FX_TURBULENT_DISPLACE = 5,
	FX_DISPLACEMENT_MAP = 6,
	FX_TYPE_COUNT = 7
};

inline constexpr int MAX_LAYER_EFFECTS = 16;
inline int g_NextEffectId = 1;

struct LayerEffect {
	int   effectId = 1;
	int   type = FX_COLOR_CORRECTION;
	bool  enabled = true;
	bool  expanded = false; // 앱 시작 및 추가 시 기본 접힘

	// 1) Color Correction
	float ccExposure = 0.0f;       // -4.0 ~ 4.0 EV
	float ccBrightness = 0.0f;     // -1.0 ~ 1.0
	float ccContrast = 1.0f;       // 0.0 ~ 3.0
	float ccSaturation = 1.0f;     // 0.0 ~ 3.0
	float ccHueShift = 0.0f;       // -180.0 ~ 180.0 deg
	float ccTemperature = 0.0f;    // -1.0 ~ 1.0
	float ccTint = 0.0f;           // -1.0 ~ 1.0
	float ccBlackPoint = 0.0f;     // 0.0 ~ 0.9
	float ccWhitePoint = 1.0f;     // 0.1 ~ 1.0
	float ccGamma = 1.0f;          // 0.2 ~ 3.0

	// 2) Gaussian Blur (2-Pass Separable)
	float blurRadius = 12.0f;      // 0.0 ~ 100.0 px
	int   blurEdgeMode = 0;        // 0: Clamp, 1: Repeat

	// 3) Directional / Radial(Zoom) Blur
	int   dirBlurMode = 0;         // 0: Directional, 1: Radial Zoom
	float dirBlurAmount = 18.0f;   // 0.0 ~ 120.0
	float dirBlurAngle = 0.0f;     // -180.0 ~ 180.0 deg
	float dirBlurCenterX = 0.5f;   // 0.0 ~ 1.0
	float dirBlurCenterY = 0.5f;   // 0.0 ~ 1.0
	int   dirBlurSamples = 16;     // 8 ~ 32

	// 4) Per-Layer Optical Glow (Modes 1~5 통합, 기본 반경 40px)
	float glowThreshold = 0.0f;    // 0.0 ~ 2.0 (0 = 전체 발광 / >0 = 하이라이트 추출)
	float glowRadius = 40.0f;      // 0.0 ~ 120.0 px (기본 40px)
	float glowIntensity = 1.5f;    // 0.0 ~ 10.0
	int   glowBlendMode = 0;       // 레거시 호환 (0: Additive, 1: Screen)
	int   glowOpticalMode = 5;     // 1:Additive, 2:Screen, 3:Dark Shadow Aura, 4:White-Hot Rim, 5:3D Translucent Silk
	float glowShadowOpacity = 0.0f;// 0.0 ~ 2.0
	float glowWhiteHotMix = 1.0f;  // 0.1 ~ 2.5
	float glowChromaShift = 5.5f;  // 1.0 ~ 20.0
	float glowTint[3] = { 1.0f, 1.0f, 1.0f };

	// 5) Chromatic Aberration
	float chromaAmount = 8.0f;     // 0.0 ~ 50.0 px
	int   chromaMode = 1;          // 0: Directional, 1: Radial
	float chromaAngle = 0.0f;      // -180.0 ~ 180.0 deg

	// 6) Turbulent Displace / Glitch
	float turbAmount = 24.0f;      // 0.0 ~ 150.0 px
	float turbSize = 90.0f;        // 10.0 ~ 400.0 px
	float turbEvolution = 0.0f;    // 0.0 ~ 3600.0 deg
	float glitchAmount = 0.0f;     // 0.0 ~ 1.0
	float glitchScanlines = 48.0f; // 8.0 ~ 240.0

	// 7) Displacement Map (Layer / Timeline Media / Pre-Comp)
	int   dmapSourceMode = 0;      // 0: Timeline Media, 1: Pre-Comp
	int   dmapPrecompId = -1;
	int   dmapChannelMode = 0;     // 0: Luminance, 1: R/G Channels
	float dmapMaxH = 30.0f;        // -200.0 ~ 200.0 px
	float dmapMaxV = 30.0f;        // -200.0 ~ 200.0 px
};

inline void ResetLayerEffectParams(LayerEffect& fx) {
	int keepId = fx.effectId;
	int keepType = fx.type;
	bool keepEn = fx.enabled;
	bool keepExp = fx.expanded;
	fx = LayerEffect{};
	fx.effectId = keepId;
	fx.type = keepType;
	fx.enabled = keepEn;
	fx.expanded = keepExp;
}

// 활성 이펙트 핵심 파라미터 오토메이션/Modulation Matrix 바인딩 미러
inline float u_fx_cc_exposure = 0.0f;
inline float u_fx_cc_brightness = 0.0f;
inline float u_fx_cc_contrast = 1.0f;
inline float u_fx_cc_saturation = 1.0f;
inline float u_fx_cc_hue = 0.0f;
inline float u_fx_blur_radius = 12.0f;
inline float u_fx_dirblur_amount = 18.0f;
inline float u_fx_dirblur_angle = 0.0f;
inline float u_fx_glow_threshold = 0.0f;
inline float u_fx_glow_radius = 40.0f;
inline float u_fx_glow_intensity = 1.5f;
inline float u_fx_glow_shadow_op = 0.0f;
inline float u_fx_glow_white_hot = 1.0f;
inline float u_fx_glow_chroma = 5.5f;
inline float u_fx_chroma_amount = 8.0f;
inline float u_fx_turb_amount = 24.0f;
inline float u_fx_turb_evolution = 0.0f;
inline float u_fx_glitch_amount = 0.0f;
inline float u_fx_dmap_h = 30.0f;
inline float u_fx_dmap_v = 30.0f;

inline std::vector<Vec2f> DefaultMaskPolygonPoints() {
	return { { 0.25f, 0.25f }, { 0.75f, 0.25f }, { 0.75f, 0.75f }, { 0.25f, 0.75f } };
}

struct FormLayer {
	int   layerId = 1;
	int   layerType = LAYER_FORM;
	int   parentLayerId = -1;
	std::string name = "Form Layer 1";
	bool  visible = true;
	int   blendMode = LAYER_BLEND_ADDITIVE;
	float anchorX = 0.0f, anchorY = 0.0f, anchorZ = 0.0f;
	float layerPosX = 0.0f, layerPosY = 0.0f, layerPosZ = 0.0f;
	float layerRotX = 0.0f, layerRotY = 0.0f, layerRotZ = 0.0f;
	float layerScale = 1.0f;
	float layerScaleX = 100.0f, layerScaleY = 100.0f, layerScaleZ = 100.0f;
	float layerOpacity = 100.0f;
	float glowWeight = 1.0f;
	// 레이어별 2D / 3D 스위치: true = 3D 카메라(Persp/Ortho, FOV, Orbit/Dolly) 적용, false = 화면 정합 2D 고정 평면
	// (구버전 프로젝트 호환을 위해 구조체 기본값은 3D, 신규 Media/Solid/Pre-Comp 생성 시 2D로 초기화)
	bool  is3DLayer = true;

	// Solid Layer 속성 (LAYER_SOLID)
	float solidWidth = 500.0f;
	float solidHeight = 500.0f;
	float solidColor[4] = { 0.16f, 0.24f, 0.38f, 1.0f };
	bool  solidGradEnabled = false;
	float solidColor2[4] = { 0.04f, 0.06f, 0.10f, 1.0f };

	// Adjustment Layer 속성 (LAYER_ADJUSTMENT)
	float adjBrightness = 0.0f;
	float adjContrast = 1.0f;
	float adjHueShift = 0.0f;
	float adjSaturation = 1.0f;
	float adjExposure = 0.0f;
	float adjGlowBoost = 0.0f;

	// 10단계: Layer Mask (도형 & 베지어/폴리곤 경로)
	bool  maskEnabled = false;
	int   maskShape = MASK_RECT;
	int   maskMode = MASK_ADD;
	float maskFeather = 12.0f;
	float maskExpansion = 0.0f;
	float maskOpacity = 100.0f;
	float maskPosX = 0.0f;
	float maskPosY = 0.0f;
	float maskScaleX = 60.0f;
	float maskScaleY = 60.0f;
	float maskRotation = 0.0f;
	bool  maskSmoothBezier = true;
	std::vector<Vec2f> maskPoints = DefaultMaskPolygonPoints();

	// 10단계: Track Matte (Alpha / Luma Matte)
	int   trackMatteMode = MATTE_NONE;
	int   trackMatteSourceLayerId = -1;
	bool  trackMatteHideSource = true;

	// 10단계: Pre-Composition 참조 ID (LAYER_PRECOMP & LMAP_PRECOMP)
	int   precompSourceCompId = -1;
	int   lmapPrecompId = -1;

	// 다중 독립 3D 미디어 레이어 (LAYER_MEDIA: Image / Video)
	std::string mediaPath = "";
	bool  mediaIsVideo = false;
	int   mediaFitMode = MEDIA_FIT_CONTAIN; // 0:Cover, 1:Contain, 2:Stretch, 3:Native Size
	float mediaUvMin[2] = { 0.0f, 0.0f };
	float mediaUvMax[2] = { 1.0f, 1.0f };
	float mediaTimeOffset = 0.0f;
	bool  mediaLoop = true;
	float mediaPlaybackSpeed = 1.0f;
	bool  mediaReverse = false;
	float mediaOrigDurationSec = 0.0f;

	// 11단계: 레이어별 모듈형 이펙트 스택 (Modular Per-Layer Effect Stack)
	std::vector<LayerEffect> effects;
	int   selectedEffectIdx = -1;

	// Base Form (전문 3D 파티클 격자 표준 초기값)
	int   baseFormType = FORM_BOX_GRID;
	int   formParticlesX = 100, formParticlesY = 100, formParticlesZ = 3;
	float formSizeX = 400.0f, formSizeY = 400.0f, formSizeZ = 200.0f;
	float formSphereRadius = 220.0f;
	float formSphereHollow = 1.0f;
	float formStringsDensity = 4.0f;
	int   formStringsAxis = 0;
	float stringTaperSize = 0.0f;
	float stringTaperOpacity = 0.0f;
	float stringTaperCurve = 1.5f;
	std::string objFilePath = "";
	float objScale = 260.0f;
	int   objSampleMode = OBJ_SAMPLE_VERTICES;
	int   objSurfaceCount = 30000;
	bool  objSequenceEnabled = false;
	float objSequenceFps = 24.0f;
	bool  objSequenceLoop = true;
	bool  objSolidBaseEnabled = false;
	float objSolidDissolveThresh = 0.12f;

	// Particle Type & Shape (+ 7단계 3D Textured Polygon 회전/조명 + 3단계 Animated Sprite)
	float ptSize = 2.0f;
	float coreRatio = 0.5f;
	int   particleType = PARTICLE_SPHERE;
	float particleFeather = 0.5f;
	float particleSizeRandom = 0.0f;
	float particleOpacityRandom = 0.0f;
	float particleRotation = 0.0f;
	float particleRotRandom = 0.0f;
	float ptRotX = 0.0f, ptRotY = 0.0f, ptRotZ = 0.0f;
	float ptRotRandomX = 0.0f, ptRotRandomY = 0.0f, ptRotRandomZ = 0.0f;
	float ptRotSpeedX = 0.0f, ptRotSpeedY = 0.0f, ptRotSpeedZ = 0.0f;
	bool  polygonOrientToCamera = false;
	bool  polygonDoubleSidedLighting = true;
	std::string spriteFilePath = "";
	int   spriteGridCols = 1;
	int   spriteGridRows = 1;
	float spriteAnimFps = 24.0f;
	int   spriteTimeMode = SPRITE_TIME_LOOP;
	bool  spriteIsVideo = false;

	// 7단계-B: Quick Maps (Over X / Y / Z)
	QuickMapState quickMap;

	// Layer Maps (독립 3슬롯 A/B/C + 채널별 슬롯 할당 + Opacity Map) & Built-in Text
	LayerMapSlot lmapSlots[MAX_LMAP_SLOTS];
	int   lmapSourceMode = LMAP_NONE;
	int   lmapAxis = LMAP_AXIS_XY;
	std::string lmapCustomPath = "";
	bool  lmapColorEn = false;
	float lmapColorStrength = 100.0f;
	int   lmapColorSlotIdx = 0;
	bool  lmapOpacityEn = false;
	float lmapOpacityStrength = 100.0f;
	bool  lmapOpacityInvert = false;
	int   lmapOpacitySlotIdx = 0;
	bool  lmapSizeEn = false;
	float lmapSizeStrength = 100.0f;
	int   lmapSizeSlotIdx = 0;
	bool  lmapDispEn = false;
	bool  lmapDispBipolar = true;
	float lmapDispX = 0.0f, lmapDispY = 0.0f, lmapDispZ = 120.0f;
	int   lmapDispSlotIdx = 0;
	bool  lmapFractalEn = false;
	float lmapFractalStrength = 100.0f;
	int   lmapFractalSlotIdx = 0;
	int   lmapDisperseSlotIdx = 0;
	bool  lmapRotEn = false;
	float lmapRotStrength = 180.0f;
	int   lmapRotSlotIdx = 0;
	bool  lmapTwistEn = false;
	float lmapTwistStrength = 100.0f;
	int   lmapTwistSlotIdx = 0;
	bool  lmapAudioEn = false;
	float lmapAudioStrength = 100.0f;
	int   lmapAudioSlotIdx = 0;
	int   lmapTimeMode = LMAP_TIME_CURRENT;
	float lmapFreezeTime = 0.0f;
	bool  lmapInvertLuma = false;
	float lmapUvScale = 1.0f;
	float lmapUvOffsetX = 0.0f, lmapUvOffsetY = 0.0f;

	std::string textContent = "AETHER\nVISION";
	std::string textFontName = "Malgun Gothic";
	bool  textBold = true;
	float textFontSize = 240.0f;
	float textLetterSpacing = 0.0f;
	float textLineSpacing = 1.15f;
	int   textAlign = 1;

	// Fractal / Jitter / Disperse / Twist / Kaleido / Multi-Spherical / Audio React
	int   formGenerationMode = 0;
	int   fractalType = 0;
	float baseJitter = 0.0f;
	float reactJitter = 0.0f;
	float noiseScale = 0.006f;
	float flowSpeed = 3.0f;
	float flowX = 0.0f, flowY = -1.0f, flowZ = 0.0f;
	bool  fractalFlowLoop = false;
	float fractalLoopSeconds = 8.0f;
	float fractalAffectSize = 0.0f;
	float fractalAffectOpacity = 0.0f;
	int   fractalDispMode = FRAC_DISP_XYZ;
	float fracDisplace = 0.0f;
	float reactFrac = 0.0f;
	float reactSph = 0.0f;

	// 8단계-A3: 속도 벡터 기반 모션 블러
	bool  motionBlurEnabled = false;
	float motionBlurShutter = 1.0f;
	int   motionBlurSamples = 5;

	float disperseAmount = 0.0f;
	float disperseSeed = 1.0f;
	float disperseLmapStrength = 0.0f;
	float twistAmount = 0.0f;
	int   twistAxis = 1;
	int   kaleidoMode = KALEIDO_OFF;
	float kaleidoOffsetX = 0.0f, kaleidoOffsetY = 0.0f, kaleidoOffsetZ = 0.0f;
	SphericalFieldSlot sphericalFields[MAX_SPHERICAL_FIELDS] = {
		{ false,  0.0f,   0.0f, 0.0f, 290.0f,  1.0f, 150.0f },
		{ false, -180.0f, 0.0f, 0.0f, 180.0f,  1.0f, 100.0f },
		{ false,  180.0f, 0.0f, 0.0f, 180.0f,  1.0f, 100.0f },
		{ false,  0.0f,  180.0f, 0.0f, 180.0f, -1.0f, 100.0f }
	};

	int   audioMapAxis = AUDIO_AXIS_X;
	float audioFreqMin = 0.0f;
	float audioFreqMax = 1.0f;
	float audioTargetDisplace = 0.0f;
	float audioTargetSize = 0.0f;
	float audioTargetOpacity = 0.0f;
	float audioTargetDisperse = 0.0f;

	// Fluid & Wind
	float windX = 0.0f, windY = 0.0f, windZ = 0.0f;
	float windAffectDisperse = 0.70f;
	bool  fluidEnabled = false;
	float fluidStrength = 60.0f;
	float fluidScale = 0.006f;
	float fluidSpeed = 1.2f;
	float fluidSwirl = 1.0f;

	// Color & HSVA Audio React (순수 흰색 #FFFFFF 기본값)
	float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	float ptHue = 0.0f;
	float ptSat = 0.0f;
	float ptVal = 100.0f;
	float ptAlpha = 100.0f;
	float reactHue = 0.0f, reactSat = 0.0f, reactVal = 0.0f, reactAlpha = 0.0f, reactGamma = 0.0f;

	// Part 2-1: 타임라인 CLIP_LAYER 연동 여부 (구버전 .avproj 하위 호환용: false면 기존처럼 상시 표시)
	bool hasTimelineClipBound = false;
};

struct FormLayerGpuCache {
	GLuint particleSSBO = 0;
	int    ssboCapacity = 0;
	GLuint objVertexSSBO = 0;
	int    objVertexCount = 0;
	GLuint objSolidVAO = 0;
	GLuint objSolidVBO = 0;
	int    objSolidVertCount = 0;
	std::string loadedObjPath = "";
	int    loadedObjSampleMode = -1;
	int    loadedObjSurfaceCount = -1;
	bool   loadedObjSeqEnabled = false;
	std::vector<std::string> objSeqPaths;
	int    objSeqCurFrame = -1;
	bool   objSeqHasNormBounds = false;
	float  objSeqNormCx = 0.0f, objSeqNormCy = 0.0f, objSeqNormCz = 0.0f, objSeqNormInvE = 1.0f;
	std::unordered_map<int, std::vector<float>> objSeqFrameCache;
	std::unordered_map<int, std::vector<float>> objSeqSolidCache;
	std::vector<int> objSeqCacheOrder;
	GLuint lmapTex = 0;
	int    lmapW = 0, lmapH = 0;
	std::string loadedLmapPath = "";
	GLuint slotLmapTex[MAX_LMAP_SLOTS] = { 0, 0, 0 };
	int    slotLmapW[MAX_LMAP_SLOTS] = { 0, 0, 0 };
	int    slotLmapH[MAX_LMAP_SLOTS] = { 0, 0, 0 };
	std::string slotLoadedLmapPath[MAX_LMAP_SLOTS] = { "", "", "" };
	GLuint slotFreezeTex[MAX_LMAP_SLOTS] = { 0, 0, 0 };
	std::string slotFreezePath[MAX_LMAP_SLOTS] = { "", "", "" };
	float  slotFreezeTime[MAX_LMAP_SLOTS] = { -999.0f, -999.0f, -999.0f };
	GLuint spriteTex = 0;
	int    spriteW = 0, spriteH = 0;
	std::string loadedSpritePath = "";
	GLuint textTex = 0;
	std::string lastText = "";
	std::string lastFont = "";
	bool   lastBold = true;
	float  lastSize = -1.0f;
	float  lastLetter = -9999.0f;
	float  lastLine = -1.0f;
	int    lastAlign = -1;
	GLuint quickMapLutTex = 0;
	uint64_t lastQuickMapRev = 0;
	bool   velocityInitialized = false;
	int    lastBaseFormType = -1;
	GLuint lmapFreezeTex = 0;
	std::string loadedFreezeVideoPath = "";
	float  loadedFreezeTime = -999.0f;
};

using SceneLayer = FormLayer;
inline std::vector<FormLayer> g_FormLayers = { FormLayer{} };
inline int active_form_layer_idx = 0;
inline FormLayerGpuCache g_FormLayerGpu[MAX_FORM_LAYERS];

// 10단계: 중첩 Pre-Composition (최대 8개 컴포지션, 각 컴포지션별 독립 레이어 스택·오프스크린 FBO·GPU 캐시)
struct SceneComposition {
	int compId = 1;
	std::string name = "Main Comp";
	std::vector<FormLayer> layers = { FormLayer{} };
	int activeLayerIdx = 0;
	GLuint fbo = 0;
	GLuint colorTex[2] = { 0, 0 };
	GLuint depthRbo = 0;
	int fboW = 0;
	int fboH = 0;
};
inline std::vector<SceneComposition> g_Compositions;
inline int g_ActiveCompIdx = 0;
inline int g_NextCompId = 2;
inline FormLayerGpuCache g_CompLayerGpu[MAX_COMPOSITIONS][MAX_FORM_LAYERS];

inline int u_fractal_type = 0;

// 파티클 컬러 (RGBA 및 개별 오토메이션 가능한 H, S, V, A — 순수 흰색 기본값)
inline float u_color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
inline float u_pt_hue = 0.0f;    // 0 ~ 360 deg
inline float u_pt_sat = 0.0f;    // 0 ~ 100 %
inline float u_pt_val = 100.0f;  // 0 ~ 100 %
inline float u_pt_alpha = 100.0f;// 0 ~ 100 %

// H, S, V, A, Gamma 오디오 반응도 (0% ~ 100%)
inline float u_react_hue = 0.0f;
inline float u_react_sat = 0.0f;
inline float u_react_val = 0.0f;
inline float u_react_alpha = 0.0f;
inline float u_react_gamma = 0.0f;

inline float u_bg_color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
inline float u_gamma = 1.0f;
inline float u_bg_gamma = 1.0f;
inline float u_core_ratio = 0.5f;
inline float u_bg_img_alpha = 1.0f;
inline int   u_bg_blend_mode = 0; // 0: Normal, 1: Additive, 2: Screen, 3: Multiply

// ====================================================================================
// --- 오디오 기반 범용 모듈레이션 소스 & Modulation Matrix 데이터 구조 (비파괴 실시간 라우팅) ---
// ====================================================================================
enum ModSource {
	MOD_AUDIO_SUB = 0,   // 20 ~ 60 Hz
	MOD_AUDIO_BASS = 1,  // 60 ~ 250 Hz
	MOD_AUDIO_MID = 2,   // 250 ~ 2000 Hz
	MOD_AUDIO_HIGH = 3,  // 2000 ~ 16000 Hz
	MOD_AUDIO_RMS = 4,   // 전체 음량 RMS
	MOD_AUDIO_PEAK = 5,  // 어택/트랜지언트 피크
	MOD_SOURCE_COUNT = 6
};

struct ModulationRoute {
	int         source = MOD_AUDIO_BASS;
	std::string targetParamId = "";
	int         targetCompId = -1;   // 레이어 종속 파라미터 소속 컴프 ID (-1 = 전역)
	int         targetLayerId = -1;  // 레이어 종속 파라미터 대상 FormLayer::layerId (-1 = 전역)
	float       amount = 0.25f;      // -1.0 ~ +1.0
	bool        bipolar = false;
	float       smoothing = 0.18f;   // 0.0 ~ 1.0
	bool        enabled = true;
	float       smoothedSrc = 0.0f;  // 런타임 스무딩 상태 (직렬화 제외)
};

struct ModParamEvalInfo {
	std::string targetKey = "";
	int    targetLayerId = -1;
	float* ptr = nullptr;
	float  baseVal = 0.0f;
	float  effectiveVal = 0.0f;
	float  minModVal = 0.0f;
	float  maxModVal = 0.0f;
	int    routeCount = 0;
};

inline float g_ModSourceValues[MOD_SOURCE_COUNT] = { 0.0f };
inline float g_ModSourceSmoothAttack[MOD_SOURCE_COUNT] = { 0.45f, 0.55f, 0.55f, 0.60f, 0.40f, 0.85f };
inline float g_ModSourceSmoothRelease[MOD_SOURCE_COUNT] = { 0.14f, 0.16f, 0.18f, 0.20f, 0.14f, 0.12f };
inline std::vector<ModulationRoute> g_ModulationRoutes;
inline std::vector<ModParamEvalInfo> g_ModParamEvals;
inline bool show_mod_matrix_window = false;
inline int  u_inspector_tab = 0; // 0: Form & Particles, 1: Fields & Physics, 2: Camera & Lights, 3: Audio & Mod, 4: Render
inline int  g_SelectedTimelineClipId = -1;
inline std::vector<int> g_SelectedTimelineClipIds;
inline bool  g_HasActiveAlignGuide = false;
inline float g_ActiveAlignGuideSec = 0.0f;

inline bool IsClipSelected(int clipId) {
	if (clipId < 0) return false;
	if (!g_SelectedTimelineClipIds.empty()) {
		for (int id : g_SelectedTimelineClipIds) {
			if (id == clipId) return true;
		}
		return false;
	}
	return (g_SelectedTimelineClipId == clipId);
}

inline void ClearClipSelection() {
	g_SelectedTimelineClipIds.clear();
	g_SelectedTimelineClipId = -1;
}

inline void SelectSingleClip(int clipId) {
	g_SelectedTimelineClipIds.clear();
	if (clipId >= 0) {
		g_SelectedTimelineClipIds.push_back(clipId);
		g_SelectedTimelineClipId = clipId;
	}
	else {
		g_SelectedTimelineClipId = -1;
	}
}

inline void AddClipToSelection(int clipId) {
	if (clipId < 0) return;
	for (int id : g_SelectedTimelineClipIds) {
		if (id == clipId) {
			g_SelectedTimelineClipId = clipId;
			return;
		}
	}
	g_SelectedTimelineClipIds.push_back(clipId);
	g_SelectedTimelineClipId = clipId;
}

inline void ToggleClipSelection(int clipId) {
	if (clipId < 0) return;
	if (g_SelectedTimelineClipIds.empty() && g_SelectedTimelineClipId >= 0) {
		g_SelectedTimelineClipIds.push_back(g_SelectedTimelineClipId);
	}
	for (auto it = g_SelectedTimelineClipIds.begin(); it != g_SelectedTimelineClipIds.end(); ++it) {
		if (*it == clipId) {
			g_SelectedTimelineClipIds.erase(it);
			g_SelectedTimelineClipId = g_SelectedTimelineClipIds.empty() ? -1 : g_SelectedTimelineClipIds.back();
			return;
		}
	}
	g_SelectedTimelineClipIds.push_back(clipId);
	g_SelectedTimelineClipId = clipId;
}

// ====================================================================================
// --- 12단계-B1: 경량 바이트코드 수식 표현식 엔진 (Expression Engine) ---
// ====================================================================================
enum ExprOpCode : uint8_t {
	EX_PUSH_CONST = 0,
	EX_PUSH_VAR,
	EX_ADD,
	EX_SUB,
	EX_MUL,
	EX_DIV,
	EX_MOD,
	EX_POW,
	EX_NEG,
	EX_SIN,
	EX_COS,
	EX_TAN,
	EX_ABS,
	EX_FLOOR,
	EX_FRACT,
	EX_SQRT,
	EX_NOISE,
	EX_MIN,
	EX_MAX,
	EX_WIGGLE,
	EX_CLAMP,
	EX_LERP,
	EX_SMOOTHSTEP
};

enum ExprVarId : int {
	EXVAR_TIME = 0,
	EXVAR_FRAME = 1,
	EXVAR_BPM = 2,
	EXVAR_BEAT = 3,
	EXVAR_VALUE = 4,
	EXVAR_AUDIO_LEVEL = 5,
	EXVAR_BASS = 6,
	EXVAR_MID = 7,
	EXVAR_HIGH = 8,
	EXVAR_PI = 9
};

struct ExprInstr {
	ExprOpCode op = EX_PUSH_CONST;
	float imm = 0.0f;
	int varId = 0;
};

struct ParamExpression {
	std::string paramName;
	int targetCompId = -1;   // 레이어 종속 파라미터 소속 컴프 ID (-1 = 전역)
	int targetLayerId = -1;  // 레이어 종속 파라미터 대상 FormLayer::layerId (-1 = 전역)
	float* cachedGlobalPtr = nullptr; // O(1) 무할당 슬라이더 조회용 캐시 포인터 (직렬화 제외)
	std::string code;
	bool enabled = false;
	bool valid = true;
	std::string errorMsg;
	std::vector<ExprInstr> bytecode;
	float lastEvalVal = 0.0f;
	float lastBaseVal = 0.0f;
	uint32_t seedHash = 1u;
};

inline std::vector<ParamExpression> g_ParamExpressions;
inline bool show_expression_editor = false;
inline std::string g_ActiveExprParamName = "";
inline char g_ExprEditorBuf[1024] = "";
inline float g_TimelineDefaultCellSec = 2.0f; // 현재 타임라인 그리드 1칸 길이 (BPM=1 Bar, Time=Major Cell)

inline const char* GetModSourceShortName(int src) {
	switch (src) {
	case MOD_AUDIO_SUB:  return "Sub";
	case MOD_AUDIO_BASS: return "Bass";
	case MOD_AUDIO_MID:  return "Mid";
	case MOD_AUDIO_HIGH: return "High";
	case MOD_AUDIO_RMS:  return "RMS";
	case MOD_AUDIO_PEAK: return "Peak";
	default:             return "Audio";
	}
}

inline const char* GetModSourceFullName(int src) {
	switch (src) {
	case MOD_AUDIO_SUB:  return "Audio Sub (20-60 Hz)";
	case MOD_AUDIO_BASS: return "Audio Bass (60-250 Hz)";
	case MOD_AUDIO_MID:  return "Audio Mid (250-2k Hz)";
	case MOD_AUDIO_HIGH: return "Audio High (2k-16k Hz)";
	case MOD_AUDIO_RMS:  return "Audio RMS Level";
	case MOD_AUDIO_PEAK: return "Audio Peak / Transient";
	default:             return "Audio";
	}
}

// 5개 Glow Architecture 모드 (1:Additive, 2:Screen, 3:Shadow Aura, 4:Classic White-Hot Rim, 5:3D Translucent Silk)
inline int u_glow_mode = 5;
inline float u_shadow_opacity = 0.0f;
inline float u_white_hot_mix = 1.0f;
inline float u_chroma_shift = 5.5f;

// Grid Generation 및 오디오 반응형 Jitter
inline int u_form_generation_mode = 0;
inline float u_base_jitter = 0.0f;
inline float u_react_jitter = 0.0f;

inline bool isColorPicking = false;
inline bool wait_for_release = false;
inline float* colorPickTarget = u_color;

inline std::atomic<bool> isDialogOpen(false);
// ====================================================================================
// --- 3단계 & 5단계: Layer Maps (이미지·비디오·내장 텍스트 텍스처 기반 파티클 제어) ---
// ====================================================================================
inline int   u_lmap_source_mode = LMAP_NONE;
inline int   u_lmap_axis = LMAP_AXIS_XY;
inline std::string u_lmap_custom_path = "";
inline GLuint layerMapTexture = 0;
inline int   layerMapTexW = 0, layerMapTexH = 0;
inline GLuint dummyWhiteTex = 0;

// 5단계: 내장 Text 생성기 (Windows GDI UTF-8 오프스크린 고해상도 텍스처)
inline std::string u_text_content = "AETHER\nVISION";
inline std::string u_text_font_name = "Malgun Gothic";
inline bool  u_text_bold = true;
inline float u_text_font_size = 240.0f;         // 24.0 ~ 560.0 px (2048x1024 캔버스 기준)
inline float u_text_letter_spacing = 0.0f;      // -40.0 ~ 120.0 px
inline float u_text_line_spacing = 1.15f;       // 0.6 ~ 2.5 x
inline int   u_text_align = 1;                  // 0: Left, 1: Center, 2: Right
inline GLuint textMapTex = 0;
inline constexpr int TEXT_MAP_TEX_W = 2048;
inline constexpr int TEXT_MAP_TEX_H = 1024;
inline bool  g_TextMapDirty = true;

inline bool  u_lmap_color_en = false;
inline float u_lmap_color_strength = 100.0f;   // 0 ~ 100 %
inline bool  u_lmap_size_en = false;
inline float u_lmap_size_strength = 100.0f;    // 0 ~ 200 %
inline bool  u_lmap_disp_en = false;
inline bool  u_lmap_disp_bipolar = true;       // true: 0.5 기준 ± 양방향, false: 0~1 단방향
inline float u_lmap_disp_x = 0.0f;             // -500 ~ 500
inline float u_lmap_disp_y = 0.0f;             // -500 ~ 500
inline float u_lmap_disp_z = 120.0f;           // -500 ~ 500
inline bool  u_lmap_fractal_en = false;
inline float u_lmap_fractal_strength = 100.0f; // 0 ~ 100 %
inline bool  u_lmap_rot_en = false;
inline float u_lmap_rot_strength = 180.0f;     // -360 ~ 360 deg
inline bool  u_lmap_twist_en = false;
inline float u_lmap_twist_strength = 100.0f;   // 0 ~ 100 %
inline bool  u_lmap_audio_en = false;
inline float u_lmap_audio_strength = 100.0f;   // 0 ~ 100 %
inline int   u_lmap_time_mode = LMAP_TIME_CURRENT;
inline float u_lmap_freeze_time = 0.0f;        // 0 ~ 300 sec

inline bool  u_lmap_invert_luma = false;
inline float u_lmap_uv_scale = 1.0f;           // 0.1 ~ 5.0
inline float u_lmap_uv_offset_x = 0.0f;        // -2.0 ~ 2.0
inline float u_lmap_uv_offset_y = 0.0f;        // -2.0 ~ 2.0

// Form 채널별 독립 Layer Map 3슬롯(A/B/C) & Opacity Map 전역 편집 미러
inline int   u_lmap_active_slot_tab = 0;       // 0: Slot A, 1: Slot B, 2: Slot C
inline LayerMapSlot u_lmap_slots[MAX_LMAP_SLOTS];
inline bool  u_lmap_opacity_en = false;
inline float u_lmap_opacity_strength = 100.0f; // 0 ~ 100 %
inline bool  u_lmap_opacity_invert = false;
inline int   u_lmap_color_slot = 0;
inline int   u_lmap_opacity_slot = 0;
inline int   u_lmap_size_slot = 0;
inline int   u_lmap_disp_slot = 0;
inline int   u_lmap_fractal_slot = 0;
inline int   u_lmap_disperse_slot = 0;
inline int   u_lmap_rot_slot = 0;
inline int   u_lmap_twist_slot = 0;
inline int   u_lmap_audio_slot = 0;

// 다중 독립 미디어 애셋 캐시 (정지 이미지 공유 캐시 + 레이어별 독립 비디오 스트림 디코더)
struct CachedImageAsset {
	GLuint tex = 0;
	int    width = 0;
	int    height = 0;
	int    refCount = 0;
	bool   valid = false;
};

struct VideoMetaInfo {
	int    width = 0;
	int    height = 0;
	double durationSec = 0.0;
	double fps = 30.0;
	bool   valid = false;
};

struct VideoStreamDecoderState {
	std::string path = "";
	int    width = 0;
	int    height = 0;
	double durationSec = 0.0;
	double fps = 30.0;
	GLuint tex = 0;
	std::vector<uint8_t> frameBuf;
	FILE*  pipe = nullptr;
	HANDLE hProc = NULL;
	double pipeCurrentSec = -1.0;
	double lastTargetSec = -999.0;
	bool   hasUploadedFrame = false;

	// 역재생(Reverse Playback) 전용 바운디드 GOP 청크 프레임 캐시 (메모리 안전 상한 내 부드러운 60fps 역재생)
	std::vector<std::vector<uint8_t>> revChunkFrames;
	double revChunkStartSec = -1.0;
	double revChunkStepSec = 0.0;

	// Part A-1: 메인 렌더 스레드 무블로킹(Non-blocking) 비동기 디코더 워커 스레드 & 더블 버퍼
	std::thread workerThread;
	std::mutex  workerMutex;
	std::condition_variable workerCv;
	bool   workerStop = false;
	bool   workerRunning = false;
	bool   workerReqValid = false;
	double workerReqTargetSec = 0.0;
	bool   workerReqReverse = false;
	bool   workerReqLoop = true;
	bool   workerFlipV = true;
	bool   workerScaleToDim = false;
	std::vector<uint8_t> asyncReadyBuf;
	std::atomic<bool> asyncFrameReady{ false };
	double asyncReadySec = -999.0;

	void StopWorker() {
		if (workerThread.joinable()) {
			{
				std::lock_guard<std::mutex> lk(workerMutex);
				workerStop = true;
			}
			workerCv.notify_all();
			workerThread.join();
		}
		workerRunning = false;
		workerStop = false;
		workerReqValid = false;
		asyncFrameReady.store(false, std::memory_order_release);
	}

	void ClosePipe() {
		if (hProc) {
			TerminateProcess(hProc, 0);
			CloseHandle(hProc);
			hProc = NULL;
		}
		if (pipe) {
			fclose(pipe);
			pipe = nullptr;
		}
		pipeCurrentSec = -1.0;
	}

	void DestroyAll() {
		StopWorker();
		ClosePipe();
		if (tex != 0) {
			glDeleteTextures(1, &tex);
			tex = 0;
		}
		frameBuf.clear();
		asyncReadyBuf.clear();
		revChunkFrames.clear();
		revChunkStartSec = -1.0;
		revChunkStepSec = 0.0;
		hasUploadedFrame = false;
		lastTargetSec = -999.0;
		asyncReadySec = -999.0;
	}

	~VideoStreamDecoderState() {
		DestroyAll();
	}
};

struct MediaAssetCache {
	std::unordered_map<std::string, CachedImageAsset> images;
	std::unordered_map<std::string, VideoMetaInfo> videoMeta;
	std::unordered_map<int, std::unique_ptr<VideoStreamDecoderState>> videoDecoders;
};

inline MediaAssetCache g_MediaAssetCache;

// 1:Audio, 2:BgImg, 3:BgVid, 4:SavePreset, 5:LoadPreset, 6:RenderStart, 7:SaveProject, 8:LoadProject, 9:LoadVST3, 10:LoadOBJ, 11:LoadLayerMap(slotArg=0..2), 12:LoadCustomSprite, 13:ImportAnyMedia, 14:AddMediaLayer, 15:ReplaceMediaLayer
inline std::atomic<int> dialogAction(0);
inline std::atomic<int> dialogSlotArg(0);
inline int g_TargetTrackForNewMedia = -1;
inline std::string dialogResultPath = "";
inline std::mutex dialogMutex;

inline float u_bg_uv_min[2] = { 0.0f, 0.0f };
inline float u_bg_uv_max[2] = { 1.0f, 1.0f };
inline int loaded_bg_w = 1;
inline int loaded_bg_h = 1;
inline bool show_crop_window = false;
inline int crop_aspect_idx = 3;
inline int u_bg_fit_mode = 1;

inline GLuint bgTexture = 0;
inline bool useBgImage = false;
inline std::string loadedBgPath = "";

inline bool useBgVideo = false;
inline std::string loadedBgVideoPath = "";
inline FILE* bgVideoPipe = nullptr;
inline HANDLE hBgVideoProcess = NULL;
inline uint8_t* bgVideoBuffer = nullptr;
inline std::atomic<bool> bgVideoFrameReady(false);
inline std::atomic<bool> stopBgVideoThread(false);
inline std::thread bgVideoThread;
inline int bgVideoW = 0, bgVideoH = 0;

inline int target_render_w = 1920;
inline int target_render_fps = 60;
inline int u_render_format_idx = 0;   // 0: MP4, 1: Alpha MOV, 2: Alpha WebM
inline int u_render_backend_idx = 0;  // 0: Native (Windows Media Foundation, MP4), 1: FFmpeg (MP4 / Alpha MOV / Alpha WebM)
inline int u_render_chroma_idx = 0;   // 0: YUV 4:2:0 (yuv420p), 1: YUV 4:4:4 (yuv444p, FFmpeg)
inline int u_render_aspect_idx = 0;   // 0: Match Composition, 1: 16:9, 2: 4:3, 3: 1:1, 4: Custom (Pixels)
inline int u_render_custom_w = 1920;
inline int u_render_custom_h = 1080;
inline bool show_render_settings = false;
inline bool show_render_confirm = false;

// ====================================================================================
// --- 앱 환경 설정 (Theme / Language / Spacebar Behavior) & StudioThemePalette ---
// ====================================================================================
inline int u_app_theme = 0;          // 0: Dark Mode (Default), 1: Light Mode
inline int u_app_language = 0;       // 0: 한국어 (Korean, Default), 1: English
inline int u_spacebar_behavior = 0;  // 0: Play / Pause (Default), 1: Play / Stop
inline ma_uint64 g_LastPlayStartFrame = 0;

// ====================================================================================
// --- 프리뷰 성능 최적화 & CPU/GPU 자원 활용률 제어 설정 ---
// ====================================================================================
inline int  u_gpu_perf_profile = 1;         // 0: Eco (Low GPU), 1: Balanced (Default), 2: Maximum (Full Quality), 3: Custom
inline int  u_preview_res_scale = 0;        // 0: Full (100%), 1: Half (50%), 2: Third (33%), 3: Quarter (25%)
inline bool u_adaptive_res = true;          // 재생/드래그 중 프레임 예산 초과 시 자동 해상도 축소, 유휴 0.3초 후 복구
inline int  u_preview_glow_scale = 1;       // 0: Full (100%), 1: Half (50%, Default), 2: Quarter (25%)
inline int  u_preview_particle_density = 0; // 0: 100%, 1: 50%, 2: 25%
inline int  u_preview_fps_limit = 1;        // 0: 30 FPS, 1: 60 FPS, 2: 120 FPS, 3: Unlimited
inline bool u_vsync_enabled = true;         // glfwSwapInterval(1 / 0)
inline bool u_idle_throttle = true;         // 일시정지 유휴 또는 창 비활성 시 20 FPS 절전 스로틀링 (렌더링 중 제외)
inline int  u_cpu_core_limit_idx = 3;       // 0: 25%, 1: 50%, 2: 75%, 3: 100%
inline int  u_process_priority_idx = 1;     // 0: Below Normal, 1: Normal, 2: Above Normal
inline bool u_show_perf_hud = false;        // Composition View 우측 상단 실시간 성능 HUD 표시
inline bool show_perf_settings_modal = false;

// 실시간 성능 측정 및 적응형 스케일 런타임 상태
inline int    g_ActivePreviewScaleIdx = 0;
inline float  g_PerfEmaFrameMs = 16.6f;
inline float  g_PerfDisplayFps = 60.0f;
inline float  g_PerfDisplayFrameMs = 16.6f;
inline float  g_AdaptiveRecoverTimer = 0.0f;
inline float  g_AdaptiveDownshiftCooldown = 0.0f;
inline bool   g_IdleThrottledNow = false;
inline double g_LastUserInputTime = 0.0;
inline int    g_TotalLogicalCores = 1;
inline int    g_AssignedLogicalCores = 1;
inline int    current_blur_w = 0, current_blur_h = 0;

inline float GetPreviewScaleFactor(int scaleIdx) {
	switch (scaleIdx) {
	case 1: return 0.50f;
	case 2: return 1.0f / 3.0f;
	case 3: return 0.25f;
	default: return 1.00f;
	}
}

inline const char* GetPreviewScaleShortLabel(int scaleIdx) {
	switch (scaleIdx) {
	case 1: return "1/2";
	case 2: return "1/3";
	case 3: return "1/4";
	default: return "Full";
	}
}

inline float GetGlowScaleFactor(int glowIdx) {
	switch (glowIdx) {
	case 1: return 0.50f;
	case 2: return 0.25f;
	default: return 1.00f;
	}
}

inline const char* GetGlowScaleShortLabel(int glowIdx) {
	switch (glowIdx) {
	case 1: return "1/2";
	case 2: return "1/4";
	default: return "Full";
	}
}

inline int GetParticleDensityStride(int densityIdx) {
	switch (densityIdx) {
	case 1: return 2;
	case 2: return 4;
	default: return 1;
	}
}

inline int GetTargetFpsFromLimitIdx(int limitIdx) {
	switch (limitIdx) {
	case 0: return 30;
	case 1: return 60;
	case 2: return 120;
	default: return 0; // Unlimited
	}
}

inline void ApplyGpuPerfProfile(int profileIdx) {
	u_gpu_perf_profile = std::clamp(profileIdx, 0, 3);
	if (u_gpu_perf_profile == 0) { // Eco (Low GPU)
		u_preview_res_scale = 1;        // Half (50%)
		u_adaptive_res = true;
		u_preview_glow_scale = 2;       // Quarter (25%)
		u_preview_particle_density = 1; // 50%
		u_preview_fps_limit = 0;        // 30 FPS
		u_idle_throttle = true;
	}
	else if (u_gpu_perf_profile == 1) { // Balanced (Default)
		u_preview_res_scale = 0;        // Full (100%)
		u_adaptive_res = true;
		u_preview_glow_scale = 1;       // Half (50%)
		u_preview_particle_density = 0; // 100%
		u_preview_fps_limit = 1;        // 60 FPS
		u_idle_throttle = true;
	}
	else if (u_gpu_perf_profile == 2) { // Maximum (Full Quality)
		u_preview_res_scale = 0;        // Full (100%)
		u_adaptive_res = false;
		u_preview_glow_scale = 0;       // Full (100%)
		u_preview_particle_density = 0; // 100%
		u_preview_fps_limit = 3;        // Unlimited
		u_idle_throttle = false;
	}
	g_ActivePreviewScaleIdx = u_preview_res_scale;
	g_AdaptiveRecoverTimer = 0.0f;
	g_AdaptiveDownshiftCooldown = 0.0f;
}

inline void ApplyCpuResourceSettings() {
	SYSTEM_INFO si{};
	GetSystemInfo(&si);
	g_TotalLogicalCores = std::max(1, (int)si.dwNumberOfProcessors);

	float pct = 1.0f;
	if (u_cpu_core_limit_idx == 0) pct = 0.25f;
	else if (u_cpu_core_limit_idx == 1) pct = 0.50f;
	else if (u_cpu_core_limit_idx == 2) pct = 0.75f;

	// 실시간 오디오 콜백 안정성을 위해 최소 2개 논리 코어 유지
	int minSafeCores = std::min(2, g_TotalLogicalCores);
	int desiredCores = std::clamp((int)std::round((double)g_TotalLogicalCores * (double)pct), minSafeCores, g_TotalLogicalCores);

	HANDLE hProc = GetCurrentProcess();
	DWORD_PTR procMask = 0, sysMask = 0;
	if (GetProcessAffinityMask(hProc, &procMask, &sysMask) && sysMask != 0) {
		DWORD_PTR newMask = 0;
		int assigned = 0;
		for (int bit = 0; bit < (int)(sizeof(DWORD_PTR) * 8) && assigned < desiredCores; ++bit) {
			DWORD_PTR flag = (DWORD_PTR)1ULL << bit;
			if (sysMask & flag) {
				newMask |= flag;
				++assigned;
			}
		}
		if (newMask != 0 && SetProcessAffinityMask(hProc, newMask)) {
			g_AssignedLogicalCores = assigned;
		}
		else {
			int curCnt = 0;
			for (int bit = 0; bit < (int)(sizeof(DWORD_PTR) * 8); ++bit) {
				if (procMask & ((DWORD_PTR)1ULL << bit)) ++curCnt;
			}
			g_AssignedLogicalCores = std::max(1, curCnt);
		}
	}
	else {
		g_AssignedLogicalCores = g_TotalLogicalCores;
	}

	DWORD prioClass = NORMAL_PRIORITY_CLASS;
	if (u_process_priority_idx == 0) prioClass = BELOW_NORMAL_PRIORITY_CLASS;
	else if (u_process_priority_idx == 2) prioClass = ABOVE_NORMAL_PRIORITY_CLASS;
	SetPriorityClass(hProc, prioClass);
}

inline const char* Tr(const char* ko, const char* en) {
	return (u_app_language == 0) ? ko : en;
}

inline ImVec4 ColU32ToVec4(ImU32 c) {
	return ImGui::ColorConvertU32ToFloat4(c);
}

struct StudioThemePalette {
	bool isLight = false;

	// 4단계 계층 깊이(Depth 0 -> Depth 1 -> Depth 2 -> Depth 3) + 캔버스 베이스
	ImU32 canvasBg = 0;        // Base Canvas / Dock Bg
	ImU32 depth0 = 0;          // Depth 0: Panel Surface
	ImU32 depth1 = 0;          // Depth 1: Section Header / Card
	ImU32 depth2 = 0;          // Depth 2: Sub-section / Nested Bg
	ImU32 depth3 = 0;          // Depth 3: Control / Slider Track
	ImU32 depth3Border = 0;    // Control / Slider Track 1px Border
	ImU32 grabBorder = 0;      // Slider Grab / Handle 1px Border

	// 호환 별칭 (기존 위젯 참조용)
	ImU32 panelBg = 0;
	ImU32 controlBg = 0;
	ImU32 controlHover = 0;
	ImU32 controlDisabled = 0;

	// 테두리 & 유리 질감 스펙큘러 하이라이트
	ImU32 border = 0;
	ImU32 topHighlight = 0;
	ImU32 outerRim = 0;
	ImU32 subtleRim = 0;
	uint8_t sheenAlpha = 14;
	uint8_t sheenHoverAlpha = 22;

	// 텍스트 (Primary / Secondary / Muted)
	ImU32 textPrimary = 0;
	ImU32 textSecondary = 0;
	ImU32 textDisabled = 0;

	// Primary UI Accent & Slider Grab Handle
	ImU32 accent = 0;
	ImU32 accentHover = 0;
	ImU32 accentActive = 0;
	ImU32 sliderGrab = 0;
	ImU32 sliderGrabHover = 0;
	ImU32 sliderGrabActive = 0;

	// 시맨틱 LED / 모듈레이션 / 경고 컬러
	ImU32 semPlay = 0;
	ImU32 semStopMute = 0;
	ImU32 semState = 0;
	ImU32 modOverlay = 0;

	// 저채도 틴티드 글래스 버튼 배경 (활성 / 호버)
	ImU32 tintAccentBg = 0;
	ImU32 tintAccentHover = 0;
	ImU32 tintPlayBg = 0;
	ImU32 tintPlayHover = 0;
	ImU32 tintStopBg = 0;
	ImU32 tintStopHover = 0;
	ImU32 tintStateBg = 0;
	ImU32 tintStateHover = 0;
	ImU32 tintActionBg = 0;
	ImU32 tintActionHover = 0;

	// 타임라인 / 클립 종류별 / 파형 / 오토메이션 / Playhead / Slice 전용 토큰
	ImU32 trackRowEven = 0;
	ImU32 trackRowOdd = 0;
	ImU32 navBarBg = 0;
	ImU32 gridMajor = 0;
	ImU32 gridMinor = 0;
	ImU32 gridSub = 0;
	ImU32 gridFine = 0;

	ImU32 clipAudioBg = 0;
	ImU32 clipAudioBorder = 0;
	ImU32 clipMediaBg = 0;
	ImU32 clipMediaBorder = 0;
	ImU32 clipAutoBg = 0;
	ImU32 clipAutoBorder = 0;
	ImU32 clipAutoCurve = 0;
	ImU32 clipAutoHandle = 0;
	ImU32 clipDeleteWarn = 0;

	ImU32 wavePeak = 0;
	ImU32 waveRms = 0;
	ImU32 waveLine = 0;
	ImU32 waveZero = 0;

	ImU32 playheadColor = 0;
	ImU32 playheadCore = 0;
	ImU32 playheadGlow = 0;
	ImU32 playheadCapTop = 0;
	ImU32 playheadCapBot = 0;
	ImU32 playheadCapRim = 0;

	ImU32 sliceCore = 0;
	ImU32 sliceGlow = 0;
	ImU32 sliceTrackGuide = 0;
	ImU32 sliceTagBg = 0;

	ImU32 glassWindowBg = 0;
	ImU32 glassPopupBg = 0;
	ImU32 glassShadow = 0;
	ImU32 knobTrack = 0;
	ImU32 knobFaceTop = 0;
	ImU32 knobFaceBot = 0;
	ImU32 clipBodyBase = 0;
	ImU32 clipTitleText = 0;
};

inline const StudioThemePalette& GetTheme() {
	static const StudioThemePalette kDark = []() {
		StudioThemePalette p;
		p.isLight = false;
		// Dark Mode: "Obsidian Slate & Warm Amber / Coral"
		p.canvasBg        = IM_COL32(19, 21, 25, 255);    // #131519 Base Canvas / Dock Bg
		p.depth0          = IM_COL32(26, 29, 35, 255);    // #1A1D23 Depth 0: Panel Surface
		p.depth1          = IM_COL32(34, 38, 47, 255);    // #22262F Depth 1: Section Header / Card
		p.depth2          = IM_COL32(42, 47, 58, 255);    // #2A2F3A Depth 2: Sub-section / Nested Bg
		p.depth3          = IM_COL32(21, 24, 30, 255);    // #15181E Depth 3: Control / Slider Track
		p.depth3Border    = IM_COL32(54, 61, 75, 255);    // #363D4B
		p.grabBorder      = IM_COL32(82, 92, 110, 255);

		p.panelBg         = p.depth0;
		p.controlBg       = p.depth1;
		p.controlHover    = p.depth2;
		p.controlDisabled = IM_COL32(26, 29, 35, 185);

		p.border          = p.depth3Border;               // #363D4B
		p.topHighlight    = IM_COL32(255, 255, 255, 20);  // rgba(255,255,255,0.08)
		p.outerRim        = IM_COL32(0, 0, 0, 128);
		p.subtleRim       = IM_COL32(255, 255, 255, 20);  // rgba(255,255,255,0.08)
		p.sheenAlpha      = 15;
		p.sheenHoverAlpha = 24;

		p.textPrimary     = IM_COL32(234, 236, 239, 255); // #EAECEF
		p.textSecondary   = IM_COL32(167, 176, 190, 255); // #A7B0BE
		p.textDisabled    = IM_COL32(111, 120, 135, 215); // #6F7887

		p.accent          = IM_COL32(130, 182, 238, 255); // #82B6EE Soft Pastel Sky Blue
		p.accentHover     = IM_COL32(154, 198, 244, 255); // #9AC6F4
		p.accentActive    = IM_COL32(109, 166, 228, 255); // #6DA6E4
		p.sliderGrab      = IM_COL32(86, 96, 112, 255);   // #566070
		p.sliderGrabHover = IM_COL32(108, 120, 140, 255); // #6C788C
		p.sliderGrabActive= p.accent;                     // #82B6EE

		p.semPlay         = IM_COL32(56, 211, 159, 255);  // #38D39F Mint Emerald
		p.semStopMute     = IM_COL32(240, 100, 120, 255); // #F06478 Soft Coral Rose
		p.semState        = IM_COL32(244, 176, 66, 255);  // #F4B042 Warm Amber Gold
		p.modOverlay      = IM_COL32(56, 211, 159, 255);  // #38D39F Mint Emerald

		p.tintAccentBg    = IM_COL32(34, 49, 68, 255);
		p.tintAccentHover = IM_COL32(43, 62, 86, 255);
		p.tintPlayBg      = IM_COL32(25, 50, 44, 255);
		p.tintPlayHover   = IM_COL32(32, 64, 56, 255);
		p.tintStopBg      = IM_COL32(58, 32, 38, 255);
		p.tintStopHover   = IM_COL32(74, 40, 48, 255);
		p.tintStateBg     = IM_COL32(56, 46, 28, 255);
		p.tintStateHover  = IM_COL32(70, 57, 34, 255);
		p.tintActionBg    = IM_COL32(36, 41, 51, 255);
		p.tintActionHover = IM_COL32(46, 53, 66, 255);

		p.trackRowEven    = IM_COL32(21, 24, 30, 255);
		p.trackRowOdd     = IM_COL32(25, 28, 35, 255);
		p.navBarBg        = IM_COL32(21, 24, 30, 255);
		p.gridMajor       = IM_COL32(64, 72, 86, 195);
		p.gridMinor       = IM_COL32(47, 53, 64, 155);
		p.gridSub         = IM_COL32(38, 43, 52, 125);
		p.gridFine        = IM_COL32(31, 35, 43, 95);

		// Timeline Clips (채도 억제 + 가독성 최우선)
		p.clipAudioBg     = IM_COL32(46, 74, 98, 255);    // #2E4A62 Slate Steel
		p.clipAudioBorder = IM_COL32(96, 144, 186, 225);
		p.clipMediaBg     = IM_COL32(75, 61, 99, 255);    // #4B3D63 Muted Plum
		p.clipMediaBorder = IM_COL32(139, 117, 181, 255); // #8B75B5
		p.clipAutoBg      = IM_COL32(37, 77, 73, 255);    // #254D49 Deep Teal
		p.clipAutoBorder  = IM_COL32(90, 210, 197, 215);
		p.clipAutoCurve   = IM_COL32(90, 210, 197, 255);  // #5AD2C5
		p.clipAutoHandle  = IM_COL32(194, 232, 228, 255); // #C2E8E4
		p.clipDeleteWarn  = IM_COL32(240, 100, 120, 255); // #F06478 Coral Rose

		p.wavePeak        = IM_COL32(127, 182, 232, 145); // #7FB6E8
		p.waveRms         = IM_COL32(174, 212, 245, 218);
		p.waveLine        = IM_COL32(160, 206, 244, 245);
		p.waveZero        = IM_COL32(167, 176, 190, 34);

		p.playheadColor   = IM_COL32(244, 176, 66, 255);  // #F4B042 Warm Amber Gold
		p.playheadCore    = IM_COL32(248, 188, 86, 255);
		p.playheadGlow    = IM_COL32(244, 176, 66, 86);
		p.playheadCapTop  = IM_COL32(252, 206, 118, 255);
		p.playheadCapBot  = IM_COL32(224, 146, 36, 255);
		p.playheadCapRim  = IM_COL32(255, 238, 204, 220);

		p.sliceCore       = IM_COL32(240, 100, 120, 255); // #F06478 Soft Coral Rose
		p.sliceGlow       = IM_COL32(240, 100, 120, 92);
		p.sliceTrackGuide = IM_COL32(240, 100, 120, 118);
		p.sliceTagBg      = IM_COL32(48, 24, 30, 232);

		p.glassWindowBg   = IM_COL32(26, 29, 35, 238);    // #1A1D23 Frosted Glass
		p.glassPopupBg    = IM_COL32(24, 27, 33, 246);
		p.glassShadow     = IM_COL32(0, 0, 0, 122);
		p.knobTrack       = p.depth3;
		p.knobFaceTop     = p.depth2;
		p.knobFaceBot     = p.depth1;
		p.clipBodyBase    = IM_COL32(26, 31, 39, 225);
		p.clipTitleText   = IM_COL32(238, 242, 248, 255);
		return p;
	}();

	static const StudioThemePalette kLight = []() {
		StudioThemePalette p;
		p.isLight = true;
		// Light Mode: "Alabaster Mist & Graphite / Deep Amber / Crimson"
		p.canvasBg        = IM_COL32(226, 230, 236, 255); // #E2E6EC Base Canvas / Dock Bg
		p.depth0          = IM_COL32(239, 242, 246, 255); // #EFF2F6 Depth 0: Panel Surface
		p.depth1          = IM_COL32(228, 232, 238, 255); // #E4E8EE Depth 1: Section Header / Card
		p.depth2          = IM_COL32(217, 223, 231, 255); // #D9DFE7 Depth 2: Sub-section / Nested Bg
		p.depth3          = IM_COL32(247, 249, 251, 255); // #F7F9FB Depth 3: Control / Slider Track
		p.depth3Border    = IM_COL32(188, 196, 208, 255); // #BCC4D0
		p.grabBorder      = IM_COL32(155, 165, 180, 255); // #9BA5B4

		p.panelBg         = p.depth0;
		p.controlBg       = p.depth3;
		p.controlHover    = p.depth1;
		p.controlDisabled = IM_COL32(230, 234, 240, 210);

		p.border          = p.depth3Border;               // #BCC4D0
		p.topHighlight    = IM_COL32(255, 255, 255, 179); // rgba(255,255,255,0.70)
		p.outerRim        = IM_COL32(30, 38, 50, 31);     // rgba(30,38,50,0.12)
		p.subtleRim       = IM_COL32(255, 255, 255, 179);
		p.sheenAlpha      = 82;
		p.sheenHoverAlpha = 112;

		p.textPrimary     = IM_COL32(29, 34, 43, 255);    // #1D222B
		p.textSecondary   = IM_COL32(78, 87, 102, 255);   // #4E5766
		p.textDisabled    = IM_COL32(124, 133, 148, 225); // #7C8594

		// Refined Slate (진한 원색 파랑 금지) + 밝은 연회색 핸들(어두운 텍스트 선명한 가독성)
		p.accent          = IM_COL32(74, 85, 104, 255);   // #4A5568 Refined Slate
		p.accentHover     = IM_COL32(58, 68, 84, 255);
		p.accentActive    = IM_COL32(43, 51, 64, 255);
		p.sliderGrab      = IM_COL32(211, 217, 226, 255); // #D3D9E2
		p.sliderGrabHover = IM_COL32(195, 203, 214, 255); // #C3CBD6
		p.sliderGrabActive= IM_COL32(178, 188, 201, 255); // #B2BCC9

		p.semPlay         = IM_COL32(15, 148, 128, 255);  // #0F9480 Deep Forest Teal
		p.semStopMute     = IM_COL32(214, 69, 93, 255);   // #D6455D Muted Crimson Coral
		p.semState        = IM_COL32(217, 119, 6, 255);   // #D97706 Deep Burnished Amber
		p.modOverlay      = IM_COL32(15, 148, 128, 255);  // #0F9480 Deep Forest Teal

		p.tintAccentBg    = IM_COL32(211, 217, 226, 255); // #D3D9E2
		p.tintAccentHover = IM_COL32(195, 203, 214, 255); // #C3CBD6
		p.tintPlayBg      = IM_COL32(214, 239, 234, 255);
		p.tintPlayHover   = IM_COL32(196, 232, 225, 255);
		p.tintStopBg      = IM_COL32(249, 226, 230, 255);
		p.tintStopHover   = IM_COL32(244, 210, 216, 255);
		p.tintStateBg     = IM_COL32(250, 236, 214, 255);
		p.tintStateHover  = IM_COL32(246, 224, 192, 255);
		p.tintActionBg    = IM_COL32(232, 236, 242, 255);
		p.tintActionHover = IM_COL32(211, 217, 226, 255);

		p.trackRowEven    = IM_COL32(236, 240, 245, 255);
		p.trackRowOdd     = IM_COL32(228, 233, 239, 255);
		p.navBarBg        = IM_COL32(231, 235, 241, 255);
		p.gridMajor       = IM_COL32(174, 182, 194, 215);
		p.gridMinor       = IM_COL32(196, 203, 214, 180);
		p.gridSub         = IM_COL32(210, 216, 224, 155);
		p.gridFine        = IM_COL32(219, 224, 232, 130);

		// Timeline Clips (부드러운 파스텔 + 선명한 다크 텍스트)
		p.clipAudioBg     = IM_COL32(203, 217, 232, 255); // #CBD9E8 Powder Steel
		p.clipAudioBorder = IM_COL32(114, 145, 178, 255);
		p.clipMediaBg     = IM_COL32(219, 211, 232, 255); // #DBD3E8 Soft Lilac
		p.clipMediaBorder = IM_COL32(107, 84, 148, 255);  // #6B5494
		p.clipAutoBg      = IM_COL32(203, 227, 221, 255); // #CBE3DD Soft Sage
		p.clipAutoBorder  = IM_COL32(72, 148, 136, 235);
		p.clipAutoCurve   = IM_COL32(20, 122, 108, 255);  // #147A6C
		p.clipAutoHandle  = IM_COL32(46, 94, 87, 255);    // #2E5E57
		p.clipDeleteWarn  = IM_COL32(214, 69, 93, 255);   // #D6455D Crimson Coral

		p.wavePeak        = IM_COL32(47, 93, 138, 138);   // #2F5D8A
		p.waveRms         = IM_COL32(47, 93, 138, 215);
		p.waveLine        = IM_COL32(34, 72, 110, 242);
		p.waveZero        = IM_COL32(78, 87, 102, 54);

		p.playheadColor   = IM_COL32(217, 119, 6, 255);   // #D97706 Deep Burnished Amber
		p.playheadCore    = IM_COL32(217, 119, 6, 255);
		p.playheadGlow    = IM_COL32(217, 119, 6, 76);
		p.playheadCapTop  = IM_COL32(236, 144, 28, 255);
		p.playheadCapBot  = IM_COL32(190, 100, 4, 255);
		p.playheadCapRim  = IM_COL32(255, 234, 198, 228);

		p.sliceCore       = IM_COL32(214, 69, 93, 255);   // #D6455D Muted Crimson Coral
		p.sliceGlow       = IM_COL32(214, 69, 93, 76);
		p.sliceTrackGuide = IM_COL32(214, 69, 93, 108);
		p.sliceTagBg      = IM_COL32(252, 236, 239, 244);

		p.glassWindowBg   = IM_COL32(239, 242, 246, 242); // #EFF2F6 Frosted Mist
		p.glassPopupBg    = IM_COL32(247, 249, 251, 248);
		p.glassShadow     = IM_COL32(30, 38, 50, 44);
		p.knobTrack       = p.depth2;
		p.knobFaceTop     = p.depth3;
		p.knobFaceBot     = p.depth1;
		p.clipBodyBase    = IM_COL32(244, 247, 250, 238);
		p.clipTitleText   = IM_COL32(29, 34, 43, 255);    // #1D222B 선명한 어두운 텍스트
		return p;
	}();

	return (u_app_theme == 1) ? kLight : kDark;
}

// ====================================================================================
// --- 멀티트랙 타임라인 & 오토메이션 데이터 구조 ---
// ====================================================================================
inline float u_bpm = 128.0f;
inline int u_timeline_grid_mode = 0; // 0: BPM (Bars / Beats / Steps), 1: Time & Frames
inline bool u_snap_enabled = true;
// 0:None, 1:Line, 2:Cell, 3:1/6 Beat, 4:1/4 Beat, 5:1/3 Beat, 6:1/2 Beat, 7:Beat, 8:Bar, 9:1/4 Step, 10:1/2 Step, 11:Step, 12:1 Frame, 13:0.1 Sec, 14:1.0 Sec
inline int u_snap_mode_idx = 1; // 기본값: BPM 모드 Line

inline bool IsSnapModeValidForGrid(int snapIdx, int gridMode) {
	if (snapIdx == 0 || snapIdx == 1 || snapIdx == 2) return true; // None, Line, Cell
	if (gridMode == 0) return (snapIdx >= 3 && snapIdx <= 11);     // BPM: Step / Beat / Bar
	return (snapIdx >= 12 && snapIdx <= 14);                       // Time & FPS: 1 Frame / 0.1 Sec / 1.0 Sec
}

inline int GetDefaultSnapModeForGrid(int gridMode) {
	return (gridMode == 0) ? 1 : 14; // BPM -> Line(1), Time & FPS -> 1.0 Sec(14)
}

inline void SetTimelineSnapEnabled(bool enable) {
	u_snap_enabled = enable;
	if (enable) {
		if (u_snap_mode_idx == 0 || !IsSnapModeValidForGrid(u_snap_mode_idx, u_timeline_grid_mode)) {
			u_snap_mode_idx = GetDefaultSnapModeForGrid(u_timeline_grid_mode);
		}
	}
	else {
		u_snap_mode_idx = 0; // SNAP: OFF 시 콤보도 None으로 일치
	}
}

inline void SetTimelineSnapMode(int newSnapIdx) {
	u_snap_mode_idx = std::clamp(newSnapIdx, 0, 14);
	u_snap_enabled = (u_snap_mode_idx != 0);
}

inline void OnTimelineGridModeChanged() {
	if (u_snap_enabled) {
		if (u_snap_mode_idx == 0 || !IsSnapModeValidForGrid(u_snap_mode_idx, u_timeline_grid_mode)) {
			u_snap_mode_idx = GetDefaultSnapModeForGrid(u_timeline_grid_mode);
		}
	}
	else {
		u_snap_mode_idx = 0;
	}
}
// 0:Draw(P), 1:Paint(B), 2:Slice(C), 3:Delete(D), 4:Mute(T), 5:Slip(S)
inline int u_playlist_tool = 0;
inline float u_timeline_zoom = 28.0f;
inline float u_timeline_scroll_x = 0.0f;
inline float u_timeline_scroll_y = 0.0f;

// Part A-4: 타임라인 구간 반복(Loop Region) 상태 및 오디오 스레드 락프리 미러
inline bool  u_loop_enabled = false;
inline float u_loop_start_sec = 0.0f;
inline float u_loop_end_sec = 0.0f;
inline std::atomic<bool>      g_LoopEnabledAtomic{ false };
inline std::atomic<ma_uint64> g_LoopStartFrameAtomic{ 0 };
inline std::atomic<ma_uint64> g_LoopEndFrameAtomic{ 0 };

enum AutoCurveMode {
	CURVE_SMOOTH = 0,
	CURVE_SINGLE = 1,
	CURVE_DOUBLE = 2,
	CURVE_HOLD = 3,
	CURVE_STAIRS = 4
};

struct AutomationPoint {
	float timeOffsetSec = 0.0f;
	float valueNorm = 0.5f;
	// 이 포인트의 왼쪽 선(이전 포인트 -> 현재 포인트 구간)에 적용되는 텐션 및 커브 모드
	float tension = 0.0f;
	int mode = CURVE_SINGLE;
};

enum PlaylistClipType {
	CLIP_AUDIO = 0,
	CLIP_VIDEO = 1,
	CLIP_IMAGE = 2,
	CLIP_AUTOMATION = 3,
	CLIP_LAYER = 4
};

struct PlaylistClip {
	int id = 1;
	int trackIdx = 0;
	int clipType = CLIP_AUDIO;
	std::string name = "Clip";
	std::string mediaPath = "";
	float startTimeSec = 0.0f;
	float durationSec = 16.0f;
	float sourceOffsetSec = 0.0f;
	float origMediaDurationSec = 0.0f;
	float gain = 1.0f;
	bool muted = false;
	ImU32 color = IM_COL32(60, 150, 220, 255);

	// Part 2-1: CLIP_LAYER 연동 대상 (SceneLayer ID 및 Composition ID)
	int linkedLayerId = -1;
	int linkedCompId = 1;

	std::string targetParamName = "";
	float* targetParamPtr = nullptr;
	float paramMin = 0.0f;
	float paramMax = 1.0f;
	// 공유 패턴 오토메이션 인스턴스 그룹 ID (0 = 미할당) 및 출력 범위 제한/반전(0.0 ~ 1.0)
	int   autoGroupId = 0;
	float autoMinNorm = 0.0f;
	float autoMaxNorm = 1.0f;
	std::vector<AutomationPoint> points;
};

struct PlaylistTrack {
	std::string name = "Track";
	int trackType = 0; // 범용 트랙 (모든 클립 수용 가능)
	bool muted = false;
	bool solo = false;
	float height = 68.0f;
	bool disabled = false;
	bool groupedWithAbove = false;
	bool groupCollapsed = false;
	bool hasCustomName = false;
};

inline constexpr int MAX_TRACK_METERS = 64;
struct TrackStereoMeterAtomic {
	std::atomic<float> peakL{ 0.0f };
	std::atomic<float> peakR{ 0.0f };
};
inline TrackStereoMeterAtomic g_TrackMeters[MAX_TRACK_METERS];
inline float g_TrackMeterDisplayL[MAX_TRACK_METERS] = { 0 };
inline float g_TrackMeterDisplayR[MAX_TRACK_METERS] = { 0 };
inline float g_TrackMeterPeakHoldDbL[MAX_TRACK_METERS] = { 0 };
inline float g_TrackMeterPeakHoldDbR[MAX_TRACK_METERS] = { 0 };
inline float g_TrackMeterPeakTimerL[MAX_TRACK_METERS] = { 0 };
inline float g_TrackMeterPeakTimerR[MAX_TRACK_METERS] = { 0 };

inline void ResetTrackMeterUiState() {
	for (int i = 0; i < MAX_TRACK_METERS; ++i) {
		g_TrackMeterDisplayL[i] = 0.0f;
		g_TrackMeterDisplayR[i] = 0.0f;
		g_TrackMeterPeakHoldDbL[i] = -100.0f;
		g_TrackMeterPeakHoldDbR[i] = -100.0f;
		g_TrackMeterPeakTimerL[i] = 0.0f;
		g_TrackMeterPeakTimerR[i] = 0.0f;
	}
}

inline std::vector<PlaylistTrack> g_PlaylistTracks;
inline std::vector<PlaylistClip> g_PlaylistClips;
inline int g_NextClipId = 100;
inline int g_NextAutoGroupId = 1;
inline float g_ClipboardParamValue = 0.5f;
inline bool g_HasClipboardParamValue = false;

// Part A-3: 전문 타임라인 Paint [B] 브러시 템플릿 기억 상태
inline PlaylistClip g_PaintBrushClipTemplate;
inline bool g_HasPaintBrushTemplate = false;
inline int g_LastFocusedClipId = -1;
inline void RememberPaintBrushClip(const PlaylistClip& clip) {
	g_PaintBrushClipTemplate = clip;
	g_HasPaintBrushTemplate = true;
	g_LastFocusedClipId = clip.id;
}

// Part A-1: 오디오 스팬 Dirty-Flag 동기화 (재생 중 매 프레임 audioMutex 경합 완전 제거)
inline std::atomic<bool> g_AudioSpansDirty{ true };
inline void MarkAudioSpansDirty() {
	g_AudioSpansDirty.store(true, std::memory_order_release);
}

// 고해상도 양방향 오디오 파형 피크 및 다단계 LOD 캐시 데이터
struct WaveformPeak {
	float minVal = 0.0f;
	float maxVal = 0.0f;
	float rmsVal = 0.0f;
};
struct WaveformLodLevel {
	int blockSize = 64;
	std::vector<WaveformPeak> peaks;
};
inline std::vector<WaveformPeak> waveformPeaks;
inline std::vector<WaveformLodLevel> g_WaveformLods;
inline ma_uint64 g_WaveformTotalFrames = 0;

// Part A-1: 다중 오디오 클립 실시간 믹싱 & Undo/Redo 완벽 동기화용 경로별 PCM/파형 에셋 캐시
struct AudioAssetBuffer {
	std::string path = "";
	std::vector<float> pcm;
	int channels = 2;
	int sampleRate = 48000;
	double durationSec = 0.0;
	ma_uint64 totalFrames = 0;
	std::vector<WaveformPeak> peaks;
	std::vector<WaveformLodLevel> lods;
};
inline std::unordered_map<std::string, std::shared_ptr<AudioAssetBuffer>> g_AudioAssetCache;
inline std::mutex g_AudioAssetCacheMutex;
inline std::string g_TempExportAudioWavPath = "";

inline std::string currentProjectPath = "";
inline bool g_HasPreviousVersionInProject = false;

inline bool show_filter_window = false;
inline bool show_limiter_window = false;
inline bool show_vst_rack_window = false;

enum SimpleFilterType {
	FLT_BYPASS = 0,
	FLT_LOWPASS = 1,
	FLT_HIGHPASS = 2,
	FLT_BANDPASS = 3,
	FLT_NOTCH = 4
};

inline int u_flt_type = FLT_BYPASS;
inline int u_flt_slope = 0;
inline float u_eq_fc = 800.0f;
inline float u_eq_q = 0.8f;
inline float u_flt_drive_db = 0.0f;

inline int u_dyn_mode = 0;
inline float u_dyn_gain_db = 0.0f;
inline float u_dyn_sat_db = 0.0f;
inline float u_lim_ceiling_db = 0.0f;
inline float u_dyn_thres_db = 0.0f;
inline float u_dyn_knee = 0.0f;
inline float u_dyn_ratio = 1.0f;
inline float u_lim_attack_ms = 2.0f;
inline float u_lim_release_ms = 85.0f;
inline float u_dyn_sustain_ms = 5.0f;
inline int u_dyn_curve = 3;
inline float u_dyn_gate_rel_ms = 100.0f;
inline float u_dyn_gate_gain_db = 0.0f;
inline float u_dyn_gate_thres_db = -60.0f;

inline bool lim_show_in = true;
inline bool lim_show_out = true;
inline bool lim_show_gr = true;
inline bool lim_show_guides = true;
inline bool lim_show_gate_viz = true;

inline float lim_env = 0.0f;
inline float sustain_hold_timer = 0.0f;
inline std::atomic<float> meter_in{ 0.0f };
inline std::atomic<float> meter_out{ 0.0f };
inline std::atomic<float> meter_gr{ 1.0f };

inline const int LIM_HIST_SIZE = 360;
inline float lim_hist_in[LIM_HIST_SIZE] = { 0 };
inline float lim_hist_out[LIM_HIST_SIZE] = { 0 };
inline float lim_hist_gr[LIM_HIST_SIZE] = { 0 };
inline int lim_hist_idx = 0;
inline float lim_graph_speed = 0.012f;
inline float lim_accum_time = 0.0f;

inline std::vector<float> eq_spectrum_db(320, -60.0f);

inline GLuint particleSSBO = 0;
struct Particle { float x, y, z, sizeScale; float r, g, b, a; float vx, vy, vz, rotOffset; };

inline GLFWwindow* g_Window = nullptr;
inline HGLRC g_MainWglContext = nullptr;
inline HDC   g_MainWglDC = nullptr;
inline WNDPROC g_OrigWndProc = nullptr;

// OpenGL 기반 외부 플러그인 GUI가 WGL 컨텍스트를 이탈/변경했을 때 메인 스레드 컨텍스트와 기본 상태를 즉시 복구
inline bool EnsureMainGlContextCurrent(GLFWwindow* win = nullptr) {
	GLFWwindow* targetWin = win ? win : g_Window;
	if (!targetWin || !g_MainWglContext) return false;
	HGLRC curCtx = wglGetCurrentContext();
	HDC   curDC  = wglGetCurrentDC();
	if (curCtx == g_MainWglContext && (!g_MainWglDC || curDC == g_MainWglDC)) {
		return false; // 이미 일치 -> 포인터 비교 1회로 즉시 리턴 (프레임 오버헤드 0)
	}
	if (g_MainWglDC) {
		wglMakeCurrent(g_MainWglDC, g_MainWglContext);
	}
	if (wglGetCurrentContext() != g_MainWglContext) {
		glfwMakeContextCurrent(nullptr);
		glfwMakeContextCurrent(targetWin);
	}
	if (wglGetCurrentContext() == g_MainWglContext && glBindFramebuffer) {
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glDisable(GL_SCISSOR_TEST);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glDepthMask(GL_TRUE);
	}
	return true;
}
inline int window_width = 1600, window_height = 900;
inline int win_x = 100, win_y = 100, win_w = 1600, win_h = 900;
inline GLuint computeProgram = 0, particleProgram = 0, particleQuadProgram = 0, particleMotionBlurProgram = 0, shadowMapProgram = 0, solidPlaneProgram = 0, objSolidMeshProgram = 0, adjustmentProgram = 0, maskMatteCompositeProgram = 0, blurProgram = 0, compositeProgram = 0;
inline GLuint fxColorCorrectionProgram = 0, fxGaussianBlurProgram = 0, fxDirRadialBlurProgram = 0, fxGlowExtractProgram = 0, fxGlowCompositeProgram = 0, fxChromaticAberrationProgram = 0, fxTurbulentDisplaceProgram = 0, fxDisplacementMapProgram = 0;
inline GLuint quadVAO = 0, quadVBO = 0, particleVAO = 0, unitQuadVAO = 0, unitQuadVBO = 0;
inline GLuint hdrFBO = 0, colorBuffers[2] = { 0,0 }, pingpongFBO[2] = { 0,0 }, pingpongColorbuffers[2] = { 0,0 };

// Part A-1: 적응형 해상도 스케일 전환 시 FBO 재할당 스톨(0.1~0.2s) 완전 제거용 4슬롯 GPU FBO 캐시 풀
struct FboPoolSlot {
	int w = 0, h = 0;
	GLuint hdrFBO = 0, colorBuffers[2] = { 0, 0 }, depthRBO = 0;
	GLuint exportFBO = 0, exportTex = 0;
	uint64_t lastUsedTick = 0;
};
struct BlurPoolSlot {
	int w = 0, h = 0;
	GLuint pingpongFBO[2] = { 0, 0 }, pingpongColorbuffers[2] = { 0, 0 };
	uint64_t lastUsedTick = 0;
};
inline constexpr int FBO_POOL_CAPACITY = 4;
inline FboPoolSlot g_MainFboPool[FBO_POOL_CAPACITY];
inline BlurPoolSlot g_BlurFboPool[FBO_POOL_CAPACITY];
inline uint64_t g_FboPoolTick = 1;
inline GLuint adjScratchFBO = 0, adjScratchColorTex[2] = { 0, 0 };
inline int current_adj_w = 0, current_adj_h = 0;
inline GLuint layerTempFBO = 0, layerTempColorTex[2] = { 0, 0 }, layerTempDepthRbo = 0;
inline GLuint matteTempFBO = 0, matteTempColorTex[2] = { 0, 0 }, matteTempDepthRbo = 0;
inline int current_layer_temp_w = 0, current_layer_temp_h = 0;
inline GLuint fxPingFBO[2] = { 0, 0 }, fxPingColorTex[2][2] = { { 0, 0 }, { 0, 0 } }, fxPingDepthRbo[2] = { 0, 0 };
inline GLuint fxGlowTempFBO[2] = { 0, 0 }, fxGlowTempTex[2] = { 0, 0 };
inline int current_fx_fbo_w = 0, current_fx_fbo_h = 0;
inline GLuint exportFBO = 0, exportTex = 0, depthRBO = 0;
inline GLuint shadowMapFBO = 0, shadowMapDepthTex = 0;
inline constexpr int SHADOW_QUAD_SIZE = 512;
inline constexpr int SHADOW_ATLAS_SIZE = 1024; // 2x2 Atlas (4x 512x512 quadrants for Light 0..3)
inline constexpr int SHADOW_MAP_SIZE = SHADOW_ATLAS_SIZE;
inline int current_fbo_w = 0, current_fbo_h = 0;
inline float global_time_val = 0.0f;
inline bool space_pressed_last_frame = false;
inline bool f11_pressed_last_frame = false;
inline bool f_pressed_last_frame = false;

inline ma_engine audioEngine;
inline ma_sound mediaSound;
inline std::atomic<bool> isMediaPlaying{ false };
inline std::string loadedAudioPath = "";
inline std::vector<float> fullAudioPCM;
inline std::vector<float> waveformUI;
inline int audioChannels = 2;
inline std::atomic<int> audioSampleRate{ 48000 };
inline int decodedAudioSampleRate = 48000;

inline FILE* ffmpegPipe = nullptr;
inline bool isRendering = false;
inline uint8_t* frameBuffer = nullptr;
inline int render_total_frames = 0;
inline int render_current_frame = 0;
inline int render_w_fixed = 1920;
inline int render_h_fixed = 1080;
inline float comp_target_w = 1280.0f;
inline float comp_target_h = 720.0f;
inline std::string renderSavePath = "";

inline void ComputeRenderResolution(int baseWidth, int& outW, int& outH) {
	if (u_render_aspect_idx == 4) {
		outW = std::clamp(u_render_custom_w, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
		outH = std::clamp(u_render_custom_h, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
	}
	else if (u_render_aspect_idx == 0 && u_aspect_ratio_idx == 4) {
		outW = std::clamp(u_custom_aspect_w, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
		outH = std::clamp(u_custom_aspect_h, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
	}
	else {
		double aspect = 16.0 / 9.0;
		if (u_render_aspect_idx == 0) {
			if (u_aspect_ratio_idx == 0) aspect = 16.0 / 9.0;
			else if (u_aspect_ratio_idx == 1) aspect = 4.0 / 3.0;
			else if (u_aspect_ratio_idx == 2) aspect = 1.0;
			else aspect = (double)std::max(10.0f, comp_target_w) / (double)std::max(10.0f, comp_target_h);
		}
		else if (u_render_aspect_idx == 1) aspect = 16.0 / 9.0;
		else if (u_render_aspect_idx == 2) aspect = 4.0 / 3.0;
		else if (u_render_aspect_idx == 3) aspect = 1.0;

		outW = std::clamp(baseWidth, MIN_CUSTOM_RES, MAX_CUSTOM_RES);
		outH = std::clamp((int)std::llround((double)outW / std::max(0.1, aspect)), MIN_CUSTOM_RES, MAX_CUSTOM_RES);
	}
	outW = std::max(MIN_CUSTOM_RES, outW & ~1);
	outH = std::max(MIN_CUSTOM_RES, outH & ~1);
}

inline void SyncRGBToHSVA() {
	float h = 0.0f, s = 0.0f, v = 0.0f;
	ImGui::ColorConvertRGBtoHSV(u_color[0], u_color[1], u_color[2], h, s, v);
	u_pt_hue = h * 360.0f;
	u_pt_sat = s * 100.0f;
	u_pt_val = v * 100.0f;
	u_pt_alpha = u_color[3] * 100.0f;
}

inline void SyncHSVAToRGB() {
	float h = std::fmod(std::max(0.0f, u_pt_hue), 360.0f) / 360.0f;
	float s = std::clamp(u_pt_sat / 100.0f, 0.0f, 1.0f);
	float v = std::clamp(u_pt_val / 100.0f, 0.0f, 1.0f);
	ImGui::ColorConvertHSVtoRGB(h, s, v, u_color[0], u_color[1], u_color[2]);
	u_color[3] = std::clamp(u_pt_alpha / 100.0f, 0.0f, 1.0f);
}

struct LimiterHistInit {
	LimiterHistInit() {
		for (int i = 0; i < LIM_HIST_SIZE; ++i) lim_hist_gr[i] = 1.0f;
		ResetSphericalFieldsToDefault();
		ResetSceneLightsToDefault();
		ResetTrackMeterUiState();
		InitDefaultViewportPanes();
		SyncRGBToHSVA();
		for (int t = 1; t <= 6; ++t) {
			g_PlaylistTracks.push_back({ "Track " + std::to_string(t), 0, false, false, 64.0f });
		}
	}
};
inline LimiterHistInit _limHistInit;