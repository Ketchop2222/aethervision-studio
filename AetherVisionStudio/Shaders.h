#pragma once
#pragma warning(disable: 4819)
#include "AppState.h"

inline const char* computeShaderSrc = R"(
#version 430 core
struct Particle { vec4 pos; vec4 colorMod; vec4 velRot; };
layout(std140, binding = 0) buffer ParticleBuffer { Particle particles[]; };
layout(std140, binding = 1) readonly buffer ObjVertexBuffer { vec4 objVerts[]; };
layout(local_size_x = 256, local_size_y = 1, local_size_z = 1) in;

uniform sampler2D u_layer_map_tex;
uniform sampler2D u_layer_map_tex_b;
uniform sampler2D u_layer_map_tex_c;
uniform sampler1D u_audio_fft_tex;
uniform int   u_lmap_slot_active[3];
uniform int   u_lmap_slot_axis[3];
uniform int   u_lmap_slot_invert[3];
uniform float u_lmap_slot_uv_scale[3];
uniform vec2  u_lmap_slot_uv_offset[3];
uniform bool  u_lmap_active;
uniform int   u_lmap_axis;
uniform bool  u_lmap_color_en;
uniform int   u_lmap_color_slot;
uniform bool  u_lmap_opacity_en;
uniform float u_lmap_opacity_strength;
uniform bool  u_lmap_opacity_invert;
uniform int   u_lmap_opacity_slot;
uniform bool  u_lmap_size_en;
uniform float u_lmap_size_strength;
uniform int   u_lmap_size_slot;
uniform bool  u_lmap_disp_en;
uniform bool  u_lmap_disp_bipolar;
uniform float u_lmap_disp_x;
uniform float u_lmap_disp_y;
uniform float u_lmap_disp_z;
uniform int   u_lmap_disp_slot;
uniform bool  u_lmap_fractal_en;
uniform float u_lmap_fractal_strength;
uniform int   u_lmap_fractal_slot;
uniform int   u_lmap_disperse_slot;
uniform bool  u_lmap_rot_en;
uniform float u_lmap_rot_strength;
uniform int   u_lmap_rot_slot;
uniform bool  u_lmap_twist_en;
uniform float u_lmap_twist_strength;
uniform int   u_lmap_twist_slot;
uniform bool  u_lmap_audio_en;
uniform float u_lmap_audio_strength;
uniform int   u_lmap_audio_slot;
uniform bool  u_lmap_invert_luma;
uniform float u_lmap_uv_scale;
uniform float u_lmap_uv_offset_x;
uniform float u_lmap_uv_offset_y;

uniform float u_time_val;
uniform float u_real_time_sec;
uniform float u_flow_speed;
uniform bool  u_fractal_flow_loop;
uniform float u_fractal_loop_seconds;
uniform float u_fractal_affect_size;
uniform float u_fractal_affect_opacity;
uniform int   u_fractal_disp_mode;
uniform bool  u_reset_velocity;
uniform float current_bass;
uniform int total_particles;
uniform int u_particle_stride;
uniform int u_fractal_mode;
uniform int u_form_generation_mode;
uniform float u_base_jitter;
uniform float u_react_jitter;

uniform int u_base_form_type;
uniform float u_form_size_x;
uniform float u_form_size_y;
uniform float u_form_size_z;
uniform int u_grid_x;
uniform int u_grid_y;
uniform int u_grid_z;
uniform float u_form_sphere_radius;
uniform float u_form_sphere_hollow;
uniform float u_form_strings_density;
uniform int u_form_strings_axis;
uniform int u_obj_vert_count;
uniform float u_obj_scale;
uniform bool  u_obj_solid_base_en;
uniform float u_obj_solid_dissolve_thresh;

uniform float u_size_y; uniform float u_sph_radius; uniform float u_sph_feather;
uniform float u_frac_displace; uniform float u_react_frac; uniform float u_react_sph;
uniform float u_noise_scale; uniform float u_flow_x; uniform float u_flow_y; uniform float u_flow_z;

// 4단계 변형 필드 유니폼 (Disperse / Twist / Kaleidospace / Multi-Spherical[4] / 1D FFT Audio React)
uniform float u_disperse_amount;
uniform float u_disperse_seed;
uniform float u_disperse_lmap_strength;
uniform float u_twist_amount;
uniform int   u_twist_axis;
uniform int   u_kaleido_mode;
uniform vec3  u_kaleido_offset;

uniform int   u_sf_enabled[4];
uniform vec3  u_sf_pos[4];
uniform float u_sf_radius[4];
uniform float u_sf_strength[4];
uniform float u_sf_feather[4];

uniform int   u_audio_map_axis;
uniform float u_audio_freq_min;
uniform float u_audio_freq_max;
uniform float u_audio_target_displace;
uniform float u_audio_target_size;
uniform float u_audio_target_opacity;
uniform float u_audio_target_disperse;

// 6단계: 유체/바람 물리 유니폼 (Directional Wind + 3D Curl Noise Fluid Turbulence)
uniform vec3  u_wind_vec;
uniform float u_wind_affect_disperse;
uniform bool  u_fluid_enabled;
uniform float u_fluid_strength;
uniform float u_fluid_scale;
uniform float u_fluid_speed;
uniform float u_fluid_swirl;

// 7단계: Quick Maps 256x4 LUT 텍스처 & String Taper 유니폼
uniform sampler2D u_qmap_lut_tex;
uniform bool  u_qmap_any_active;
uniform int   u_qmap_color_axis;
uniform float u_qmap_color_strength;
uniform float u_string_taper_size;
uniform float u_string_taper_opacity;
uniform float u_string_taper_curve;
uniform mat4  u_layer_world_matrix;

vec4 permute(vec4 x){return mod(((x*34.0)+1.0)*x, 289.0);}
vec4 taylorInvSqrt(vec4 r){return 1.79284291400159 - 0.85373472095314 * r;}
float snoise(vec3 v){
  const vec2 C = vec2(1.0/6.0, 1.0/3.0); const vec4 D = vec4(0.0, 0.5, 1.0, 2.0);
  vec3 i = floor(v + dot(v, C.yyy)); vec3 x0 = v - i + dot(i, C.xxx);
  vec3 g = step(x0.yzx, x0.xyz); vec3 l = 1.0 - g;
  vec3 i1 = min(g.xyz, l.zxy); vec3 i2 = max(g.xyz, l.zxy);
  vec3 x1 = x0 - i1 + 1.0 * C.xxx; vec3 x2 = x0 - i2 + 2.0 * C.xxx; vec3 x3 = x0 - 1.0 + 3.0 * C.xxx;
  i = mod(i, 289.0);
  vec4 p = permute(permute(permute(i.z + vec4(0.0, i1.z, i2.z, 1.0)) + i.y + vec4(0.0, i1.y, i2.y, 1.0)) + i.x + vec4(0.0, i1.x, i2.x, 1.0));
  vec3 ns = (1.0/7.0) * D.wyz - D.xzx;
  vec4 j = p - 49.0 * floor(p * ns.z *ns.z);
  vec4 x_ = floor(j * ns.z); vec4 y_ = floor(j - 7.0 * x_);
  vec4 x = x_ *ns.x + ns.yyyy; vec4 y = y_ *ns.x + ns.yyyy;
  vec4 h = 1.0 - abs(x) - abs(y);
  vec4 b0 = vec4(x.xy, y.xy); vec4 b1 = vec4(x.zw, y.zw);
  vec4 s0 = floor(b0)*2.0 + 1.0; vec4 s1 = floor(b1)*2.0 + 1.0;
  vec4 sh = -step(h, vec4(0.0));
  vec4 a0 = b0.xzyw + s0.xzyw*sh.xxyy; vec4 a1 = b1.xzyw + s1.xzyw*sh.zzww;
  vec3 p0 = vec3(a0.xy,h.x); vec3 p1 = vec3(a0.zw,h.y); vec3 p2 = vec3(a1.xy,h.z); vec3 p3 = vec3(a1.zw,h.w);
  vec4 norm = taylorInvSqrt(vec4(dot(p0,p0), dot(p1,p1), dot(p2, p2), dot(p3,p3)));
  p0 *= norm.x; p1 *= norm.y; p2 *= norm.z; p3 *= norm.w;
  vec4 m = max(0.6 - vec4(dot(x0,x0), dot(x1,x1), dot(x2,x2), dot(x3,x3)), 0.0);
  m = m * m; return 42.0 * dot(m*m, vec4(dot(p0,x0), dot(p1,x1), dot(p2,x2), dot(p3,x3)));
}

float multi_octave_fbm(vec3 p, float evol) {
    vec3 evo_vec = vec3(evol * 0.35, -evol * 0.25, evol * 0.65);
    float n1 = snoise(p + evo_vec);
    float n2 = snoise(p * 1.5 - evo_vec * 1.3 + vec3(19.3, 47.1, 83.7)) * 0.5;
    return (n1 + n2) / 1.5;
}

vec2 hash21(uint n) {
    n = (n << 13U) ^ n;
    uint m = n * (n * n * 15731U + 789221U) + 1376312589U;
    uint m2 = (n + 1013904223U) * (n * 1664525U + 1013904223U);
    return vec2(float(m & 0x0fffffffU) / float(0x0fffffffU) - 0.5,
                float(m2 & 0x0fffffffU) / float(0x0fffffffU) - 0.5);
}

// 3D 균일 구면 분포 난수 벡터 (Disperse 입자 분산용)
vec3 hashSphereDir3D(uint idx, float seedVal) {
    uint s = uint(max(0.0, seedVal * 997.0)) * 747796405U + 2891336453U;
    vec2 h1 = hash21(idx * 1664525U ^ s) + vec2(0.5);
    vec2 h2 = hash21((idx + 7919U) * 2246822519U ^ (s >> 3U)) + vec2(0.5);
    float z = clamp(h1.x * 2.0 - 1.0, -1.0, 1.0);
    float theta = h1.y * 6.28318530718;
    float rxy = sqrt(max(0.0, 1.0 - z * z));
    float rad = pow(clamp(h2.x, 0.02, 1.0), 0.3333333);
    return vec3(cos(theta) * rxy, sin(theta) * rxy, z) * rad;
}

// 6단계: 발산 없는(Divergence-Free) 3D Curl Noise 회전 벡터 필드
vec3 sampleFluidPotential(vec3 q, float t) {
    vec3 drift = vec3(t * 0.31, -t * 0.23, t * 0.19);
    float px = snoise(q + drift);
    float py = snoise(q + vec3(31.416, -47.853, 12.793) - drift * 0.85);
    float pz = snoise(q + vec3(-23.191, 19.732, -59.417) + drift * 0.72);
    return vec3(px, py, pz);
}

vec3 curlNoise3D(vec3 p, float t) {
    const float eps = 0.06;
    vec3 dx = vec3(eps, 0.0, 0.0);
    vec3 dy = vec3(0.0, eps, 0.0);
    vec3 dz = vec3(0.0, 0.0, eps);

    vec3 px1 = sampleFluidPotential(p + dx, t);
    vec3 px0 = sampleFluidPotential(p - dx, t);
    vec3 py1 = sampleFluidPotential(p + dy, t);
    vec3 py0 = sampleFluidPotential(p - dy, t);
    vec3 pz1 = sampleFluidPotential(p + dz, t);
    vec3 pz0 = sampleFluidPotential(p - dz, t);

    float inv2e = 0.5 / eps;
    float cx = (py1.z - py0.z) * inv2e - (pz1.y - pz0.y) * inv2e;
    float cy = (pz1.x - pz0.x) * inv2e - (px1.z - px0.z) * inv2e;
    float cz = (px1.y - px0.y) * inv2e - (py1.x - py0.x) * inv2e;
    return vec3(cx, cy, cz);
}

void main() {
    uint stride = uint(max(u_particle_stride, 1));
    uint idx = gl_GlobalInvocationID.x * stride;
    if(idx >= uint(total_particles)) return;

    vec3 prevP = particles[idx].pos.xyz;
    vec3 p = vec3(0.0);
    vec3 normCoord = vec3(0.5);
    float stringU = 0.5;
    if (u_base_form_type == 1) {
        // FORM_BOX_STRINGS: String Density가 높을수록 가닥 수 증가(촘촘), 낮을수록 가닥 수 감소(성김)
        uint totalN = uint(max(total_particles, 1));
        float dens = clamp(u_form_strings_density, 1.0, 16.0);
        uint maxStrings = max(1U, totalN / 8U);
        uint desiredStrings = clamp(uint(round(9.0 * dens * dens)), 4U, maxStrings);
        uint ptsPerString = max(2U, totalN / desiredStrings);
        uint numStrings = max(1U, totalN / ptsPerString);
        uint sIdx = min(idx / ptsPerString, numStrings - 1U);
        uint pInS = idx % ptsPerString;
        float along = (ptsPerString > 1U) ? (float(pInS) / float(ptsPerString - 1U) - 0.5) : 0.0;
        stringU = clamp(along + 0.5, 0.0, 1.0);

        uint cols = max(1U, uint(round(sqrt(float(numStrings)))));
        uint rows = max(1U, (numStrings + cols - 1U) / cols);
        uint sc = sIdx % cols;
        uint sr = min(sIdx / cols, rows - 1U);
        float uCross = (cols > 1U) ? (float(sc) / float(cols - 1U) - 0.5) : 0.0;
        float vCross = (rows > 1U) ? (float(sr) / float(rows - 1U) - 0.5) : 0.0;

        if (u_form_strings_axis == 0) {
            p = vec3(along * u_form_size_x, uCross * u_form_size_y, vCross * u_form_size_z);
            normCoord = vec3(along + 0.5, uCross + 0.5, vCross + 0.5);
        } else {
            p = vec3(uCross * u_form_size_x, vCross * u_form_size_y, along * u_form_size_z);
            normCoord = vec3(uCross + 0.5, vCross + 0.5, along + 0.5);
        }
    }
    else if (u_base_form_type == 2) {
        // FORM_SPHERE: 황금각 피보나치 구체 분포 + u_form_sphere_hollow (0=볼륨 ~ 1=표면 껍질)
        float N = float(max(total_particles, 1));
        float fi = float(idx) + 0.5;
        float yNorm = 1.0 - 2.0 * (fi / N);
        float rHoriz = sqrt(max(0.0, 1.0 - yNorm * yNorm));
        float theta = 2.39996323 * fi;
        vec3 dir = vec3(cos(theta) * rHoriz, yNorm, sin(theta) * rHoriz);
        vec2 h = hash21(idx * 3U + 17U) + vec2(0.5);
        float volR = pow(clamp(h.x, 0.0, 1.0), 0.3333333);
        float radFrac = mix(volR, 1.0, clamp(u_form_sphere_hollow, 0.0, 1.0));
        p = dir * (u_form_sphere_radius * radFrac);
        normCoord = clamp(dir * (0.5 * radFrac) + vec3(0.5), 0.0, 1.0);
    }
    else if (u_base_form_type == 3 && u_obj_vert_count > 0) {
        // FORM_OBJ_MODEL: 업로드된 정규화 Wavefront .obj 정점 SSBO
        uint vIdx = idx % uint(u_obj_vert_count);
        vec3 nPos = objVerts[vIdx].xyz;
        p = nPos * u_obj_scale;
        normCoord = clamp(nPos + vec3(0.5), 0.0, 1.0);
    }
    else {
        // FORM_BOX_GRID (기본값, 기존 2D/3D 격자 100% 호환)
        uint gx = uint(max(u_grid_x, 1));
        uint gy = uint(max(u_grid_y, 1));
        uint gz = uint(max(u_grid_z, 1));
        uint ix = idx % gx;
        uint iy = (idx / gx) % gy;
        uint iz = min(idx / (gx * gy), gz - 1U);
        float fx = (gx > 1U) ? (float(ix) / float(gx - 1U) - 0.5) : 0.0;
        float fy = (gy > 1U) ? (float(iy) / float(gy - 1U) - 0.5) : 0.0;
        float fz = (gz > 1U) ? (float(iz) / float(gz - 1U) - 0.5) : 0.0;
        p = vec3(fx * u_form_size_x, fy * u_form_size_y, fz * u_form_size_z);
        normCoord = vec3(fx + 0.5, fy + 0.5, fz + 0.5);
    }

    // 3단계 & 8단계: Layer Maps (XY/XZ/YZ/Spherical/Cylindrical 투영 -> Color/Size/Displace/Fractal/Rotation/Twist/Audio)
    float sizeScale = 1.0;
    float fractalMask = 1.0;
    float twistMask = 1.0;
    float audioMask = 1.0;
    float rotMapDeg = 0.0;
    vec4 mapColor = vec4(1.0, 1.0, 1.0, 1.0);

    // Part B: 3개 독립 Layer Map 슬롯(A/B/C) 평가 (비활성 슬롯은 텍스처 샘플링 완전 스킵)
    vec4  slotSample[3];
    float slotLuma[3];
    slotSample[0] = vec4(1.0); slotSample[1] = vec4(1.0); slotSample[2] = vec4(1.0);
    slotLuma[0] = 1.0; slotLuma[1] = 1.0; slotLuma[2] = 1.0;

    bool anyLmapSlotActive = (u_lmap_slot_active[0] != 0) || (u_lmap_slot_active[1] != 0) || (u_lmap_slot_active[2] != 0);
    if (anyLmapSlotActive) {
        vec3 baseP = p;
        for (int s = 0; s < 3; ++s) {
            if (u_lmap_slot_active[s] == 0) continue;
            int ax = u_lmap_slot_axis[s];
            vec2 uv = normCoord.xy;
            if (ax == 1) uv = normCoord.xz;
            else if (ax == 2) uv = normCoord.yz;
            else if (ax == 3) {
                float rSp = max(length(baseP), 0.0001);
                vec3 nd = baseP / rSp;
                uv = vec2(atan(nd.z, nd.x) / 6.28318530718 + 0.5, asin(clamp(nd.y, -1.0, 1.0)) / 3.14159265359 + 0.5);
            }
            else if (ax == 4) {
                uv = vec2(atan(baseP.z, baseP.x) / 6.28318530718 + 0.5, normCoord.y);
            }
            uv = (uv - vec2(0.5)) / max(u_lmap_slot_uv_scale[s], 0.05) + vec2(0.5) + u_lmap_slot_uv_offset[s];
            vec4 ts = (s == 0) ? textureLod(u_layer_map_tex, uv, 0.0)
                    : ((s == 1) ? textureLod(u_layer_map_tex_b, uv, 0.0)
                                : textureLod(u_layer_map_tex_c, uv, 0.0));
            float lu = dot(ts.rgb, vec3(0.299, 0.587, 0.114));
            if (u_lmap_slot_invert[s] != 0) lu = 1.0 - lu;
            slotSample[s] = ts;
            slotLuma[s] = lu;
        }

        int cs = clamp(u_lmap_color_slot, 0, 2);
        if (u_lmap_color_en && u_lmap_slot_active[cs] != 0) {
            mapColor = slotSample[cs];
        }
        int os = clamp(u_lmap_opacity_slot, 0, 2);
        if (u_lmap_opacity_en && u_lmap_slot_active[os] != 0) {
            float opLuma = u_lmap_opacity_invert ? (1.0 - slotLuma[os]) : slotLuma[os];
            float opStr = clamp(u_lmap_opacity_strength / 100.0, 0.0, 1.0);
            mapColor.a *= clamp(mix(1.0, opLuma, opStr), 0.0, 1.0);
        }
        int ss = clamp(u_lmap_size_slot, 0, 2);
        if (u_lmap_size_en && u_lmap_slot_active[ss] != 0) {
            float sStr = max(0.0, u_lmap_size_strength / 100.0);
            sizeScale = max(0.0, mix(1.0, slotLuma[ss], min(sStr, 1.0)) * max(1.0, sStr));
        }
        int ds = clamp(u_lmap_disp_slot, 0, 2);
        if (u_lmap_disp_en && u_lmap_slot_active[ds] != 0) {
            float dVal = u_lmap_disp_bipolar ? ((slotLuma[ds] - 0.5) * 2.0) : slotLuma[ds];
            p += vec3(u_lmap_disp_x, u_lmap_disp_y, u_lmap_disp_z) * dVal;
        }
        int fs = clamp(u_lmap_fractal_slot, 0, 2);
        if (u_lmap_fractal_en && u_lmap_slot_active[fs] != 0) {
            float fStr = clamp(u_lmap_fractal_strength / 100.0, 0.0, 1.0);
            fractalMask = mix(1.0, slotLuma[fs], fStr);
        }
        int rs = clamp(u_lmap_rot_slot, 0, 2);
        if (u_lmap_rot_en && u_lmap_slot_active[rs] != 0) {
            rotMapDeg = (slotLuma[rs] - 0.5) * 2.0 * u_lmap_rot_strength;
        }
        int tsIdx = clamp(u_lmap_twist_slot, 0, 2);
        if (u_lmap_twist_en && u_lmap_slot_active[tsIdx] != 0) {
            float tStr = clamp(u_lmap_twist_strength / 100.0, 0.0, 1.0);
            twistMask = mix(1.0, slotLuma[tsIdx], tStr);
        }
        int asIdx = clamp(u_lmap_audio_slot, 0, 2);
        if (u_lmap_audio_en && u_lmap_slot_active[asIdx] != 0) {
            float aStr = clamp(u_lmap_audio_strength / 100.0, 0.0, 1.0);
            audioMask = mix(1.0, slotLuma[asIdx], aStr);
        }
    }

    // 7단계-C: String Taper (FORM_BOX_STRINGS 양 끝단 크기/투명도 부드러운 감쇠)
    if (u_base_form_type == 1 && (u_string_taper_size > 0.0001 || u_string_taper_opacity > 0.0001)) {
        float taperProfile = pow(clamp(sin(stringU * 3.14159265), 0.0, 1.0), max(u_string_taper_curve, 0.1));
        if (u_string_taper_size > 0.0001) {
            sizeScale *= mix(1.0, taperProfile, clamp(u_string_taper_size, 0.0, 1.0));
        }
        if (u_string_taper_opacity > 0.0001) {
            mapColor.a *= mix(1.0, taperProfile, clamp(u_string_taper_opacity, 0.0, 1.0));
        }
    }

    // 7단계-B: Quick Maps (256x4 LUT 텍스처 샘플링 -> Size/Opacity/Color over X,Y,Z)
    if (u_qmap_any_active) {
        vec3 qnc = clamp(normCoord, 0.0, 1.0);
        // Row 0 (v=0.125): R=SizeX, G=SizeY, B=SizeZ
        float qSizeX = textureLod(u_qmap_lut_tex, vec2(qnc.x, 0.125), 0.0).r;
        float qSizeY = textureLod(u_qmap_lut_tex, vec2(qnc.y, 0.125), 0.0).g;
        float qSizeZ = textureLod(u_qmap_lut_tex, vec2(qnc.z, 0.125), 0.0).b;
        sizeScale *= max(0.0, qSizeX * qSizeY * qSizeZ);

        // Row 1 (v=0.375): R=OpacX, G=OpacY, B=OpacZ
        float qOpacX = textureLod(u_qmap_lut_tex, vec2(qnc.x, 0.375), 0.0).r;
        float qOpacY = textureLod(u_qmap_lut_tex, vec2(qnc.y, 0.375), 0.0).g;
        float qOpacZ = textureLod(u_qmap_lut_tex, vec2(qnc.z, 0.375), 0.0).b;
        mapColor.a *= clamp(qOpacX * qOpacY * qOpacZ, 0.0, 1.0);

        // Row 2 (v=0.625): RGBA = Color Over Axis (1=X, 2=Y, 3=Z, 4=Radial)
        if (u_qmap_color_axis > 0 && u_qmap_color_strength > 0.0005) {
            float cU = qnc.x;
            if (u_qmap_color_axis == 2) cU = qnc.y;
            else if (u_qmap_color_axis == 3) cU = qnc.z;
            else if (u_qmap_color_axis == 4) cU = clamp(length(qnc - vec3(0.5)) * 2.0, 0.0, 1.0);
            vec4 qmCol = textureLod(u_qmap_lut_tex, vec2(cU, 0.625), 0.0);
            float qmMix = clamp(u_qmap_color_strength, 0.0, 1.0);
            if (u_lmap_color_en && u_lmap_slot_active[clamp(u_lmap_color_slot, 0, 2)] != 0) {
                mapColor.rgb = mix(mapColor.rgb, qmCol.rgb, qmMix);
            } else {
                mapColor.rgb = qmCol.rgb;
            }
            mapColor.a *= mix(1.0, clamp(qmCol.a, 0.0, 1.0), qmMix);
        }
    }

    // 4단계-A: 1D FFT 스펙트럼 텍스처 기반 위치별 독립 주파수 Audio React (모든 타깃 0일 때 샘플링 스킵)
    float specAmp = 0.0;
    bool audioReactAny = (u_audio_target_displace > 0.0001 || u_audio_target_size > 0.0001
                       || u_audio_target_opacity > 0.0001 || u_audio_target_disperse > 0.0001);
    if (audioReactAny) {
        float uAxis = normCoord.x;
        if (u_audio_map_axis == 1) uAxis = normCoord.y;
        else if (u_audio_map_axis == 2) uAxis = normCoord.z;
        else if (u_audio_map_axis == 3) uAxis = clamp(length(normCoord - vec3(0.5)) * 2.0, 0.0, 1.0);

        float fMin = clamp(u_audio_freq_min, 0.0, 0.99);
        float fMax = clamp(max(u_audio_freq_max, fMin + 0.01), 0.01, 1.0);
        float freqU = mix(fMin, fMax, clamp(uAxis, 0.0, 1.0));
        specAmp = textureLod(u_audio_fft_tex, freqU, 0.0).r * audioMask;

        if (u_audio_target_displace > 0.0001) {
            vec3 sDir = (u_base_form_type == 2 || u_base_form_type == 3)
                ? normalize(p + vec3(0.0, 0.0, 0.0001))
                : vec3(0.0, 0.0, 1.0);
            p += sDir * (specAmp * u_audio_target_displace);
        }
        if (u_audio_target_size > 0.0001) {
            sizeScale *= max(0.0, 1.0 + specAmp * (u_audio_target_size / 100.0));
        }
        if (u_audio_target_opacity > 0.0001) {
            float opStr = clamp(u_audio_target_opacity / 100.0, 0.0, 1.0);
            float audioAlpha = mix(1.0, clamp(specAmp * 1.35, 0.04, 1.0), opStr);
            mapColor.a *= audioAlpha;
        }
    }

    float effBass = current_bass * audioMask;

    if (u_form_generation_mode == 0) {
        float total_jitter = u_base_jitter + (effBass * u_react_jitter);
        if (total_jitter > 0.0001) {
            vec2 jdir = hash21(idx + 1U);
            p.xy += jdir * total_jitter;
            if (u_base_form_type != 0 || u_grid_z > 1) {
                vec2 jz = hash21(idx + 911U);
                p.z += jz.x * total_jitter;
            }
        }
    }

    // 8단계-A1: Fractal Field 고도화 (Seamless Flow Loop, Affect Size/Opacity, XYZ / Spherical Radial 변위)
    float displace_mag = (u_frac_displace + (effBass * u_react_frac)) * fractalMask;
    bool needFractalEval = (displace_mag > 0.0001 || u_fractal_affect_size > 0.0005 || u_fractal_affect_opacity > 0.0005);
    if (needFractalEval) {
        vec3 fVec = vec3(0.0);
        if (u_fractal_flow_loop) {
            float period = max(u_fractal_loop_seconds, 0.5);
            float phase = fract(u_real_time_sec / period);
            float loopSpan = period * max(u_flow_speed, 0.25) * 0.42;
            float wA = 0.5 - 0.5 * cos(phase * 6.28318530718);
            float wB = 1.0 - wA;
            float tA = (phase - 0.5) * loopSpan;
            float tB = (fract(phase + 0.5) - 0.5) * loopSpan;

            vec3 nPosA = p * u_noise_scale - vec3(u_flow_x, u_flow_y, u_flow_z) * tA;
            vec3 nPosB = p * u_noise_scale - vec3(u_flow_x, u_flow_y, u_flow_z) * tB;
            vec3 fA, fB;
            if (u_fractal_mode == 0) {
                float eA = tA * 0.45;
                float eB = tB * 0.45;
                fA = vec3(multi_octave_fbm(nPosA, eA),
                          multi_octave_fbm(nPosA + vec3(43.1, 12.3, 0.0), eA),
                          multi_octave_fbm(nPosA + vec3(17.5, 89.2, 0.0), eA));
                fB = vec3(multi_octave_fbm(nPosB, eB),
                          multi_octave_fbm(nPosB + vec3(43.1, 12.3, 0.0), eB),
                          multi_octave_fbm(nPosB + vec3(17.5, 89.2, 0.0), eB));
            } else {
                fA = vec3(snoise(nPosA + vec3(0.0, 0.0, tA * 0.2)),
                          snoise(nPosA + vec3(43.1, 12.3, tA * 0.2)),
                          snoise(nPosA + vec3(17.5, 89.2, tA * 0.2)));
                fB = vec3(snoise(nPosB + vec3(0.0, 0.0, tB * 0.2)),
                          snoise(nPosB + vec3(43.1, 12.3, tB * 0.2)),
                          snoise(nPosB + vec3(17.5, 89.2, tB * 0.2)));
            }
            fVec = fA * wA + fB * wB;
        } else {
            vec3 n_pos = p * u_noise_scale - vec3(u_flow_x, u_flow_y, u_flow_z) * u_time_val;
            if (u_fractal_mode == 0) {
                float evol = u_time_val * 0.45;
                fVec = vec3(multi_octave_fbm(n_pos, evol),
                            multi_octave_fbm(n_pos + vec3(43.1, 12.3, 0.0), evol),
                            multi_octave_fbm(n_pos + vec3(17.5, 89.2, 0.0), evol));
            } else {
                fVec = vec3(snoise(n_pos + vec3(0.0, 0.0, u_time_val * 0.2)),
                            snoise(n_pos + vec3(43.1, 12.3, u_time_val * 0.2)),
                            snoise(n_pos + vec3(17.5, 89.2, u_time_val * 0.2)));
            }
        }

        if (displace_mag > 0.0001) {
            if (u_fractal_disp_mode == 1) {
                vec3 rDir = (length(p) > 0.001) ? normalize(p) : normalize(hashSphereDir3D(idx, 13.0));
                p += rDir * (fVec.x * displace_mag);
            } else {
                p += fVec * displace_mag;
            }
        }

        float fNorm = clamp(fVec.x * 0.5 + 0.5, 0.0, 1.0);
        if (u_fractal_affect_size > 0.0005) {
            float szA = clamp(u_fractal_affect_size, 0.0, 2.0);
            float modSz = mix(1.0, fNorm * 2.0, min(szA, 1.0)) * (1.0 + max(0.0, szA - 1.0) * fNorm);
            sizeScale *= max(0.0, modSz);
        }
        if (u_fractal_affect_opacity > 0.0005) {
            float opA = clamp(u_fractal_affect_opacity, 0.0, 1.0);
            mapColor.a *= clamp(mix(1.0, fNorm, opA), 0.0, 1.0);
        }
    }

    // 4단계-B: Twist (축 기준 비틀림 + Layer Map Twist Mask)
    if (abs(u_twist_amount) > 0.001) {
        float radTotal = radians(u_twist_amount) * twistMask;
        if (u_twist_axis == 0) {
            float a = (p.x / max(u_form_size_x, 200.0)) * radTotal;
            float c = cos(a), s = sin(a);
            p.yz = mat2(c, -s, s, c) * p.yz;
        } else if (u_twist_axis == 1) {
            float a = (p.y / max(u_form_size_y, 200.0)) * radTotal;
            float c = cos(a), s = sin(a);
            p.xz = mat2(c, -s, s, c) * p.xz;
        } else {
            float a = (p.z / max(u_form_size_z, 200.0)) * radTotal;
            float c = cos(a), s = sin(a);
            p.xy = mat2(c, -s, s, c) * p.xy;
        }
    }

    // 4단계-C: Disperse (비활성 시 즉시 스킵, 독립 Disperse 슬롯 지원)
    float totalDisperse = 0.0;
    if (u_disperse_amount > 0.0001 || (u_audio_target_disperse > 0.0001 && specAmp > 0.0001)) {
        int dpSlot = clamp(u_lmap_disperse_slot, 0, 2);
        float disperseMask = (u_lmap_slot_active[dpSlot] != 0) ? mix(1.0, slotLuma[dpSlot], clamp(u_disperse_lmap_strength, 0.0, 1.0)) : 1.0;
        totalDisperse = (u_disperse_amount + specAmp * u_audio_target_disperse) * disperseMask;
        if (totalDisperse > 0.0005) {
            p += hashSphereDir3D(idx, u_disperse_seed) * totalDisperse;
        }
    }

    // 6단계-B1: Directional Wind (벡터 0일 때 즉시 스킵)
    if (dot(u_wind_vec, u_wind_vec) > 0.000001) {
        vec2 wh = hash21(idx * 7U + 313U) + vec2(0.5);
        float particleSpeedVar = 0.65 + 0.70 * wh.x;
        float gust = 0.75 + 0.25 * sin(u_time_val * 0.85 + wh.y * 6.2831853);
        float dispFactor = clamp(totalDisperse / 140.0, 0.0, 4.0);
        float affectDisp = clamp(u_wind_affect_disperse, 0.0, 1.0);
        float globalDrift = (1.0 - affectDisp) * (0.45 + 0.35 * sin(u_time_val * 0.55 + wh.x * 3.14159));
        float dispDrift = affectDisp * dispFactor * particleSpeedVar;
        p += u_wind_vec * ((globalDrift + dispDrift) * gust);
    }

    // 6단계-B2: Fluid Turbulence (3D Curl Noise 회전 소용돌이 + 2단 어드벡션 Swirl)
    if (u_fluid_enabled && u_fluid_strength > 0.001) {
        float fTime = u_time_val * u_fluid_speed * 0.35;
        float fScale = max(u_fluid_scale, 0.0002);
        vec3 curl1 = curlNoise3D(p * fScale, fTime);
        vec3 curlTotal = curl1;
        if (u_fluid_swirl > 0.05) {
            float swirlAmt = clamp(u_fluid_swirl, 0.0, 3.0);
            vec3 advP = p + curl1 * (u_fluid_strength * 0.28 * swirlAmt);
            vec3 curl2 = curlNoise3D(advP * (fScale * 1.35) + vec3(7.1, -11.3, 5.7), fTime * 1.15);
            curlTotal = mix(curl1, (curl1 * 0.55 + curl2 * 0.65), clamp(swirlAmt * 0.5, 0.0, 1.0));
        }
        float fluidWeight = max(fractalMask, clamp(totalDisperse / 120.0, 0.0, 1.0));
        p += curlTotal * (u_fluid_strength * 0.45 * fluidWeight);
    }

    // 4단계-D: 다중 Spherical Field (최대 4개 슬롯, 양수=밀어내기 / 음수=끌어당기기)
    for (int s = 0; s < 4; ++s) {
        if (u_sf_enabled[s] == 0) continue;
        float curr_radius = u_sf_radius[s] + ((s == 0) ? (effBass * u_react_sph) : 0.0);
        if (curr_radius <= 0.001) continue;
        vec3 dVec = p - u_sf_pos[s];
        float dist = length(dVec);
        float dist_safe = max(dist, 0.0001);
        if (dist < curr_radius) {
            float push_dist = curr_radius - dist_safe;
            float feather_safe = max(1.0, u_sf_feather[s]);
            float t = clamp(push_dist / feather_safe, 0.0, 1.0);
            float smooth_push = t * t * (3.0 - 2.0 * t);
            float str = u_sf_strength[s];
            if (str >= 0.0) {
                p += (dVec / dist_safe) * (push_dist * smooth_push * str);
            } else {
                float pullFrac = clamp(smooth_push * abs(str), 0.0, 1.0);
                p -= dVec * pullFrac;
            }
        }
    }

    // 4단계-E: Kaleidospace (3D 공간 대칭 미러링 / Radial 6 & 8 극좌표 폴딩)
    if (u_kaleido_mode > 0) {
        vec3 q = p - u_kaleido_offset;
        if (u_kaleido_mode == 1) {
            float sx = ((idx & 1U) == 0U) ? 1.0 : -1.0;
            q.x = abs(q.x) * sx;
        } else if (u_kaleido_mode == 2) {
            float sx = ((idx & 1U) == 0U) ? 1.0 : -1.0;
            float sy = ((idx & 2U) == 0U) ? 1.0 : -1.0;
            q.x = abs(q.x) * sx;
            q.y = abs(q.y) * sy;
        } else if (u_kaleido_mode == 3) {
            float sx = ((idx & 1U) == 0U) ? 1.0 : -1.0;
            float sy = ((idx & 2U) == 0U) ? 1.0 : -1.0;
            float sz = ((idx & 4U) == 0U) ? 1.0 : -1.0;
            q.x = abs(q.x) * sx;
            q.y = abs(q.y) * sy;
            q.z = abs(q.z) * sz;
        } else if (u_kaleido_mode == 4 || u_kaleido_mode == 5) {
            uint petals = (u_kaleido_mode == 4) ? 6U : 8U;
            float sector = 6.28318530718 / float(petals);
            float halfSec = sector * 0.5;
            float r = length(q.xy);
            float ang = atan(q.y, q.x);
            if (ang < 0.0) ang += 6.28318530718;
            float localAng = mod(ang, sector);
            if (localAng > halfSec) localAng = sector - localAng;
            uint k = idx % petals;
            float finalAng = float(k) * sector + (((k & 1U) == 0U) ? localAng : (sector - localAng));
            q.x = cos(finalAng) * r;
            q.y = sin(finalAng) * r;
        }
        p = q + u_kaleido_offset;
    }

    vec3 frameVel = u_reset_velocity ? vec3(0.0) : (p - prevP);
    float velLen = length(frameVel);
    if (velLen > 250.0) frameVel *= (250.0 / velLen);

    // Part B-2: .OBJ Solid Mesh Base -> Disperse 하이브리드 크로스페이드
    // 고체 영역(effDisp == 0)에서는 파티클을 숨겨 번짐/겹침을 방지하고, 분해 경계부터 자연스럽게 가루 입자 등장
    if (u_base_form_type == 3 && u_obj_solid_base_en) {
        float fracActive = max(u_frac_displace + effBass * u_react_frac, 0.0) * fractalMask;
        float effDisp = totalDisperse + fracActive * 0.35;
        float dissolveSpan = max(u_obj_solid_dissolve_thresh * 120.0, 0.5);
        float dissolveT = clamp(effDisp / dissolveSpan, 0.0, 1.0);
        float reveal = smoothstep(0.004, 0.32, dissolveT);
        sizeScale *= reveal;
        mapColor.a *= reveal;
    }

    particles[idx].pos = vec4(p, sizeScale);
    particles[idx].colorMod = mapColor;
    particles[idx].velRot = vec4(frameVel, rotMapDeg);
}
)";

inline const char* vertexShaderSrc = R"(
#version 430 core
struct Particle { vec4 pos; vec4 colorMod; vec4 velRot; };
layout(std140, binding = 0) buffer ParticleBuffer { Particle particles[]; };

uniform float u_ortho_blend;
uniform float u_pt_size; uniform vec4 u_color;
uniform float u_lmap_color_mix;
uniform bool  u_lmap_size_en;
uniform bool  u_audio_opacity_en;
uniform float u_particle_size_random;
uniform float u_particle_opacity_random;
uniform float u_particle_rotation;
uniform float u_particle_rot_random;
uniform float u_aspect;
uniform float u_screen_height;
uniform float u_pos_x; uniform float u_pos_y; uniform float u_zoom;
uniform float u_rot_x; uniform float u_rot_y; uniform float u_rot_z;
uniform vec3  u_layer_pos;
uniform vec3  u_layer_rot;
uniform float u_layer_scale;
uniform mat4  u_layer_world_matrix;
uniform int u_particle_stride;
uniform int u_total_particles;

// 6단계: 3D 조명(Point / Spot Light) & Shadowlets 근사 유니폼
uniform bool  u_lights_active;
uniform vec3  u_ambient_color;
uniform float u_ambient_intensity;
uniform int   u_light_enabled[4];
uniform int   u_light_type[4];
uniform vec3  u_light_pos[4];
uniform vec3  u_light_target[4];
uniform vec3  u_light_color[4];
uniform float u_light_intensity[4];
uniform float u_light_falloff[4];
uniform float u_light_cone[4];
uniform float u_light_feather[4];
uniform bool  u_shadowlets_enabled;
uniform float u_shadowlets_opacity;
uniform float u_shadowlets_radius;
uniform vec3  u_shadowlets_color;
uniform sampler2D u_shadow_map_tex;
uniform mat4  u_light_view_proj[4];
uniform int   u_shadow_light_mask;
uniform bool  u_shadow_map_ready;

uniform mat4 u_view;
uniform mat4 u_proj;
uniform mat4 u_ortho_proj;
uniform float u_cam_tan_half_fov;
uniform float u_cam_dist;
uniform float u_cam_near;
uniform bool u_cam_dof_enabled;
uniform float u_cam_focus_dist;
uniform float u_cam_aperture;
uniform float u_cam_dof_blur_scale;

// 7단계-D: Near / Far Visibility & Far Color Fog 유니폼
uniform bool  u_vis_enabled;
uniform float u_vis_near_vanish;
uniform float u_vis_near_fade;
uniform float u_vis_far_fade;
uniform float u_vis_far_vanish;
uniform bool  u_vis_far_color_fog;
uniform vec3  u_vis_fog_color;

out vec4 vColor;
out float vCoc;
out float vRotRad;
out float vRandSeed;

vec3 rotateX(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x, v.y*c-v.z*s, v.y*s+v.z*c); }
vec3 rotateY(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x*c+v.z*s, v.y, -v.x*s+v.z*c); }
vec3 rotateZ(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x*c-v.y*s, v.x*s+v.y*c, v.z); }

float hash11u(uint n) {
    n = (n << 13U) ^ n;
    n = n * (n * n * 15731U + 789221U) + 1376312589U;
    return float(n & 0x7fffffffU) / 2147483647.0;
}

float hash31v(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.x + p.y) * p.z);
}

float shadowletNoise3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    vec3 u = f * f * (3.0 - 2.0 * f);
    float n000 = hash31v(i + vec3(0.0, 0.0, 0.0));
    float n100 = hash31v(i + vec3(1.0, 0.0, 0.0));
    float n010 = hash31v(i + vec3(0.0, 1.0, 0.0));
    float n110 = hash31v(i + vec3(1.0, 1.0, 0.0));
    float n001 = hash31v(i + vec3(0.0, 0.0, 1.0));
    float n101 = hash31v(i + vec3(1.0, 0.0, 1.0));
    float n011 = hash31v(i + vec3(0.0, 1.0, 1.0));
    float n111 = hash31v(i + vec3(1.0, 1.0, 1.0));
    float nx00 = mix(n000, n100, u.x);
    float nx10 = mix(n010, n110, u.x);
    float nx01 = mix(n001, n101, u.x);
    float nx11 = mix(n011, n111, u.x);
    return mix(mix(nx00, nx10, u.y), mix(nx01, nx11, u.y), u.z);
}

float sampleShadowMapPCF_V(vec3 worldPos, float shadowRadius, int lightIdx) {
    vec4 lsClip = u_light_view_proj[lightIdx] * vec4(worldPos, 1.0);
    if (lsClip.w <= 0.001) return 0.0;
    vec3 proj = (lsClip.xyz / lsClip.w) * 0.5 + 0.5;
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) return 0.0;
    vec2 atlasDim = max(vec2(textureSize(u_shadow_map_tex, 0)), vec2(2.0));
    vec2 quadOff = vec2(float(lightIdx & 1) * 0.5, float(lightIdx >> 1) * 0.5);
    vec2 halfTexel = 0.5 / atlasDim;
    vec2 uvMin = quadOff + halfTexel;
    vec2 uvMax = quadOff + vec2(0.5) - halfTexel;
    vec2 baseUv = clamp(quadOff + proj.xy * 0.5, uvMin, uvMax);
    vec2 texelSize = (1.0 / atlasDim) * clamp(shadowRadius / 180.0, 0.75, 3.0);
    float bias = 0.0020;
    float occSum = 0.0;
    for (int ox = -1; ox <= 1; ++ox) {
        for (int oy = -1; oy <= 1; ++oy) {
            vec2 suv = clamp(baseUv + vec2(ox, oy) * texelSize, uvMin, uvMax);
            float mapD = textureLod(u_shadow_map_tex, suv, 0.0).r;
            float diff = proj.z - mapD;
            if (diff > bias) {
                occSum += smoothstep(bias, bias + 0.025, diff);
            }
        }
    }
    return clamp((occSum / 9.0) * u_shadowlets_opacity, 0.0, 0.96);
}

void main() {
    int stride = max(u_particle_stride, 1);
    int pid = min(gl_VertexID * stride, max(u_total_particles - 1, 0));
    vec4 pData = particles[pid].pos;
    vec4 pMapCol = particles[pid].colorMod;
    float rotMapDeg = particles[pid].velRot.w;
    vec3 p = pData.xyz;
    float mapSizeScale = max(pData.w, 0.0);

    // 5단계: 파티클 ID 기반 결정적 무작위 해시 (Size / Opacity / Rotation / Cloudlet Seed)
    uint upid = uint(pid);
    float rSize = hash11u(upid * 3U + 11U);
    float rOpac = hash11u(upid * 3U + 29U);
    float rRot  = hash11u(upid * 3U + 53U);
    float rSeed = hash11u(upid * 3U + 97U);

    float cMix = clamp(u_lmap_color_mix, 0.0, 1.0);
    vec3 finalRgb = mix(u_color.rgb, pMapCol.rgb, cMix);
    float finalAlpha = mix(u_color.a, u_color.a * pMapCol.a, cMix);
    if (u_audio_opacity_en) {
        finalAlpha = u_color.a * pMapCol.a;
    }
    float opacRandFactor = mix(1.0, 0.12 + rOpac * 0.88, clamp(u_particle_opacity_random, 0.0, 1.0));
    finalAlpha *= opacRandFactor;

    if ((u_lmap_size_en && mapSizeScale <= 0.01) || finalAlpha <= 0.0005) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        vColor = vec4(0.0);
        vCoc = 0.0;
        vRotRad = 0.0;
        vRandSeed = 0.0;
        return;
    }
    
    // 9~10단계: Parent-Child 계층 3D World Matrix + 글로벌 씬 Transform 일괄 적용
    vec3 worldP = (u_layer_world_matrix * vec4(p, 1.0)).xyz;
    vec3 layerCenterWorld = (u_layer_world_matrix * vec4(0.0, 0.0, 0.0, 1.0)).xyz;

    // 6단계-A: 3D 조명(Point / Spot Light) + Shadowlets 자가 차폐 근사 (모두 OFF일 때는 100% Unlit 유지)
    if (u_lights_active) {
        vec3 litAccum = u_ambient_color * max(u_ambient_intensity, 0.0);
        float maxShadowOcc = 0.0;
        float shRad = max(u_shadowlets_radius, 20.0);
        float shNoise = u_shadowlets_enabled ? shadowletNoise3D(worldP / max(shRad * 0.45, 10.0)) : 0.0;

        for (int li = 0; li < 4; ++li) {
            if (u_light_enabled[li] == 0) continue;
            vec3 toLight = u_light_pos[li] - worldP;
            float dist = length(toLight);
            float safeDist = max(dist, 0.001);
            vec3 lightToP = -toLight / safeDist;

            float falloff = max(u_light_falloff[li], 20.0);
            float nd = clamp(dist / falloff, 0.0, 1.0);
            float smoothFall = (1.0 - nd * nd);
            smoothFall *= smoothFall;
            float invSq = 1.0 / (1.0 + (dist * dist) / (falloff * falloff * 0.36));
            float atten = mix(invSq, smoothFall, 0.52);

            if (u_light_type[li] == 1) {
                vec3 spotDir = normalize(u_light_target[li] - u_light_pos[li] + vec3(0.0, 0.0, -0.0001));
                float cosAng = dot(spotDir, lightToP);
                float outerRad = radians(clamp(u_light_cone[li], 4.0, 175.0) * 0.5);
                float innerRad = outerRad * clamp(1.0 - u_light_feather[li], 0.02, 0.99);
                float spotFactor = smoothstep(cos(outerRad), cos(innerRad), cosAng);
                atten *= spotFactor;
            }

            float occ = 0.0;
            if (u_shadowlets_enabled && u_shadowlets_opacity > 0.001) {
                if (u_shadow_map_ready && ((u_shadow_light_mask & (1 << li)) != 0)) {
                    occ = sampleShadowMapPCF_V(worldP, shRad, li);
                } else {
                    vec3 relFromCenter = worldP - layerCenterWorld;
                    float projDepth = dot(relFromCenter, lightToP);
                    vec3 perpVec = relFromCenter - lightToP * projDepth;
                    float radialFall = exp(-dot(perpVec, perpVec) / (shRad * shRad * 1.45));
                    float depthBehind = smoothstep(-shRad * 0.65, shRad * 0.85, projDepth);
                    float cloudMod = 0.58 + 0.42 * shNoise;
                    occ = clamp(depthBehind * (0.35 + 0.65 * radialFall) * cloudMod * u_shadowlets_opacity, 0.0, 0.95);
                }
                maxShadowOcc = max(maxShadowOcc, occ * atten);
            }

            litAccum += u_light_color[li] * (max(u_light_intensity[li], 0.0) * atten * (1.0 - occ));
        }

        finalRgb *= litAccum;
        if (u_shadowlets_enabled && maxShadowOcc > 0.001) {
            finalRgb = mix(finalRgb, finalRgb * (0.25 + 0.75 * u_shadowlets_color) + u_shadowlets_color * 0.06, clamp(maxShadowOcc * 0.65, 0.0, 0.85));
        }
    }

    // 3D 카메라 뷰 공간 변환
    vec4 viewPos = u_view * vec4(worldP, 1.0);
    float viewDepth = -viewPos.z;

    if (u_ortho_blend < 0.999 && viewDepth <= u_cam_near) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        vColor = vec4(0.0);
        vCoc = 0.0;
        vRotRad = 0.0;
        vRandSeed = 0.0;
        return;
    }

    // 7단계-D: 카메라 거리 기반 Near/Far Visibility 페이드 & 원거리 안개(Fog) + 조기 클리핑
    if (u_vis_enabled) {
        float nearFadeSafe = max(u_vis_near_fade, u_vis_near_vanish + 0.001);
        float nearVis = smoothstep(u_vis_near_vanish, nearFadeSafe, viewDepth);
        float farFadeSafe = max(u_vis_far_fade, nearFadeSafe);
        float farVanSafe = max(u_vis_far_vanish, farFadeSafe + 0.001);
        float farT = smoothstep(farFadeSafe, farVanSafe, viewDepth);
        float visFactor = nearVis * (1.0 - farT);
        if (u_vis_far_color_fog) {
            finalRgb = mix(finalRgb, u_vis_fog_color, clamp(farT, 0.0, 1.0));
        }
        finalAlpha *= visFactor;
        if (finalAlpha <= 0.001) {
            gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
            gl_PointSize = 0.0;
            vColor = vec4(0.0);
            vCoc = 0.0;
            vRotRad = 0.0;
            vRandSeed = 0.0;
            return;
        }
    }

    vec4 perspClip = u_proj * viewPos;
    if (u_ortho_blend <= 0.0001) {
        gl_Position = perspClip;
    } else {
        vec4 orthoClip = u_ortho_proj * viewPos;
        vec3 perspNdc = perspClip.xyz / max(perspClip.w, 0.0001);
        vec3 finalNdc = mix(perspNdc, orthoClip.xyz, u_ortho_blend);
        gl_Position = vec4(finalNdc, 1.0);
    }

    // 기본 파티클 크기 (기존 기본 뷰 617.143 world half-height 기준 정합 + Size Random 편차)
    float safeDepth = max(viewDepth, u_cam_near);
    float tanHf = max(u_cam_tan_half_fov, 0.05);
    float perspFactor = 617.143 / max(safeDepth * tanHf, 1.0);
    float orthoFactor = 617.143 / max(max(u_cam_dist, 10.0) * tanHf, 1.0);
    float resScale = u_screen_height / 1080.0;
    float sizeRandFactor = mix(1.0, 0.25 + rSize * 1.5, clamp(u_particle_size_random, 0.0, 1.0));
    float scaledDiameter = (u_pt_size * 1.35) * sizeRandFactor * (u_lmap_size_en ? mapSizeScale : 1.0);
    float minPtPx = (u_lmap_size_en || u_particle_size_random > 0.001) ? 0.5 : 1.5;
    float basePtSize = max(scaledDiameter * max(u_zoom * max(u_layer_scale, 0.05), 0.05) * mix(perspFactor, orthoFactor, u_ortho_blend) * resScale, minPtPx);

    // 실시간 피사계 심도(DOF): Circle of Confusion(CoC) 기반 크기 확장 + 에너지 보존 알파 감쇠
    float cocNorm = 0.0;
    float dofAlphaScale = 1.0;
    if (u_cam_dof_enabled && u_cam_aperture > 0.001) {
        float focusSafe = max(u_cam_focus_dist, 1.0);
        float relDefocus = abs(safeDepth - focusSafe) / max(safeDepth, 25.0);
        float cocPx = relDefocus * (u_cam_aperture * 1.25) * u_cam_dof_blur_scale * resScale;
        float maxPtPx = 96.0 * resScale;
        float expandedPt = min(basePtSize + cocPx, maxPtPx);
        float actualCoc = max(0.0, expandedPt - basePtSize);
        float areaRatio = (basePtSize * basePtSize) / max(expandedPt * expandedPt, 0.0001);
        dofAlphaScale = clamp(pow(areaRatio, 0.72), 0.035, 1.0);
        cocNorm = clamp(actualCoc / max(18.0 * resScale, 1.0), 0.0, 1.0);
        gl_PointSize = expandedPt;
    } else {
        gl_PointSize = min(basePtSize, 160.0 * resScale);
    }

    vColor = vec4(finalRgb, finalAlpha * dofAlphaScale);
    vCoc = cocNorm;
    vRotRad = radians(u_particle_rotation + rotMapDeg) + (rRot * 2.0 - 1.0) * 3.14159265 * clamp(u_particle_rot_random, 0.0, 1.0);
    vRandSeed = rSeed;
}
)";

inline const char* fragmentShaderSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor; 
uniform float u_core_ratio;
uniform int   u_particle_type;
uniform float u_particle_feather;
uniform sampler2D u_sprite_tex;
uniform bool  u_has_sprite_tex;
uniform float u_layer_glow_weight;
uniform int   u_sprite_grid_cols;
uniform int   u_sprite_grid_rows;
uniform float u_sprite_anim_fps;
uniform int   u_sprite_time_mode;
uniform float u_sprite_time_sec;

in vec4 vColor;
in float vCoc;
in float vRotRad;
in float vRandSeed;

vec2 mapSpriteSheetUvP(vec2 localUv, float randSeed) {
    int cols = max(u_sprite_grid_cols, 1);
    int rows = max(u_sprite_grid_rows, 1);
    int totalFrames = cols * rows;
    if (totalFrames <= 1) return localUv;
    float fps = max(u_sprite_anim_fps, 0.01);
    float frameF = 0.0;
    if (u_sprite_time_mode == 1) {
        frameF = clamp(floor(max(u_sprite_time_sec, 0.0) * fps), 0.0, float(totalFrames - 1));
    } else if (u_sprite_time_mode == 2) {
        frameF = floor(clamp(randSeed, 0.0, 0.9999) * float(totalFrames));
    } else if (u_sprite_time_mode == 3) {
        float startF = floor(clamp(randSeed, 0.0, 0.9999) * float(totalFrames));
        frameF = mod(startF + floor(max(u_sprite_time_sec, 0.0) * fps), float(totalFrames));
    } else {
        frameF = mod(floor(max(u_sprite_time_sec, 0.0) * fps), float(totalFrames));
    }
    int fi = clamp(int(frameF), 0, totalFrames - 1);
    int col = fi % cols;
    int row = fi / cols;
    vec2 cellSize = vec2(1.0 / float(cols), 1.0 / float(rows));
    return (vec2(float(col), float(row)) + clamp(localUv, 0.0, 1.0)) * cellSize;
}

float vhash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float vnoise2D(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = vhash21(i);
    float b = vhash21(i + vec2(1.0, 0.0));
    float c = vhash21(i + vec2(0.0, 1.0));
    float d = vhash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float cloudFbm2D(vec2 p) {
    float v = 0.0;
    v += 0.62 * vnoise2D(p);
    v += 0.38 * vnoise2D(p * 2.13 + vec2(13.7, 29.1));
    return v;
}

void main() {
    vec2 centered = gl_PointCoord - vec2(0.5);
    float ca = cos(vRotRad);
    float sa = sin(vRotRad);
    vec2 rcoord = vec2(centered.x * ca - centered.y * sa, centered.x * sa + centered.y * ca);

    float bokehSoft = clamp(vCoc, 0.0, 1.0);
    float feather = clamp(mix(u_particle_feather, max(u_particle_feather, 0.82), bokehSoft * 0.72), 0.02, 1.0);

    vec3 outColorRgb = vColor.rgb;
    float shapeAlpha = 0.0;
    float brightBoost = 1.0;

    int effType = u_particle_type;
    if (effType == 5 && !u_has_sprite_tex) {
        effType = 0; // Custom Sprite 미로드 시 기본 Sphere 폴백
    }

    if (effType == 1) {
        // PARTICLE_GLOW_SPHERE: 중심이 밝고 외곽이 지수적으로 번지는 광원 구체
        float dist = length(rcoord) * 2.0;
        if (dist > 1.0) discard;
        float falloffK = mix(6.8, 2.4, feather);
        float halo = exp(-dist * dist * falloffK);
        float hotCore = exp(-dist * dist * mix(26.0, 10.0, bokehSoft)) * mix(0.45, 1.05, u_core_ratio);
        float edgeFade = 1.0 - smoothstep(0.70, 1.0, dist);
        shapeAlpha = clamp((halo + hotCore * 0.68) * edgeFade, 0.0, 1.0);
        brightBoost = 1.0 + hotCore * 0.85;
    }
    else if (effType == 2) {
        // PARTICLE_STAR: 4각 주 광선 + 45도 보조 광선 + 중심 코어 별빛 플레어
        float dist = length(rcoord) * 2.0;
        if (dist > 1.0) discard;
        vec2 a = abs(rcoord) * 2.0;
        float raySharp = mix(15.0, 4.5, feather);
        float rayMain = exp(-a.x * raySharp) * exp(-a.y * 2.3) + exp(-a.y * raySharp) * exp(-a.x * 2.3);
        vec2 diag = abs(vec2(rcoord.x + rcoord.y, rcoord.x - rcoord.y)) * 1.41421356;
        float rayDiag = (exp(-diag.x * (raySharp * 1.15)) * exp(-diag.y * 3.6)
                       + exp(-diag.y * (raySharp * 1.15)) * exp(-diag.x * 3.6)) * 0.42;
        float centerCore = exp(-dist * dist * mix(16.0, 6.0, feather));
        float edgeFade = 1.0 - smoothstep(0.75, 1.0, dist);
        shapeAlpha = clamp((rayMain * 0.75 + rayDiag + centerCore * 0.85) * edgeFade, 0.0, 1.0);
        brightBoost = 1.0 + centerCore * 0.55;
    }
    else if (effType == 3) {
        // PARTICLE_CLOUDLET: 내부 2-옥타브 노이즈가 섞인 부드러운 연기/구름 입자
        float dist = length(rcoord) * 2.0;
        if (dist > 1.0) discard;
        vec2 nuv = rcoord * 4.4 + vec2(vRandSeed * 23.1, vRandSeed * 11.7);
        float n = cloudFbm2D(nuv);
        float radial = 1.0 - smoothstep(mix(0.18, 0.0, feather), 1.0, dist);
        float cloud = smoothstep(0.16, 0.88, radial * (0.55 + 0.80 * n));
        shapeAlpha = pow(clamp(cloud, 0.0, 1.0), mix(0.95, 1.65, feather));
    }
    else if (effType == 4) {
        // PARTICLE_POLYGON: 각진 6각형 광학 보케 (Feather 및 Core Ratio 연동)
        vec2 p = rcoord * 2.0;
        float ang = atan(p.y, p.x);
        float seg = 6.28318530718 / 6.0;
        float polyDist = length(p) * cos(mod(ang + seg * 0.5, seg) - seg * 0.5) / cos(seg * 0.5);
        if (polyDist > 1.0) discard;
        float edgeW = clamp(mix(0.05, 0.62, feather), 0.04, 0.88);
        float polyMask = 1.0 - smoothstep(1.0 - edgeW, 1.0, polyDist);
        float bokehRim = 1.0 + smoothstep(0.55, 0.92, polyDist) * (1.0 - u_core_ratio) * 0.25 * (1.0 - feather * 0.6);
        shapeAlpha = clamp(polyMask * bokehRim, 0.0, 1.0);
    }
    else if (effType == 5) {
        // PARTICLE_CUSTOM_SPRITE: 외부 이미지/비디오/스프라이트 시트 텍스처 (GL_TEXTURE3)
        vec2 suv = rcoord + vec2(0.5);
        if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) discard;
        vec2 sheetUv = mapSpriteSheetUvP(suv, vRandSeed);
        vec4 tex = texture(u_sprite_tex, sheetUv);
        outColorRgb = vColor.rgb * tex.rgb;
        float edgeBox = max(abs(rcoord.x), abs(rcoord.y)) * 2.0;
        float softBorder = 1.0 - smoothstep(mix(1.0, 0.68, bokehSoft), 1.0, edgeBox) * (0.35 * bokehSoft);
        shapeAlpha = tex.a * softBorder;
    }
    else {
        // PARTICLE_SPHERE (기본값): 부드러운 원형 구체 + Feather 제어 + DOF 소프트 보케
        float dist = length(rcoord) * 2.0;
        if (dist > 1.0) discard;
        float featherCore = clamp(1.0 - feather, 0.0, 0.90);
        float base_core_r = clamp(mix(featherCore, u_core_ratio * 0.55, 0.50), 0.0, 0.85);
        float core_r = mix(base_core_r, 0.16, bokehSoft * 0.78);
        float t = clamp((dist - core_r) / max(1.0 - core_r, 0.001), 0.0, 1.0);
        float sphere_alpha = 0.5 * (1.0 + cos(t * 3.14159265));
        float base_exp = mix(0.65, 2.25, feather) * mix(1.22, 0.76, u_core_ratio);
        float shape_exp = mix(base_exp, 1.32, bokehSoft);
        float edge_feather = 1.0 - smoothstep(0.62, 1.0, dist) * (0.28 * bokehSoft);
        shapeAlpha = pow(max(sphere_alpha, 0.0), shape_exp) * edge_feather;
    }

    float final_alpha = shapeAlpha * vColor.a;
    if (final_alpha <= 0.0005) discard;
    
    FragColor = vec4(outColorRgb * final_alpha, final_alpha);
    BrightColor = vec4(outColorRgb * final_alpha * brightBoost * max(u_layer_glow_weight, 0.0), final_alpha * clamp(u_layer_glow_weight, 0.0, 1.0));
}
)";

// ====================================================================================
// --- 7단계-A: 진짜 3D 회전 Textured Polygon (Instanced Quad 전용 Vertex/Fragment) ---
// ====================================================================================
inline const char* quadVertexShaderSrc = R"(
#version 430 core
layout (location = 0) in vec2 aQuadPos;

struct Particle { vec4 pos; vec4 colorMod; vec4 velRot; };
layout(std140, binding = 0) buffer ParticleBuffer { Particle particles[]; };

uniform float u_ortho_blend;
uniform float u_pt_size; uniform vec4 u_color;
uniform float u_lmap_color_mix;
uniform bool  u_lmap_size_en;
uniform bool  u_audio_opacity_en;
uniform float u_particle_size_random;
uniform float u_particle_opacity_random;
uniform float u_screen_height;
uniform float u_pos_x; uniform float u_pos_y; uniform float u_zoom;
uniform float u_rot_x; uniform float u_rot_y; uniform float u_rot_z;
uniform vec3  u_layer_pos;
uniform vec3  u_layer_rot;
uniform float u_layer_scale;
uniform mat4  u_layer_world_matrix;
uniform int   u_particle_stride;
uniform int   u_total_particles;

// 7단계-A: 3D 회전 파라미터 + 8단계-A3: 멀티샘플 3D 모션 블러
uniform vec3  u_pt_rot;
uniform vec3  u_pt_rot_rand;
uniform vec3  u_pt_rot_speed;
uniform float u_time_sec;
uniform bool  u_polygon_orient_to_camera;
uniform bool  u_motion_blur_enabled;
uniform float u_motion_blur_shutter;
uniform int   u_motion_blur_samples;
uniform float u_frame_dt_sec;

uniform mat4  u_view;
uniform mat4  u_proj;
uniform mat4  u_ortho_proj;
uniform vec3  u_cam_right;
uniform vec3  u_cam_up;
uniform vec3  u_cam_forward;
uniform float u_cam_tan_half_fov;
uniform float u_cam_dist;
uniform float u_cam_near;
uniform bool  u_cam_dof_enabled;
uniform float u_cam_focus_dist;
uniform float u_cam_aperture;
uniform float u_cam_dof_blur_scale;

// 7단계-D: Near / Far Visibility & Far Color Fog
uniform bool  u_vis_enabled;
uniform float u_vis_near_vanish;
uniform float u_vis_near_fade;
uniform float u_vis_far_fade;
uniform float u_vis_far_vanish;
uniform bool  u_vis_far_color_fog;
uniform vec3  u_vis_fog_color;

out vec4  vBaseColor;
out vec2  vTexCoord;
out vec3  vWorldPos;
out vec3  vWorldNormal;
out vec3  vLayerCenterWorld;
out float vCoc;
out float vFogFactor;
out float vRandSeed;

vec3 rotateX(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x, v.y*c-v.z*s, v.y*s+v.z*c); }
vec3 rotateY(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x*c+v.z*s, v.y, -v.x*s+v.z*c); }
vec3 rotateZ(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x*c-v.y*s, v.x*s+v.y*c, v.z); }

float hash11q(uint n) {
    n = (n << 13U) ^ n;
    n = n * (n * n * 15731U + 789221U) + 1376312589U;
    return float(n & 0x7fffffffU) / 2147483647.0;
}

void main() {
    int stride = max(u_particle_stride, 1);
    int mbSamples = u_motion_blur_enabled ? clamp(u_motion_blur_samples, 2, 8) : 1;
    int instIdx = gl_InstanceID / mbSamples;
    int subIdx  = gl_InstanceID % mbSamples;
    float subT  = (mbSamples > 1) ? (float(subIdx) / float(mbSamples - 1) - 0.5) : 0.0;

    int pid = min(instIdx * stride, max(u_total_particles - 1, 0));
    vec4 pData = particles[pid].pos;
    vec4 pMapCol = particles[pid].colorMod;
    vec4 pVelRot = particles[pid].velRot;
    vec3 p = pData.xyz;
    float mapSizeScale = max(pData.w, 0.0);
    float rotMapDeg = pVelRot.w;

    if (mbSamples > 1) {
        p += pVelRot.xyz * (u_motion_blur_shutter * subT);
    }

    uint upid = uint(pid);
    float rSize = hash11q(upid * 3U + 11U);
    float rOpac = hash11q(upid * 3U + 29U);
    float rRotX = hash11q(upid * 3U + 53U) * 2.0 - 1.0;
    float rRotY = hash11q(upid * 3U + 71U) * 2.0 - 1.0;
    float rRotZ = hash11q(upid * 3U + 89U) * 2.0 - 1.0;
    float rSeed = hash11q(upid * 3U + 97U);
    vRandSeed = rSeed;

    float cMix = clamp(u_lmap_color_mix, 0.0, 1.0);
    vec3 finalRgb = mix(u_color.rgb, pMapCol.rgb, cMix);
    float finalAlpha = mix(u_color.a, u_color.a * pMapCol.a, cMix);
    if (u_audio_opacity_en) {
        finalAlpha = u_color.a * pMapCol.a;
    }
    float opacRandFactor = mix(1.0, 0.12 + rOpac * 0.88, clamp(u_particle_opacity_random, 0.0, 1.0));
    finalAlpha *= opacRandFactor;
    if (mbSamples > 1) {
        finalAlpha /= float(mbSamples);
    }

    vTexCoord = aQuadPos + vec2(0.5);
    vFogFactor = 0.0;

    if ((u_lmap_size_en && mapSizeScale <= 0.01) || finalAlpha <= 0.0005) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        vBaseColor = vec4(0.0);
        vWorldPos = vec3(0.0);
        vWorldNormal = vec3(0.0, 0.0, 1.0);
        vLayerCenterWorld = vec3(0.0);
        vCoc = 0.0;
        return;
    }

    // 9~10단계: Parent-Child 계층 3D World Matrix + 글로벌 씬 Transform 일괄 적용
    vec3 centerWorld = (u_layer_world_matrix * vec4(p, 1.0)).xyz;
    vec3 layerCenterWorld = (u_layer_world_matrix * vec4(0.0, 0.0, 0.0, 1.0)).xyz;

    vec4 centerView = u_view * vec4(centerWorld, 1.0);
    float viewDepth = -centerView.z;
    if (u_ortho_blend < 0.999 && viewDepth <= u_cam_near) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        vBaseColor = vec4(0.0);
        vWorldPos = centerWorld;
        vWorldNormal = vec3(0.0, 0.0, 1.0);
        vLayerCenterWorld = layerCenterWorld;
        vCoc = 0.0;
        return;
    }

    if (u_vis_enabled) {
        float nearFadeSafe = max(u_vis_near_fade, u_vis_near_vanish + 0.001);
        float nearVis = smoothstep(u_vis_near_vanish, nearFadeSafe, viewDepth);
        float farFadeSafe = max(u_vis_far_fade, nearFadeSafe);
        float farVanSafe = max(u_vis_far_vanish, farFadeSafe + 0.001);
        float farT = smoothstep(farFadeSafe, farVanSafe, viewDepth);
        float visFactor = nearVis * (1.0 - farT);
        vFogFactor = clamp(farT, 0.0, 1.0);
        finalAlpha *= visFactor;
        if (finalAlpha <= 0.001) {
            gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
            vBaseColor = vec4(0.0);
            vWorldPos = centerWorld;
            vWorldNormal = vec3(0.0, 0.0, 1.0);
            vLayerCenterWorld = layerCenterWorld;
            vCoc = 0.0;
            return;
        }
    }

    // 월드 공간 카드 크기 + DOF CoC 확장
    float safeDepth = max(viewDepth, u_cam_near);
    float tanHf = max(u_cam_tan_half_fov, 0.05);
    float resScale = u_screen_height / 1080.0;
    float totalScale = max(u_zoom * max(u_layer_scale, 0.05), 0.05);
    float sizeRandFactor = mix(1.0, 0.25 + rSize * 1.5, clamp(u_particle_size_random, 0.0, 1.0));
    float scaledDiameter = (u_pt_size * 1.35) * sizeRandFactor * (u_lmap_size_en ? mapSizeScale : 1.0);
    float worldExtent = max(scaledDiameter * totalScale * 1.142857, 0.35);

    float cocNorm = 0.0;
    float dofAlphaScale = 1.0;
    if (u_cam_dof_enabled && u_cam_aperture > 0.001) {
        float perspFactor = 617.143 / max(safeDepth * tanHf, 1.0);
        float orthoFactor = 617.143 / max(max(u_cam_dist, 10.0) * tanHf, 1.0);
        float basePtPx = max(scaledDiameter * totalScale * mix(perspFactor, orthoFactor, u_ortho_blend) * resScale, 0.5);
        float focusSafe = max(u_cam_focus_dist, 1.0);
        float relDefocus = abs(safeDepth - focusSafe) / max(safeDepth, 25.0);
        float cocPx = relDefocus * (u_cam_aperture * 1.25) * u_cam_dof_blur_scale * resScale;
        float maxPtPx = 96.0 * resScale;
        float expandedPt = min(basePtPx + cocPx, maxPtPx);
        float expandRatio = clamp(expandedPt / max(basePtPx, 0.5), 1.0, 8.0);
        worldExtent *= expandRatio;
        float actualCoc = max(0.0, expandedPt - basePtPx);
        float areaRatio = (basePtPx * basePtPx) / max(expandedPt * expandedPt, 0.0001);
        dofAlphaScale = clamp(pow(areaRatio, 0.72), 0.035, 1.0);
        cocNorm = clamp(actualCoc / max(18.0 * resScale, 1.0), 0.0, 1.0);
    }

    // 3축 오일러 회전 (Base + Random + Layer Map Rotation + Speed * SubstepTime)
    float sampleTime = u_time_sec + ((mbSamples > 1) ? (subT * u_frame_dt_sec * u_motion_blur_shutter) : 0.0);
    vec3 eulerDeg = u_pt_rot
                  + vec3(0.0, 0.0, rotMapDeg)
                  + vec3(rRotX, rRotY, rRotZ) * clamp(u_pt_rot_rand, 0.0, 1.0) * 180.0
                  + u_pt_rot_speed * sampleTime;
    vec3 eulerRad = radians(eulerDeg);

    vec3 cornerOffset = vec3(0.0);
    vec3 worldNormal = vec3(0.0, 0.0, 1.0);

    if (u_polygon_orient_to_camera) {
        float cz = cos(eulerRad.z);
        float sz = sin(eulerRad.z);
        vec2 rot2 = vec2(aQuadPos.x * cz - aQuadPos.y * sz, aQuadPos.x * sz + aQuadPos.y * cz);
        cornerOffset = (u_cam_right * rot2.x + u_cam_up * rot2.y) * worldExtent;
        worldNormal = normalize(-u_cam_forward);
    } else {
        vec3 localCorner = vec3(aQuadPos.x * worldExtent, aQuadPos.y * worldExtent, 0.0);
        vec3 localN = vec3(0.0, 0.0, 1.0);

        localCorner = rotateZ(localCorner, eulerRad.z);
        localCorner = rotateY(localCorner, eulerRad.y);
        localCorner = rotateX(localCorner, eulerRad.x);
        localN = rotateZ(localN, eulerRad.z);
        localN = rotateY(localN, eulerRad.y);
        localN = rotateX(localN, eulerRad.x);

        // 9~10단계: Parent-Child 계층 회전 동기화 (정규화 직교 기저로 전단 없이 3D 회전)
        vec3 mRx = normalize(u_layer_world_matrix[0].xyz + vec3(1e-6, 0.0, 0.0));
        vec3 mRy = normalize(u_layer_world_matrix[1].xyz + vec3(0.0, 1e-6, 0.0));
        vec3 mRz = normalize(u_layer_world_matrix[2].xyz + vec3(0.0, 0.0, 1e-6));
        mat3 rotWorldM = mat3(mRx, mRy, mRz);
        cornerOffset = rotWorldM * localCorner;
        worldNormal = normalize(rotWorldM * localN);
    }

    vec3 vertWorld = centerWorld + cornerOffset;
    vec4 vertView = u_view * vec4(vertWorld, 1.0);
    vec4 perspClip = u_proj * vertView;
    if (u_ortho_blend <= 0.0001) {
        gl_Position = perspClip;
    } else {
        vec4 orthoClip = u_ortho_proj * vertView;
        vec3 perspNdc = perspClip.xyz / max(perspClip.w, 0.0001);
        vec3 finalNdc = mix(perspNdc, orthoClip.xyz, u_ortho_blend);
        gl_Position = vec4(finalNdc, 1.0);
    }

    vWorldPos = vertWorld;
    vWorldNormal = worldNormal;
    vLayerCenterWorld = layerCenterWorld;
    vBaseColor = vec4(finalRgb, finalAlpha * dofAlphaScale);
    vCoc = cocNorm;
}
)";

inline const char* quadFragmentShaderSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

uniform float u_particle_feather;
uniform sampler2D u_sprite_tex;
uniform bool  u_has_sprite_tex;
uniform float u_layer_glow_weight;
uniform bool  u_polygon_double_sided_lighting;
uniform vec3  u_cam_pos;
uniform int   u_sprite_grid_cols;
uniform int   u_sprite_grid_rows;
uniform float u_sprite_anim_fps;
uniform int   u_sprite_time_mode;
uniform float u_sprite_time_sec;

// 6단계: 3D 조명(Point / Spot Light) & Shadowlets
uniform bool  u_lights_active;
uniform vec3  u_ambient_color;
uniform float u_ambient_intensity;
uniform int   u_light_enabled[4];
uniform int   u_light_type[4];
uniform vec3  u_light_pos[4];
uniform vec3  u_light_target[4];
uniform vec3  u_light_color[4];
uniform float u_light_intensity[4];
uniform float u_light_falloff[4];
uniform float u_light_cone[4];
uniform float u_light_feather[4];
uniform bool  u_shadowlets_enabled;
uniform float u_shadowlets_opacity;
uniform float u_shadowlets_radius;
uniform vec3  u_shadowlets_color;
uniform sampler2D u_shadow_map_tex;
uniform mat4  u_light_view_proj[4];
uniform int   u_shadow_light_mask;
uniform bool  u_shadow_map_ready;

// 7단계-D: Far Color Fog
uniform bool  u_vis_enabled;
uniform bool  u_vis_far_color_fog;
uniform vec3  u_vis_fog_color;

in vec4  vBaseColor;
in vec2  vTexCoord;
in vec3  vWorldPos;
in vec3  vWorldNormal;
in vec3  vLayerCenterWorld;
in float vCoc;
in float vFogFactor;
in float vRandSeed;

vec2 mapSpriteSheetUvQ(vec2 localUv, float randSeed) {
    vec2 topDownUv = vec2(localUv.x, 1.0 - localUv.y);
    int cols = max(u_sprite_grid_cols, 1);
    int rows = max(u_sprite_grid_rows, 1);
    int totalFrames = cols * rows;
    if (totalFrames <= 1) return topDownUv;
    float fps = max(u_sprite_anim_fps, 0.01);
    float frameF = 0.0;
    if (u_sprite_time_mode == 1) {
        frameF = clamp(floor(max(u_sprite_time_sec, 0.0) * fps), 0.0, float(totalFrames - 1));
    } else if (u_sprite_time_mode == 2) {
        frameF = floor(clamp(randSeed, 0.0, 0.9999) * float(totalFrames));
    } else if (u_sprite_time_mode == 3) {
        float startF = floor(clamp(randSeed, 0.0, 0.9999) * float(totalFrames));
        frameF = mod(startF + floor(max(u_sprite_time_sec, 0.0) * fps), float(totalFrames));
    } else {
        frameF = mod(floor(max(u_sprite_time_sec, 0.0) * fps), float(totalFrames));
    }
    int fi = clamp(int(frameF), 0, totalFrames - 1);
    int col = fi % cols;
    int row = fi / cols;
    vec2 cellSize = vec2(1.0 / float(cols), 1.0 / float(rows));
    return (vec2(float(col), float(row)) + clamp(topDownUv, 0.0, 1.0)) * cellSize;
}

float hash31q(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.x + p.y) * p.z);
}

float shadowletNoise3Dq(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    vec3 u = f * f * (3.0 - 2.0 * f);
    float n000 = hash31q(i + vec3(0.0, 0.0, 0.0));
    float n100 = hash31q(i + vec3(1.0, 0.0, 0.0));
    float n010 = hash31q(i + vec3(0.0, 1.0, 0.0));
    float n110 = hash31q(i + vec3(1.0, 1.0, 0.0));
    float n001 = hash31q(i + vec3(0.0, 0.0, 1.0));
    float n101 = hash31q(i + vec3(1.0, 0.0, 1.0));
    float n011 = hash31q(i + vec3(0.0, 1.0, 1.0));
    float n111 = hash31q(i + vec3(1.0, 1.0, 1.0));
    float nx00 = mix(n000, n100, u.x);
    float nx10 = mix(n010, n110, u.x);
    float nx01 = mix(n001, n101, u.x);
    float nx11 = mix(n011, n111, u.x);
    return mix(mix(nx00, nx10, u.y), mix(nx01, nx11, u.y), u.z);
}

float sampleShadowMapPCF_Q(vec3 worldPos, float shadowRadius, int lightIdx) {
    vec4 lsClip = u_light_view_proj[lightIdx] * vec4(worldPos, 1.0);
    if (lsClip.w <= 0.001) return 0.0;
    vec3 proj = (lsClip.xyz / lsClip.w) * 0.5 + 0.5;
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) return 0.0;
    vec2 atlasDim = max(vec2(textureSize(u_shadow_map_tex, 0)), vec2(2.0));
    vec2 quadOff = vec2(float(lightIdx & 1) * 0.5, float(lightIdx >> 1) * 0.5);
    vec2 halfTexel = 0.5 / atlasDim;
    vec2 uvMin = quadOff + halfTexel;
    vec2 uvMax = quadOff + vec2(0.5) - halfTexel;
    vec2 baseUv = clamp(quadOff + proj.xy * 0.5, uvMin, uvMax);
    vec2 texelSize = (1.0 / atlasDim) * clamp(shadowRadius / 180.0, 0.75, 3.0);
    float bias = 0.0022;
    float occSum = 0.0;
    for (int ox = -1; ox <= 1; ++ox) {
        for (int oy = -1; oy <= 1; ++oy) {
            vec2 suv = clamp(baseUv + vec2(ox, oy) * texelSize, uvMin, uvMax);
            float mapD = texture(u_shadow_map_tex, suv).r;
            float diff = proj.z - mapD;
            if (diff > bias) {
                occSum += smoothstep(bias, bias + 0.025, diff);
            }
        }
    }
    return clamp((occSum / 9.0) * u_shadowlets_opacity, 0.0, 0.96);
}

void main() {
    vec2 centered = vTexCoord - vec2(0.5);
    float bokehSoft = clamp(vCoc, 0.0, 1.0);
    float feather = clamp(mix(u_particle_feather, max(u_particle_feather, 0.78), bokehSoft * 0.72), 0.02, 1.0);

    vec3 outColorRgb = vBaseColor.rgb;
    float shapeAlpha = 1.0;

    if (u_has_sprite_tex) {
        vec2 sheetUv = mapSpriteSheetUvQ(vTexCoord, vRandSeed);
        vec4 tex = texture(u_sprite_tex, sheetUv);
        outColorRgb *= tex.rgb;
        float edgeBox = max(abs(centered.x), abs(centered.y)) * 2.0;
        float softBorder = 1.0 - smoothstep(mix(1.0, 0.68, bokehSoft), 1.0, edgeBox) * (0.35 * bokehSoft);
        shapeAlpha = tex.a * softBorder;
    } else {
        // 스프라이트 미로드 시 깔끔한 3D 폴리곤 카드(미세 라운딩 + 페더 제어)
        vec2 q = abs(centered) * 2.0;
        float cornerR = 0.14;
        vec2 d = q - vec2(1.0 - cornerR);
        float sd = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - cornerR;
        if (sd > 0.0) discard;
        float edgeW = clamp(mix(0.06, 0.65, feather), 0.04, 0.85);
        shapeAlpha = 1.0 - smoothstep(-edgeW, 0.0, sd);
        // 은은한 3D 카드 베벨 하이라이트
        float bevel = 1.0 + smoothstep(-0.22, -0.02, sd) * (1.0 - feather * 0.75) * 0.14;
        outColorRgb *= bevel;
    }

    float finalAlpha = shapeAlpha * vBaseColor.a;
    if (finalAlpha <= 0.0005) discard;

    // 3D 법선 기반 실시간 라이팅 + 스펙큘러 반사 + Shadowlets
    vec3 litRgb = outColorRgb;
    float specGlowBoost = 1.0;
    if (u_lights_active) {
        vec3 N = normalize(vWorldNormal);
        vec3 V = normalize(u_cam_pos - vWorldPos + vec3(0.0, 0.0, 0.0001));
        vec3 faceN = (u_polygon_double_sided_lighting && dot(N, V) < 0.0) ? -N : N;

        vec3 litAccum = u_ambient_color * max(u_ambient_intensity, 0.0);
        vec3 specAccum = vec3(0.0);
        float maxShadowOcc = 0.0;
        float shRad = max(u_shadowlets_radius, 20.0);
        float shNoise = u_shadowlets_enabled ? shadowletNoise3Dq(vWorldPos / max(shRad * 0.45, 10.0)) : 0.0;

        for (int li = 0; li < 4; ++li) {
            if (u_light_enabled[li] == 0) continue;
            vec3 toLight = u_light_pos[li] - vWorldPos;
            float dist = length(toLight);
            float safeDist = max(dist, 0.001);
            vec3 L = toLight / safeDist;
            vec3 lightToP = -L;

            float falloff = max(u_light_falloff[li], 20.0);
            float nd = clamp(dist / falloff, 0.0, 1.0);
            float smoothFall = (1.0 - nd * nd);
            smoothFall *= smoothFall;
            float invSq = 1.0 / (1.0 + (dist * dist) / (falloff * falloff * 0.36));
            float atten = mix(invSq, smoothFall, 0.52);

            if (u_light_type[li] == 1) {
                vec3 spotDir = normalize(u_light_target[li] - u_light_pos[li] + vec3(0.0, 0.0, -0.0001));
                float cosAng = dot(spotDir, lightToP);
                float outerRad = radians(clamp(u_light_cone[li], 4.0, 175.0) * 0.5);
                float innerRad = outerRad * clamp(1.0 - u_light_feather[li], 0.02, 0.99);
                atten *= smoothstep(cos(outerRad), cos(innerRad), cosAng);
            }

            float occ = 0.0;
            if (u_shadowlets_enabled && u_shadowlets_opacity > 0.001) {
                if (u_shadow_map_ready && ((u_shadow_light_mask & (1 << li)) != 0)) {
                    occ = sampleShadowMapPCF_Q(vWorldPos, shRad, li);
                } else {
                    vec3 relFromCenter = vWorldPos - vLayerCenterWorld;
                    float projDepth = dot(relFromCenter, lightToP);
                    vec3 perpVec = relFromCenter - lightToP * projDepth;
                    float radialFall = exp(-dot(perpVec, perpVec) / (shRad * shRad * 1.45));
                    float depthBehind = smoothstep(-shRad * 0.65, shRad * 0.85, projDepth);
                    float cloudMod = 0.58 + 0.42 * shNoise;
                    occ = clamp(depthBehind * (0.35 + 0.65 * radialFall) * cloudMod * u_shadowlets_opacity, 0.0, 0.95);
                }
                maxShadowOcc = max(maxShadowOcc, occ * atten);
            }

            float NdotL = u_polygon_double_sided_lighting ? abs(dot(N, L)) : max(dot(N, L), 0.0);
            float diffTerm = u_polygon_double_sided_lighting ? (0.14 + 0.86 * NdotL) : NdotL;
            float lightEnergy = max(u_light_intensity[li], 0.0) * atten * (1.0 - occ);
            litAccum += u_light_color[li] * (lightEnergy * diffTerm);

            if (NdotL > 0.001) {
                vec3 H = normalize(L + V);
                float spec = pow(max(dot(faceN, H), 0.0), 28.0) * 0.60;
                specAccum += u_light_color[li] * (lightEnergy * spec);
            }
        }

        litRgb = outColorRgb * litAccum + specAccum;
        specGlowBoost = 1.0 + clamp(max(specAccum.r, max(specAccum.g, specAccum.b)) * 0.85, 0.0, 1.2);
        if (u_shadowlets_enabled && maxShadowOcc > 0.001) {
            litRgb = mix(litRgb, litRgb * (0.25 + 0.75 * u_shadowlets_color) + u_shadowlets_color * 0.06, clamp(maxShadowOcc * 0.65, 0.0, 0.85));
        }
    }

    if (u_vis_enabled && u_vis_far_color_fog) {
        litRgb = mix(litRgb, u_vis_fog_color, clamp(vFogFactor, 0.0, 1.0));
    }

    FragColor = vec4(litRgb * finalAlpha, finalAlpha);
    BrightColor = vec4(litRgb * finalAlpha * specGlowBoost * max(u_layer_glow_weight, 0.0), finalAlpha * clamp(u_layer_glow_weight, 0.0, 1.0));
}
)";

inline const char* blurVertSrc = R"(
#version 430 core
layout (location = 0) in vec2 aPos; layout (location = 1) in vec2 aTexCoords; out vec2 TexCoords;
void main() { TexCoords = aTexCoords; gl_Position = vec4(aPos.x, aPos.y, 0.0, 1.0); }
)";

// [요청 9 해결] 5개 Glow Architecture 분리 (Mode 4: Classic White-Hot Rim, Mode 5: 3D Translucent Silk)
inline const char* blurFragSrc = R"(
#version 430 core
out vec4 FragColor; in vec2 TexCoords;
uniform sampler2D image; 
uniform bool horizontal;
uniform int u_glow_rad;
uniform int u_glow_mode;
uniform float u_white_hot_mix;
uniform vec2 u_blur_tex_size;

void main() {             
    vec2 base_size = (u_blur_tex_size.x > 0.5 && u_blur_tex_size.y > 0.5) ? u_blur_tex_size : vec2(textureSize(image, 0));
    vec2 tex_offset = 1.0 / base_size; 
    vec4 result = texture(image, TexCoords);
    
    if (u_glow_rad <= 0) {
        FragColor = result;
        return;
    }

    float total_weight = 1.0;
    float sigma_wide  = max(float(u_glow_rad) / 2.2, 1.0); 
    float sigma_mid   = max(sigma_wide * 0.42, 0.8);
    float sigma_tight = max(sigma_wide * 0.15, 0.5);
    
    for(int i = 1; i <= 100; ++i) {
        if (i > u_glow_rad) break; 
        float fi = float(i);
        
        float w_wide = exp(-0.5 * (fi * fi) / (sigma_wide * sigma_wide));
        float weight = w_wide;
        
        if (u_glow_mode == 4) {
            float w_mid   = exp(-0.5 * (fi * fi) / (sigma_mid * sigma_mid));
            float w_tight = exp(-0.5 * (fi * fi) / (sigma_tight * sigma_tight));
            weight = w_tight * 0.40 + w_mid * 0.35 + w_wide * 0.25;
        } else if (u_glow_mode == 5) {
            float w_mid   = exp(-0.5 * (fi * fi) / (sigma_mid * sigma_mid));
            weight = w_mid * 0.45 + w_wide * 0.55;
        }
        
        if(horizontal) {
            result += texture(image, TexCoords + vec2(tex_offset.x * fi, 0.0)) * weight;
            result += texture(image, TexCoords - vec2(tex_offset.x * fi, 0.0)) * weight;
        } else {
            result += texture(image, TexCoords + vec2(0.0, tex_offset.y * fi)) * weight;
            result += texture(image, TexCoords - vec2(0.0, tex_offset.y * fi)) * weight;
        }
        total_weight += 2.0 * weight;
    }
    FragColor = result / total_weight;
}
)";

// [요청 9 해결] Mode 4(Classic White-Hot Rim)와 Mode 5(3D Translucent Silk)를 독립 제공하며 급격한 밝기 점프 방지!
inline const char* compositeFragSrc = R"(
#version 430 core
out vec4 FragColor; in vec2 TexCoords;
uniform sampler2D scene; uniform sampler2D bloomBlur; uniform sampler2D bgImage; uniform sampler2D rawBright;
uniform bool u_has_raw_bright;
uniform float u_glow_int; uniform bool u_use_bg; 
uniform float u_gamma; uniform float u_bg_gamma; 
uniform float u_bg_img_alpha; uniform vec4 u_bg_color;
uniform vec2 u_bg_uv_min; uniform vec2 u_bg_uv_max;
uniform int u_glow_mode;
uniform float u_shadow_opacity;
uniform float u_white_hot_mix;
uniform float u_chroma_shift;
uniform int u_bg_fit_mode;
uniform int u_bg_blend_mode;
uniform float u_comp_aspect;
uniform float u_img_aspect;
uniform bool u_is_rendering_alpha;

void main() {             
    vec4 pt = texture(scene, TexCoords);      
    vec4 blur = texture(bloomBlur, TexCoords);
    vec4 rb = u_has_raw_bright ? texture(rawBright, TexCoords) : pt;
    
    vec3 bgRgb = pow(max(u_bg_color.rgb, 0.0), vec3(1.0 / max(u_bg_gamma, 0.1)));
    float bgAlpha = u_bg_color.a;

    if (u_use_bg) { 
        vec2 uvSpan = max(u_bg_uv_max - u_bg_uv_min, vec2(0.0001));
        float croppedAspect = u_img_aspect * (uvSpan.x / uvSpan.y);
        vec2 localUV = TexCoords;
        bool insideImage = true;

        if (u_bg_fit_mode == 1) {
            if (u_comp_aspect > croppedAspect) {
                float scale = u_comp_aspect / croppedAspect;
                localUV.x = (TexCoords.x - 0.5) * scale + 0.5;
            } else {
                float scale = croppedAspect / u_comp_aspect;
                localUV.y = (TexCoords.y - 0.5) * scale + 0.5;
            }
            if (localUV.x < 0.0 || localUV.x > 1.0 || localUV.y < 0.0 || localUV.y > 1.0) {
                insideImage = false;
            }
        } else if (u_bg_fit_mode == 0) {
            if (u_comp_aspect > croppedAspect) {
                float scale = croppedAspect / u_comp_aspect;
                localUV.y = (TexCoords.y - 0.5) * scale + 0.5;
            } else {
                float scale = u_comp_aspect / croppedAspect;
                localUV.x = (TexCoords.x - 0.5) * scale + 0.5;
            }
        }

        if (insideImage) {
            vec2 mappedTexCoords = mix(u_bg_uv_min, u_bg_uv_max, clamp(localUV, 0.0, 1.0));
            vec4 bgTex = texture(bgImage, mappedTexCoords);
            bgTex.rgb = pow(max(bgTex.rgb, 0.0), vec3(1.0 / max(u_bg_gamma, 0.1)));
            float imgA = bgTex.a * u_bg_img_alpha;
            vec3 blendedBg = bgTex.rgb;
            if (u_bg_blend_mode == 1) blendedBg = clamp(bgRgb + bgTex.rgb, 0.0, 1.0);
            else if (u_bg_blend_mode == 2) blendedBg = vec3(1.0) - (vec3(1.0) - bgRgb) * (vec3(1.0) - bgTex.rgb);
            else if (u_bg_blend_mode == 3) blendedBg = bgRgb * bgTex.rgb;
            bgRgb = mix(bgRgb, blendedBg, imgA);
            bgAlpha = bgAlpha + imgA * (1.0 - bgAlpha);
        }
    }

    // Part A-1: 일반 3D 미디어/솔리드(colorBuffers[1] 발광 기여 0)와 발광 파티클 색공간 완전 분리
    // 비발광 픽셀은 Chromatic Shift / White-Hot Rim / Silk 감쇠 없이 원본 RGB를 1:1 색정확도로 패스스루
    float nonEmissiveAlpha = clamp(pt.a - rb.a, 0.0, 1.0);
    if (nonEmissiveAlpha > 0.0005) {
        vec3 nonEmissivePremul = max(pt.rgb - rb.rgb, vec3(0.0));
        vec3 exactMediaRgb = clamp(nonEmissivePremul / max(nonEmissiveAlpha, 0.0001), 0.0, 1.0);
        bgRgb = mix(bgRgb, exactMediaRgb, nonEmissiveAlpha);
        bgAlpha = clamp(bgAlpha + nonEmissiveAlpha * (1.0 - bgAlpha), 0.0, 1.0);
    }
    
    float invGamma = 1.0 / max(u_gamma, 0.1);
    float overlapDensity = max(rb.a, 0.0);
    bool hasMediaBelow = (nonEmissiveAlpha > 0.0005);
    vec4 emSrc = hasMediaBelow ? rb : pt;
    
    vec3 straightPt = overlapDensity > 0.0001 ? clamp(emSrc.rgb / max(hasMediaBelow ? overlapDensity : pt.a, 0.0001), 0.0, 1.0) : vec3(0.0);
    if (overlapDensity > 0.0001) {
        straightPt = pow(straightPt, vec3(invGamma));
    }
    
    vec3 straightBlur = blur.a > 0.0001 ? clamp(blur.rgb / blur.a, 0.0, 1.0) : straightPt;
    if (blur.a > 0.0001) {
        straightBlur = pow(straightBlur, vec3(invGamma));
    }

    float blurOpacity = (u_glow_mode == 4) ? (1.0 - exp(-blur.a * 0.85)) : clamp(blur.a, 0.0, 1.0);
    float glowEnergy = blurOpacity * u_glow_int;

    float shadowFactor = clamp(blurOpacity * u_shadow_opacity, 0.0, 0.96);
    vec3 shadowedBg = bgRgb * bgAlpha * (1.0 - shadowFactor);
    float baseAlpha = bgAlpha + shadowFactor * (1.0 - bgAlpha);

    vec3 finalColor = shadowedBg;
    float finalAlpha = baseAlpha;

    if (overlapDensity <= 0.0001 && glowEnergy <= 0.0001) {
        // 발광 파티클 및 블룸 기여가 전혀 없는 순수 미디어/배경 픽셀: 1:1 무왜곡 패스스루
        finalColor = bgRgb * bgAlpha;
        finalAlpha = bgAlpha;
    }
    else if (u_glow_mode == 1) {
        float coreAlpha = clamp(1.0 - exp(-overlapDensity * 0.9), 0.0, 1.0);
        vec3 baseImage = mix(shadowedBg, straightPt, coreAlpha);
        vec3 glow = straightBlur * glowEnergy;
        finalColor = baseImage + glow;
        float glowVisA = clamp(max(glow.r, max(glow.g, glow.b)), 0.0, 1.0);
        finalAlpha = clamp(baseAlpha + coreAlpha * (1.0 - baseAlpha) + glowVisA * (1.0 - baseAlpha), 0.0, 1.0);
    } 
    else if (u_glow_mode == 2) {
        float coreAlpha = clamp(1.0 - exp(-overlapDensity * 0.9), 0.0, 1.0);
        vec3 baseImage = mix(shadowedBg, straightPt, coreAlpha);
        vec3 glow = clamp(straightBlur * glowEnergy, 0.0, 1.0);
        finalColor = baseImage + glow - (baseImage * glow);
        float glowVisA = clamp(max(glow.r, max(glow.g, glow.b)), 0.0, 1.0);
        finalAlpha = clamp(baseAlpha + coreAlpha * (1.0 - baseAlpha) + glowVisA * (1.0 - baseAlpha), 0.0, 1.0);
    } 
    else if (u_glow_mode == 3) {
        float coreAlpha = clamp(1.0 - exp(-overlapDensity * 0.9), 0.0, 1.0);
        finalColor = mix(shadowedBg, straightPt, coreAlpha);
        finalAlpha = clamp(baseAlpha + coreAlpha * (1.0 - baseAlpha), 0.0, 1.0);
    } 
    else if (u_glow_mode == 4) {
        // [Mode 4: Classic White-Hot Rim] - u_white_hot_mix를 0에서부터 연속적으로 부드럽게 반영
        float coreAlpha = clamp(1.0 - exp(-overlapDensity * 1.05), 0.0, 1.0);
        vec3 deepPrimaryCol = pow(max(straightBlur, 0.0), vec3(max(u_chroma_shift, 1.0)));
        float maxOrig = max(straightBlur.r, max(straightBlur.g, straightBlur.b));
        float maxDeep = max(deepPrimaryCol.r, max(deepPrimaryCol.g, deepPrimaryCol.b));
        if (maxDeep > 0.0001) deepPrimaryCol *= (maxOrig / maxDeep);

        vec3 neonBloom = clamp(deepPrimaryCol * glowEnergy * 0.95 + straightBlur * pow(glowEnergy, 1.35) * 0.45, 0.0, 1.0);
        vec3 canvas = shadowedBg + neonBloom - (shadowedBg * neonBloom);

        float localHotness = (overlapDensity * 0.55 + blur.a * 0.35) * (0.35 + u_glow_int * 0.55) * u_white_hot_mix;
        float hotFactor = clamp(pow(max(0.0, localHotness - 0.65), 1.45) * 0.75, 0.0, 1.0);

        vec3 overexposedPt = mix(straightPt, pow(max(straightPt, 0.001), vec3(0.30)), clamp(hotFactor * 1.4, 0.0, 1.0));
        overexposedPt = mix(overexposedPt, vec3(1.0), clamp((hotFactor - 0.25) * 1.3, 0.0, 1.0) * maxOrig);

        float rimHotHalo = clamp(pow(max(0.0, blur.a * u_glow_int * 0.5 * u_white_hot_mix - 0.75), 1.8) * 0.45, 0.0, 0.85) * maxOrig;
        canvas = clamp(canvas + mix(straightBlur, vec3(1.0), 0.65) * rimHotHalo, 0.0, 1.0);

        finalColor = mix(canvas, overexposedPt, coreAlpha);
        float glowVisA = clamp(max(neonBloom.r, max(neonBloom.g, neonBloom.b)) + rimHotHalo, 0.0, 1.0);
        float afterGlowA = baseAlpha + glowVisA * (1.0 - baseAlpha);
        finalAlpha = clamp(afterGlowA + coreAlpha * (1.0 - afterGlowA), 0.0, 1.0);
    } 
    else {
        // [Mode 5: 3D Translucent Silk Optical]
        float shiftVal = max(u_chroma_shift, 1.0);
        vec3 deepPrimaryCol = pow(max(straightBlur, 0.0), vec3(shiftVal));
        float maxOrig = max(straightBlur.r, max(straightBlur.g, straightBlur.b));
        float maxDeep = max(deepPrimaryCol.r, max(deepPrimaryCol.g, deepPrimaryCol.b));
        if (maxDeep > 0.0001) deepPrimaryCol *= (maxOrig / maxDeep);

        float chromaMix = clamp((shiftVal - 1.0) / 3.0, 0.0, 1.0);
        vec3 spatialEnergyRGB = straightBlur * glowEnergy * 1.25;
        vec3 ePow = pow(max(spatialEnergyRGB, 0.0), vec3(mix(1.0, 2.6, chromaMix)));
        vec3 perChannelShiftedGlow = ePow / (ePow + vec3(0.35));

        vec3 opticalGlow = clamp(deepPrimaryCol * (1.0 - exp(-glowEnergy * 1.5)) * 0.85 + perChannelShiftedGlow * 0.55, 0.0, 1.0);
        vec3 canvas = shadowedBg + opticalGlow - (shadowedBg * opticalGlow);

        float silkAlpha = clamp(1.0 - exp(-overlapDensity * 0.42), 0.0, 1.0);
        float foldWeight = smoothstep(0.25, 2.2, overlapDensity);
        vec3 silkParticleColor = mix(mix(deepPrimaryCol, straightPt, 0.72), straightPt, foldWeight);

        finalColor = mix(canvas, silkParticleColor, silkAlpha);
        float glowVisA = clamp(max(opticalGlow.r, max(opticalGlow.g, opticalGlow.b)), 0.0, 1.0);
        float afterGlowA = baseAlpha + glowVisA * (1.0 - baseAlpha);
        finalAlpha = clamp(afterGlowA + silkAlpha * (1.0 - afterGlowA), 0.0, 1.0);
    }

    vec3 outRgb = clamp(finalColor, 0.0, 1.0);
    if (u_is_rendering_alpha && finalAlpha > 0.001 && bgAlpha < 0.999) {
        outRgb = clamp(finalColor / finalAlpha, 0.0, 1.0);
    }

    FragColor = vec4(outRgb, clamp(finalAlpha, 0.0, 1.0));
}
)";

// ====================================================================================
// --- 8단계-A4: 실제 주 3D 조명 시점 Shadow Map 패스 (512x512 GL_DEPTH_COMPONENT24) ---
// ====================================================================================
inline const char* shadowVertexShaderSrc = R"(
#version 430 core
struct Particle { vec4 pos; vec4 colorMod; vec4 velRot; };
layout(std140, binding = 0) buffer ParticleBuffer { Particle particles[]; };

uniform mat4  u_light_view_proj;
uniform float u_pt_size;
uniform float u_shadowlets_radius;
uniform float u_particle_size_random;
uniform float u_particle_opacity_random;
uniform float u_lmap_color_mix;
uniform bool  u_lmap_size_en;
uniform bool  u_audio_opacity_en;
uniform vec4  u_color;
uniform float u_pos_x; uniform float u_pos_y; uniform float u_zoom;
uniform float u_rot_x; uniform float u_rot_y; uniform float u_rot_z;
uniform vec3  u_layer_pos;
uniform vec3  u_layer_rot;
uniform float u_layer_scale;
uniform mat4  u_layer_world_matrix;
uniform int   u_particle_stride;
uniform int   u_total_particles;

vec3 rotateX(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x, v.y*c-v.z*s, v.y*s+v.z*c); }
vec3 rotateY(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x*c+v.z*s, v.y, -v.x*s+v.z*c); }
vec3 rotateZ(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x*c-v.y*s, v.x*s+v.y*c, v.z); }

float hash11s(uint n) {
    n = (n << 13U) ^ n;
    n = n * (n * n * 15731U + 789221U) + 1376312589U;
    return float(n & 0x7fffffffU) / 2147483647.0;
}

void main() {
    int stride = max(u_particle_stride, 1);
    int pid = min(gl_VertexID * stride, max(u_total_particles - 1, 0));
    vec4 pData = particles[pid].pos;
    vec4 pMapCol = particles[pid].colorMod;
    vec3 p = pData.xyz;
    float mapSizeScale = max(pData.w, 0.0);

    uint upid = uint(pid);
    float rSize = hash11s(upid * 3U + 11U);
    float rOpac = hash11s(upid * 3U + 29U);
    float cMix = clamp(u_lmap_color_mix, 0.0, 1.0);
    float finalAlpha = u_audio_opacity_en ? (u_color.a * pMapCol.a) : mix(u_color.a, u_color.a * pMapCol.a, cMix);
    finalAlpha *= mix(1.0, 0.12 + rOpac * 0.88, clamp(u_particle_opacity_random, 0.0, 1.0));

    if ((u_lmap_size_en && mapSizeScale <= 0.01) || finalAlpha <= 0.02) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        return;
    }

    p = (u_layer_world_matrix * vec4(p, 1.0)).xyz;

    vec4 clipPos = u_light_view_proj * vec4(p, 1.0);
    gl_Position = clipPos;
    float sizeRandFactor = mix(1.0, 0.25 + rSize * 1.5, clamp(u_particle_size_random, 0.0, 1.0));
    float radBoost = clamp(u_shadowlets_radius / 220.0, 0.5, 3.5);
    float sz = (u_pt_size * 1.65) * sizeRandFactor * (u_lmap_size_en ? mapSizeScale : 1.0) * max(u_zoom * max(u_layer_scale, 0.05), 0.05) * radBoost;
    gl_PointSize = clamp(sz * (480.0 / max(clipPos.w, 25.0)), 1.5, 28.0);
}
)";

inline const char* shadowFragmentShaderSrc = R"(
#version 430 core
void main() {
    vec2 c = gl_PointCoord - vec2(0.5);
    if (dot(c, c) > 0.25) discard;
}
)";

// ====================================================================================
// --- 8단계-A3: 속도 벡터 기반 실시간 모션 블러 (Velocity Streaklet Instanced Quad) ---
// ====================================================================================
inline const char* motionBlurVertexShaderSrc = R"(
#version 430 core
layout (location = 0) in vec2 aQuadPos;

struct Particle { vec4 pos; vec4 colorMod; vec4 velRot; };
layout(std140, binding = 0) buffer ParticleBuffer { Particle particles[]; };

uniform float u_ortho_blend;
uniform float u_pt_size; uniform vec4 u_color;
uniform float u_lmap_color_mix;
uniform bool  u_lmap_size_en;
uniform bool  u_audio_opacity_en;
uniform float u_particle_size_random;
uniform float u_particle_opacity_random;
uniform float u_particle_rotation;
uniform float u_particle_rot_random;
uniform vec2  u_screen_size;
uniform float u_pos_x; uniform float u_pos_y; uniform float u_zoom;
uniform float u_rot_x; uniform float u_rot_y; uniform float u_rot_z;
uniform vec3  u_layer_pos;
uniform vec3  u_layer_rot;
uniform float u_layer_scale;
uniform mat4  u_layer_world_matrix;
uniform int   u_particle_stride;
uniform int   u_total_particles;
uniform float u_motion_blur_shutter;
uniform int   u_motion_blur_samples;

// 3D 조명 & Shadow Map
uniform bool  u_lights_active;
uniform vec3  u_ambient_color;
uniform float u_ambient_intensity;
uniform int   u_light_enabled[4];
uniform int   u_light_type[4];
uniform vec3  u_light_pos[4];
uniform vec3  u_light_target[4];
uniform vec3  u_light_color[4];
uniform float u_light_intensity[4];
uniform float u_light_falloff[4];
uniform float u_light_cone[4];
uniform float u_light_feather[4];
uniform bool  u_shadowlets_enabled;
uniform float u_shadowlets_opacity;
uniform float u_shadowlets_radius;
uniform vec3  u_shadowlets_color;
uniform sampler2D u_shadow_map_tex;
uniform mat4  u_light_view_proj[4];
uniform int   u_shadow_light_mask;
uniform bool  u_shadow_map_ready;

uniform mat4  u_view;
uniform mat4  u_proj;
uniform mat4  u_ortho_proj;
uniform float u_cam_tan_half_fov;
uniform float u_cam_dist;
uniform float u_cam_near;
uniform bool  u_cam_dof_enabled;
uniform float u_cam_focus_dist;
uniform float u_cam_aperture;
uniform float u_cam_dof_blur_scale;

uniform bool  u_vis_enabled;
uniform float u_vis_near_vanish;
uniform float u_vis_near_fade;
uniform float u_vis_far_fade;
uniform float u_vis_far_vanish;
uniform bool  u_vis_far_color_fog;
uniform vec3  u_vis_fog_color;

out vec4  vColor;
out float vCoc;
out float vRotRad;
out float vRandSeed;
out vec2  vLocalPx;
out float vRadiusPx;
out float vStreakLenPx;
flat out int vMbSamples;

vec3 rotateX(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x, v.y*c-v.z*s, v.y*s+v.z*c); }
vec3 rotateY(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x*c+v.z*s, v.y, -v.x*s+v.z*c); }
vec3 rotateZ(vec3 v, float a) { float s=sin(a),c=cos(a); return vec3(v.x*c-v.y*s, v.x*s+v.y*c, v.z); }

float hash11m(uint n) {
    n = (n << 13U) ^ n;
    n = n * (n * n * 15731U + 789221U) + 1376312589U;
    return float(n & 0x7fffffffU) / 2147483647.0;
}

float hash31m(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.x + p.y) * p.z);
}

float shadowletNoise3Dm(vec3 p) {
    vec3 i = floor(p); vec3 f = fract(p); vec3 u = f * f * (3.0 - 2.0 * f);
    float n000 = hash31m(i); float n100 = hash31m(i + vec3(1,0,0));
    float n010 = hash31m(i + vec3(0,1,0)); float n110 = hash31m(i + vec3(1,1,0));
    float n001 = hash31m(i + vec3(0,0,1)); float n101 = hash31m(i + vec3(1,0,1));
    float n011 = hash31m(i + vec3(0,1,1)); float n111 = hash31m(i + vec3(1,1,1));
    return mix(mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y),
               mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y), u.z);
}

float sampleShadowMapPCF_M(vec3 worldPos, float shadowRadius, int lightIdx) {
    vec4 lsClip = u_light_view_proj[lightIdx] * vec4(worldPos, 1.0);
    if (lsClip.w <= 0.001) return 0.0;
    vec3 proj = (lsClip.xyz / lsClip.w) * 0.5 + 0.5;
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) return 0.0;
    vec2 atlasDim = max(vec2(textureSize(u_shadow_map_tex, 0)), vec2(2.0));
    vec2 quadOff = vec2(float(lightIdx & 1) * 0.5, float(lightIdx >> 1) * 0.5);
    vec2 halfTexel = 0.5 / atlasDim;
    vec2 uvMin = quadOff + halfTexel;
    vec2 uvMax = quadOff + vec2(0.5) - halfTexel;
    vec2 baseUv = clamp(quadOff + proj.xy * 0.5, uvMin, uvMax);
    vec2 texelSize = (1.0 / atlasDim) * clamp(shadowRadius / 180.0, 0.75, 3.0);
    float bias = 0.0020;
    float occSum = 0.0;
    for (int ox = -1; ox <= 1; ++ox) {
        for (int oy = -1; oy <= 1; ++oy) {
            vec2 suv = clamp(baseUv + vec2(ox, oy) * texelSize, uvMin, uvMax);
            float mapD = textureLod(u_shadow_map_tex, suv, 0.0).r;
            float diff = proj.z - mapD;
            if (diff > bias) occSum += smoothstep(bias, bias + 0.025, diff);
        }
    }
    return clamp((occSum / 9.0) * u_shadowlets_opacity, 0.0, 0.96);
}

vec3 toWorldPoint(vec3 lp) {
    return (u_layer_world_matrix * vec4(lp, 1.0)).xyz;
}

vec3 projectToNdc(vec3 wp, out float outDepth) {
    vec4 vp = u_view * vec4(wp, 1.0);
    outDepth = -vp.z;
    vec4 perspClip = u_proj * vp;
    vec3 perspNdc = perspClip.xyz / max(perspClip.w, 0.0001);
    if (u_ortho_blend <= 0.0001) return perspNdc;
    vec4 orthoClip = u_ortho_proj * vp;
    return mix(perspNdc, orthoClip.xyz, u_ortho_blend);
}

void main() {
    int stride = max(u_particle_stride, 1);
    int pid = min(gl_InstanceID * stride, max(u_total_particles - 1, 0));
    vec4 pData = particles[pid].pos;
    vec4 pMapCol = particles[pid].colorMod;
    vec4 pVelRot = particles[pid].velRot;
    vec3 pLocal = pData.xyz;
    float mapSizeScale = max(pData.w, 0.0);
    float rotMapDeg = pVelRot.w;

    uint upid = uint(pid);
    float rSize = hash11m(upid * 3U + 11U);
    float rOpac = hash11m(upid * 3U + 29U);
    float rRot  = hash11m(upid * 3U + 53U);
    float rSeed = hash11m(upid * 3U + 97U);

    float cMix = clamp(u_lmap_color_mix, 0.0, 1.0);
    vec3 finalRgb = mix(u_color.rgb, pMapCol.rgb, cMix);
    float finalAlpha = u_audio_opacity_en ? (u_color.a * pMapCol.a) : mix(u_color.a, u_color.a * pMapCol.a, cMix);
    finalAlpha *= mix(1.0, 0.12 + rOpac * 0.88, clamp(u_particle_opacity_random, 0.0, 1.0));

    vMbSamples = clamp(u_motion_blur_samples, 2, 8);
    if ((u_lmap_size_en && mapSizeScale <= 0.01) || finalAlpha <= 0.0005) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        vColor = vec4(0.0); vCoc = 0.0; vRotRad = 0.0; vRandSeed = 0.0;
        vLocalPx = vec2(0.0); vRadiusPx = 1.0; vStreakLenPx = 0.0;
        return;
    }

    vec3 worldP = toWorldPoint(pLocal);
    vec3 worldPrevP = toWorldPoint(pLocal - pVelRot.xyz * max(u_motion_blur_shutter, 0.0));
    vec3 layerCenterWorld = toWorldPoint(vec3(0.0));

    if (u_lights_active) {
        vec3 litAccum = u_ambient_color * max(u_ambient_intensity, 0.0);
        float maxShadowOcc = 0.0;
        float shRad = max(u_shadowlets_radius, 20.0);
        float shNoise = u_shadowlets_enabled ? shadowletNoise3Dm(worldP / max(shRad * 0.45, 10.0)) : 0.0;
        for (int li = 0; li < 4; ++li) {
            if (u_light_enabled[li] == 0) continue;
            vec3 toLight = u_light_pos[li] - worldP;
            float dist = length(toLight);
            float safeDist = max(dist, 0.001);
            vec3 lightToP = -toLight / safeDist;
            float falloff = max(u_light_falloff[li], 20.0);
            float nd = clamp(dist / falloff, 0.0, 1.0);
            float smoothFall = (1.0 - nd * nd); smoothFall *= smoothFall;
            float invSq = 1.0 / (1.0 + (dist * dist) / (falloff * falloff * 0.36));
            float atten = mix(invSq, smoothFall, 0.52);
            if (u_light_type[li] == 1) {
                vec3 spotDir = normalize(u_light_target[li] - u_light_pos[li] + vec3(0.0, 0.0, -0.0001));
                float cosAng = dot(spotDir, lightToP);
                float outerRad = radians(clamp(u_light_cone[li], 4.0, 175.0) * 0.5);
                float innerRad = outerRad * clamp(1.0 - u_light_feather[li], 0.02, 0.99);
                atten *= smoothstep(cos(outerRad), cos(innerRad), cosAng);
            }
            float occ = 0.0;
            if (u_shadowlets_enabled && u_shadowlets_opacity > 0.001) {
                if (u_shadow_map_ready && ((u_shadow_light_mask & (1 << li)) != 0)) {
                    occ = sampleShadowMapPCF_M(worldP, shRad, li);
                } else {
                    vec3 relFromCenter = worldP - layerCenterWorld;
                    float projDepth = dot(relFromCenter, lightToP);
                    vec3 perpVec = relFromCenter - lightToP * projDepth;
                    float radialFall = exp(-dot(perpVec, perpVec) / (shRad * shRad * 1.45));
                    float depthBehind = smoothstep(-shRad * 0.65, shRad * 0.85, projDepth);
                    occ = clamp(depthBehind * (0.35 + 0.65 * radialFall) * (0.58 + 0.42 * shNoise) * u_shadowlets_opacity, 0.0, 0.95);
                }
                maxShadowOcc = max(maxShadowOcc, occ * atten);
            }
            litAccum += u_light_color[li] * (max(u_light_intensity[li], 0.0) * atten * (1.0 - occ));
        }
        finalRgb *= litAccum;
        if (u_shadowlets_enabled && maxShadowOcc > 0.001) {
            finalRgb = mix(finalRgb, finalRgb * (0.25 + 0.75 * u_shadowlets_color) + u_shadowlets_color * 0.06, clamp(maxShadowOcc * 0.65, 0.0, 0.85));
        }
    }

    float viewDepth = 0.0, prevDepth = 0.0;
    vec3 ndcCurr = projectToNdc(worldP, viewDepth);
    vec3 ndcPrev = projectToNdc(worldPrevP, prevDepth);

    if (u_ortho_blend < 0.999 && viewDepth <= u_cam_near) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        vColor = vec4(0.0); vCoc = 0.0; vRotRad = 0.0; vRandSeed = 0.0;
        vLocalPx = vec2(0.0); vRadiusPx = 1.0; vStreakLenPx = 0.0;
        return;
    }

    if (u_vis_enabled) {
        float nearFadeSafe = max(u_vis_near_fade, u_vis_near_vanish + 0.001);
        float nearVis = smoothstep(u_vis_near_vanish, nearFadeSafe, viewDepth);
        float farFadeSafe = max(u_vis_far_fade, nearFadeSafe);
        float farVanSafe = max(u_vis_far_vanish, farFadeSafe + 0.001);
        float farT = smoothstep(farFadeSafe, farVanSafe, viewDepth);
        if (u_vis_far_color_fog) finalRgb = mix(finalRgb, u_vis_fog_color, clamp(farT, 0.0, 1.0));
        finalAlpha *= nearVis * (1.0 - farT);
        if (finalAlpha <= 0.001) {
            gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
            vColor = vec4(0.0); vCoc = 0.0; vRotRad = 0.0; vRandSeed = 0.0;
            vLocalPx = vec2(0.0); vRadiusPx = 1.0; vStreakLenPx = 0.0;
            return;
        }
    }

    float safeDepth = max(viewDepth, u_cam_near);
    float tanHf = max(u_cam_tan_half_fov, 0.05);
    float perspFactor = 617.143 / max(safeDepth * tanHf, 1.0);
    float orthoFactor = 617.143 / max(max(u_cam_dist, 10.0) * tanHf, 1.0);
    float resScale = u_screen_size.y / 1080.0;
    float sizeRandFactor = mix(1.0, 0.25 + rSize * 1.5, clamp(u_particle_size_random, 0.0, 1.0));
    float scaledDiameter = (u_pt_size * 1.35) * sizeRandFactor * (u_lmap_size_en ? mapSizeScale : 1.0);
    float minPtPx = (u_lmap_size_en || u_particle_size_random > 0.001) ? 0.5 : 1.5;
    float basePtSize = max(scaledDiameter * max(u_zoom * max(u_layer_scale, 0.05), 0.05) * mix(perspFactor, orthoFactor, u_ortho_blend) * resScale, minPtPx);

    float cocNorm = 0.0;
    float dofAlphaScale = 1.0;
    float ptDiameterPx = min(basePtSize, 160.0 * resScale);
    if (u_cam_dof_enabled && u_cam_aperture > 0.001) {
        float focusSafe = max(u_cam_focus_dist, 1.0);
        float relDefocus = abs(safeDepth - focusSafe) / max(safeDepth, 25.0);
        float cocPx = relDefocus * (u_cam_aperture * 1.25) * u_cam_dof_blur_scale * resScale;
        float maxPtPx = 96.0 * resScale;
        float expandedPt = min(basePtSize + cocPx, maxPtPx);
        float actualCoc = max(0.0, expandedPt - basePtSize);
        float areaRatio = (basePtSize * basePtSize) / max(expandedPt * expandedPt, 0.0001);
        dofAlphaScale = clamp(pow(areaRatio, 0.72), 0.035, 1.0);
        cocNorm = clamp(actualCoc / max(18.0 * resScale, 1.0), 0.0, 1.0);
        ptDiameterPx = expandedPt;
    }

    float radiusPx = max(ptDiameterPx * 0.5, 0.75);
    vec2 screenHalf = max(u_screen_size * 0.5, vec2(1.0));
    vec2 velPx = (prevDepth > u_cam_near) ? ((ndcCurr.xy - ndcPrev.xy) * screenHalf) : vec2(0.0);
    float rawStreakLen = length(velPx);
    float streakLenPx = min(rawStreakLen, 220.0 * resScale);
    vec2 dirPx = (rawStreakLen > 0.05) ? (velPx / rawStreakLen) : vec2(1.0, 0.0);
    vec2 perpPx = vec2(-dirPx.y, dirPx.x);

    // 스트릭 중심은 현재 위치와 이전 위치의 중간으로 배치해 잔상이 이동 궤적을 자연스럽게 따름
    vec2 centerNdc = ndcCurr.xy - (dirPx * (streakLenPx * 0.5)) / screenHalf;
    float halfLenPx = radiusPx + streakLenPx * 0.5;
    vec2 localPx = vec2(aQuadPos.x * (halfLenPx * 2.0), aQuadPos.y * (radiusPx * 2.0));
    vec2 offsetNdc = (dirPx * localPx.x + perpPx * localPx.y) / screenHalf;

    gl_Position = vec4(centerNdc + offsetNdc, ndcCurr.z, 1.0);

    // 에너지 보존 알파: 길게 늘어날수록 부드럽게 투명해져 잔상이 자연스럽게 번짐
    float energyPreserve = radiusPx / max(radiusPx + streakLenPx * 0.42, 0.75);
    vColor = vec4(finalRgb, finalAlpha * dofAlphaScale * clamp(energyPreserve, 0.08, 1.0));
    vCoc = cocNorm;
    vRotRad = radians(u_particle_rotation + rotMapDeg) + (rRot * 2.0 - 1.0) * 3.14159265 * clamp(u_particle_rot_random, 0.0, 1.0);
    vRandSeed = rSeed;
    vLocalPx = localPx;
    vRadiusPx = radiusPx;
    vStreakLenPx = streakLenPx;
}
)";

inline const char* motionBlurFragmentShaderSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

uniform float u_core_ratio;
uniform int   u_particle_type;
uniform float u_particle_feather;
uniform sampler2D u_sprite_tex;
uniform bool  u_has_sprite_tex;
uniform float u_layer_glow_weight;
uniform int   u_sprite_grid_cols;
uniform int   u_sprite_grid_rows;
uniform float u_sprite_anim_fps;
uniform int   u_sprite_time_mode;
uniform float u_sprite_time_sec;

in vec4  vColor;
in float vCoc;
in float vRotRad;
in float vRandSeed;
in vec2  vLocalPx;
in float vRadiusPx;
in float vStreakLenPx;
flat in int vMbSamples;

vec2 mapSpriteSheetUvM(vec2 localUv, float randSeed) {
    int cols = max(u_sprite_grid_cols, 1);
    int rows = max(u_sprite_grid_rows, 1);
    int totalFrames = cols * rows;
    if (totalFrames <= 1) return localUv;
    float fps = max(u_sprite_anim_fps, 0.01);
    float frameF = 0.0;
    if (u_sprite_time_mode == 1) {
        frameF = clamp(floor(max(u_sprite_time_sec, 0.0) * fps), 0.0, float(totalFrames - 1));
    } else if (u_sprite_time_mode == 2) {
        frameF = floor(clamp(randSeed, 0.0, 0.9999) * float(totalFrames));
    } else if (u_sprite_time_mode == 3) {
        float startF = floor(clamp(randSeed, 0.0, 0.9999) * float(totalFrames));
        frameF = mod(startF + floor(max(u_sprite_time_sec, 0.0) * fps), float(totalFrames));
    } else {
        frameF = mod(floor(max(u_sprite_time_sec, 0.0) * fps), float(totalFrames));
    }
    int fi = clamp(int(frameF), 0, totalFrames - 1);
    int col = fi % cols;
    int row = fi / cols;
    vec2 cellSize = vec2(1.0 / float(cols), 1.0 / float(rows));
    return (vec2(float(col), float(row)) + clamp(localUv, 0.0, 1.0)) * cellSize;
}

float vhash21m(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
float vnoise2Dm(vec2 p) {
    vec2 i = floor(p); vec2 f = fract(p); vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(vhash21m(i), vhash21m(i + vec2(1,0)), u.x),
               mix(vhash21m(i + vec2(0,1)), vhash21m(i + vec2(1,1)), u.x), u.y);
}

void evalParticleTap(vec2 centered, int effType, float feather, float bokehSoft, out vec3 outRgb, out float outAlpha, out float outBoost) {
    float ca = cos(vRotRad);
    float sa = sin(vRotRad);
    vec2 rcoord = vec2(centered.x * ca - centered.y * sa, centered.x * sa + centered.y * ca);
    outRgb = vColor.rgb;
    outAlpha = 0.0;
    outBoost = 1.0;

    if (effType == 1) {
        float dist = length(rcoord) * 2.0;
        if (dist > 1.0) return;
        float halo = exp(-dist * dist * mix(6.8, 2.4, feather));
        float hotCore = exp(-dist * dist * mix(26.0, 10.0, bokehSoft)) * mix(0.45, 1.05, u_core_ratio);
        float edgeFade = 1.0 - smoothstep(0.70, 1.0, dist);
        outAlpha = clamp((halo + hotCore * 0.68) * edgeFade, 0.0, 1.0);
        outBoost = 1.0 + hotCore * 0.85;
    } else if (effType == 2) {
        float dist = length(rcoord) * 2.0;
        if (dist > 1.0) return;
        vec2 a = abs(rcoord) * 2.0;
        float raySharp = mix(15.0, 4.5, feather);
        float rayMain = exp(-a.x * raySharp) * exp(-a.y * 2.3) + exp(-a.y * raySharp) * exp(-a.x * 2.3);
        vec2 diag = abs(vec2(rcoord.x + rcoord.y, rcoord.x - rcoord.y)) * 1.41421356;
        float rayDiag = (exp(-diag.x * (raySharp * 1.15)) * exp(-diag.y * 3.6) + exp(-diag.y * (raySharp * 1.15)) * exp(-diag.x * 3.6)) * 0.42;
        float centerCore = exp(-dist * dist * mix(16.0, 6.0, feather));
        outAlpha = clamp((rayMain * 0.75 + rayDiag + centerCore * 0.85) * (1.0 - smoothstep(0.75, 1.0, dist)), 0.0, 1.0);
        outBoost = 1.0 + centerCore * 0.55;
    } else if (effType == 3) {
        float dist = length(rcoord) * 2.0;
        if (dist > 1.0) return;
        vec2 nuv = rcoord * 4.4 + vec2(vRandSeed * 23.1, vRandSeed * 11.7);
        float n = 0.62 * vnoise2Dm(nuv) + 0.38 * vnoise2Dm(nuv * 2.13 + vec2(13.7, 29.1));
        float radial = 1.0 - smoothstep(mix(0.18, 0.0, feather), 1.0, dist);
        outAlpha = pow(clamp(smoothstep(0.16, 0.88, radial * (0.55 + 0.80 * n)), 0.0, 1.0), mix(0.95, 1.65, feather));
    } else if (effType == 4) {
        vec2 p = rcoord * 2.0;
        float ang = atan(p.y, p.x);
        float seg = 6.28318530718 / 6.0;
        float polyDist = length(p) * cos(mod(ang + seg * 0.5, seg) - seg * 0.5) / cos(seg * 0.5);
        if (polyDist > 1.0) return;
        float edgeW = clamp(mix(0.05, 0.62, feather), 0.04, 0.88);
        outAlpha = clamp(1.0 - smoothstep(1.0 - edgeW, 1.0, polyDist), 0.0, 1.0);
    } else if (effType == 5) {
        vec2 suv = rcoord + vec2(0.5);
        if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) return;
        vec2 sheetUv = mapSpriteSheetUvM(suv, vRandSeed);
        vec4 tex = texture(u_sprite_tex, sheetUv);
        outRgb = vColor.rgb * tex.rgb;
        outAlpha = tex.a;
    } else {
        float dist = length(rcoord) * 2.0;
        if (dist > 1.0) return;
        float featherCore = clamp(1.0 - feather, 0.0, 0.90);
        float base_core_r = clamp(mix(featherCore, u_core_ratio * 0.55, 0.50), 0.0, 0.85);
        float core_r = mix(base_core_r, 0.16, bokehSoft * 0.78);
        float t = clamp((dist - core_r) / max(1.0 - core_r, 0.001), 0.0, 1.0);
        float sphere_alpha = 0.5 * (1.0 + cos(t * 3.14159265));
        float shape_exp = mix(mix(0.65, 2.25, feather) * mix(1.22, 0.76, u_core_ratio), 1.32, bokehSoft);
        outAlpha = pow(max(sphere_alpha, 0.0), shape_exp) * (1.0 - smoothstep(0.62, 1.0, dist) * (0.28 * bokehSoft));
    }
}

void main() {
    float bokehSoft = clamp(vCoc, 0.0, 1.0);
    float feather = clamp(mix(u_particle_feather, max(u_particle_feather, 0.82), bokehSoft * 0.72), 0.02, 1.0);
    int effType = u_particle_type;
    if (effType == 5 && !u_has_sprite_tex) effType = 0;

    float invDiam = 1.0 / max(vRadiusPx * 2.0, 1.0);
    int taps = (vStreakLenPx < 0.65) ? 1 : clamp(vMbSamples, 2, 8);
    vec3 accumRgb = vec3(0.0);
    float accumAlpha = 0.0;
    float accumBoost = 0.0;

    for (int i = 0; i < 8; ++i) {
        if (i >= taps) break;
        float u = (taps > 1) ? (float(i) / float(taps - 1) - 0.5) : 0.0;
        vec2 tapPx = vLocalPx - vec2(u * vStreakLenPx, 0.0);
        vec2 centered = tapPx * invDiam;
        if (abs(centered.x) > 0.55 || abs(centered.y) > 0.55) continue;
        vec3 tRgb; float tA; float tB;
        evalParticleTap(centered, effType, feather, bokehSoft, tRgb, tA, tB);
        accumRgb += tRgb * tA;
        accumAlpha += tA;
        accumBoost += tB * tA;
    }

    float shapeAlpha = accumAlpha / float(taps);
    if (shapeAlpha <= 0.0005) discard;
    vec3 outColorRgb = (accumAlpha > 0.0001) ? (accumRgb / accumAlpha) : vColor.rgb;
    float brightBoost = (accumAlpha > 0.0001) ? (accumBoost / accumAlpha) : 1.0;

    float final_alpha = shapeAlpha * vColor.a;
    if (final_alpha <= 0.0005) discard;

    FragColor = vec4(outColorRgb * final_alpha, final_alpha);
    BrightColor = vec4(outColorRgb * final_alpha * brightBoost * max(u_layer_glow_weight, 0.0), final_alpha * clamp(u_layer_glow_weight, 0.0, 1.0));
}
)";

// ====================================================================================
// --- 9단계: 3D Solid / Gradient 평면 레이어 & Adjustment 보정 레이어 셰이더 ---
// ====================================================================================
inline const char* solidVertexShaderSrc = R"(
#version 430 core
layout (location = 0) in vec2 aQuadPos;

uniform mat4  u_layer_world_matrix;
uniform mat4  u_view;
uniform mat4  u_proj;
uniform mat4  u_ortho_proj;
uniform float u_ortho_blend;
uniform vec2  u_solid_size;

out vec2  vUv;
out vec3  vWorldPos;
out vec3  vWorldNormal;
out float vViewDepth;

void main() {
    vUv = aQuadPos + vec2(0.5);
    vec3 localP = vec3(aQuadPos.x * u_solid_size.x, aQuadPos.y * u_solid_size.y, 0.0);
    vec3 worldP = (u_layer_world_matrix * vec4(localP, 1.0)).xyz;
    vec3 mRx = normalize(u_layer_world_matrix[0].xyz + vec3(1e-6, 0.0, 0.0));
    vec3 mRy = normalize(u_layer_world_matrix[1].xyz + vec3(0.0, 1e-6, 0.0));
    vec3 mRz = normalize(u_layer_world_matrix[2].xyz + vec3(0.0, 0.0, 1e-6));
    vWorldNormal = normalize(mat3(mRx, mRy, mRz) * vec3(0.0, 0.0, 1.0));
    vWorldPos = worldP;

    vec4 vp = u_view * vec4(worldP, 1.0);
    vViewDepth = -vp.z;
    vec4 perspClip = u_proj * vp;
    if (u_ortho_blend <= 0.0001) {
        gl_Position = perspClip;
    } else {
        vec4 orthoClip = u_ortho_proj * vp;
        vec3 perspNdc = perspClip.xyz / max(perspClip.w, 0.0001);
        gl_Position = vec4(mix(perspNdc, orthoClip.xyz, u_ortho_blend), 1.0);
    }
}
)";

inline const char* solidFragmentShaderSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec2  vUv;
in vec3  vWorldPos;
in vec3  vWorldNormal;
in float vViewDepth;

uniform vec4  u_solid_color;
uniform vec4  u_solid_color2;
uniform bool  u_solid_grad_en;
uniform bool  u_use_plane_tex;
uniform bool  u_plane_tex_straight_alpha;
uniform vec2  u_plane_uv_min;
uniform vec2  u_plane_uv_max;
uniform sampler2D u_plane_tex;
uniform sampler2D u_plane_bright_tex;
uniform float u_layer_opacity;
uniform float u_layer_glow_weight;

uniform bool  u_vis_enabled;
uniform float u_vis_near_vanish;
uniform float u_vis_near_fade;
uniform float u_vis_far_fade;
uniform float u_vis_far_vanish;
uniform bool  u_vis_far_color_fog;
uniform vec3  u_vis_fog_color;

uniform bool  u_lights_active;
uniform vec3  u_ambient_color;
uniform float u_ambient_intensity;
uniform int   u_light_enabled[4];
uniform int   u_light_type[4];
uniform vec3  u_light_pos[4];
uniform vec3  u_light_target[4];
uniform vec3  u_light_color[4];
uniform float u_light_intensity[4];
uniform float u_light_falloff[4];
uniform float u_light_cone[4];
uniform float u_light_feather[4];

void main() {
    vec3 rgb;
    float alpha;
    vec3 brightRgb;
    float brightAlpha;
    if (u_use_plane_tex) {
        vec2 sampledUv = mix(u_plane_uv_min, u_plane_uv_max, clamp(vUv, 0.0, 1.0));
        vec4 sc = texture(u_plane_tex, sampledUv);
        if (u_plane_tex_straight_alpha) {
            alpha = clamp(sc.a * u_layer_opacity, 0.0, 1.0);
            if (alpha <= 0.0005) discard;
            rgb = sc.rgb;
            brightRgb = rgb;
            brightAlpha = alpha;
        } else {
            vec4 br = texture(u_plane_bright_tex, sampledUv);
            alpha = clamp(sc.a * u_layer_opacity, 0.0, 1.0);
            if (alpha <= 0.0005) discard;
            rgb = (sc.a > 0.0001) ? (sc.rgb / sc.a) : vec3(0.0);
            brightAlpha = clamp(br.a * u_layer_opacity, 0.0, 1.0);
            brightRgb = (br.a > 0.0001) ? (br.rgb / br.a) : rgb;
        }
    } else {
        vec4 baseCol = u_solid_grad_en ? mix(u_solid_color2, u_solid_color, clamp(vUv.y, 0.0, 1.0)) : u_solid_color;
        rgb = baseCol.rgb;
        alpha = clamp(baseCol.a * u_layer_opacity, 0.0, 1.0);
        if (alpha <= 0.0005) discard;
        brightRgb = rgb;
        brightAlpha = alpha;
    }

    if (u_lights_active) {
        vec3 N = normalize(vWorldNormal);
        vec3 litAccum = u_ambient_color * max(u_ambient_intensity, 0.0);
        for (int li = 0; li < 4; ++li) {
            if (u_light_enabled[li] == 0) continue;
            vec3 toLight = u_light_pos[li] - vWorldPos;
            float dist = length(toLight);
            float safeDist = max(dist, 0.001);
            vec3 L = toLight / safeDist;
            float falloff = max(u_light_falloff[li], 20.0);
            float nd = clamp(dist / falloff, 0.0, 1.0);
            float smoothFall = (1.0 - nd * nd); smoothFall *= smoothFall;
            float invSq = 1.0 / (1.0 + (dist * dist) / (falloff * falloff * 0.36));
            float atten = mix(invSq, smoothFall, 0.52);
            if (u_light_type[li] == 1) {
                vec3 spotDir = normalize(u_light_target[li] - u_light_pos[li] + vec3(0.0, 0.0, -0.0001));
                float cosAng = dot(spotDir, -L);
                float outerRad = radians(clamp(u_light_cone[li], 4.0, 175.0) * 0.5);
                float innerRad = outerRad * clamp(1.0 - u_light_feather[li], 0.02, 0.99);
                atten *= smoothstep(cos(outerRad), cos(innerRad), cosAng);
            }
            float ndl = 0.16 + 0.84 * abs(dot(N, L));
            litAccum += u_light_color[li] * (max(u_light_intensity[li], 0.0) * atten * ndl);
        }
        rgb *= litAccum;
        brightRgb *= litAccum;
    }

    if (u_vis_enabled) {
        float nearFadeSafe = max(u_vis_near_fade, u_vis_near_vanish + 0.001);
        float nearVis = smoothstep(u_vis_near_vanish, nearFadeSafe, vViewDepth);
        float farFadeSafe = max(u_vis_far_fade, nearFadeSafe);
        float farVanSafe = max(u_vis_far_vanish, farFadeSafe + 0.001);
        float farT = smoothstep(farFadeSafe, farVanSafe, vViewDepth);
        if (u_vis_far_color_fog) {
            rgb = mix(rgb, u_vis_fog_color, clamp(farT, 0.0, 1.0));
            brightRgb = mix(brightRgb, u_vis_fog_color, clamp(farT, 0.0, 1.0));
        }
        float visM = nearVis * (1.0 - farT);
        alpha *= visM;
        brightAlpha *= visM;
        if (alpha <= 0.0005) discard;
    }

    FragColor = vec4(rgb * alpha, alpha);
    BrightColor = vec4(brightRgb * brightAlpha * max(u_layer_glow_weight, 0.0), brightAlpha * clamp(u_layer_glow_weight, 0.0, 1.0));
}
)";

inline const char* adjustmentFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec2 TexCoords;

uniform sampler2D u_src_scene;
uniform sampler2D u_src_bright;
uniform float u_adj_brightness;
uniform float u_adj_contrast;
uniform float u_adj_hue_shift;
uniform float u_adj_saturation;
uniform float u_adj_exposure;
uniform float u_adj_glow_boost;
uniform float u_adj_opacity;

vec3 rgb2hsvAdj(vec3 c) {
    vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 p = mix(vec4(c.bg, K.wz), vec4(c.gb, K.xy), step(c.b, c.g));
    vec4 q = mix(vec4(p.xyw, c.r), vec4(c.r, p.yzx), step(p.x, c.r));
    float d = q.x - min(q.w, q.y);
    float e = 1.0e-10;
    return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + e)), d / (q.x + e), q.x);
}

vec3 hsv2rgbAdj(vec3 c) {
    vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

vec3 applyGrade(vec3 c) {
    c *= exp2(u_adj_exposure);
    c += vec3(u_adj_brightness);
    c = (c - vec3(0.5)) * max(u_adj_contrast, 0.0) + vec3(0.5);
    c = max(c, vec3(0.0));
    if (abs(u_adj_hue_shift) > 0.01) {
        float peak = max(max(c.r, c.g), max(c.b, 1.0));
        vec3 hsv = rgb2hsvAdj(c / peak);
        hsv.x = fract(hsv.x + (u_adj_hue_shift / 360.0));
        c = hsv2rgbAdj(hsv) * peak;
    }
    float luma = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = max(mix(vec3(luma), c, max(u_adj_saturation, 0.0)), vec3(0.0));
    return c;
}

void main() {
    vec4 sc = texture(u_src_scene, TexCoords);
    vec4 br = texture(u_src_bright, TexCoords);
    float op = clamp(u_adj_opacity, 0.0, 1.0);

    if (sc.a > 0.0001) {
        vec3 straightSc = sc.rgb / sc.a;
        vec3 gradedSc = mix(straightSc, applyGrade(straightSc), op);
        FragColor = vec4(gradedSc * sc.a, sc.a);
    } else {
        FragColor = sc;
    }

    if (br.a > 0.0001) {
        vec3 straightBr = br.rgb / br.a;
        vec3 gradedBr = mix(straightBr, applyGrade(straightBr), op);
        float glowMul = max(0.0, 1.0 + u_adj_glow_boost * op);
        BrightColor = vec4(gradedBr * br.a * glowMul, br.a);
    } else {
        BrightColor = br;
    }
}
)";

// ====================================================================================
// --- 10단계: Layer Mask (도형 SDF + 베지어/폴리곤 SDF) & Track Matte (Alpha/Luma) 합성 셰이더 ---
// ====================================================================================
inline const char* maskMatteCompositeFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec2 TexCoords;

uniform sampler2D u_layer_scene;
uniform sampler2D u_layer_bright;
uniform sampler2D u_matte_tex;
uniform vec2  u_resolution;

uniform bool  u_mask_enabled;
uniform int   u_mask_shape;       // 0: Rect, 1: Ellipse, 2: Polygon / Bezier
uniform int   u_mask_mode;        // 0: Add, 1: Subtract
uniform float u_mask_feather;     // px
uniform float u_mask_expansion;   // px
uniform float u_mask_opacity;     // 0.0 ~ 1.0
uniform vec2  u_mask_pos;         // -1.0 ~ 1.0
uniform vec2  u_mask_scale;       // 0.05 ~ 2.5
uniform float u_mask_rot;         // radians
uniform int   u_mask_pt_count;
uniform vec2  u_mask_pts[32];

uniform int   u_matte_mode;       // 0: None, 1: Alpha, 2: Alpha Inv, 3: Luma, 4: Luma Inv

float evalMaskCoverage() {
    vec2 res = max(u_resolution, vec2(1.0));
    vec2 pxPos = TexCoords * res;
    vec2 centerPx = (vec2(0.5) + u_mask_pos * 0.5) * res;
    float ca = cos(-u_mask_rot);
    float sa = sin(-u_mask_rot);

    float sdfPx = -1000.0;
    if (u_mask_shape == 0) {
        // Rectangle SDF (px)
        vec2 rel = pxPos - centerPx;
        vec2 p = vec2(rel.x * ca - rel.y * sa, rel.x * sa + rel.y * ca);
        vec2 halfExt = max(vec2(1.0), 0.5 * max(u_mask_scale, vec2(0.01)) * res);
        vec2 d = abs(p) - halfExt;
        sdfPx = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
    } else if (u_mask_shape == 1) {
        // Ellipse SDF (px, 등방성 Feather 보장)
        vec2 rel = pxPos - centerPx;
        vec2 p = vec2(rel.x * ca - rel.y * sa, rel.x * sa + rel.y * ca);
        vec2 rad = max(vec2(1.0), 0.5 * max(u_mask_scale, vec2(0.01)) * res);
        vec2 q = p / rad;
        float k0 = length(q);
        float k1 = length(q / rad);
        sdfPx = (k0 > 1e-5) ? (k0 * (k0 - 1.0) / max(k1, 1e-6)) : -min(rad.x, rad.y);
    } else {
        // Polygon / Bezier Path SDF (px, exact edge distance + even-odd winding)
        int n = clamp(u_mask_pt_count, 3, 32);
        vec2 pivotPx = vec2(0.5) * res;
        vec2 rel = pxPos - (pivotPx + u_mask_pos * 0.5 * res);
        vec2 p = vec2(rel.x * ca - rel.y * sa, rel.x * sa + rel.y * ca) + pivotPx;

        float minD2 = 1e20;
        bool inside = false;
        vec2 prev = u_mask_pts[n - 1] * res;
        for (int i = 0; i < 32; ++i) {
            if (i >= n) break;
            vec2 curr = u_mask_pts[i] * res;
            vec2 e = curr - prev;
            vec2 w = p - prev;
            float eLen2 = max(dot(e, e), 1e-6);
            float t = clamp(dot(w, e) / eLen2, 0.0, 1.0);
            vec2 diff = w - e * t;
            minD2 = min(minD2, dot(diff, diff));
            bool cond = ((curr.y > p.y) != (prev.y > p.y))
                     && (p.x < (prev.x - curr.x) * (p.y - curr.y) / (prev.y - curr.y + 1e-7) + curr.x);
            if (cond) inside = !inside;
            prev = curr;
        }
        float d = sqrt(max(minD2, 0.0));
        sdfPx = inside ? -d : d;
    }

    sdfPx -= u_mask_expansion;
    float halfFeather = max(0.5, u_mask_feather * 0.5);
    float cov = 1.0 - smoothstep(-halfFeather, halfFeather, sdfPx);
    if (u_mask_mode == 1) cov = 1.0 - cov;
    return mix(1.0, cov, clamp(u_mask_opacity, 0.0, 1.0));
}

void main() {
    vec4 sc = texture(u_layer_scene, TexCoords);
    vec4 br = texture(u_layer_bright, TexCoords);
    if (sc.a <= 0.0002 && br.a <= 0.0002) discard;

    float factor = 1.0;
    if (u_mask_enabled) {
        factor *= evalMaskCoverage();
    }
    if (u_matte_mode > 0) {
        vec4 mt = texture(u_matte_tex, TexCoords);
        float tm = 1.0;
        if (u_matte_mode == 1) tm = clamp(mt.a, 0.0, 1.0);
        else if (u_matte_mode == 2) tm = 1.0 - clamp(mt.a, 0.0, 1.0);
        else if (u_matte_mode == 3) tm = clamp(dot(mt.rgb, vec3(0.2126, 0.7152, 0.0722)), 0.0, 1.0);
        else if (u_matte_mode == 4) tm = 1.0 - clamp(dot(mt.rgb, vec3(0.2126, 0.7152, 0.0722)), 0.0, 1.0);
        factor *= tm;
    }

    if (factor <= 0.0002) discard;
    FragColor = sc * factor;
    BrightColor = br * factor;
}
)";

// ====================================================================================
// --- 11단계: 레이어별 모듈형 이펙트 파이프라인 (4대 카테고리 / 8종 GLSL 패스) ---
// ====================================================================================
inline const char* fxColorCorrectionFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
in vec2 TexCoords;

uniform sampler2D u_src_scene;
uniform sampler2D u_src_bright;
uniform float u_cc_exposure;
uniform float u_cc_brightness;
uniform float u_cc_contrast;
uniform float u_cc_saturation;
uniform float u_cc_hue;
uniform float u_cc_temp;
uniform float u_cc_tint;
uniform float u_cc_black;
uniform float u_cc_white;
uniform float u_cc_gamma;

vec3 hueShiftRGB(vec3 col, float deg) {
    float rad = radians(deg);
    float c = cos(rad);
    float s = sin(rad);
    vec3 k = vec3(0.57735027);
    return col * c + cross(k, col) * s + k * dot(k, col) * (1.0 - c);
}

vec4 applyColorCorrectionPremul(vec4 src) {
    float a = src.a;
    if (a <= 0.00005) return vec4(0.0);
    vec3 rgb = src.rgb / a;

    // Exposure (EV stops)
    rgb *= exp2(u_cc_exposure);

    // Temperature & Tint
    rgb.r *= max(1.0 + u_cc_temp * 0.35 + u_cc_tint * 0.12, 0.05);
    rgb.g *= max(1.0 - u_cc_tint * 0.25, 0.05);
    rgb.b *= max(1.0 - u_cc_temp * 0.35 + u_cc_tint * 0.12, 0.05);

    // Brightness & Contrast
    rgb += vec3(u_cc_brightness);
    rgb = (rgb - vec3(0.5)) * max(u_cc_contrast, 0.0) + vec3(0.5);

    // Levels (Black Point / White Point / Gamma)
    float span = max(u_cc_white - u_cc_black, 0.002);
    rgb = max((rgb - vec3(u_cc_black)) / span, vec3(0.0));
    float invGamma = 1.0 / max(u_cc_gamma, 0.05);
    rgb = pow(max(rgb, vec3(0.0)), vec3(invGamma));

    // Hue Shift & Saturation
    if (abs(u_cc_hue) > 0.001) {
        rgb = max(hueShiftRGB(rgb, u_cc_hue), vec3(0.0));
    }
    float lum = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
    rgb = max(mix(vec3(lum), rgb, max(u_cc_saturation, 0.0)), vec3(0.0));

    return vec4(rgb * a, a);
}

void main() {
    FragColor = applyColorCorrectionPremul(texture(u_src_scene, TexCoords));
    BrightColor = applyColorCorrectionPremul(texture(u_src_bright, TexCoords));
}
)";

inline const char* fxGaussianBlurFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
in vec2 TexCoords;

uniform sampler2D u_src_scene;
uniform sampler2D u_src_bright;
uniform vec2  u_resolution;
uniform bool  u_horizontal;
uniform float u_radius;
uniform bool  u_edge_repeat;
uniform bool  u_single_tex_mode;
uniform int   u_optical_mode; // 0: 일반 가우시안 / Mode 1~3, 4: White-Hot Rim 3단 멀티스케일, 5: Translucent Silk 3단 멀티스케일

vec2 mapSampleUV(vec2 uv) {
    return u_edge_repeat ? fract(uv) : clamp(uv, vec2(0.0), vec2(1.0));
}

void main() {
    vec4 scCenter = texture(u_src_scene, TexCoords);
    vec4 brCenter = u_single_tex_mode ? vec4(0.0) : texture(u_src_bright, TexCoords);

    if (u_radius <= 0.05) {
        FragColor = scCenter;
        BrightColor = brCenter;
        return;
    }

    vec2 res = max(u_resolution, vec2(1.0));
    vec2 dir = u_horizontal ? vec2(1.0 / res.x, 0.0) : vec2(0.0, 1.0 / res.y);

    vec4 scSum = scCenter;
    vec4 brSum = brCenter;
    float wSum = 1.0;

    if (u_optical_mode == 4) {
        // Mode 4 (White-Hot Rim): 최대 2.45 * u_radius 초광역 3단 멀티스케일 광학 확산 (Tight 0.24 / Mid 0.68 / Wide 1.55)
        float maxDistPx = u_radius * 2.45;
        int taps = clamp(int(ceil(maxDistPx)), 1, 52);
        float stepPx = max(1.0, maxDistPx / float(taps));
        float sigmaTight = max(u_radius * 0.24, 0.75);
        float sigmaMid   = max(u_radius * 0.68, 1.80);
        float sigmaWide  = max(u_radius * 1.55, 3.80);
        float invTight = 0.5 / (sigmaTight * sigmaTight);
        float invMid   = 0.5 / (sigmaMid * sigmaMid);
        float invWide  = 0.5 / (sigmaWide * sigmaWide);

        for (int i = 1; i <= 52; ++i) {
            if (i > taps) break;
            float distPx = float(i) * stepPx;
            float d2 = distPx * distPx;
            float w = exp(-d2 * invTight) * 0.36
                    + exp(-d2 * invMid)   * 0.34
                    + exp(-d2 * invWide)  * 0.30;
            vec2 off = dir * distPx;
            vec2 uvP = mapSampleUV(TexCoords + off);
            vec2 uvN = mapSampleUV(TexCoords - off);
            scSum += (texture(u_src_scene, uvP) + texture(u_src_scene, uvN)) * w;
            if (!u_single_tex_mode) {
                brSum += (texture(u_src_bright, uvP) + texture(u_src_bright, uvN)) * w;
            }
            wSum += 2.0 * w;
        }
    } else if (u_optical_mode == 5) {
        // Mode 5 (Translucent Silk): 3단 멀티스케일 광학 블러 커널 (최대 1.55 * u_radius 확산)
        float maxDistPx = u_radius * 1.55;
        int taps = clamp(int(ceil(maxDistPx)), 1, 44);
        float stepPx = max(1.0, maxDistPx / float(taps));
        float sigmaTight = max(u_radius * 0.22, 0.75);
        float sigmaMid   = max(u_radius * 0.55, 1.50);
        float sigmaWide  = max(u_radius * 1.15, 3.00);
        float invTight = 0.5 / (sigmaTight * sigmaTight);
        float invMid   = 0.5 / (sigmaMid * sigmaMid);
        float invWide  = 0.5 / (sigmaWide * sigmaWide);

        for (int i = 1; i <= 44; ++i) {
            if (i > taps) break;
            float distPx = float(i) * stepPx;
            float d2 = distPx * distPx;
            float w = exp(-d2 * invTight) * 0.28
                    + exp(-d2 * invMid)   * 0.42
                    + exp(-d2 * invWide)  * 0.30;
            vec2 off = dir * distPx;
            vec2 uvP = mapSampleUV(TexCoords + off);
            vec2 uvN = mapSampleUV(TexCoords - off);
            scSum += (texture(u_src_scene, uvP) + texture(u_src_scene, uvN)) * w;
            if (!u_single_tex_mode) {
                brSum += (texture(u_src_bright, uvP) + texture(u_src_bright, uvN)) * w;
            }
            wSum += 2.0 * w;
        }
    } else {
        int taps = clamp(int(ceil(u_radius)), 1, 36);
        float stepPx = max(1.0, u_radius / float(taps));
        float sigma = max(u_radius * 0.42, 0.65);
        float invTwoSigma2 = 0.5 / (sigma * sigma);

        for (int i = 1; i <= 36; ++i) {
            if (i > taps) break;
            float distPx = float(i) * stepPx;
            float w = exp(-distPx * distPx * invTwoSigma2);
            vec2 off = dir * distPx;
            vec2 uvP = mapSampleUV(TexCoords + off);
            vec2 uvN = mapSampleUV(TexCoords - off);
            scSum += (texture(u_src_scene, uvP) + texture(u_src_scene, uvN)) * w;
            if (!u_single_tex_mode) {
                brSum += (texture(u_src_bright, uvP) + texture(u_src_bright, uvN)) * w;
            }
            wSum += 2.0 * w;
        }
    }

    FragColor = scSum / wSum;
    BrightColor = u_single_tex_mode ? vec4(0.0) : (brSum / wSum);
}
)";

inline const char* fxDirRadialBlurFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
in vec2 TexCoords;

uniform sampler2D u_src_scene;
uniform sampler2D u_src_bright;
uniform vec2  u_resolution;
uniform int   u_mode;       // 0: Directional Motion Blur, 1: Radial Zoom Blur
uniform float u_amount;
uniform float u_angle_rad;
uniform vec2  u_center;
uniform int   u_samples;

void main() {
    if (u_amount <= 0.05) {
        FragColor = texture(u_src_scene, TexCoords);
        BrightColor = texture(u_src_bright, TexCoords);
        return;
    }

    vec2 res = max(u_resolution, vec2(1.0));
    int n = clamp(u_samples, 4, 32);
    vec2 totalDelta = vec2(0.0);
    if (u_mode == 0) {
        totalDelta = vec2(cos(u_angle_rad), sin(u_angle_rad)) * (u_amount / res);
    } else {
        vec2 fromCenter = TexCoords - u_center;
        totalDelta = fromCenter * clamp(u_amount * 0.0045, 0.0, 0.85);
    }

    vec4 scSum = vec4(0.0);
    vec4 brSum = vec4(0.0);
    float wSum = 0.0;
    float denom = max(float(n - 1), 1.0);

    for (int i = 0; i < 32; ++i) {
        if (i >= n) break;
        float t = float(i) / denom;
        float centeredT = (u_mode == 0) ? (t - 0.5) : (-t);
        float w = (u_mode == 0) ? (1.0 - abs(centeredT) * 0.45) : (1.0 - t * 0.55);
        vec2 uv = clamp(TexCoords + totalDelta * centeredT, vec2(0.0), vec2(1.0));
        scSum += texture(u_src_scene, uv) * w;
        brSum += texture(u_src_bright, uv) * w;
        wSum += w;
    }

    FragColor = scSum / max(wSum, 1e-4);
    BrightColor = brSum / max(wSum, 1e-4);
}
)";

inline const char* fxGlowExtractFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
in vec2 TexCoords;

uniform sampler2D u_src_scene;
uniform float u_threshold;
uniform vec3  u_tint;

void main() {
    vec4 sc = texture(u_src_scene, TexCoords);
    if (sc.a <= 0.0001) {
        FragColor = vec4(0.0);
        return;
    }
    // Part A-1(b): Additive 누적 알파(sc.a > 1.0) 및 극단 HDR로 인한 광학 글로우 과폭발 원천 차단
    float safeA = clamp(sc.a, 0.0, 1.0);
    vec3 rawStraight = max(sc.rgb / max(sc.a, 0.0001), vec3(0.0));
    vec3 straight = min(rawStraight / (vec3(1.0) + rawStraight * 0.25), vec3(2.0));
    float thresh = max(u_threshold, 0.0);
    if (thresh <= 0.001) {
        // 임계값 0: 정규화된 레이어 에너지를 광학 글로우 소스로 추출
        FragColor = vec4(straight * u_tint * safeA, safeA);
        return;
    }
    float lum = max(max(straight.r, straight.g), straight.b) * 0.65
              + dot(straight, vec3(0.2126, 0.7152, 0.0722)) * 0.35;
    float softKnee = 0.18;
    float contrib = smoothstep(max(thresh - softKnee, 0.0), thresh + softKnee + 0.001, lum);
    float boost = max(lum - thresh * 0.5, 0.0) / max(lum, 0.0001);
    vec3 extracted = straight * (contrib * max(boost, 0.35)) * u_tint;
    FragColor = vec4(extracted * safeA, safeA * contrib);
}
)";

inline const char* fxGlowCompositeFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
in vec2 TexCoords;

uniform sampler2D u_src_scene;
uniform sampler2D u_src_bright;
uniform sampler2D u_glow_tex;
uniform float u_intensity;
uniform int   u_blend_mode;      // 레거시 호환
uniform int   u_glow_mode;       // 1:Additive, 2:Screen, 3:Dark Shadow Aura, 4:White-Hot Rim, 5:3D Translucent Silk
uniform float u_shadow_opacity;
uniform float u_white_hot_mix;
uniform float u_chroma_shift;
uniform vec3  u_tint;

void main() {
    vec4 sc = texture(u_src_scene, TexCoords);
    vec4 gl = texture(u_glow_tex, TexCoords);

    float scA = clamp(sc.a, 0.0, 1.0);
    float glA = clamp(gl.a, 0.0, 1.0);
    vec3 straightSc = (sc.a > 0.0001) ? clamp(sc.rgb / sc.a, 0.0, 2.0) : vec3(0.0);
    vec3 straightGl = (gl.a > 0.0001) ? clamp((gl.rgb / gl.a) * u_tint, 0.0, 2.0) : vec3(0.0);
    vec3 scPremul = straightSc * scA;

    int mode = (u_glow_mode >= 1 && u_glow_mode <= 5) ? u_glow_mode : ((u_blend_mode == 1) ? 2 : 1);
    float blurOpacity = (mode == 4) ? (1.0 - exp(-glA * 0.85)) : glA;
    float glowEnergy = blurOpacity * max(u_intensity, 0.0);
    float shadowA = clamp(blurOpacity * max(u_shadow_opacity, 0.0), 0.0, 0.96);

    vec3 outPremul = scPremul;
    float outA = scA;

    if (mode == 1) {
        // Mode 1: Additive (Linear Optical Glow)
        vec3 glow = straightGl * glowEnergy;
        float glowVisA = clamp(max(max(glow.r, glow.g), glow.b), 0.0, 1.0);
        outPremul = scPremul + glow;
        outA = clamp(max(scA, shadowA) + glowVisA * (1.0 - max(scA, shadowA)), 0.0, 1.0);
    }
    else if (mode == 2) {
        // Mode 2: Screen (Soft Neon)
        vec3 glow = clamp(straightGl * glowEnergy, 0.0, 1.0);
        float glowVisA = clamp(max(max(glow.r, glow.g), glow.b), 0.0, 1.0);
        outPremul = scPremul + glow - clamp(scPremul, 0.0, 1.0) * glow;
        outA = clamp(max(scA, shadowA) + glowVisA * (1.0 - max(scA, shadowA)), 0.0, 1.0);
    }
    else if (mode == 3) {
        // Mode 3: Dark Shadow Aura (Alpha Matte behind layer)
        outPremul = scPremul;
        outA = clamp(shadowA + scA * (1.0 - shadowA), 0.0, 1.0);
    }
    else if (mode == 4) {
        // Mode 4: Classic White-Hot Rim (초광역 외곽 빛 퍼짐 + 눈부신 White-Hot 코어 및 부드러운 톤 감쇠)
        vec3 deepPrimaryCol = pow(max(straightGl, 0.0), vec3(max(u_chroma_shift, 1.0)));
        float maxOrig = max(straightGl.r, max(straightGl.g, straightGl.b));
        float maxDeep = max(deepPrimaryCol.r, max(deepPrimaryCol.g, deepPrimaryCol.b));
        if (maxDeep > 0.0001) deepPrimaryCol *= (maxOrig / maxDeep);

        float inten = max(u_intensity, 0.0);
        float whMix = max(u_white_hot_mix, 0.0);
        // 저밀도 외곽(glA 0.01~0.4) 에너지를 크게 살려 주변 공간으로 넓고 환하게 퍼지는 광학 확산
        float softSpread = pow(clamp(glA, 0.0, 1.0), 0.58);
        float wideEnergy = softSpread * inten;
        float coreEnergy = glA * inten;

        vec3 outerAura = deepPrimaryCol * (1.0 - exp(-wideEnergy * 1.45)) * 1.35;
        vec3 midBloom = straightGl * (1.0 - exp(-coreEnergy * 1.15)) * 0.90;

        float coreHeat = (scA * 0.60 + glA * 0.50) * (0.48 + inten * 0.55) * whMix;
        float hotFactor = clamp(pow(max(0.0, coreHeat - 0.22), 1.30) * 1.05, 0.0, 1.0);
        vec3 overexposedPt = mix(straightSc, pow(max(straightSc, 0.001), vec3(0.30)), clamp(hotFactor * 1.30, 0.0, 1.0));
        overexposedPt = mix(overexposedPt, vec3(1.0), clamp((hotFactor - 0.16) * 1.30, 0.0, 1.0) * maxOrig);

        // 정규화 알파 기준 0.18 이상부터 환하게 점화되는 White-Hot 외곽 림 광채 (딱딱한 링 없이 부드럽게 감쇠)
        float rimDrive = (glA * 0.80 + softSpread * 0.42) * inten * 0.82 * whMix;
        float rimHotHalo = (1.0 - exp(-pow(max(0.0, rimDrive - 0.18), 1.40) * 1.35)) * 1.15 * maxOrig;

        vec3 rawHalo = outerAura + midBloom + mix(straightGl, vec3(1.0), 0.74) * rimHotHalo;
        vec3 haloRgb = clamp(rawHalo / (vec3(1.0) + rawHalo * 0.16), 0.0, 1.0);
        float glowVisA = clamp(max(haloRgb.r, max(haloRgb.g, haloRgb.b)), 0.0, 1.0);
        vec3 corePremul = overexposedPt * scA;
        outPremul = corePremul + haloRgb * (1.0 - scA * 0.28);
        float baseA = max(shadowA, glowVisA);
        outA = clamp(baseA + scA * (1.0 - baseA), 0.0, 1.0);
    }
    else {
        // Mode 5: Modern 3D Translucent Silk Optical
        float shiftVal = max(u_chroma_shift, 1.0);
        vec3 deepPrimaryCol = pow(max(straightGl, 0.0), vec3(shiftVal));
        float maxOrig = max(straightGl.r, max(straightGl.g, straightGl.b));
        float maxDeep = max(deepPrimaryCol.r, max(deepPrimaryCol.g, deepPrimaryCol.b));
        if (maxDeep > 0.0001) deepPrimaryCol *= (maxOrig / maxDeep);

        float chromaMix = clamp((shiftVal - 1.0) / 3.0, 0.0, 1.0);
        vec3 spatialEnergyRGB = straightGl * glowEnergy * 1.25;
        vec3 ePow = pow(max(spatialEnergyRGB, 0.0), vec3(mix(1.0, 2.6, chromaMix)));
        vec3 perChannelShiftedGlow = ePow / (ePow + vec3(0.35));

        vec3 opticalGlow = clamp(deepPrimaryCol * (1.0 - exp(-glowEnergy * 1.5)) * 0.85 + perChannelShiftedGlow * 0.55, 0.0, 1.0);
        float glowVisA = clamp(max(opticalGlow.r, max(opticalGlow.g, opticalGlow.b)), 0.0, 1.0);

        float silkMix = clamp(glowEnergy * 0.35, 0.0, 0.45);
        vec3 silkCoreRgb = mix(straightSc, mix(deepPrimaryCol, straightSc, 0.72), silkMix);
        vec3 basePremul = silkCoreRgb * scA;
        outPremul = basePremul + opticalGlow - clamp(basePremul, 0.0, 1.0) * opticalGlow;
        float baseA = max(shadowA, glowVisA);
        outA = clamp(baseA + scA * (1.0 - baseA), 0.0, 1.0);
    }

    FragColor = vec4(max(outPremul, vec3(0.0)), clamp(outA, 0.0, 1.0));
    // 레이어 자체에서 Optical Glow 합성이 완료되었으므로 다운스트림 중복 글로우/색왜곡을 차단
    BrightColor = vec4(0.0);
}
)";

// ====================================================================================
// --- Part B-2: .OBJ 고체(Solid) 3D 메쉬 -> 가루 분해(Disperse) 하이브리드 셰이더 ---
// ====================================================================================
inline const char* objSolidVertexShaderSrc = R"(
#version 430 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

uniform mat4  u_layer_world_matrix;
uniform mat4  u_view;
uniform mat4  u_proj;
uniform mat4  u_ortho_proj;
uniform float u_ortho_blend;
uniform float u_obj_scale;

out vec3  vLocalNormPos;
out vec3  vWorldPos;
out vec3  vWorldNormal;
out float vViewDepth;

void main() {
    vLocalNormPos = aPos;
    vec3 localScaled = aPos * max(u_obj_scale, 1.0);
    vec3 worldP = (u_layer_world_matrix * vec4(localScaled, 1.0)).xyz;
    vec3 mRx = normalize(u_layer_world_matrix[0].xyz + vec3(1e-6, 0.0, 0.0));
    vec3 mRy = normalize(u_layer_world_matrix[1].xyz + vec3(0.0, 1e-6, 0.0));
    vec3 mRz = normalize(u_layer_world_matrix[2].xyz + vec3(0.0, 0.0, 1e-6));
    vWorldNormal = normalize(mat3(mRx, mRy, mRz) * normalize(aNormal + vec3(0.0, 0.0, 1e-6)));
    vWorldPos = worldP;

    vec4 vp = u_view * vec4(worldP, 1.0);
    vViewDepth = -vp.z;
    vec4 perspClip = u_proj * vp;
    if (u_ortho_blend <= 0.0001) {
        gl_Position = perspClip;
    } else {
        vec4 orthoClip = u_ortho_proj * vp;
        vec3 perspNdc = perspClip.xyz / max(perspClip.w, 0.0001);
        gl_Position = vec4(mix(perspNdc, orthoClip.xyz, u_ortho_blend), 1.0);
    }
}
)";

inline const char* objSolidFragmentShaderSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec3  vLocalNormPos;
in vec3  vWorldPos;
in vec3  vWorldNormal;
in float vViewDepth;

uniform vec4  u_color;
uniform float u_layer_opacity;
uniform float u_layer_glow_weight;
uniform float u_obj_scale;
uniform vec3  u_cam_pos;

// Disperse & Fractal Dissolve 크로스페이드
uniform float u_disperse_amount;
uniform float u_disperse_seed;
uniform float u_disperse_lmap_strength;
uniform float u_frac_displace;
uniform float u_react_frac;
uniform float u_current_bass;
uniform float u_solid_dissolve_thresh;

// 3슬롯 Layer Map (Color & Alpha / Opacity / Disperse Mask)
uniform sampler2D u_layer_map_tex;
uniform sampler2D u_layer_map_tex_b;
uniform sampler2D u_layer_map_tex_c;
uniform int   u_lmap_slot_active[3];
uniform int   u_lmap_slot_axis[3];
uniform int   u_lmap_slot_invert[3];
uniform float u_lmap_slot_uv_scale[3];
uniform vec2  u_lmap_slot_uv_offset[3];
uniform bool  u_lmap_color_en;
uniform float u_lmap_color_mix;
uniform int   u_lmap_color_slot;
uniform bool  u_lmap_opacity_en;
uniform float u_lmap_opacity_strength;
uniform bool  u_lmap_opacity_invert;
uniform int   u_lmap_opacity_slot;
uniform int   u_lmap_disperse_slot;

// 3D Lighting + 2x2 Shadow Map Atlas
uniform bool  u_lights_active;
uniform vec3  u_ambient_color;
uniform float u_ambient_intensity;
uniform int   u_light_enabled[4];
uniform int   u_light_type[4];
uniform vec3  u_light_pos[4];
uniform vec3  u_light_target[4];
uniform vec3  u_light_color[4];
uniform float u_light_intensity[4];
uniform float u_light_falloff[4];
uniform float u_light_cone[4];
uniform float u_light_feather[4];
uniform bool  u_shadowlets_enabled;
uniform float u_shadowlets_opacity;
uniform float u_shadowlets_radius;
uniform vec3  u_shadowlets_color;
uniform sampler2D u_shadow_map_tex;
uniform mat4  u_light_view_proj[4];
uniform int   u_shadow_light_mask;
uniform bool  u_shadow_map_ready;

// Near/Far Visibility & Fog
uniform bool  u_vis_enabled;
uniform float u_vis_near_vanish;
uniform float u_vis_near_fade;
uniform float u_vis_far_fade;
uniform float u_vis_far_vanish;
uniform bool  u_vis_far_color_fog;
uniform vec3  u_vis_fog_color;

float hash31s(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.x + p.y) * p.z);
}

float dissolveNoise3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    vec3 u = f * f * (3.0 - 2.0 * f);
    float n000 = hash31s(i + vec3(0,0,0)); float n100 = hash31s(i + vec3(1,0,0));
    float n010 = hash31s(i + vec3(0,1,0)); float n110 = hash31s(i + vec3(1,1,0));
    float n001 = hash31s(i + vec3(0,0,1)); float n101 = hash31s(i + vec3(1,0,1));
    float n011 = hash31s(i + vec3(0,1,1)); float n111 = hash31s(i + vec3(1,1,1));
    return mix(mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y),
               mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y), u.z);
}

vec4 sampleLmapSlotS(int slotIdx, vec3 normPos) {
    vec2 uv = vec2(0.5);
    int ax = u_lmap_slot_axis[slotIdx];
    if (ax == 0) uv = normPos.xy + vec2(0.5);
    else if (ax == 1) uv = vec2(normPos.x, normPos.z) + vec2(0.5);
    else if (ax == 2) uv = vec2(normPos.z, normPos.y) + vec2(0.5);
    else if (ax == 3) {
        vec3 d = normalize(normPos + vec3(0.0, 0.0, 1e-5));
        uv = vec2(atan(d.x, d.z) / 6.2831853 + 0.5, asin(clamp(d.y, -1.0, 1.0)) / 3.14159265 + 0.5);
    } else {
        float ang = atan(normPos.x, normPos.z) / 6.2831853 + 0.5;
        uv = vec2(ang, normPos.y + 0.5);
    }
    uv = (uv - vec2(0.5)) / max(u_lmap_slot_uv_scale[slotIdx], 0.05) + vec2(0.5) + u_lmap_slot_uv_offset[slotIdx];
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) return vec4(0.0);
    if (slotIdx == 1) return texture(u_layer_map_tex_b, uv);
    if (slotIdx == 2) return texture(u_layer_map_tex_c, uv);
    return texture(u_layer_map_tex, uv);
}

float evalSlotLumaS(int slotIdx, vec4 tex) {
    float l = dot(tex.rgb, vec3(0.2126, 0.7152, 0.0722)) * tex.a;
    return (u_lmap_slot_invert[slotIdx] != 0) ? (1.0 - l) : l;
}

float sampleShadowAtlasS(vec3 worldPos, float shadowRadius, int lightIdx) {
    vec4 lsClip = u_light_view_proj[lightIdx] * vec4(worldPos, 1.0);
    if (lsClip.w <= 0.001) return 0.0;
    vec3 proj = (lsClip.xyz / lsClip.w) * 0.5 + 0.5;
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) return 0.0;
    vec2 atlasDim = max(vec2(textureSize(u_shadow_map_tex, 0)), vec2(2.0));
    vec2 quadOff = vec2(float(lightIdx & 1) * 0.5, float(lightIdx >> 1) * 0.5);
    vec2 halfTexel = 0.5 / atlasDim;
    vec2 uvMin = quadOff + halfTexel;
    vec2 uvMax = quadOff + vec2(0.5) - halfTexel;
    vec2 baseUv = clamp(quadOff + proj.xy * 0.5, uvMin, uvMax);
    vec2 texelSize = (1.0 / atlasDim) * clamp(shadowRadius / 180.0, 0.75, 3.0);
    float bias = 0.0024;
    float occSum = 0.0;
    for (int ox = -1; ox <= 1; ++ox) {
        for (int oy = -1; oy <= 1; ++oy) {
            vec2 suv = clamp(baseUv + vec2(ox, oy) * texelSize, uvMin, uvMax);
            float mapD = texture(u_shadow_map_tex, suv).r;
            float diff = proj.z - mapD;
            if (diff > bias) occSum += smoothstep(bias, bias + 0.025, diff);
        }
    }
    return clamp((occSum / 9.0) * u_shadowlets_opacity, 0.0, 0.96);
}

void main() {
    // 1) 유효 분산 강도(Disperse + Fractal) 기반 실시간 노이즈 디졸브 크로스페이드
    int dpSlot = clamp(u_lmap_disperse_slot, 0, 2);
    float disperseMask = 1.0;
    if (u_lmap_slot_active[dpSlot] != 0) {
        vec4 dpTex = sampleLmapSlotS(dpSlot, vLocalNormPos);
        disperseMask = mix(1.0, evalSlotLumaS(dpSlot, dpTex), clamp(u_disperse_lmap_strength, 0.0, 1.0));
    }
    float totalDisp = u_disperse_amount * disperseMask;
    float fracActive = max(u_frac_displace + u_react_frac * u_current_bass, 0.0);
    float effDisp = totalDisp + fracActive * 0.35;
    float dissolveSpan = max(u_solid_dissolve_thresh * 120.0, 0.5);
    float dissolveT = clamp(effDisp / dissolveSpan, 0.0, 1.0);

    float edgeGlow = 0.0;
    if (dissolveT >= 0.995) discard;
    if (dissolveT > 0.001) {
        float n1 = dissolveNoise3D(vLocalNormPos * 26.0 + vec3(u_disperse_seed * 7.3));
        float n2 = dissolveNoise3D(vLocalNormPos * 62.0 + vec3(19.1, -11.7, u_disperse_seed * 3.1));
        float n = n1 * 0.65 + n2 * 0.35;
        if (n < dissolveT) discard;
        edgeGlow = 1.0 - smoothstep(dissolveT, dissolveT + 0.08, n);
    }

    // 2) 베이스 컬러 + Layer Map Color & Opacity
    vec3 baseRgb = u_color.rgb;
    float alpha = clamp(u_color.a * u_layer_opacity, 0.0, 1.0);
    if (u_lmap_color_en) {
        int cSlot = clamp(u_lmap_color_slot, 0, 2);
        if (u_lmap_slot_active[cSlot] != 0) {
            vec4 cTex = sampleLmapSlotS(cSlot, vLocalNormPos);
            float cMix = clamp(u_lmap_color_mix, 0.0, 1.0);
            baseRgb = mix(baseRgb, cTex.rgb, cMix);
            alpha *= mix(1.0, cTex.a, cMix);
        }
    }
    if (u_lmap_opacity_en) {
        int oSlot = clamp(u_lmap_opacity_slot, 0, 2);
        if (u_lmap_slot_active[oSlot] != 0) {
            vec4 oTex = sampleLmapSlotS(oSlot, vLocalNormPos);
            float oLuma = evalSlotLumaS(oSlot, oTex);
            if (u_lmap_opacity_invert) oLuma = 1.0 - oLuma;
            alpha *= mix(1.0, clamp(oLuma, 0.0, 1.0), clamp(u_lmap_opacity_strength, 0.0, 1.0));
        }
    }
    if (alpha <= 0.001) discard;

    // 3) 3D 셰이딩 (3D 조명 활성 시 4광원 + 2x2 Shadow Atlas, 미활성 시 은은한 스튜디오 키라이트 음영)
    vec3 N = normalize(vWorldNormal);
    vec3 V = normalize(u_cam_pos - vWorldPos + vec3(0.0, 0.0, 0.0001));
    vec3 faceN = (dot(N, V) < 0.0) ? -N : N;
    vec3 litRgb = baseRgb;

    if (u_lights_active) {
        vec3 litAccum = u_ambient_color * max(u_ambient_intensity, 0.0);
        vec3 specAccum = vec3(0.0);
        float maxShadowOcc = 0.0;
        float shRad = max(u_shadowlets_radius, 20.0);
        for (int li = 0; li < 4; ++li) {
            if (u_light_enabled[li] == 0) continue;
            vec3 toLight = u_light_pos[li] - vWorldPos;
            float dist = length(toLight);
            vec3 L = toLight / max(dist, 0.001);
            float falloff = max(u_light_falloff[li], 20.0);
            float nd = clamp(dist / falloff, 0.0, 1.0);
            float smoothFall = (1.0 - nd * nd); smoothFall *= smoothFall;
            float invSq = 1.0 / (1.0 + (dist * dist) / (falloff * falloff * 0.36));
            float atten = mix(invSq, smoothFall, 0.52);
            if (u_light_type[li] == 1) {
                vec3 spotDir = normalize(u_light_target[li] - u_light_pos[li] + vec3(0.0, 0.0, -0.0001));
                float cosAng = dot(spotDir, -L);
                float outerRad = radians(clamp(u_light_cone[li], 4.0, 175.0) * 0.5);
                float innerRad = outerRad * clamp(1.0 - u_light_feather[li], 0.02, 0.99);
                atten *= smoothstep(cos(outerRad), cos(innerRad), cosAng);
            }
            float occ = 0.0;
            if (u_shadowlets_enabled && u_shadowlets_opacity > 0.001 && u_shadow_map_ready && ((u_shadow_light_mask & (1 << li)) != 0)) {
                occ = sampleShadowAtlasS(vWorldPos, shRad, li);
                maxShadowOcc = max(maxShadowOcc, occ * atten);
            }
            float ndl = max(dot(faceN, L), 0.0);
            float energy = max(u_light_intensity[li], 0.0) * atten * (1.0 - occ);
            litAccum += u_light_color[li] * (energy * (0.14 + 0.86 * ndl));
            if (ndl > 0.001) {
                vec3 H = normalize(L + V);
                specAccum += u_light_color[li] * (energy * pow(max(dot(faceN, H), 0.0), 32.0) * 0.42);
            }
        }
        litRgb = baseRgb * litAccum + specAccum;
        if (u_shadowlets_enabled && maxShadowOcc > 0.001) {
            litRgb = mix(litRgb, litRgb * (0.25 + 0.75 * u_shadowlets_color), clamp(maxShadowOcc * 0.65, 0.0, 0.85));
        }
    } else {
        // 조명이 꺼진 상태에서도 3D 고체 입체감이 명확히 드러나는 중립 스튜디오 3점 키/림 셰이딩
        vec3 keyDir = normalize(vec3(0.45, 0.65, 0.62));
        vec3 fillDir = normalize(vec3(-0.6, -0.25, 0.5));
        float keyDiff = max(dot(faceN, keyDir), 0.0);
        float fillDiff = max(dot(faceN, fillDir), 0.0);
        float rim = pow(1.0 - max(dot(faceN, V), 0.0), 3.0) * 0.18;
        float shade = 0.28 + keyDiff * 0.62 + fillDiff * 0.18 + rim;
        litRgb = baseRgb * shade;
    }

    // 디졸브 분해 경계선에 은은한 가루 엣지 하이라이트
    litRgb += baseRgb * (edgeGlow * 0.45);

    if (u_vis_enabled) {
        float nearFadeSafe = max(u_vis_near_fade, u_vis_near_vanish + 0.001);
        float nearVis = smoothstep(u_vis_near_vanish, nearFadeSafe, vViewDepth);
        float farFadeSafe = max(u_vis_far_fade, nearFadeSafe);
        float farVanSafe = max(u_vis_far_vanish, farFadeSafe + 0.001);
        float farT = smoothstep(farFadeSafe, farVanSafe, vViewDepth);
        if (u_vis_far_color_fog) litRgb = mix(litRgb, u_vis_fog_color, clamp(farT, 0.0, 1.0));
        alpha *= nearVis * (1.0 - farT);
        if (alpha <= 0.001) discard;
    }

    FragColor = vec4(litRgb * alpha, alpha);
    BrightColor = vec4(litRgb * alpha * max(u_layer_glow_weight, 0.0), alpha * clamp(u_layer_glow_weight, 0.0, 1.0));
}
)";

inline const char* fxChromaticAberrationFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
in vec2 TexCoords;

uniform sampler2D u_src_scene;
uniform sampler2D u_src_bright;
uniform vec2  u_resolution;
uniform float u_amount;
uniform int   u_mode;       // 0: Directional, 1: Radial
uniform float u_angle_rad;

vec4 sampleSplit(sampler2D tex, vec2 uv, vec2 shift) {
    vec4 rS = texture(tex, clamp(uv + shift, vec2(0.0), vec2(1.0)));
    vec4 gS = texture(tex, clamp(uv,         vec2(0.0), vec2(1.0)));
    vec4 bS = texture(tex, clamp(uv - shift, vec2(0.0), vec2(1.0)));
    float maxA = max(rS.a, max(gS.a, bS.a));
    float avgA = (rS.a + gS.a + bS.a) * 0.3333333;
    float outA = mix(avgA, maxA, 0.65);
    return vec4(rS.r, gS.g, bS.b, outA);
}

void main() {
    if (abs(u_amount) <= 0.02) {
        FragColor = texture(u_src_scene, TexCoords);
        BrightColor = texture(u_src_bright, TexCoords);
        return;
    }
    vec2 res = max(u_resolution, vec2(1.0));
    vec2 shift = vec2(0.0);
    if (u_mode == 0) {
        shift = vec2(cos(u_angle_rad), sin(u_angle_rad)) * (u_amount / res);
    } else {
        vec2 rel = TexCoords - vec2(0.5);
        shift = rel * (u_amount * 2.5 / max(min(res.x, res.y), 1.0)) * 2.0;
    }
    FragColor = sampleSplit(u_src_scene, TexCoords, shift);
    BrightColor = sampleSplit(u_src_bright, TexCoords, shift);
}
)";

inline const char* fxTurbulentDisplaceFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
in vec2 TexCoords;

uniform sampler2D u_src_scene;
uniform sampler2D u_src_bright;
uniform vec2  u_resolution;
uniform float u_amount;
uniform float u_size;
uniform float u_evolution;
uniform float u_glitch_amount;
uniform float u_scanlines;
uniform float u_time_sec;

float hash21fx(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise2Dfx(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash21fx(i + vec2(0.0, 0.0));
    float b = hash21fx(i + vec2(1.0, 0.0));
    float c = hash21fx(i + vec2(0.0, 1.0));
    float d = hash21fx(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float fbm2fx(vec2 p) {
    return noise2Dfx(p) * 0.65 + noise2Dfx(p * 2.07 + vec2(17.3, 9.2)) * 0.35;
}

void main() {
    vec2 res = max(u_resolution, vec2(1.0));
    vec2 uv = TexCoords;

    // 2-Octave Turbulent Displace
    if (abs(u_amount) > 0.02) {
        float cellSize = max(u_size, 4.0);
        vec2 nCoord = (TexCoords * res) / cellSize;
        vec2 evoOff = vec2(cos(u_evolution), sin(u_evolution)) * 2.2 + vec2(u_evolution * 0.45, -u_evolution * 0.31);
        float nx = fbm2fx(nCoord + evoOff) * 2.0 - 1.0;
        float ny = fbm2fx(nCoord + vec2(31.7, 57.1) - evoOff * 0.8) * 2.0 - 1.0;
        uv += vec2(nx, ny) * (u_amount / res);
    }

    // Glitch / Scanline Horizontal Block Displacement
    float glitchSplit = 0.0;
    if (u_glitch_amount > 0.001) {
        float bands = max(u_scanlines, 4.0);
        float bandIdx = floor(uv.y * bands);
        float timeStep = floor((u_time_sec + u_evolution * 0.5) * 14.0);
        float bandRnd = hash21fx(vec2(bandIdx, timeStep));
        float burst = step(1.0 - clamp(u_glitch_amount * 0.65, 0.02, 0.92), bandRnd);
        float dir = (hash21fx(vec2(bandIdx + 19.0, timeStep + 3.0)) * 2.0 - 1.0);
        float shiftPx = burst * dir * u_glitch_amount * 68.0;
        uv.x += shiftPx / res.x;
        glitchSplit = burst * u_glitch_amount * 10.0 / res.x;
    }

    vec2 baseUV = clamp(uv, vec2(0.0), vec2(1.0));
    if (glitchSplit > 0.0001) {
        vec4 rSc = texture(u_src_scene, clamp(baseUV + vec2(glitchSplit, 0.0), vec2(0.0), vec2(1.0)));
        vec4 gSc = texture(u_src_scene, baseUV);
        vec4 bSc = texture(u_src_scene, clamp(baseUV - vec2(glitchSplit, 0.0), vec2(0.0), vec2(1.0)));
        FragColor = vec4(rSc.r, gSc.g, bSc.b, max(rSc.a, max(gSc.a, bSc.a)));

        vec4 rBr = texture(u_src_bright, clamp(baseUV + vec2(glitchSplit, 0.0), vec2(0.0), vec2(1.0)));
        vec4 gBr = texture(u_src_bright, baseUV);
        vec4 bBr = texture(u_src_bright, clamp(baseUV - vec2(glitchSplit, 0.0), vec2(0.0), vec2(1.0)));
        BrightColor = vec4(rBr.r, gBr.g, bBr.b, max(rBr.a, max(gBr.a, bBr.a)));
    } else {
        FragColor = texture(u_src_scene, baseUV);
        BrightColor = texture(u_src_bright, baseUV);
    }
}
)";

inline const char* fxDisplacementMapFragSrc = R"(
#version 430 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
in vec2 TexCoords;

uniform sampler2D u_src_scene;
uniform sampler2D u_src_bright;
uniform sampler2D u_disp_map;
uniform bool  u_has_disp_map;
uniform vec2  u_resolution;
uniform int   u_channel_mode; // 0: Luminance, 1: R / G Channels
uniform float u_max_h;
uniform float u_max_v;

void main() {
    if (!u_has_disp_map || (abs(u_max_h) <= 0.01 && abs(u_max_v) <= 0.01)) {
        FragColor = texture(u_src_scene, TexCoords);
        BrightColor = texture(u_src_bright, TexCoords);
        return;
    }

    vec2 res = max(u_resolution, vec2(1.0));
    vec4 m = texture(u_disp_map, TexCoords);
    vec2 dispNorm = vec2(0.0);
    if (u_channel_mode == 1) {
        dispNorm = (m.rg - vec2(0.5)) * 2.0;
    } else {
        float lum = dot(m.rgb, vec3(0.2126, 0.7152, 0.0722));
        dispNorm = vec2((lum - 0.5) * 2.0);
    }
    vec2 sampleUV = clamp(TexCoords + vec2(dispNorm.x * u_max_h, dispNorm.y * u_max_v) / res, vec2(0.0), vec2(1.0));
    FragColor = texture(u_src_scene, sampleUV);
    BrightColor = texture(u_src_bright, sampleUV);
}
)";

inline GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type); glShaderSource(s, 1, &src, NULL); glCompileShader(s); return s;
}
inline GLuint createProgram(const char* vs, const char* fs) {
    GLuint p = glCreateProgram(); glAttachShader(p, compileShader(GL_VERTEX_SHADER, vs));
    glAttachShader(p, compileShader(GL_FRAGMENT_SHADER, fs)); glLinkProgram(p); return p;
}

// ====================================================================================
// --- Part 5 최적화: OpenGL Uniform Location 1회 캐싱 (프레임당 문자열 탐색 제거) ---
// ====================================================================================
struct ComputeUniformLocs {
    GLint u_layer_map_tex = -1, u_layer_map_tex_b = -1, u_layer_map_tex_c = -1, u_audio_fft_tex = -1;
    GLint u_lmap_slot_active = -1, u_lmap_slot_axis = -1, u_lmap_slot_invert = -1, u_lmap_slot_uv_scale = -1, u_lmap_slot_uv_offset = -1;
    GLint u_lmap_active = -1, u_lmap_axis = -1, u_lmap_color_en = -1, u_lmap_color_slot = -1;
    GLint u_lmap_opacity_en = -1, u_lmap_opacity_strength = -1, u_lmap_opacity_invert = -1, u_lmap_opacity_slot = -1;
    GLint u_lmap_size_en = -1, u_lmap_size_strength = -1, u_lmap_size_slot = -1;
    GLint u_lmap_disp_en = -1, u_lmap_disp_bipolar = -1, u_lmap_disp_x = -1, u_lmap_disp_y = -1, u_lmap_disp_z = -1, u_lmap_disp_slot = -1;
    GLint u_lmap_fractal_en = -1, u_lmap_fractal_strength = -1, u_lmap_fractal_slot = -1, u_lmap_disperse_slot = -1, u_lmap_invert_luma = -1;
    GLint u_lmap_rot_en = -1, u_lmap_rot_strength = -1, u_lmap_rot_slot = -1;
    GLint u_lmap_twist_en = -1, u_lmap_twist_strength = -1, u_lmap_twist_slot = -1;
    GLint u_lmap_audio_en = -1, u_lmap_audio_strength = -1, u_lmap_audio_slot = -1;
    GLint u_lmap_uv_scale = -1, u_lmap_uv_offset_x = -1, u_lmap_uv_offset_y = -1;
    GLint u_disperse_amount = -1, u_disperse_seed = -1, u_disperse_lmap_strength = -1;
    GLint u_twist_amount = -1, u_twist_axis = -1, u_kaleido_mode = -1, u_kaleido_offset = -1;
    GLint u_sf_enabled = -1, u_sf_pos = -1, u_sf_radius = -1, u_sf_strength = -1, u_sf_feather = -1;
    GLint u_audio_map_axis = -1, u_audio_freq_min = -1, u_audio_freq_max = -1;
    GLint u_audio_target_displace = -1, u_audio_target_size = -1, u_audio_target_opacity = -1, u_audio_target_disperse = -1;
    GLint u_wind_vec = -1, u_wind_affect_disperse = -1;
    GLint u_fluid_enabled = -1, u_fluid_strength = -1, u_fluid_scale = -1, u_fluid_speed = -1, u_fluid_swirl = -1;
    GLint u_time_val = -1, u_real_time_sec = -1, u_flow_speed = -1, current_bass = -1, total_particles = -1, u_particle_stride = -1;
    GLint u_fractal_flow_loop = -1, u_fractal_loop_seconds = -1, u_fractal_affect_size = -1, u_fractal_affect_opacity = -1, u_fractal_disp_mode = -1, u_reset_velocity = -1;
    GLint u_fractal_mode = -1, u_form_generation_mode = -1, u_base_jitter = -1, u_react_jitter = -1;
    GLint u_base_form_type = -1, u_form_size_x = -1, u_form_size_y = -1, u_form_size_z = -1;
    GLint u_grid_x = -1, u_grid_y = -1, u_grid_z = -1;
    GLint u_form_sphere_radius = -1, u_form_sphere_hollow = -1, u_form_strings_density = -1, u_form_strings_axis = -1;
    GLint u_obj_vert_count = -1, u_obj_scale = -1, u_obj_solid_base_en = -1, u_obj_solid_dissolve_thresh = -1;
    GLint u_sph_radius = -1, u_sph_feather = -1, u_frac_displace = -1, u_react_frac = -1, u_react_sph = -1;
    GLint u_noise_scale = -1, u_flow_x = -1, u_flow_y = -1, u_flow_z = -1;
    GLint u_qmap_lut_tex = -1, u_qmap_any_active = -1, u_qmap_color_axis = -1, u_qmap_color_strength = -1;
    GLint u_string_taper_size = -1, u_string_taper_opacity = -1, u_string_taper_curve = -1;
    GLint u_layer_world_matrix = -1;
};

struct ParticleUniformLocs {
    GLint u_sprite_tex = -1, u_has_sprite_tex = -1, u_particle_type = -1, u_particle_feather = -1;
    GLint u_sprite_grid_cols = -1, u_sprite_grid_rows = -1, u_sprite_anim_fps = -1, u_sprite_time_mode = -1, u_sprite_time_sec = -1;
    GLint u_particle_size_random = -1, u_particle_opacity_random = -1, u_particle_rotation = -1, u_particle_rot_random = -1;
    GLint u_layer_glow_weight = -1, u_ortho_blend = -1, u_pt_size = -1, u_core_ratio = -1, u_color = -1;
    GLint u_lmap_color_mix = -1, u_lmap_size_en = -1, u_audio_opacity_en = -1;
    GLint u_pos_x = -1, u_pos_y = -1, u_zoom = -1, u_rot_x = -1, u_rot_y = -1, u_rot_z = -1;
    GLint u_layer_pos = -1, u_layer_rot = -1, u_layer_scale = -1, u_layer_world_matrix = -1;
    GLint u_aspect = -1, u_screen_height = -1, u_particle_stride = -1, u_total_particles = -1;
    GLint u_view = -1, u_proj = -1, u_ortho_proj = -1;
    GLint u_cam_tan_half_fov = -1, u_cam_dist = -1, u_cam_near = -1;
    GLint u_cam_dof_enabled = -1, u_cam_focus_dist = -1, u_cam_aperture = -1, u_cam_dof_blur_scale = -1;
    GLint u_vis_enabled = -1, u_vis_near_vanish = -1, u_vis_near_fade = -1, u_vis_far_fade = -1, u_vis_far_vanish = -1;
    GLint u_vis_far_color_fog = -1, u_vis_fog_color = -1;
    GLint u_lights_active = -1, u_ambient_color = -1, u_ambient_intensity = -1;
    GLint u_light_enabled = -1, u_light_type = -1, u_light_pos = -1, u_light_target = -1;
    GLint u_light_color = -1, u_light_intensity = -1, u_light_falloff = -1, u_light_cone = -1, u_light_feather = -1;
    GLint u_shadowlets_enabled = -1, u_shadowlets_opacity = -1, u_shadowlets_radius = -1, u_shadowlets_color = -1;
    GLint u_shadow_map_tex = -1, u_light_view_proj = -1, u_shadow_light_mask = -1, u_shadow_map_ready = -1;
};

struct QuadParticleUniformLocs {
    GLint u_sprite_tex = -1, u_has_sprite_tex = -1, u_particle_feather = -1, u_layer_glow_weight = -1;
    GLint u_sprite_grid_cols = -1, u_sprite_grid_rows = -1, u_sprite_anim_fps = -1, u_sprite_time_mode = -1, u_sprite_time_sec = -1;
    GLint u_polygon_orient_to_camera = -1, u_polygon_double_sided_lighting = -1;
    GLint u_pt_rot = -1, u_pt_rot_rand = -1, u_pt_rot_speed = -1, u_time_sec = -1;
    GLint u_motion_blur_enabled = -1, u_motion_blur_shutter = -1, u_motion_blur_samples = -1, u_frame_dt_sec = -1;
    GLint u_particle_size_random = -1, u_particle_opacity_random = -1;
    GLint u_ortho_blend = -1, u_pt_size = -1, u_color = -1;
    GLint u_lmap_color_mix = -1, u_lmap_size_en = -1, u_audio_opacity_en = -1;
    GLint u_pos_x = -1, u_pos_y = -1, u_zoom = -1, u_rot_x = -1, u_rot_y = -1, u_rot_z = -1;
    GLint u_layer_pos = -1, u_layer_rot = -1, u_layer_scale = -1, u_layer_world_matrix = -1;
    GLint u_screen_height = -1, u_particle_stride = -1, u_total_particles = -1;
    GLint u_view = -1, u_proj = -1, u_ortho_proj = -1;
    GLint u_cam_pos = -1, u_cam_right = -1, u_cam_up = -1, u_cam_forward = -1;
    GLint u_cam_tan_half_fov = -1, u_cam_dist = -1, u_cam_near = -1;
    GLint u_cam_dof_enabled = -1, u_cam_focus_dist = -1, u_cam_aperture = -1, u_cam_dof_blur_scale = -1;
    GLint u_vis_enabled = -1, u_vis_near_vanish = -1, u_vis_near_fade = -1, u_vis_far_fade = -1, u_vis_far_vanish = -1;
    GLint u_vis_far_color_fog = -1, u_vis_fog_color = -1;
    GLint u_lights_active = -1, u_ambient_color = -1, u_ambient_intensity = -1;
    GLint u_light_enabled = -1, u_light_type = -1, u_light_pos = -1, u_light_target = -1;
    GLint u_light_color = -1, u_light_intensity = -1, u_light_falloff = -1, u_light_cone = -1, u_light_feather = -1;
    GLint u_shadowlets_enabled = -1, u_shadowlets_opacity = -1, u_shadowlets_radius = -1, u_shadowlets_color = -1;
    GLint u_shadow_map_tex = -1, u_light_view_proj = -1, u_shadow_light_mask = -1, u_shadow_map_ready = -1;
};

struct MotionBlurUniformLocs {
    GLint u_sprite_tex = -1, u_has_sprite_tex = -1, u_particle_type = -1, u_particle_feather = -1;
    GLint u_sprite_grid_cols = -1, u_sprite_grid_rows = -1, u_sprite_anim_fps = -1, u_sprite_time_mode = -1, u_sprite_time_sec = -1;
    GLint u_particle_size_random = -1, u_particle_opacity_random = -1, u_particle_rotation = -1, u_particle_rot_random = -1;
    GLint u_layer_glow_weight = -1, u_ortho_blend = -1, u_pt_size = -1, u_core_ratio = -1, u_color = -1;
    GLint u_lmap_color_mix = -1, u_lmap_size_en = -1, u_audio_opacity_en = -1;
    GLint u_pos_x = -1, u_pos_y = -1, u_zoom = -1, u_rot_x = -1, u_rot_y = -1, u_rot_z = -1;
    GLint u_layer_pos = -1, u_layer_rot = -1, u_layer_scale = -1, u_layer_world_matrix = -1;
    GLint u_screen_size = -1, u_particle_stride = -1, u_total_particles = -1;
    GLint u_motion_blur_shutter = -1, u_motion_blur_samples = -1;
    GLint u_view = -1, u_proj = -1, u_ortho_proj = -1;
    GLint u_cam_tan_half_fov = -1, u_cam_dist = -1, u_cam_near = -1;
    GLint u_cam_dof_enabled = -1, u_cam_focus_dist = -1, u_cam_aperture = -1, u_cam_dof_blur_scale = -1;
    GLint u_vis_enabled = -1, u_vis_near_vanish = -1, u_vis_near_fade = -1, u_vis_far_fade = -1, u_vis_far_vanish = -1;
    GLint u_vis_far_color_fog = -1, u_vis_fog_color = -1;
    GLint u_lights_active = -1, u_ambient_color = -1, u_ambient_intensity = -1;
    GLint u_light_enabled = -1, u_light_type = -1, u_light_pos = -1, u_light_target = -1;
    GLint u_light_color = -1, u_light_intensity = -1, u_light_falloff = -1, u_light_cone = -1, u_light_feather = -1;
    GLint u_shadowlets_enabled = -1, u_shadowlets_opacity = -1, u_shadowlets_radius = -1, u_shadowlets_color = -1;
    GLint u_shadow_map_tex = -1, u_light_view_proj = -1, u_shadow_light_mask = -1, u_shadow_map_ready = -1;
};

struct ShadowMapUniformLocs {
    GLint u_light_view_proj = -1, u_pt_size = -1, u_shadowlets_radius = -1;
    GLint u_particle_size_random = -1, u_particle_opacity_random = -1;
    GLint u_lmap_color_mix = -1, u_lmap_size_en = -1, u_audio_opacity_en = -1, u_color = -1;
    GLint u_pos_x = -1, u_pos_y = -1, u_zoom = -1, u_rot_x = -1, u_rot_y = -1, u_rot_z = -1;
    GLint u_layer_pos = -1, u_layer_rot = -1, u_layer_scale = -1, u_layer_world_matrix = -1;
    GLint u_particle_stride = -1, u_total_particles = -1;
};

struct SolidPlaneUniformLocs {
    GLint u_layer_world_matrix = -1, u_view = -1, u_proj = -1, u_ortho_proj = -1, u_ortho_blend = -1, u_solid_size = -1;
    GLint u_solid_color = -1, u_solid_color2 = -1, u_solid_grad_en = -1, u_layer_opacity = -1, u_layer_glow_weight = -1;
    GLint u_use_plane_tex = -1, u_plane_tex_straight_alpha = -1, u_plane_uv_min = -1, u_plane_uv_max = -1, u_plane_tex = -1, u_plane_bright_tex = -1;
    GLint u_vis_enabled = -1, u_vis_near_vanish = -1, u_vis_near_fade = -1, u_vis_far_fade = -1, u_vis_far_vanish = -1;
    GLint u_vis_far_color_fog = -1, u_vis_fog_color = -1;
    GLint u_lights_active = -1, u_ambient_color = -1, u_ambient_intensity = -1;
    GLint u_light_enabled = -1, u_light_type = -1, u_light_pos = -1, u_light_target = -1;
    GLint u_light_color = -1, u_light_intensity = -1, u_light_falloff = -1, u_light_cone = -1, u_light_feather = -1;
};

struct MaskMatteUniformLocs {
    GLint u_layer_scene = -1, u_layer_bright = -1, u_matte_tex = -1, u_resolution = -1;
    GLint u_mask_enabled = -1, u_mask_shape = -1, u_mask_mode = -1;
    GLint u_mask_feather = -1, u_mask_expansion = -1, u_mask_opacity = -1;
    GLint u_mask_pos = -1, u_mask_scale = -1, u_mask_rot = -1;
    GLint u_mask_pt_count = -1, u_mask_pts = -1;
    GLint u_matte_mode = -1;
};

struct AdjustmentUniformLocs {
    GLint u_src_scene = -1, u_src_bright = -1;
    GLint u_adj_brightness = -1, u_adj_contrast = -1, u_adj_hue_shift = -1;
    GLint u_adj_saturation = -1, u_adj_exposure = -1, u_adj_glow_boost = -1, u_adj_opacity = -1;
};

struct BlurUniformLocs {
    GLint image = -1, horizontal = -1, u_glow_rad = -1, u_glow_mode = -1, u_white_hot_mix = -1, u_blur_tex_size = -1;
};

struct CompositeUniformLocs {
    GLint scene = -1, bloomBlur = -1, bgImage = -1, rawBright = -1, u_has_raw_bright = -1;
    GLint u_glow_mode = -1, u_glow_int = -1, u_gamma = -1, u_bg_gamma = -1;
    GLint u_use_bg = -1, u_bg_img_alpha = -1, u_bg_color = -1, u_bg_uv_min = -1, u_bg_uv_max = -1;
    GLint u_shadow_opacity = -1, u_white_hot_mix = -1, u_chroma_shift = -1;
    GLint u_bg_fit_mode = -1, u_bg_blend_mode = -1, u_comp_aspect = -1, u_img_aspect = -1, u_is_rendering_alpha = -1;
};

inline ComputeUniformLocs      g_CompLoc;
inline ParticleUniformLocs     g_PartLoc;
inline QuadParticleUniformLocs g_QuadLoc;
inline MotionBlurUniformLocs   g_MbLoc;
inline ShadowMapUniformLocs    g_ShadowLoc;
inline SolidPlaneUniformLocs   g_SolidLoc;
inline AdjustmentUniformLocs   g_AdjLoc;
inline MaskMatteUniformLocs    g_MaskMatteLoc;
inline BlurUniformLocs         g_BlurLoc;
inline CompositeUniformLocs    g_PostLoc;

inline void CacheAllShaderUniformLocations(GLuint compProg, GLuint partProg, GLuint quadProg, GLuint mbProg, GLuint shadowProg, GLuint solidProg, GLuint adjProg, GLuint maskMatteProg, GLuint blurProg, GLuint postProg) {
    auto gc = [&](const char* n) { return glGetUniformLocation(compProg, n); };
    g_CompLoc.u_layer_map_tex = gc("u_layer_map_tex"); g_CompLoc.u_layer_map_tex_b = gc("u_layer_map_tex_b"); g_CompLoc.u_layer_map_tex_c = gc("u_layer_map_tex_c");
    g_CompLoc.u_audio_fft_tex = gc("u_audio_fft_tex");
    g_CompLoc.u_lmap_slot_active = gc("u_lmap_slot_active"); g_CompLoc.u_lmap_slot_axis = gc("u_lmap_slot_axis");
    g_CompLoc.u_lmap_slot_invert = gc("u_lmap_slot_invert"); g_CompLoc.u_lmap_slot_uv_scale = gc("u_lmap_slot_uv_scale"); g_CompLoc.u_lmap_slot_uv_offset = gc("u_lmap_slot_uv_offset");
    g_CompLoc.u_lmap_active = gc("u_lmap_active"); g_CompLoc.u_lmap_axis = gc("u_lmap_axis");
    g_CompLoc.u_lmap_color_en = gc("u_lmap_color_en"); g_CompLoc.u_lmap_color_slot = gc("u_lmap_color_slot");
    g_CompLoc.u_lmap_opacity_en = gc("u_lmap_opacity_en"); g_CompLoc.u_lmap_opacity_strength = gc("u_lmap_opacity_strength");
    g_CompLoc.u_lmap_opacity_invert = gc("u_lmap_opacity_invert"); g_CompLoc.u_lmap_opacity_slot = gc("u_lmap_opacity_slot");
    g_CompLoc.u_lmap_size_en = gc("u_lmap_size_en"); g_CompLoc.u_lmap_size_strength = gc("u_lmap_size_strength"); g_CompLoc.u_lmap_size_slot = gc("u_lmap_size_slot");
    g_CompLoc.u_lmap_disp_en = gc("u_lmap_disp_en"); g_CompLoc.u_lmap_disp_bipolar = gc("u_lmap_disp_bipolar");
    g_CompLoc.u_lmap_disp_x = gc("u_lmap_disp_x"); g_CompLoc.u_lmap_disp_y = gc("u_lmap_disp_y"); g_CompLoc.u_lmap_disp_z = gc("u_lmap_disp_z"); g_CompLoc.u_lmap_disp_slot = gc("u_lmap_disp_slot");
    g_CompLoc.u_lmap_fractal_en = gc("u_lmap_fractal_en"); g_CompLoc.u_lmap_fractal_strength = gc("u_lmap_fractal_strength"); g_CompLoc.u_lmap_fractal_slot = gc("u_lmap_fractal_slot");
    g_CompLoc.u_lmap_disperse_slot = gc("u_lmap_disperse_slot");
    g_CompLoc.u_lmap_rot_en = gc("u_lmap_rot_en"); g_CompLoc.u_lmap_rot_strength = gc("u_lmap_rot_strength"); g_CompLoc.u_lmap_rot_slot = gc("u_lmap_rot_slot");
    g_CompLoc.u_lmap_twist_en = gc("u_lmap_twist_en"); g_CompLoc.u_lmap_twist_strength = gc("u_lmap_twist_strength"); g_CompLoc.u_lmap_twist_slot = gc("u_lmap_twist_slot");
    g_CompLoc.u_lmap_audio_en = gc("u_lmap_audio_en"); g_CompLoc.u_lmap_audio_strength = gc("u_lmap_audio_strength"); g_CompLoc.u_lmap_audio_slot = gc("u_lmap_audio_slot");
    g_CompLoc.u_lmap_invert_luma = gc("u_lmap_invert_luma"); g_CompLoc.u_lmap_uv_scale = gc("u_lmap_uv_scale");
    g_CompLoc.u_lmap_uv_offset_x = gc("u_lmap_uv_offset_x"); g_CompLoc.u_lmap_uv_offset_y = gc("u_lmap_uv_offset_y");
    g_CompLoc.u_disperse_amount = gc("u_disperse_amount"); g_CompLoc.u_disperse_seed = gc("u_disperse_seed"); g_CompLoc.u_disperse_lmap_strength = gc("u_disperse_lmap_strength");
    g_CompLoc.u_twist_amount = gc("u_twist_amount"); g_CompLoc.u_twist_axis = gc("u_twist_axis");
    g_CompLoc.u_kaleido_mode = gc("u_kaleido_mode"); g_CompLoc.u_kaleido_offset = gc("u_kaleido_offset");
    g_CompLoc.u_sf_enabled = gc("u_sf_enabled"); g_CompLoc.u_sf_pos = gc("u_sf_pos"); g_CompLoc.u_sf_radius = gc("u_sf_radius");
    g_CompLoc.u_sf_strength = gc("u_sf_strength"); g_CompLoc.u_sf_feather = gc("u_sf_feather");
    g_CompLoc.u_audio_map_axis = gc("u_audio_map_axis"); g_CompLoc.u_audio_freq_min = gc("u_audio_freq_min"); g_CompLoc.u_audio_freq_max = gc("u_audio_freq_max");
    g_CompLoc.u_audio_target_displace = gc("u_audio_target_displace"); g_CompLoc.u_audio_target_size = gc("u_audio_target_size");
    g_CompLoc.u_audio_target_opacity = gc("u_audio_target_opacity"); g_CompLoc.u_audio_target_disperse = gc("u_audio_target_disperse");
    g_CompLoc.u_wind_vec = gc("u_wind_vec"); g_CompLoc.u_wind_affect_disperse = gc("u_wind_affect_disperse");
    g_CompLoc.u_fluid_enabled = gc("u_fluid_enabled"); g_CompLoc.u_fluid_strength = gc("u_fluid_strength");
    g_CompLoc.u_fluid_scale = gc("u_fluid_scale"); g_CompLoc.u_fluid_speed = gc("u_fluid_speed"); g_CompLoc.u_fluid_swirl = gc("u_fluid_swirl");
    g_CompLoc.u_time_val = gc("u_time_val"); g_CompLoc.u_real_time_sec = gc("u_real_time_sec"); g_CompLoc.u_flow_speed = gc("u_flow_speed");
    g_CompLoc.current_bass = gc("current_bass");
    g_CompLoc.total_particles = gc("total_particles"); g_CompLoc.u_particle_stride = gc("u_particle_stride");
    g_CompLoc.u_fractal_flow_loop = gc("u_fractal_flow_loop"); g_CompLoc.u_fractal_loop_seconds = gc("u_fractal_loop_seconds");
    g_CompLoc.u_fractal_affect_size = gc("u_fractal_affect_size"); g_CompLoc.u_fractal_affect_opacity = gc("u_fractal_affect_opacity");
    g_CompLoc.u_fractal_disp_mode = gc("u_fractal_disp_mode"); g_CompLoc.u_reset_velocity = gc("u_reset_velocity");
    g_CompLoc.u_fractal_mode = gc("u_fractal_mode"); g_CompLoc.u_form_generation_mode = gc("u_form_generation_mode");
    g_CompLoc.u_base_jitter = gc("u_base_jitter"); g_CompLoc.u_react_jitter = gc("u_react_jitter");
    g_CompLoc.u_base_form_type = gc("u_base_form_type"); g_CompLoc.u_form_size_x = gc("u_form_size_x");
    g_CompLoc.u_form_size_y = gc("u_form_size_y"); g_CompLoc.u_form_size_z = gc("u_form_size_z");
    g_CompLoc.u_grid_x = gc("u_grid_x"); g_CompLoc.u_grid_y = gc("u_grid_y"); g_CompLoc.u_grid_z = gc("u_grid_z");
    g_CompLoc.u_form_sphere_radius = gc("u_form_sphere_radius"); g_CompLoc.u_form_sphere_hollow = gc("u_form_sphere_hollow");
    g_CompLoc.u_form_strings_density = gc("u_form_strings_density"); g_CompLoc.u_form_strings_axis = gc("u_form_strings_axis");
    g_CompLoc.u_obj_vert_count = gc("u_obj_vert_count"); g_CompLoc.u_obj_scale = gc("u_obj_scale");
    g_CompLoc.u_obj_solid_base_en = gc("u_obj_solid_base_en"); g_CompLoc.u_obj_solid_dissolve_thresh = gc("u_obj_solid_dissolve_thresh");
    g_CompLoc.u_sph_radius = gc("u_sph_radius"); g_CompLoc.u_sph_feather = gc("u_sph_feather");
    g_CompLoc.u_frac_displace = gc("u_frac_displace"); g_CompLoc.u_react_frac = gc("u_react_frac"); g_CompLoc.u_react_sph = gc("u_react_sph");
    g_CompLoc.u_noise_scale = gc("u_noise_scale"); g_CompLoc.u_flow_x = gc("u_flow_x"); g_CompLoc.u_flow_y = gc("u_flow_y"); g_CompLoc.u_flow_z = gc("u_flow_z");
    g_CompLoc.u_qmap_lut_tex = gc("u_qmap_lut_tex"); g_CompLoc.u_qmap_any_active = gc("u_qmap_any_active");
    g_CompLoc.u_qmap_color_axis = gc("u_qmap_color_axis"); g_CompLoc.u_qmap_color_strength = gc("u_qmap_color_strength");
    g_CompLoc.u_string_taper_size = gc("u_string_taper_size"); g_CompLoc.u_string_taper_opacity = gc("u_string_taper_opacity");
    g_CompLoc.u_string_taper_curve = gc("u_string_taper_curve");
    g_CompLoc.u_layer_world_matrix = gc("u_layer_world_matrix");

    auto gp = [&](const char* n) { return glGetUniformLocation(partProg, n); };
    g_PartLoc.u_sprite_tex = gp("u_sprite_tex"); g_PartLoc.u_has_sprite_tex = gp("u_has_sprite_tex");
    g_PartLoc.u_sprite_grid_cols = gp("u_sprite_grid_cols"); g_PartLoc.u_sprite_grid_rows = gp("u_sprite_grid_rows");
    g_PartLoc.u_sprite_anim_fps = gp("u_sprite_anim_fps"); g_PartLoc.u_sprite_time_mode = gp("u_sprite_time_mode"); g_PartLoc.u_sprite_time_sec = gp("u_sprite_time_sec");
    g_PartLoc.u_particle_type = gp("u_particle_type"); g_PartLoc.u_particle_feather = gp("u_particle_feather");
    g_PartLoc.u_particle_size_random = gp("u_particle_size_random"); g_PartLoc.u_particle_opacity_random = gp("u_particle_opacity_random");
    g_PartLoc.u_particle_rotation = gp("u_particle_rotation"); g_PartLoc.u_particle_rot_random = gp("u_particle_rot_random");
    g_PartLoc.u_layer_glow_weight = gp("u_layer_glow_weight"); g_PartLoc.u_ortho_blend = gp("u_ortho_blend");
    g_PartLoc.u_pt_size = gp("u_pt_size"); g_PartLoc.u_core_ratio = gp("u_core_ratio"); g_PartLoc.u_color = gp("u_color");
    g_PartLoc.u_lmap_color_mix = gp("u_lmap_color_mix"); g_PartLoc.u_lmap_size_en = gp("u_lmap_size_en"); g_PartLoc.u_audio_opacity_en = gp("u_audio_opacity_en");
    g_PartLoc.u_pos_x = gp("u_pos_x"); g_PartLoc.u_pos_y = gp("u_pos_y"); g_PartLoc.u_zoom = gp("u_zoom");
    g_PartLoc.u_rot_x = gp("u_rot_x"); g_PartLoc.u_rot_y = gp("u_rot_y"); g_PartLoc.u_rot_z = gp("u_rot_z");
    g_PartLoc.u_layer_pos = gp("u_layer_pos"); g_PartLoc.u_layer_rot = gp("u_layer_rot"); g_PartLoc.u_layer_scale = gp("u_layer_scale"); g_PartLoc.u_layer_world_matrix = gp("u_layer_world_matrix");
    g_PartLoc.u_aspect = gp("u_aspect"); g_PartLoc.u_screen_height = gp("u_screen_height");
    g_PartLoc.u_particle_stride = gp("u_particle_stride"); g_PartLoc.u_total_particles = gp("u_total_particles");
    g_PartLoc.u_view = gp("u_view"); g_PartLoc.u_proj = gp("u_proj"); g_PartLoc.u_ortho_proj = gp("u_ortho_proj");
    g_PartLoc.u_cam_tan_half_fov = gp("u_cam_tan_half_fov"); g_PartLoc.u_cam_dist = gp("u_cam_dist"); g_PartLoc.u_cam_near = gp("u_cam_near");
    g_PartLoc.u_cam_dof_enabled = gp("u_cam_dof_enabled"); g_PartLoc.u_cam_focus_dist = gp("u_cam_focus_dist");
    g_PartLoc.u_cam_aperture = gp("u_cam_aperture"); g_PartLoc.u_cam_dof_blur_scale = gp("u_cam_dof_blur_scale");
    g_PartLoc.u_vis_enabled = gp("u_vis_enabled"); g_PartLoc.u_vis_near_vanish = gp("u_vis_near_vanish");
    g_PartLoc.u_vis_near_fade = gp("u_vis_near_fade"); g_PartLoc.u_vis_far_fade = gp("u_vis_far_fade");
    g_PartLoc.u_vis_far_vanish = gp("u_vis_far_vanish"); g_PartLoc.u_vis_far_color_fog = gp("u_vis_far_color_fog");
    g_PartLoc.u_vis_fog_color = gp("u_vis_fog_color");
    g_PartLoc.u_lights_active = gp("u_lights_active"); g_PartLoc.u_ambient_color = gp("u_ambient_color"); g_PartLoc.u_ambient_intensity = gp("u_ambient_intensity");
    g_PartLoc.u_light_enabled = gp("u_light_enabled"); g_PartLoc.u_light_type = gp("u_light_type");
    g_PartLoc.u_light_pos = gp("u_light_pos"); g_PartLoc.u_light_target = gp("u_light_target");
    g_PartLoc.u_light_color = gp("u_light_color"); g_PartLoc.u_light_intensity = gp("u_light_intensity");
    g_PartLoc.u_light_falloff = gp("u_light_falloff"); g_PartLoc.u_light_cone = gp("u_light_cone"); g_PartLoc.u_light_feather = gp("u_light_feather");
    g_PartLoc.u_shadowlets_enabled = gp("u_shadowlets_enabled"); g_PartLoc.u_shadowlets_opacity = gp("u_shadowlets_opacity");
    g_PartLoc.u_shadowlets_radius = gp("u_shadowlets_radius"); g_PartLoc.u_shadowlets_color = gp("u_shadowlets_color");
    g_PartLoc.u_shadow_map_tex = gp("u_shadow_map_tex"); g_PartLoc.u_light_view_proj = gp("u_light_view_proj");
    g_PartLoc.u_shadow_light_mask = gp("u_shadow_light_mask"); g_PartLoc.u_shadow_map_ready = gp("u_shadow_map_ready");

    auto gq = [&](const char* n) { return glGetUniformLocation(quadProg, n); };
    g_QuadLoc.u_sprite_tex = gq("u_sprite_tex"); g_QuadLoc.u_has_sprite_tex = gq("u_has_sprite_tex");
    g_QuadLoc.u_sprite_grid_cols = gq("u_sprite_grid_cols"); g_QuadLoc.u_sprite_grid_rows = gq("u_sprite_grid_rows");
    g_QuadLoc.u_sprite_anim_fps = gq("u_sprite_anim_fps"); g_QuadLoc.u_sprite_time_mode = gq("u_sprite_time_mode"); g_QuadLoc.u_sprite_time_sec = gq("u_sprite_time_sec");
    g_QuadLoc.u_particle_feather = gq("u_particle_feather"); g_QuadLoc.u_layer_glow_weight = gq("u_layer_glow_weight");
    g_QuadLoc.u_polygon_orient_to_camera = gq("u_polygon_orient_to_camera");
    g_QuadLoc.u_polygon_double_sided_lighting = gq("u_polygon_double_sided_lighting");
    g_QuadLoc.u_pt_rot = gq("u_pt_rot"); g_QuadLoc.u_pt_rot_rand = gq("u_pt_rot_rand");
    g_QuadLoc.u_pt_rot_speed = gq("u_pt_rot_speed"); g_QuadLoc.u_time_sec = gq("u_time_sec");
    g_QuadLoc.u_motion_blur_enabled = gq("u_motion_blur_enabled"); g_QuadLoc.u_motion_blur_shutter = gq("u_motion_blur_shutter");
    g_QuadLoc.u_motion_blur_samples = gq("u_motion_blur_samples"); g_QuadLoc.u_frame_dt_sec = gq("u_frame_dt_sec");
    g_QuadLoc.u_particle_size_random = gq("u_particle_size_random"); g_QuadLoc.u_particle_opacity_random = gq("u_particle_opacity_random");
    g_QuadLoc.u_ortho_blend = gq("u_ortho_blend"); g_QuadLoc.u_pt_size = gq("u_pt_size"); g_QuadLoc.u_color = gq("u_color");
    g_QuadLoc.u_lmap_color_mix = gq("u_lmap_color_mix"); g_QuadLoc.u_lmap_size_en = gq("u_lmap_size_en"); g_QuadLoc.u_audio_opacity_en = gq("u_audio_opacity_en");
    g_QuadLoc.u_pos_x = gq("u_pos_x"); g_QuadLoc.u_pos_y = gq("u_pos_y"); g_QuadLoc.u_zoom = gq("u_zoom");
    g_QuadLoc.u_rot_x = gq("u_rot_x"); g_QuadLoc.u_rot_y = gq("u_rot_y"); g_QuadLoc.u_rot_z = gq("u_rot_z");
    g_QuadLoc.u_layer_pos = gq("u_layer_pos"); g_QuadLoc.u_layer_rot = gq("u_layer_rot"); g_QuadLoc.u_layer_scale = gq("u_layer_scale"); g_QuadLoc.u_layer_world_matrix = gq("u_layer_world_matrix");
    g_QuadLoc.u_screen_height = gq("u_screen_height"); g_QuadLoc.u_particle_stride = gq("u_particle_stride"); g_QuadLoc.u_total_particles = gq("u_total_particles");
    g_QuadLoc.u_view = gq("u_view"); g_QuadLoc.u_proj = gq("u_proj"); g_QuadLoc.u_ortho_proj = gq("u_ortho_proj");
    g_QuadLoc.u_cam_pos = gq("u_cam_pos"); g_QuadLoc.u_cam_right = gq("u_cam_right"); g_QuadLoc.u_cam_up = gq("u_cam_up"); g_QuadLoc.u_cam_forward = gq("u_cam_forward");
    g_QuadLoc.u_cam_tan_half_fov = gq("u_cam_tan_half_fov"); g_QuadLoc.u_cam_dist = gq("u_cam_dist"); g_QuadLoc.u_cam_near = gq("u_cam_near");
    g_QuadLoc.u_cam_dof_enabled = gq("u_cam_dof_enabled"); g_QuadLoc.u_cam_focus_dist = gq("u_cam_focus_dist");
    g_QuadLoc.u_cam_aperture = gq("u_cam_aperture"); g_QuadLoc.u_cam_dof_blur_scale = gq("u_cam_dof_blur_scale");
    g_QuadLoc.u_vis_enabled = gq("u_vis_enabled"); g_QuadLoc.u_vis_near_vanish = gq("u_vis_near_vanish");
    g_QuadLoc.u_vis_near_fade = gq("u_vis_near_fade"); g_QuadLoc.u_vis_far_fade = gq("u_vis_far_fade");
    g_QuadLoc.u_vis_far_vanish = gq("u_vis_far_vanish"); g_QuadLoc.u_vis_far_color_fog = gq("u_vis_far_color_fog");
    g_QuadLoc.u_vis_fog_color = gq("u_vis_fog_color");
    g_QuadLoc.u_lights_active = gq("u_lights_active"); g_QuadLoc.u_ambient_color = gq("u_ambient_color"); g_QuadLoc.u_ambient_intensity = gq("u_ambient_intensity");
    g_QuadLoc.u_light_enabled = gq("u_light_enabled"); g_QuadLoc.u_light_type = gq("u_light_type");
    g_QuadLoc.u_light_pos = gq("u_light_pos"); g_QuadLoc.u_light_target = gq("u_light_target");
    g_QuadLoc.u_light_color = gq("u_light_color"); g_QuadLoc.u_light_intensity = gq("u_light_intensity");
    g_QuadLoc.u_light_falloff = gq("u_light_falloff"); g_QuadLoc.u_light_cone = gq("u_light_cone"); g_QuadLoc.u_light_feather = gq("u_light_feather");
    g_QuadLoc.u_shadowlets_enabled = gq("u_shadowlets_enabled"); g_QuadLoc.u_shadowlets_opacity = gq("u_shadowlets_opacity");
    g_QuadLoc.u_shadowlets_radius = gq("u_shadowlets_radius"); g_QuadLoc.u_shadowlets_color = gq("u_shadowlets_color");
    g_QuadLoc.u_shadow_map_tex = gq("u_shadow_map_tex"); g_QuadLoc.u_light_view_proj = gq("u_light_view_proj");
    g_QuadLoc.u_shadow_light_mask = gq("u_shadow_light_mask"); g_QuadLoc.u_shadow_map_ready = gq("u_shadow_map_ready");

    auto gm = [&](const char* n) { return glGetUniformLocation(mbProg, n); };
    g_MbLoc.u_sprite_tex = gm("u_sprite_tex"); g_MbLoc.u_has_sprite_tex = gm("u_has_sprite_tex");
    g_MbLoc.u_sprite_grid_cols = gm("u_sprite_grid_cols"); g_MbLoc.u_sprite_grid_rows = gm("u_sprite_grid_rows");
    g_MbLoc.u_sprite_anim_fps = gm("u_sprite_anim_fps"); g_MbLoc.u_sprite_time_mode = gm("u_sprite_time_mode"); g_MbLoc.u_sprite_time_sec = gm("u_sprite_time_sec");
    g_MbLoc.u_particle_type = gm("u_particle_type"); g_MbLoc.u_particle_feather = gm("u_particle_feather");
    g_MbLoc.u_particle_size_random = gm("u_particle_size_random"); g_MbLoc.u_particle_opacity_random = gm("u_particle_opacity_random");
    g_MbLoc.u_particle_rotation = gm("u_particle_rotation"); g_MbLoc.u_particle_rot_random = gm("u_particle_rot_random");
    g_MbLoc.u_layer_glow_weight = gm("u_layer_glow_weight"); g_MbLoc.u_ortho_blend = gm("u_ortho_blend");
    g_MbLoc.u_pt_size = gm("u_pt_size"); g_MbLoc.u_core_ratio = gm("u_core_ratio"); g_MbLoc.u_color = gm("u_color");
    g_MbLoc.u_lmap_color_mix = gm("u_lmap_color_mix"); g_MbLoc.u_lmap_size_en = gm("u_lmap_size_en"); g_MbLoc.u_audio_opacity_en = gm("u_audio_opacity_en");
    g_MbLoc.u_pos_x = gm("u_pos_x"); g_MbLoc.u_pos_y = gm("u_pos_y"); g_MbLoc.u_zoom = gm("u_zoom");
    g_MbLoc.u_rot_x = gm("u_rot_x"); g_MbLoc.u_rot_y = gm("u_rot_y"); g_MbLoc.u_rot_z = gm("u_rot_z");
    g_MbLoc.u_layer_pos = gm("u_layer_pos"); g_MbLoc.u_layer_rot = gm("u_layer_rot"); g_MbLoc.u_layer_scale = gm("u_layer_scale"); g_MbLoc.u_layer_world_matrix = gm("u_layer_world_matrix");
    g_MbLoc.u_screen_size = gm("u_screen_size"); g_MbLoc.u_particle_stride = gm("u_particle_stride"); g_MbLoc.u_total_particles = gm("u_total_particles");
    g_MbLoc.u_motion_blur_shutter = gm("u_motion_blur_shutter"); g_MbLoc.u_motion_blur_samples = gm("u_motion_blur_samples");
    g_MbLoc.u_view = gm("u_view"); g_MbLoc.u_proj = gm("u_proj"); g_MbLoc.u_ortho_proj = gm("u_ortho_proj");
    g_MbLoc.u_cam_tan_half_fov = gm("u_cam_tan_half_fov"); g_MbLoc.u_cam_dist = gm("u_cam_dist"); g_MbLoc.u_cam_near = gm("u_cam_near");
    g_MbLoc.u_cam_dof_enabled = gm("u_cam_dof_enabled"); g_MbLoc.u_cam_focus_dist = gm("u_cam_focus_dist");
    g_MbLoc.u_cam_aperture = gm("u_cam_aperture"); g_MbLoc.u_cam_dof_blur_scale = gm("u_cam_dof_blur_scale");
    g_MbLoc.u_vis_enabled = gm("u_vis_enabled"); g_MbLoc.u_vis_near_vanish = gm("u_vis_near_vanish");
    g_MbLoc.u_vis_near_fade = gm("u_vis_near_fade"); g_MbLoc.u_vis_far_fade = gm("u_vis_far_fade");
    g_MbLoc.u_vis_far_vanish = gm("u_vis_far_vanish"); g_MbLoc.u_vis_far_color_fog = gm("u_vis_far_color_fog");
    g_MbLoc.u_vis_fog_color = gm("u_vis_fog_color");
    g_MbLoc.u_lights_active = gm("u_lights_active"); g_MbLoc.u_ambient_color = gm("u_ambient_color"); g_MbLoc.u_ambient_intensity = gm("u_ambient_intensity");
    g_MbLoc.u_light_enabled = gm("u_light_enabled"); g_MbLoc.u_light_type = gm("u_light_type");
    g_MbLoc.u_light_pos = gm("u_light_pos"); g_MbLoc.u_light_target = gm("u_light_target");
    g_MbLoc.u_light_color = gm("u_light_color"); g_MbLoc.u_light_intensity = gm("u_light_intensity");
    g_MbLoc.u_light_falloff = gm("u_light_falloff"); g_MbLoc.u_light_cone = gm("u_light_cone"); g_MbLoc.u_light_feather = gm("u_light_feather");
    g_MbLoc.u_shadowlets_enabled = gm("u_shadowlets_enabled"); g_MbLoc.u_shadowlets_opacity = gm("u_shadowlets_opacity");
    g_MbLoc.u_shadowlets_radius = gm("u_shadowlets_radius"); g_MbLoc.u_shadowlets_color = gm("u_shadowlets_color");
    g_MbLoc.u_shadow_map_tex = gm("u_shadow_map_tex"); g_MbLoc.u_light_view_proj = gm("u_light_view_proj");
    g_MbLoc.u_shadow_light_mask = gm("u_shadow_light_mask"); g_MbLoc.u_shadow_map_ready = gm("u_shadow_map_ready");

    auto gs = [&](const char* n) { return glGetUniformLocation(shadowProg, n); };
    g_ShadowLoc.u_light_view_proj = gs("u_light_view_proj"); g_ShadowLoc.u_pt_size = gs("u_pt_size");
    g_ShadowLoc.u_shadowlets_radius = gs("u_shadowlets_radius");
    g_ShadowLoc.u_particle_size_random = gs("u_particle_size_random"); g_ShadowLoc.u_particle_opacity_random = gs("u_particle_opacity_random");
    g_ShadowLoc.u_lmap_color_mix = gs("u_lmap_color_mix"); g_ShadowLoc.u_lmap_size_en = gs("u_lmap_size_en");
    g_ShadowLoc.u_audio_opacity_en = gs("u_audio_opacity_en"); g_ShadowLoc.u_color = gs("u_color");
    g_ShadowLoc.u_pos_x = gs("u_pos_x"); g_ShadowLoc.u_pos_y = gs("u_pos_y"); g_ShadowLoc.u_zoom = gs("u_zoom");
    g_ShadowLoc.u_rot_x = gs("u_rot_x"); g_ShadowLoc.u_rot_y = gs("u_rot_y"); g_ShadowLoc.u_rot_z = gs("u_rot_z");
    g_ShadowLoc.u_layer_pos = gs("u_layer_pos"); g_ShadowLoc.u_layer_rot = gs("u_layer_rot"); g_ShadowLoc.u_layer_scale = gs("u_layer_scale"); g_ShadowLoc.u_layer_world_matrix = gs("u_layer_world_matrix");
    g_ShadowLoc.u_particle_stride = gs("u_particle_stride"); g_ShadowLoc.u_total_particles = gs("u_total_particles");

    auto gsol = [&](const char* n) { return glGetUniformLocation(solidProg, n); };
    g_SolidLoc.u_layer_world_matrix = gsol("u_layer_world_matrix"); g_SolidLoc.u_view = gsol("u_view");
    g_SolidLoc.u_proj = gsol("u_proj"); g_SolidLoc.u_ortho_proj = gsol("u_ortho_proj");
    g_SolidLoc.u_ortho_blend = gsol("u_ortho_blend"); g_SolidLoc.u_solid_size = gsol("u_solid_size");
    g_SolidLoc.u_solid_color = gsol("u_solid_color"); g_SolidLoc.u_solid_color2 = gsol("u_solid_color2");
    g_SolidLoc.u_solid_grad_en = gsol("u_solid_grad_en"); g_SolidLoc.u_layer_opacity = gsol("u_layer_opacity");
    g_SolidLoc.u_layer_glow_weight = gsol("u_layer_glow_weight");
    g_SolidLoc.u_use_plane_tex = gsol("u_use_plane_tex"); g_SolidLoc.u_plane_tex_straight_alpha = gsol("u_plane_tex_straight_alpha");
    g_SolidLoc.u_plane_uv_min = gsol("u_plane_uv_min"); g_SolidLoc.u_plane_uv_max = gsol("u_plane_uv_max");
    g_SolidLoc.u_plane_tex = gsol("u_plane_tex"); g_SolidLoc.u_plane_bright_tex = gsol("u_plane_bright_tex");
    g_SolidLoc.u_vis_enabled = gsol("u_vis_enabled"); g_SolidLoc.u_vis_near_vanish = gsol("u_vis_near_vanish");
    g_SolidLoc.u_vis_near_fade = gsol("u_vis_near_fade"); g_SolidLoc.u_vis_far_fade = gsol("u_vis_far_fade");
    g_SolidLoc.u_vis_far_vanish = gsol("u_vis_far_vanish"); g_SolidLoc.u_vis_far_color_fog = gsol("u_vis_far_color_fog");
    g_SolidLoc.u_vis_fog_color = gsol("u_vis_fog_color");
    g_SolidLoc.u_lights_active = gsol("u_lights_active"); g_SolidLoc.u_ambient_color = gsol("u_ambient_color");
    g_SolidLoc.u_ambient_intensity = gsol("u_ambient_intensity"); g_SolidLoc.u_light_enabled = gsol("u_light_enabled");
    g_SolidLoc.u_light_type = gsol("u_light_type"); g_SolidLoc.u_light_pos = gsol("u_light_pos");
    g_SolidLoc.u_light_target = gsol("u_light_target"); g_SolidLoc.u_light_color = gsol("u_light_color");
    g_SolidLoc.u_light_intensity = gsol("u_light_intensity"); g_SolidLoc.u_light_falloff = gsol("u_light_falloff");
    g_SolidLoc.u_light_cone = gsol("u_light_cone"); g_SolidLoc.u_light_feather = gsol("u_light_feather");

    auto gadj = [&](const char* n) { return glGetUniformLocation(adjProg, n); };
    g_AdjLoc.u_src_scene = gadj("u_src_scene"); g_AdjLoc.u_src_bright = gadj("u_src_bright");
    g_AdjLoc.u_adj_brightness = gadj("u_adj_brightness"); g_AdjLoc.u_adj_contrast = gadj("u_adj_contrast");
    g_AdjLoc.u_adj_hue_shift = gadj("u_adj_hue_shift"); g_AdjLoc.u_adj_saturation = gadj("u_adj_saturation");
    g_AdjLoc.u_adj_exposure = gadj("u_adj_exposure"); g_AdjLoc.u_adj_glow_boost = gadj("u_adj_glow_boost");
    g_AdjLoc.u_adj_opacity = gadj("u_adj_opacity");

    auto gmm = [&](const char* n) { return glGetUniformLocation(maskMatteProg, n); };
    g_MaskMatteLoc.u_layer_scene = gmm("u_layer_scene"); g_MaskMatteLoc.u_layer_bright = gmm("u_layer_bright");
    g_MaskMatteLoc.u_matte_tex = gmm("u_matte_tex"); g_MaskMatteLoc.u_resolution = gmm("u_resolution");
    g_MaskMatteLoc.u_mask_enabled = gmm("u_mask_enabled"); g_MaskMatteLoc.u_mask_shape = gmm("u_mask_shape");
    g_MaskMatteLoc.u_mask_mode = gmm("u_mask_mode"); g_MaskMatteLoc.u_mask_feather = gmm("u_mask_feather");
    g_MaskMatteLoc.u_mask_expansion = gmm("u_mask_expansion"); g_MaskMatteLoc.u_mask_opacity = gmm("u_mask_opacity");
    g_MaskMatteLoc.u_mask_pos = gmm("u_mask_pos"); g_MaskMatteLoc.u_mask_scale = gmm("u_mask_scale");
    g_MaskMatteLoc.u_mask_rot = gmm("u_mask_rot"); g_MaskMatteLoc.u_mask_pt_count = gmm("u_mask_pt_count");
    g_MaskMatteLoc.u_mask_pts = gmm("u_mask_pts"); g_MaskMatteLoc.u_matte_mode = gmm("u_matte_mode");

    auto gb = [&](const char* n) { return glGetUniformLocation(blurProg, n); };
    g_BlurLoc.image = gb("image"); g_BlurLoc.horizontal = gb("horizontal");
    g_BlurLoc.u_glow_rad = gb("u_glow_rad"); g_BlurLoc.u_glow_mode = gb("u_glow_mode");
    g_BlurLoc.u_white_hot_mix = gb("u_white_hot_mix"); g_BlurLoc.u_blur_tex_size = gb("u_blur_tex_size");

    auto gpo = [&](const char* n) { return glGetUniformLocation(postProg, n); };
    g_PostLoc.scene = gpo("scene"); g_PostLoc.bloomBlur = gpo("bloomBlur"); g_PostLoc.bgImage = gpo("bgImage");
    g_PostLoc.rawBright = gpo("rawBright"); g_PostLoc.u_has_raw_bright = gpo("u_has_raw_bright");
    g_PostLoc.u_glow_mode = gpo("u_glow_mode"); g_PostLoc.u_glow_int = gpo("u_glow_int");
    g_PostLoc.u_gamma = gpo("u_gamma"); g_PostLoc.u_bg_gamma = gpo("u_bg_gamma");
    g_PostLoc.u_use_bg = gpo("u_use_bg"); g_PostLoc.u_bg_img_alpha = gpo("u_bg_img_alpha");
    g_PostLoc.u_bg_color = gpo("u_bg_color"); g_PostLoc.u_bg_uv_min = gpo("u_bg_uv_min"); g_PostLoc.u_bg_uv_max = gpo("u_bg_uv_max");
    g_PostLoc.u_shadow_opacity = gpo("u_shadow_opacity"); g_PostLoc.u_white_hot_mix = gpo("u_white_hot_mix");
    g_PostLoc.u_chroma_shift = gpo("u_chroma_shift"); g_PostLoc.u_bg_fit_mode = gpo("u_bg_fit_mode");
    g_PostLoc.u_bg_blend_mode = gpo("u_bg_blend_mode"); g_PostLoc.u_comp_aspect = gpo("u_comp_aspect");
    g_PostLoc.u_img_aspect = gpo("u_img_aspect"); g_PostLoc.u_is_rendering_alpha = gpo("u_is_rendering_alpha");
}

// ====================================================================================
// --- 11단계: Per-Layer Effect Pipeline Uniform Location 캐시 ---
// ====================================================================================
struct FxColorCorrLocs {
    GLint u_src_scene = -1, u_src_bright = -1;
    GLint u_cc_exposure = -1, u_cc_brightness = -1, u_cc_contrast = -1, u_cc_saturation = -1;
    GLint u_cc_hue = -1, u_cc_temp = -1, u_cc_tint = -1;
    GLint u_cc_black = -1, u_cc_white = -1, u_cc_gamma = -1;
};
struct FxGaussBlurLocs {
    GLint u_src_scene = -1, u_src_bright = -1, u_resolution = -1;
    GLint u_horizontal = -1, u_radius = -1, u_edge_repeat = -1, u_single_tex_mode = -1, u_optical_mode = -1;
};
struct FxDirBlurLocs {
    GLint u_src_scene = -1, u_src_bright = -1, u_resolution = -1;
    GLint u_mode = -1, u_amount = -1, u_angle_rad = -1, u_center = -1, u_samples = -1;
};
struct FxGlowExtLocs {
    GLint u_src_scene = -1, u_threshold = -1, u_tint = -1;
};
struct FxGlowCompLocs {
    GLint u_src_scene = -1, u_src_bright = -1, u_glow_tex = -1;
    GLint u_intensity = -1, u_blend_mode = -1, u_glow_mode = -1;
    GLint u_shadow_opacity = -1, u_white_hot_mix = -1, u_chroma_shift = -1, u_tint = -1;
};

struct ObjSolidMeshLocs {
    GLint u_layer_world_matrix = -1, u_view = -1, u_proj = -1, u_ortho_proj = -1, u_ortho_blend = -1, u_obj_scale = -1;
    GLint u_color = -1, u_layer_opacity = -1, u_layer_glow_weight = -1, u_cam_pos = -1;
    GLint u_disperse_amount = -1, u_disperse_seed = -1, u_disperse_lmap_strength = -1;
    GLint u_frac_displace = -1, u_react_frac = -1, u_current_bass = -1, u_solid_dissolve_thresh = -1;
    GLint u_layer_map_tex = -1, u_layer_map_tex_b = -1, u_layer_map_tex_c = -1;
    GLint u_lmap_slot_active = -1, u_lmap_slot_axis = -1, u_lmap_slot_invert = -1, u_lmap_slot_uv_scale = -1, u_lmap_slot_uv_offset = -1;
    GLint u_lmap_color_en = -1, u_lmap_color_mix = -1, u_lmap_color_slot = -1;
    GLint u_lmap_opacity_en = -1, u_lmap_opacity_strength = -1, u_lmap_opacity_invert = -1, u_lmap_opacity_slot = -1;
    GLint u_lmap_disperse_slot = -1;
    GLint u_lights_active = -1, u_ambient_color = -1, u_ambient_intensity = -1;
    GLint u_light_enabled = -1, u_light_type = -1, u_light_pos = -1, u_light_target = -1;
    GLint u_light_color = -1, u_light_intensity = -1, u_light_falloff = -1, u_light_cone = -1, u_light_feather = -1;
    GLint u_shadowlets_enabled = -1, u_shadowlets_opacity = -1, u_shadowlets_radius = -1, u_shadowlets_color = -1;
    GLint u_shadow_map_tex = -1, u_light_view_proj = -1, u_shadow_light_mask = -1, u_shadow_map_ready = -1;
    GLint u_vis_enabled = -1, u_vis_near_vanish = -1, u_vis_near_fade = -1, u_vis_far_fade = -1, u_vis_far_vanish = -1;
    GLint u_vis_far_color_fog = -1, u_vis_fog_color = -1;
};
inline ObjSolidMeshLocs g_ObjSolidLoc;
struct FxChromaLocs {
    GLint u_src_scene = -1, u_src_bright = -1, u_resolution = -1;
    GLint u_amount = -1, u_mode = -1, u_angle_rad = -1;
};
struct FxTurbLocs {
    GLint u_src_scene = -1, u_src_bright = -1, u_resolution = -1;
    GLint u_amount = -1, u_size = -1, u_evolution = -1, u_glitch_amount = -1, u_scanlines = -1, u_time_sec = -1;
};
struct FxDmapLocs {
    GLint u_src_scene = -1, u_src_bright = -1, u_disp_map = -1, u_has_disp_map = -1;
    GLint u_resolution = -1, u_channel_mode = -1, u_max_h = -1, u_max_v = -1;
};

inline FxColorCorrLocs g_FxCcLoc;
inline FxGaussBlurLocs g_FxGaussLoc;
inline FxDirBlurLocs   g_FxDirBlurLoc;
inline FxGlowExtLocs   g_FxGlowExtLoc;
inline FxGlowCompLocs  g_FxGlowCompLoc;
inline FxChromaLocs    g_FxChromaLoc;
inline FxTurbLocs      g_FxTurbLoc;
inline FxDmapLocs      g_FxDmapLoc;

inline void CacheStage11FxUniformLocations(
    GLuint ccProg, GLuint gaussProg, GLuint dirProg,
    GLuint glowExtProg, GLuint glowCompProg,
    GLuint chromaProg, GLuint turbProg, GLuint dmapProg)
{
    auto gcc = [&](const char* n) { return glGetUniformLocation(ccProg, n); };
    g_FxCcLoc.u_src_scene = gcc("u_src_scene"); g_FxCcLoc.u_src_bright = gcc("u_src_bright");
    g_FxCcLoc.u_cc_exposure = gcc("u_cc_exposure"); g_FxCcLoc.u_cc_brightness = gcc("u_cc_brightness");
    g_FxCcLoc.u_cc_contrast = gcc("u_cc_contrast"); g_FxCcLoc.u_cc_saturation = gcc("u_cc_saturation");
    g_FxCcLoc.u_cc_hue = gcc("u_cc_hue"); g_FxCcLoc.u_cc_temp = gcc("u_cc_temp"); g_FxCcLoc.u_cc_tint = gcc("u_cc_tint");
    g_FxCcLoc.u_cc_black = gcc("u_cc_black"); g_FxCcLoc.u_cc_white = gcc("u_cc_white"); g_FxCcLoc.u_cc_gamma = gcc("u_cc_gamma");

    auto gg = [&](const char* n) { return glGetUniformLocation(gaussProg, n); };
    g_FxGaussLoc.u_src_scene = gg("u_src_scene"); g_FxGaussLoc.u_src_bright = gg("u_src_bright");
    g_FxGaussLoc.u_resolution = gg("u_resolution"); g_FxGaussLoc.u_horizontal = gg("u_horizontal");
    g_FxGaussLoc.u_radius = gg("u_radius"); g_FxGaussLoc.u_edge_repeat = gg("u_edge_repeat");
    g_FxGaussLoc.u_single_tex_mode = gg("u_single_tex_mode"); g_FxGaussLoc.u_optical_mode = gg("u_optical_mode");

    auto gd = [&](const char* n) { return glGetUniformLocation(dirProg, n); };
    g_FxDirBlurLoc.u_src_scene = gd("u_src_scene"); g_FxDirBlurLoc.u_src_bright = gd("u_src_bright");
    g_FxDirBlurLoc.u_resolution = gd("u_resolution"); g_FxDirBlurLoc.u_mode = gd("u_mode");
    g_FxDirBlurLoc.u_amount = gd("u_amount"); g_FxDirBlurLoc.u_angle_rad = gd("u_angle_rad");
    g_FxDirBlurLoc.u_center = gd("u_center"); g_FxDirBlurLoc.u_samples = gd("u_samples");

    auto gge = [&](const char* n) { return glGetUniformLocation(glowExtProg, n); };
    g_FxGlowExtLoc.u_src_scene = gge("u_src_scene"); g_FxGlowExtLoc.u_threshold = gge("u_threshold");
    g_FxGlowExtLoc.u_tint = gge("u_tint");

    auto ggc = [&](const char* n) { return glGetUniformLocation(glowCompProg, n); };
    g_FxGlowCompLoc.u_src_scene = ggc("u_src_scene"); g_FxGlowCompLoc.u_src_bright = ggc("u_src_bright");
    g_FxGlowCompLoc.u_glow_tex = ggc("u_glow_tex"); g_FxGlowCompLoc.u_intensity = ggc("u_intensity");
    g_FxGlowCompLoc.u_blend_mode = ggc("u_blend_mode"); g_FxGlowCompLoc.u_glow_mode = ggc("u_glow_mode");
    g_FxGlowCompLoc.u_shadow_opacity = ggc("u_shadow_opacity"); g_FxGlowCompLoc.u_white_hot_mix = ggc("u_white_hot_mix");
    g_FxGlowCompLoc.u_chroma_shift = ggc("u_chroma_shift"); g_FxGlowCompLoc.u_tint = ggc("u_tint");

    auto gch = [&](const char* n) { return glGetUniformLocation(chromaProg, n); };
    g_FxChromaLoc.u_src_scene = gch("u_src_scene"); g_FxChromaLoc.u_src_bright = gch("u_src_bright");
    g_FxChromaLoc.u_resolution = gch("u_resolution"); g_FxChromaLoc.u_amount = gch("u_amount");
    g_FxChromaLoc.u_mode = gch("u_mode"); g_FxChromaLoc.u_angle_rad = gch("u_angle_rad");

    auto gt = [&](const char* n) { return glGetUniformLocation(turbProg, n); };
    g_FxTurbLoc.u_src_scene = gt("u_src_scene"); g_FxTurbLoc.u_src_bright = gt("u_src_bright");
    g_FxTurbLoc.u_resolution = gt("u_resolution"); g_FxTurbLoc.u_amount = gt("u_amount");
    g_FxTurbLoc.u_size = gt("u_size"); g_FxTurbLoc.u_evolution = gt("u_evolution");
    g_FxTurbLoc.u_glitch_amount = gt("u_glitch_amount"); g_FxTurbLoc.u_scanlines = gt("u_scanlines");
    g_FxTurbLoc.u_time_sec = gt("u_time_sec");

    auto gdm = [&](const char* n) { return glGetUniformLocation(dmapProg, n); };
    g_FxDmapLoc.u_src_scene = gdm("u_src_scene"); g_FxDmapLoc.u_src_bright = gdm("u_src_bright");
    g_FxDmapLoc.u_disp_map = gdm("u_disp_map"); g_FxDmapLoc.u_has_disp_map = gdm("u_has_disp_map");
    g_FxDmapLoc.u_resolution = gdm("u_resolution"); g_FxDmapLoc.u_channel_mode = gdm("u_channel_mode");
    g_FxDmapLoc.u_max_h = gdm("u_max_h"); g_FxDmapLoc.u_max_v = gdm("u_max_v");
}

inline void CacheObjSolidMeshUniformLocations(GLuint prog) {
    auto go = [&](const char* n) { return glGetUniformLocation(prog, n); };
    g_ObjSolidLoc.u_layer_world_matrix = go("u_layer_world_matrix"); g_ObjSolidLoc.u_view = go("u_view");
    g_ObjSolidLoc.u_proj = go("u_proj"); g_ObjSolidLoc.u_ortho_proj = go("u_ortho_proj");
    g_ObjSolidLoc.u_ortho_blend = go("u_ortho_blend"); g_ObjSolidLoc.u_obj_scale = go("u_obj_scale");
    g_ObjSolidLoc.u_color = go("u_color"); g_ObjSolidLoc.u_layer_opacity = go("u_layer_opacity");
    g_ObjSolidLoc.u_layer_glow_weight = go("u_layer_glow_weight"); g_ObjSolidLoc.u_cam_pos = go("u_cam_pos");
    g_ObjSolidLoc.u_disperse_amount = go("u_disperse_amount"); g_ObjSolidLoc.u_disperse_seed = go("u_disperse_seed");
    g_ObjSolidLoc.u_disperse_lmap_strength = go("u_disperse_lmap_strength");
    g_ObjSolidLoc.u_frac_displace = go("u_frac_displace"); g_ObjSolidLoc.u_react_frac = go("u_react_frac");
    g_ObjSolidLoc.u_current_bass = go("u_current_bass"); g_ObjSolidLoc.u_solid_dissolve_thresh = go("u_solid_dissolve_thresh");
    g_ObjSolidLoc.u_layer_map_tex = go("u_layer_map_tex"); g_ObjSolidLoc.u_layer_map_tex_b = go("u_layer_map_tex_b");
    g_ObjSolidLoc.u_layer_map_tex_c = go("u_layer_map_tex_c");
    g_ObjSolidLoc.u_lmap_slot_active = go("u_lmap_slot_active"); g_ObjSolidLoc.u_lmap_slot_axis = go("u_lmap_slot_axis");
    g_ObjSolidLoc.u_lmap_slot_invert = go("u_lmap_slot_invert"); g_ObjSolidLoc.u_lmap_slot_uv_scale = go("u_lmap_slot_uv_scale");
    g_ObjSolidLoc.u_lmap_slot_uv_offset = go("u_lmap_slot_uv_offset");
    g_ObjSolidLoc.u_lmap_color_en = go("u_lmap_color_en"); g_ObjSolidLoc.u_lmap_color_mix = go("u_lmap_color_mix");
    g_ObjSolidLoc.u_lmap_color_slot = go("u_lmap_color_slot");
    g_ObjSolidLoc.u_lmap_opacity_en = go("u_lmap_opacity_en"); g_ObjSolidLoc.u_lmap_opacity_strength = go("u_lmap_opacity_strength");
    g_ObjSolidLoc.u_lmap_opacity_invert = go("u_lmap_opacity_invert"); g_ObjSolidLoc.u_lmap_opacity_slot = go("u_lmap_opacity_slot");
    g_ObjSolidLoc.u_lmap_disperse_slot = go("u_lmap_disperse_slot");
    g_ObjSolidLoc.u_lights_active = go("u_lights_active"); g_ObjSolidLoc.u_ambient_color = go("u_ambient_color");
    g_ObjSolidLoc.u_ambient_intensity = go("u_ambient_intensity"); g_ObjSolidLoc.u_light_enabled = go("u_light_enabled");
    g_ObjSolidLoc.u_light_type = go("u_light_type"); g_ObjSolidLoc.u_light_pos = go("u_light_pos");
    g_ObjSolidLoc.u_light_target = go("u_light_target"); g_ObjSolidLoc.u_light_color = go("u_light_color");
    g_ObjSolidLoc.u_light_intensity = go("u_light_intensity"); g_ObjSolidLoc.u_light_falloff = go("u_light_falloff");
    g_ObjSolidLoc.u_light_cone = go("u_light_cone"); g_ObjSolidLoc.u_light_feather = go("u_light_feather");
    g_ObjSolidLoc.u_shadowlets_enabled = go("u_shadowlets_enabled"); g_ObjSolidLoc.u_shadowlets_opacity = go("u_shadowlets_opacity");
    g_ObjSolidLoc.u_shadowlets_radius = go("u_shadowlets_radius"); g_ObjSolidLoc.u_shadowlets_color = go("u_shadowlets_color");
    g_ObjSolidLoc.u_shadow_map_tex = go("u_shadow_map_tex"); g_ObjSolidLoc.u_light_view_proj = go("u_light_view_proj");
    g_ObjSolidLoc.u_shadow_light_mask = go("u_shadow_light_mask"); g_ObjSolidLoc.u_shadow_map_ready = go("u_shadow_map_ready");
    g_ObjSolidLoc.u_vis_enabled = go("u_vis_enabled"); g_ObjSolidLoc.u_vis_near_vanish = go("u_vis_near_vanish");
    g_ObjSolidLoc.u_vis_near_fade = go("u_vis_near_fade"); g_ObjSolidLoc.u_vis_far_fade = go("u_vis_far_fade");
    g_ObjSolidLoc.u_vis_far_vanish = go("u_vis_far_vanish"); g_ObjSolidLoc.u_vis_far_color_fog = go("u_vis_far_color_fog");
    g_ObjSolidLoc.u_vis_fog_color = go("u_vis_fog_color");
}