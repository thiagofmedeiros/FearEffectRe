#include "GlRenderer.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <GL/gl.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace app {

namespace {

// ---- the OpenGL 3.3 functions (Windows only exports 1.1) ---------------------
using GLchar = char;
using GLsizeiptr = std::ptrdiff_t;
using GLintptr = std::ptrdiff_t;

constexpr GLenum kFramebuffer = 0x8D40, kReadFramebuffer = 0x8CA8, kDrawFramebuffer = 0x8CA9;
constexpr GLenum kColorAttachment0 = 0x8CE0, kFramebufferComplete = 0x8CD5;
constexpr GLenum kArrayBuffer = 0x8892, kStreamDraw = 0x88E0;
constexpr GLenum kVertexShader = 0x8B31, kFragmentShader = 0x8B30, kCompileStatus = 0x8B81, kLinkStatus = 0x8B82;
constexpr GLenum kTexture0 = 0x84C0, kR16ui = 0x8234, kRedInteger = 0x8D94, kRgba8 = 0x8058;
constexpr GLenum kUnsignedShort1555Rev = 0x8366, kClampToEdge = 0x812F;
constexpr GLenum kFuncAdd = 0x8006, kFuncReverseSubtract = 0x800B, kConstantAlpha = 0x8003;
constexpr GLenum kUnpackRowLength = 0x0CF2, kPackRowLength = 0x0D02;
constexpr GLenum kRenderbuffer = 0x8D41, kDepthStencilAttachment = 0x821A, kElementArrayBuffer = 0x8893, kStaticDraw = 0x88E4;

#define FE_GL_FUNCTIONS(X)                                                                                    \
    X(void, GenFramebuffers, (GLsizei, GLuint*))                                                             \
    X(void, BindFramebuffer, (GLenum, GLuint))                                                                \
    X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint))                                    \
    X(GLenum, CheckFramebufferStatus, (GLenum))                                                               \
    X(void, BlitFramebuffer, (GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum))    \
    X(void, DeleteFramebuffers, (GLsizei, const GLuint*))                                                     \
    X(GLuint, CreateShader, (GLenum))                                                                         \
    X(void, ShaderSource, (GLuint, GLsizei, const GLchar* const*, const GLint*))                              \
    X(void, CompileShader, (GLuint))                                                                          \
    X(void, GetShaderiv, (GLuint, GLenum, GLint*))                                                            \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*))                                           \
    X(GLuint, CreateProgram, ())                                                                              \
    X(void, AttachShader, (GLuint, GLuint))                                                                   \
    X(void, BindAttribLocation, (GLuint, GLuint, const GLchar*))                                              \
    X(void, LinkProgram, (GLuint))                                                                            \
    X(void, GetProgramiv, (GLuint, GLenum, GLint*))                                                           \
    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*))                                          \
    X(void, UseProgram, (GLuint))                                                                             \
    X(GLint, GetUniformLocation, (GLuint, const GLchar*))                                                     \
    X(void, Uniform1i, (GLint, GLint))                                                                        \
    X(void, Uniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat))                                           \
    X(void, GenBuffers, (GLsizei, GLuint*))                                                                   \
    X(void, BindBuffer, (GLenum, GLuint))                                                                     \
    X(void, BufferData, (GLenum, GLsizeiptr, const void*, GLenum))                                            \
    X(void, GenVertexArrays, (GLsizei, GLuint*))                                                              \
    X(void, BindVertexArray, (GLuint))                                                                        \
    X(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*))                    \
    X(void, VertexAttribIPointer, (GLuint, GLint, GLenum, GLsizei, const void*))                              \
    X(void, EnableVertexAttribArray, (GLuint))                                                                \
    X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum))                                              \
    X(void, BlendEquation, (GLenum))                                                                          \
    X(void, BlendColor, (GLfloat, GLfloat, GLfloat, GLfloat))                                                 \
    X(void, ActiveTexture, (GLenum))                                                                             X(void, GenRenderbuffers, (GLsizei, GLuint*))                                                                 X(void, BindRenderbuffer, (GLenum, GLuint))                                                                   X(void, RenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei))                                              X(void, FramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint))                                            X(void, Uniform4fv, (GLint, GLsizei, const GLfloat*))                                                         X(void, Uniform1f, (GLint, GLfloat))                                                                          X(void, GenerateMipmap, (GLenum)) X(void, RenderbufferStorageMultisample, (GLenum, GLsizei, GLenum, GLsizei, GLsizei)) X(void, Uniform3f, (GLint, GLfloat, GLfloat, GLfloat)) X(void, Uniform2f, (GLint, GLfloat, GLfloat)) X(void, BlendEquationSeparate, (GLenum, GLenum)) X(void, Uniform2i, (GLint, GLint, GLint))

struct Gl {
#define FE_GL_MEMBER(ret, name, args) ret(WINAPI* name) args = nullptr;
    FE_GL_FUNCTIONS(FE_GL_MEMBER)
#undef FE_GL_MEMBER
    bool load(std::string& missing) {
#define FE_GL_LOAD(ret, name, args)                                                                            \
    name = reinterpret_cast<ret(WINAPI*) args>(reinterpret_cast<void*>(wglGetProcAddress("gl" #name)));       \
    if (!name) missing += "gl" #name " ";
        FE_GL_FUNCTIONS(FE_GL_LOAD)
#undef FE_GL_LOAD
        return missing.empty();
    }
};

// ---- shaders ---------------------------------------------------------------------
// Positions are native video memory pixels; the viewport does the scaling.
// Video memory row y is texture row y throughout (upside down for OpenGL,
// which only matters when the picture is shown).
const char* const kDrawVs = R"(#version 330
layout(location = 0) in vec3 a_pos;   // x, y, w
layout(location = 1) in vec4 a_col;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in ivec4 a_tex;  // texture page x, y, palette x, y
layout(location = 4) in ivec4 a_win;  // texture window mask x, y, offset x, y
layout(location = 5) in int a_flags;
layout(location = 6) in ivec4 a_box;  // the triangle's texture rectangle (u, v from, u, v to)
out vec4 v_col;
out vec2 v_uv;
flat out ivec4 v_tex;
flat out ivec4 v_win;
flat out int v_flags;
flat out ivec4 v_box;
void main() {
    v_box = a_box;
    // w: perspective (1 = flat, as the console draws)
    gl_Position = vec4((a_pos.x / 512.0 - 1.0) * a_pos.z, (a_pos.y / 256.0 - 1.0) * a_pos.z, 0.0, a_pos.z);
    v_col = a_col;
    v_uv = a_uv;
    v_tex = a_tex;
    v_win = a_win;
    v_flags = a_flags;
}
)";

const char* const kDrawFs = R"(#version 330
uniform usampler2D u_vram;  // video memory at the console's resolution
uniform sampler2D u_hi;     // the picture at the render scale (a copy of it), for 15-bit textures
uniform int u_scale;
uniform int u_pass;         // 0 everything, 1 the opaque texels, 2 the semi-transparent ones
in vec4 v_col;
in vec2 v_uv;
flat in ivec4 v_tex;
flat in ivec4 v_win;
flat in int v_flags;
flat in ivec4 v_box;
out vec4 o;
uint fetch(int x, int y) { return texelFetch(u_vram, ivec2(x & 1023, y & 511), 0).r; }
void main() {
    bool textured = (v_flags & 1) != 0, raw = (v_flags & 2) != 0, semi = (v_flags & 16) != 0, setmask = (v_flags & 32) != 0;
    int depth = (v_flags >> 2) & 3;
    vec3 c;
    float stp = 1.0;
    if (!textured) {
        c = floor(floor(v_col.rgb * 255.0 + 0.5) / 8.0);
    } else {
        vec2 uvc = clamp(v_uv, vec2(0.0), vec2(255.998));
        // placed precisely, the triangle no longer lines up with its texture
        // to the texel: its edges would pick up the texels next to it
        if ((v_flags & 64) != 0) uvc = clamp(uvc, vec2(v_box.xy), max(vec2(v_box.xy), vec2(v_box.zw) - 0.002));
        ivec2 t = ivec2(uvc) & 255;
        t.x = (t.x & ~(v_win.x * 8)) | ((v_win.z & v_win.x) * 8);
        t.y = (t.y & ~(v_win.y * 8)) | ((v_win.w & v_win.y) * 8);
        uint texel;
        if (depth == 0) {
            uint w = fetch(v_tex.x + (t.x >> 2), v_tex.y + t.y);
            texel = fetch(v_tex.z + int((w >> uint((t.x & 3) * 4)) & 15u), v_tex.w);
        } else if (depth == 1) {
            uint w = fetch(v_tex.x + (t.x >> 1), v_tex.y + t.y);
            texel = fetch(v_tex.z + int((w >> uint((t.x & 1) * 8)) & 255u), v_tex.w);
        } else {
            // from the picture at the render scale: pictures drawn or enlarged there keep their detail
            vec2 hp = (vec2(v_tex.x + t.x, v_tex.y + t.y) + fract(uvc)) * float(u_scale);
            vec4 h = texelFetch(u_hi, ivec2(int(hp.x) % (1024 * u_scale), int(hp.y) % (512 * u_scale)), 0);
            uvec3 q = uvec3(floor(h.rgb * 31.0 + 0.5));
            texel = q.r | (q.g << 5) | (q.b << 10) | (h.a > 0.5 ? 0x8000u : 0u);
        }
        if (texel == 0u) discard;
        stp = (texel & 0x8000u) != 0u ? 1.0 : 0.0;
        vec3 t5 = vec3(float(texel & 31u), float((texel >> 5) & 31u), float((texel >> 10) & 31u));
        c = raw ? t5 : min(floor(t5 * floor(v_col.rgb * 255.0 + 0.5) / 128.0), vec3(31.0));
    }
    bool s = semi && stp > 0.5;
    if (u_pass == 1 && s) discard;
    if (u_pass == 2 && !s) discard;
    o = vec4(c / 31.0, setmask ? 1.0 : (textured ? stp : 0.0));
}
)";

// a quad over the whole target; the scissor picks the part drawn
const char* const kQuadVs = R"(#version 330
layout(location = 0) in vec2 a_pos;
out vec2 v_p;
uniform vec4 u_src;  // for showing: the texture rectangle (x, y, w, h, normalised), top row first
void main() {
    gl_Position = vec4(a_pos, 0.0, 1.0);
    v_p = vec2(u_src.x + (a_pos.x * 0.5 + 0.5) * u_src.z, u_src.y + (0.5 - a_pos.y * 0.5) * u_src.w);
}
)";

// pixels uploaded to video memory, drawn into the picture enlarged
const char* const kUploadFs = R"(#version 330
uniform usampler2D u_vram;
uniform int u_scale;
out vec4 o;
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy) / u_scale;
    uint w = texelFetch(u_vram, ivec2(p.x & 1023, p.y & 511), 0).r;
    o = vec4(float(w & 31u) / 31.0, float((w >> 5) & 31u) / 31.0, float((w >> 10) & 31u) / 31.0, float(w >> 15));
}
)";

// the picture in the window
const char* const kShowFs = R"(#version 330
uniform sampler2D u_fb;
uniform int u_key;     // black is see-through
uniform vec4 u_inside; // the shown rectangle less half a pixel: the filter does not reach past its edges
in vec2 v_p;
out vec4 o;
void main() {
    vec3 c = texture(u_fb, clamp(v_p, u_inside.xy, u_inside.zw)).rgb;
    if (u_key != 0 && max(c.r, max(c.g, c.b)) < 0.07) discard;
    o = vec4(c, 1.0);
}
)";

// ---- remaster models: skinned meshes (after project-helix's gpu_hw.c, MIT) --------
// Positions are the geometry engine's view space: each vertex is moved by up
// to 4 parts' matrices, then projected as the GTE does (H, OFX, OFY). The
// colour is the texture lit by the game's own colour of the original face
// (or a blend of the faces round it), with cel bands and an ink outline.
const char* const kMeshVs = R"(#version 330
layout(location=0) in vec3 a_pos; layout(location=1) in vec3 a_nrm; layout(location=2) in vec2 a_uv;
layout(location=3) in uvec4 a_j; layout(location=4) in vec4 a_w; layout(location=5) in uint a_face;
layout(location=6) in vec3 a_ink; layout(location=7) in uvec4 a_lf; layout(location=8) in vec4 a_lw;
layout(location=9) in vec3 a_sn;
uniform vec4 u_bones[60]; uniform vec4 u_proj; uniform vec4 u_off; uniform vec4 u_ink; uniform vec4 u_fix;
uniform sampler2D u_colors; uniform vec4 u_fix2;
out vec2 v_uv; out vec3 v_nrm; flat out uint v_face; out vec3 v_light;
void main(){
  v_light = vec3(0.0);
  if (u_fix.x > 0.0) for (int i = 0; i < 4; i++) v_light += a_lw[i] * texelFetch(u_colors, ivec2(int(a_lf[i]), 0), 0).rgb;
  vec3 p = vec3(0.0), n = vec3(0.0), k = vec3(0.0); float ws = 0.0;
  vec3 an = u_fix.y > 0.0 ? a_sn : a_nrm;
  for (int i = 0; i < 4; i++) {
    float w = a_w[i]; if (w <= 0.0) continue;
    int j = int(a_j[i]) * 3; vec4 r0 = u_bones[j], r1 = u_bones[j + 1], r2 = u_bones[j + 2];
    p += w * vec3(dot(r0.xyz, a_pos) + r0.w, dot(r1.xyz, a_pos) + r1.w, dot(r2.xyz, a_pos) + r2.w);
    n += w * vec3(dot(r0.xyz, an), dot(r1.xyz, an), dot(r2.xyz, an));
    k += w * vec3(dot(r0.xyz, a_ink), dot(r1.xyz, a_ink), dot(r2.xyz, a_ink));
    ws += w;
  }
  if (ws > 0.0) p /= ws;
  // the GTE's view: y squashed by the 512-wide mode (u_proj.w); normals unsquashed for the light
  v_nrm = vec3(n.x, n.y / u_proj.w, n.z);
  if (u_fix.y > 0.0) { // the head's normals (stored at length 2) lean toward the camera
    float hf = clamp(length(v_nrm) / max(ws, 1e-4) - 1.0, 0.0, 1.0);
    v_nrm = normalize(mix(normalize(v_nrm), normalize(-vec3(p.x, p.y / u_proj.w, p.z)), 0.45 * hf));
  }
  if (u_ink.x > 0.0) { // the outline: the surface pushed out along its normal, and back
    vec3 kn = vec3(k.x, k.y / u_proj.w, k.z); float kl = length(kn); kn = kl > 1e-6 ? kn / kl : vec3(0.0);
    float z0 = max(p.z, 1.0);
    float wpx = u_ink.x; if (u_ink.z > 0.0) wpx = min(wpx, u_ink.z * u_proj.x / z0);
    wpx = max(wpx, u_fix2.x);
    p += vec3(kn.x, kn.y * u_proj.w, kn.z) * wpx * z0 / u_proj.x;
    float zb = max(p.z, 1.0); float back = (zb + u_ink.y) / zb;
    p.xy *= back; p.z += u_ink.y;
  }
  float z = max(p.z, 1.0);
  float vx = u_proj.y + u_proj.x * p.x / z + u_off.x, vy = u_proj.z + u_proj.x * p.y / z + u_off.y;
  float d = clamp(z / 65536.0, 0.0, 1.0) * 2.0 - 1.0;
  gl_Position = vec4((vx / 512.0 - 1.0) * z, (vy / 256.0 - 1.0) * z, d * z, z);
  v_uv = a_uv; v_face = a_face;
}
)";

const char* const kMeshFs = R"(#version 330
uniform sampler2D u_atlas; uniform sampler2D u_colors; uniform vec4 u_ink; uniform float u_shade;
uniform vec4 u_fix; uniform vec4 u_fix2;
in vec2 v_uv; in vec3 v_nrm; flat in uint v_face; in vec3 v_light; out vec4 o;
void main(){
  vec4 tex = u_ink.x > 0.0 ? vec4(22.0, 18.0, 26.0, 255.0) / 255.0 : texture(u_atlas, v_uv);
  if (tex.a < 0.5) discard;
  vec3 light = u_fix.x > 0.0 ? v_light : texelFetch(u_colors, ivec2(int(v_face), 0), 0).rgb;
  vec3 col = tex.rgb * light * 2.0;
  vec3 l = normalize(vec3(-0.45, -0.65, -0.6));
  if (u_shade < 0.0) {
    vec3 n = normalize(v_nrm); float d = dot(n, l); float amb = -u_shade;
    float k = amb + (1.0 - amb) * clamp(d * 0.6 + 0.4, 0.0, 1.0) * 1.12;
    vec3 h = normalize(l + vec3(0.0, 0.0, -1.0));
    float spec = pow(clamp(dot(n, h), 0.0, 1.0), 28.0) * 0.18;
    col = col * k + spec * light * 2.0;
  } else if (u_shade > 0.0) {
    vec3 n = normalize(v_nrm); float d = dot(n, l); float aa = max(fwidth(d), 0.0001);
    float lit = smoothstep(0.30 - aa, 0.30 + aa, d), mid = smoothstep(-0.20 - aa, -0.20 + aa, d);
    float k = mix(u_shade, 0.92, mid); k = mix(k, 1.10, lit); col *= k;
  }
  if (u_fix2.y > 0.0 && u_ink.x <= 0.0) { // dark fabric catches the light in a thin band at its lit edge
    vec3 n = normalize(v_nrm); float rim = 1.0 - clamp(-n.z, 0.0, 1.0); float aa = max(fwidth(rim), 0.0001);
    float band = smoothstep(0.55 - aa, 0.55 + aa, rim) * smoothstep(-0.05, 0.15, dot(n, l));
    float lum = dot(tex.rgb, vec3(0.3, 0.55, 0.15)); float dark = 1.0 - smoothstep(0.10, 0.30, lum);
    col += u_fix2.y * band * dark * light * 2.0 * vec3(0.80, 0.86, 1.0);
  }
  o = vec4(min(col, vec3(1.0)), u_ink.w);  // alpha: coverage into the anti-aliasing target, else the mask bit (0)
}
)";

// the anti-aliased model laid over the picture: premultiplied by its coverage
const char* const kCompFs = R"(#version 330
uniform sampler2D u_t; uniform ivec2 u_origin; out vec4 o;
void main(){ o = texelFetch(u_t, ivec2(gl_FragCoord.xy) - u_origin, 0); }
)";

// ---- soft shadows (after project-helix's gpu_hw.c, MIT) ------------------------
// In place of the game's blob under a character, the remodel is flattened onto
// the blob's floor along the light into a half-resolution mask (each point
// weighs exp(-height / fade): feet dark, raised arms faint), blurred, and the
// picture is darkened by it.
const char* const kShadowVs = R"(#version 330
layout(location=0) in vec3 a_pos; layout(location=3) in uvec4 a_j; layout(location=4) in vec4 a_w;
uniform vec4 u_bones[60]; uniform vec4 u_proj; uniform vec4 u_off; uniform vec3 u_q; uniform vec3 u_n;
uniform vec3 u_l; uniform float u_fade; out float v_k;
void main(){
  vec3 p = vec3(0.0); float ws = 0.0;
  for (int i = 0; i < 4; i++) {
    float w = a_w[i]; if (w <= 0.0) continue;
    int j = int(a_j[i]) * 3; vec4 r0 = u_bones[j], r1 = u_bones[j + 1], r2 = u_bones[j + 2];
    p += w * vec3(dot(r0.xyz, a_pos) + r0.w, dot(r1.xyz, a_pos) + r1.w, dot(r2.xyz, a_pos) + r2.w);
    ws += w;
  }
  if (ws > 0.0) p /= ws;
  float d = dot(p - u_q, u_n);
  p -= u_l * (d / dot(u_l, u_n));
  v_k = exp(-max(d, 0.0) / u_fade);
  float z = max(p.z, 1.0);
  float vx = u_proj.y + u_proj.x * p.x / z + u_off.x, vy = u_proj.z + u_proj.x * p.y / z + u_off.y;
  gl_Position = vec4((vx / 512.0 - 1.0) * z, (vy / 256.0 - 1.0) * z, 0.0, z);
}
)";
const char* const kShadowFs = R"(#version 330
in float v_k; out vec4 o;
void main(){ o = vec4(v_k, 0.0, 0.0, 1.0); }
)";
// 9 taps, Gaussian, step = u_dir (texels)
const char* const kShadowBlurFs = R"(#version 330
uniform sampler2D u_src; uniform vec2 u_dir; out vec4 o;
void main(){ vec2 px = 1.0 / vec2(textureSize(u_src, 0)); vec2 uv = gl_FragCoord.xy * px;
  float w[5] = float[](0.2270, 0.1946, 0.1216, 0.0541, 0.0162); float s = texture(u_src, uv).r * w[0];
  for (int i = 1; i < 5; i++) s += (texture(u_src, uv + u_dir * px * float(i)).r + texture(u_src, uv - u_dir * px * float(i)).r) * w[i];
  o = vec4(s, 0.0, 0.0, 1.0); }
)";
// the picture darkened under the mask (at half resolution: sampled, filtered)
const char* const kShadowCompFs = R"(#version 330
uniform sampler2D u_t; uniform ivec2 u_origin; uniform float u_k; out vec4 o;
void main(){ vec2 uv = (gl_FragCoord.xy - vec2(u_origin)) * 0.5 / vec2(textureSize(u_t, 0));
  o = vec4(0.0, 0.0, 0.0, min(u_k * texture(u_t, uv).r, 0.9)); }
)";

struct HmVert {
    float pos[3], nrm[3], uv[2];
    std::uint8_t joints[4], weights[4];
    std::uint16_t face, material;
};
static_assert(sizeof(HmVert) == 44, ".hm vertex layout");

struct Vert {
    float x, y, w;
    std::uint8_t r, g, b, a;
    float u, v;
    std::int16_t tex[4];
    std::int16_t win[4];
    std::int32_t flags;
    std::int16_t box[4];
};

struct Cmd {
    GLint first;
    GLsizei count;
    int blend;  // -1 none, else the console's mode
    int pass;
    int sx, sy, sw, sh;  // scissor, native pixels
};

struct Rect {
    int x1 = 1 << 30, y1 = 1 << 30, x2 = -1, y2 = -1;
    bool empty() const { return x2 < x1; }
    void add(int ax1, int ay1, int ax2, int ay2) {
        x1 = std::min(x1, ax1);
        y1 = std::min(y1, ay1);
        x2 = std::max(x2, ax2);
        y2 = std::max(y2, ay2);
    }
    bool meets(int ax1, int ay1, int ax2, int ay2) const { return !empty() && ax1 <= x2 && ax2 >= x1 && ay1 <= y2 && ay2 >= y1; }
};

}  // namespace

struct GlRenderer::Impl {
    fe::Gpu& gpu;
    int S;
    int W, H;
    Gl gl;
    GLuint fbTex = 0, tmpTex = 0, snapTex = 0, mixTex = 0, vramTex = 0;
    GLuint fbFbo = 0, tmpFbo = 0, snapFbo = 0, mixFbo = 0;
    GLuint drawProg = 0, uploadProg = 0, showProg = 0;
    GLint uPass = -1, uDrawScale = -1, uUploadScale = -1, uShowSrc = -1, uShowKey = -1, uUploadSrc = -1, uShowInside = -1;
    GLuint vao = 0, vbo = 0, quadVao = 0, quadVbo = 0;
    std::vector<Vert> verts;
    std::vector<Cmd> cmds;
    Rect drawn, hiRead;    // this batch: what it draws, and where its 15-bit textures are read
    int dirtyY1 = 0, dirtyY2 = 511;  // rows of video memory to send before the next draw
    bool between = false;  // drawing the frame in between (into mixFbo)

    // remaster models
    struct Mesh {
        GLuint vao = 0;
        std::uint32_t nverts = 0;
        bool hasLook = false;
        struct Mat {
            std::uint32_t first, count;
            GLuint tex;
        };
        std::vector<Mat> mats;
    };
    std::vector<std::unique_ptr<Mesh>> meshes;
    GLuint meshProg = 0, depthRb = 0, colorsTex = 0;
    GLuint depthOn[2] = {0, 0};  // the framebuffers the depth buffer is attached to
    GLint umBones = -1, umProj = -1, umOff = -1, umInk = -1, umShade = -1, umFix = -1, umFix2 = -1;
    fe::u64 depthPass = ~0ull;
    GLuint depthTarget = 0;
    // anti-aliasing: the drawing area multisampled, resolved, then laid over the picture
    GLuint aaFbo = 0, aaColor = 0, aaDepth = 0, aaResFbo = 0, aaResTex = 0, compProg = 0;
    GLint ucOrigin = -1;
    int aaW = 0, aaH = 0, aaSamples = 0;
    fe::u64 aaDepthPass = ~0ull;
    GLuint aaDepthTarget = 0;
    bool aaTarget(int w, int h, int samples) {
        if (aaFbo && w <= aaW && h <= aaH && samples == aaSamples) return true;
        w = std::max(w, aaW);
        h = std::max(h, aaH);
        if (!aaFbo) {
            std::string err;
            compProg = compile(kQuadVs, kCompFs, err);
            if (!err.empty()) return false;
            ucOrigin = gl.GetUniformLocation(compProg, "u_origin");
            gl.UseProgram(compProg);
            gl.Uniform1i(gl.GetUniformLocation(compProg, "u_t"), 0);
            gl.GenFramebuffers(1, &aaFbo);
            gl.GenRenderbuffers(1, &aaColor);
            gl.GenRenderbuffers(1, &aaDepth);
            gl.GenFramebuffers(1, &aaResFbo);
            glGenTextures(1, &aaResTex);
        }
        gl.BindRenderbuffer(kRenderbuffer, aaColor);
        gl.RenderbufferStorageMultisample(kRenderbuffer, samples, kRgba8, w, h);
        gl.BindRenderbuffer(kRenderbuffer, aaDepth);
        gl.RenderbufferStorageMultisample(kRenderbuffer, samples, 0x88F0, w, h);
        gl.BindFramebuffer(kFramebuffer, aaFbo);
        gl.FramebufferRenderbuffer(kFramebuffer, kColorAttachment0, kRenderbuffer, aaColor);
        gl.FramebufferRenderbuffer(kFramebuffer, kDepthStencilAttachment, kRenderbuffer, aaDepth);
        bool okv = gl.CheckFramebufferStatus(kFramebuffer) == kFramebufferComplete;
        glBindTexture(GL_TEXTURE_2D, aaResTex);
        glTexImage2D(GL_TEXTURE_2D, 0, kRgba8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        gl.BindFramebuffer(kFramebuffer, aaResFbo);
        gl.FramebufferTexture2D(kFramebuffer, kColorAttachment0, GL_TEXTURE_2D, aaResTex, 0);
        okv = okv && gl.CheckFramebufferStatus(kFramebuffer) == kFramebufferComplete;
        aaW = w;
        aaH = h;
        aaSamples = samples;
        aaDepthPass = ~0ull;
        if (!okv) std::printf("models  anti-aliasing target failed, drawing without\n");
        return okv;
    }
    // soft shadows: two half-resolution masks (drawn, blurred across and back)
    GLuint shTex[2] = {0, 0}, shFbo[2] = {0, 0}, shProg = 0, shBlurProg = 0, shCompProg = 0;
    GLint usBones = -1, usProj = -1, usOff = -1, usQ = -1, usN = -1, usL = -1, usFade = -1, ubDir = -1, uqOrigin = -1, uqK = -1;
    int shW = 0, shH = 0, shState = 0;
    bool shadowInit(int w, int h) {
        if (shState < 0) return false;
        if (!shState) {
            shState = -1;
            std::string err;
            shProg = compile(kShadowVs, kShadowFs, err);
            shBlurProg = compile(kQuadVs, kShadowBlurFs, err);
            shCompProg = compile(kQuadVs, kShadowCompFs, err);
            if (!err.empty()) {
                std::printf("models  shadow shaders failed: %s\n", err.c_str());
                return false;
            }
            usBones = gl.GetUniformLocation(shProg, "u_bones");
            usProj = gl.GetUniformLocation(shProg, "u_proj");
            usOff = gl.GetUniformLocation(shProg, "u_off");
            usQ = gl.GetUniformLocation(shProg, "u_q");
            usN = gl.GetUniformLocation(shProg, "u_n");
            usL = gl.GetUniformLocation(shProg, "u_l");
            usFade = gl.GetUniformLocation(shProg, "u_fade");
            ubDir = gl.GetUniformLocation(shBlurProg, "u_dir");
            gl.UseProgram(shBlurProg);
            gl.Uniform1i(gl.GetUniformLocation(shBlurProg, "u_src"), 0);
            uqOrigin = gl.GetUniformLocation(shCompProg, "u_origin");
            uqK = gl.GetUniformLocation(shCompProg, "u_k");
            gl.UseProgram(shCompProg);
            gl.Uniform1i(gl.GetUniformLocation(shCompProg, "u_t"), 0);
            shState = 1;
        }
        if (w > shW || h > shH) {
            shW = std::max(w, shW);
            shH = std::max(h, shH);
            for (int i = 0; i < 2; ++i) {
                if (!shTex[i]) {
                    std::string err;
                    shTex[i] = makeTexture(kRgba8, GL_RGBA, GL_UNSIGNED_BYTE, shW, shH, GL_LINEAR);
                    shFbo[i] = makeFbo(shTex[i], err);
                    continue;
                }
                glBindTexture(GL_TEXTURE_2D, shTex[i]);
                glTexImage2D(GL_TEXTURE_2D, 0, kRgba8, shW, shH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            }
        }
        return true;
    }
    // the soft shadow of a mesh about to be drawn, darkening the picture under it
    void shadow(const fe::HwMeshDraw& d, const Mesh* mesh, GLuint target) {
        const int x1 = d.areaX1, y1 = d.areaY1, aw = (d.areaX2 - d.areaX1 + 1) * S, ah = (d.areaY2 - d.areaY1 + 1) * S;
        const int sw = (aw + 1) / 2, sh = (ah + 1) / 2;  // the mask at half the picture's resolution
        if (!shadowInit(sw, sh)) return;
        // 1: the flattened mesh into mask 0 (the picture's mapping, shifted to the area, halved)
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0, 0, 0, 0);
        gl.BindFramebuffer(kFramebuffer, shFbo[1]);
        glViewport(0, 0, shW, shH);
        glClear(GL_COLOR_BUFFER_BIT);  // the blur reads a little past the area
        gl.BindFramebuffer(kFramebuffer, shFbo[0]);
        glViewport(0, 0, shW, shH);
        glClear(GL_COLOR_BUFFER_BIT);
        glViewport(-x1 * S / 2, -y1 * S / 2, W / 2, H / 2);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        gl.BlendEquation(0x8008 /* GL_MAX */);
        gl.BlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
        gl.UseProgram(shProg);
        float ub[fe::HwMeshDraw::kMaxBones * 12] = {};
        std::memcpy(ub, d.bones, sizeof(float) * 12 * static_cast<size_t>(std::min(d.nbones, fe::HwMeshDraw::kMaxBones)));
        gl.Uniform4fv(usBones, fe::HwMeshDraw::kMaxBones * 3, ub);
        gl.Uniform4f(usProj, d.h, d.ofx, d.ofy, 1.0f);
        gl.Uniform4f(usOff, static_cast<float>(d.offX), static_cast<float>(d.offY), 0, 0);
        gl.Uniform3f(usQ, d.plane[0], d.plane[1], d.plane[2]);
        gl.Uniform3f(usN, d.plane[3], d.plane[4], d.plane[5]);
        gl.Uniform3f(usL, d.light[0], d.light[1], d.light[2]);
        gl.Uniform1f(usFade, std::max(d.fade, 1.0f));
        gl.BindVertexArray(mesh->vao);
        for (const auto& mat : mesh->mats)
            if (mat.count)
                glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mat.count), GL_UNSIGNED_INT,
                               reinterpret_cast<void*>(static_cast<size_t>(mat.first) * 4));
        gl.BlendEquation(kFuncAdd);
        glDisable(GL_BLEND);
        // 2: blurred 0 -> 1 across, 1 -> 0 down; on the floor seen at a grazing
        // angle the blur is foreshortened, so the step down shrinks with it
        float step = d.blur * S / 2.0f / 4.0f;
        const float ql = std::sqrt(d.plane[0] * d.plane[0] + d.plane[1] * d.plane[1] + d.plane[2] * d.plane[2]);
        float fore = ql > 1e-3f ? std::fabs(d.plane[0] * d.plane[3] + d.plane[1] * d.plane[4] + d.plane[2] * d.plane[5]) / ql : 1.0f;
        fore = std::max(fore, 0.15f);
        step = std::max(step, 0.5f);
        const float stepY = std::max(step * fore, 0.35f);
        gl.UseProgram(shBlurProg);
        gl.ActiveTexture(kTexture0);
        gl.BindVertexArray(quadVao);
        for (int pass = 0; pass < 2; ++pass) {
            gl.BindFramebuffer(kFramebuffer, shFbo[1 - pass]);
            glViewport(0, 0, sw, sh);
            glBindTexture(GL_TEXTURE_2D, shTex[pass]);
            gl.Uniform2f(ubDir, pass ? 0.0f : step, pass ? stepY : 0.0f);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        // 3: the picture darkened over the area (its alpha, the mask bit, kept)
        gl.BindFramebuffer(kFramebuffer, target);
        glViewport(x1 * S, y1 * S, aw, ah);
        gl.UseProgram(shCompProg);
        gl.Uniform2i(uqOrigin, x1 * S, y1 * S);
        gl.Uniform1f(uqK, d.strength);
        glBindTexture(GL_TEXTURE_2D, shTex[0]);
        glEnable(GL_BLEND);
        gl.BlendFuncSeparate(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDisable(GL_BLEND);
        glViewport(0, 0, W, H);
    }
    GlRenderer::ModelStyle style;
    bool meshInit(std::string& err) {
        if (meshProg) return true;
        GLuint p = compile(kMeshVs, kMeshFs, err);
        if (!err.empty()) return false;
        meshProg = p;
        umBones = gl.GetUniformLocation(meshProg, "u_bones");
        umProj = gl.GetUniformLocation(meshProg, "u_proj");
        umOff = gl.GetUniformLocation(meshProg, "u_off");
        umInk = gl.GetUniformLocation(meshProg, "u_ink");
        umShade = gl.GetUniformLocation(meshProg, "u_shade");
        umFix = gl.GetUniformLocation(meshProg, "u_fix");
        umFix2 = gl.GetUniformLocation(meshProg, "u_fix2");
        gl.UseProgram(meshProg);
        gl.Uniform1i(gl.GetUniformLocation(meshProg, "u_atlas"), 0);
        gl.Uniform1i(gl.GetUniformLocation(meshProg, "u_colors"), 1);
        gl.GenRenderbuffers(1, &depthRb);
        gl.BindRenderbuffer(kRenderbuffer, depthRb);
        gl.RenderbufferStorage(kRenderbuffer, 0x88F0 /* GL_DEPTH24_STENCIL8 */, W, H);
        colorsTex = makeTexture(kRgba8, GL_RGBA, GL_UNSIGNED_BYTE, 2048, 1, GL_NEAREST);
        restore();
        return true;
    }

    Impl(fe::Gpu& g, int scale) : gpu(g), S(scale), W(1024 * scale), H(512 * scale) {}

    GLuint target() const { return between ? mixFbo : fbFbo; }

    GLuint makeTexture(GLint internal, GLenum format, GLenum type, int w, int h, GLint filter) {
        GLuint t = 0;
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, kClampToEdge);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, kClampToEdge);
        glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, format, type, nullptr);
        return t;
    }
    GLuint makeFbo(GLuint tex, std::string& err) {
        GLuint f = 0;
        gl.GenFramebuffers(1, &f);
        gl.BindFramebuffer(kFramebuffer, f);
        gl.FramebufferTexture2D(kFramebuffer, kColorAttachment0, GL_TEXTURE_2D, tex, 0);
        if (gl.CheckFramebufferStatus(kFramebuffer) != kFramebufferComplete) err = "a framebuffer of " + std::to_string(W) + " x " + std::to_string(H) + " could not be made";
        glViewport(0, 0, W, H);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        gl.BindFramebuffer(kFramebuffer, 0);
        return f;
    }
    GLuint compile(const char* vs, const char* fs, std::string& err) {
        auto shader = [&](GLenum type, const char* src) {
            GLuint s = gl.CreateShader(type);
            gl.ShaderSource(s, 1, &src, nullptr);
            gl.CompileShader(s);
            GLint okv = 0;
            gl.GetShaderiv(s, kCompileStatus, &okv);
            if (!okv) {
                char log[2048] = {};
                gl.GetShaderInfoLog(s, sizeof log, nullptr, log);
                err += std::string("shader: ") + log;
            }
            return s;
        };
        GLuint p = gl.CreateProgram();
        gl.AttachShader(p, shader(kVertexShader, vs));
        gl.AttachShader(p, shader(kFragmentShader, fs));
        gl.LinkProgram(p);
        GLint okv = 0;
        gl.GetProgramiv(p, kLinkStatus, &okv);
        if (!okv) {
            char log[2048] = {};
            gl.GetProgramInfoLog(p, sizeof log, nullptr, log);
            err += std::string("program: ") + log;
        }
        return p;
    }
    void blit(GLuint from, GLuint to, int x, int y, int w, int h, int dx, int dy) {
        gl.BindFramebuffer(kReadFramebuffer, from);
        gl.BindFramebuffer(kDrawFramebuffer, to);
        glDisable(GL_SCISSOR_TEST);
        gl.BlitFramebuffer(x * S, y * S, (x + w) * S, (y + h) * S, dx * S, dy * S, (dx + w) * S, (dy + h) * S, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    void sendVram() {
        if (dirtyY2 < dirtyY1) return;
        glBindTexture(GL_TEXTURE_2D, vramTex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
        glPixelStorei(kUnpackRowLength, 1024);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, dirtyY1, 1024, dirtyY2 - dirtyY1 + 1, kRedInteger, GL_UNSIGNED_SHORT,
                        gpu.vram.data() + static_cast<size_t>(dirtyY1) * 1024);
        glPixelStorei(kUnpackRowLength, 0);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        dirtyY1 = 512;
        dirtyY2 = -1;
    }
    // leaves OpenGL as the window's own drawing expects it
    void restore() {
        gl.UseProgram(0);
        gl.BindVertexArray(0);
        gl.BindFramebuffer(kFramebuffer, 0);
        gl.ActiveTexture(kTexture0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        gl.BlendEquation(kFuncAdd);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    void setBlend(int mode) {
        if (mode < 0) {
            glDisable(GL_BLEND);
            return;
        }
        glEnable(GL_BLEND);
        // the alpha channel keeps the mask bit of the picture
        switch (mode) {
            case 0:  // B/2 + F/2
                gl.BlendEquation(kFuncAdd);
                gl.BlendColor(0, 0, 0, 0.5f);
                gl.BlendFuncSeparate(kConstantAlpha, kConstantAlpha, GL_ONE, GL_ZERO);
                break;
            case 1:  // B + F
                gl.BlendEquation(kFuncAdd);
                gl.BlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ZERO);
                break;
            case 2:  // B - F
                gl.BlendEquation(kFuncReverseSubtract);
                gl.BlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ZERO);
                break;
            default:  // B + F/4
                gl.BlendEquation(kFuncAdd);
                gl.BlendColor(0, 0, 0, 0.25f);
                gl.BlendFuncSeparate(kConstantAlpha, GL_ONE, GL_ONE, GL_ZERO);
                break;
        }
    }
    void addCmd(GLint first, int blend, int pass, const fe::HwState& s) {
        Cmd c{first, 3, blend, pass, s.areaX1, s.areaY1, s.areaX2 - s.areaX1 + 1, s.areaY2 - s.areaY1 + 1};
        if (!cmds.empty()) {
            Cmd& last = cmds.back();
            if (last.first + last.count == first && last.blend == blend && last.pass == pass && last.sx == c.sx && last.sy == c.sy &&
                last.sw == c.sw && last.sh == c.sh) {
                last.count += 3;
                return;
            }
        }
        cmds.push_back(c);
    }
    void flush() {
        if (cmds.empty()) return;
        sendVram();
        if (!hiRead.empty()) {
            // the 15-bit textures this batch reads, as the picture holds them now
            const int x1 = std::clamp(hiRead.x1, 0, 1023), y1 = std::clamp(hiRead.y1, 0, 511);
            const int x2 = std::clamp(hiRead.x2, 0, 1023), y2 = std::clamp(hiRead.y2, 0, 511);
            blit(fbFbo, tmpFbo, x1, y1, x2 - x1 + 1, y2 - y1 + 1, x1, y1);
        }
        gl.BindFramebuffer(kFramebuffer, target());
        glViewport(0, 0, W, H);
        gl.UseProgram(drawProg);
        gl.ActiveTexture(kTexture0);
        glBindTexture(GL_TEXTURE_2D, vramTex);
        gl.ActiveTexture(kTexture0 + 1);
        glBindTexture(GL_TEXTURE_2D, tmpTex);
        gl.BindVertexArray(vao);
        gl.BindBuffer(kArrayBuffer, vbo);
        gl.BufferData(kArrayBuffer, static_cast<GLsizeiptr>(verts.size() * sizeof(Vert)), verts.data(), kStreamDraw);
        glEnable(GL_SCISSOR_TEST);
        int lastBlend = -2, lastPass = -1;
        for (const Cmd& c : cmds) {
            glScissor(c.sx * S, c.sy * S, std::max(0, c.sw) * S, std::max(0, c.sh) * S);
            if (c.blend != lastBlend) setBlend(lastBlend = c.blend);
            if (c.pass != lastPass) gl.Uniform1i(uPass, lastPass = c.pass);
            glDrawArrays(GL_TRIANGLES, c.first, c.count);
        }
        verts.clear();
        cmds.clear();
        drawn = Rect{};
        hiRead = Rect{};
        restore();
    }
};

GlRenderer::GlRenderer(fe::Gpu& gpu, int scale) : impl_(new Impl(gpu, scale)) {
    Impl& m = *impl_;
    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major = 0, minor = 0;
    if (!version || std::sscanf(version, "%d.%d", &major, &minor) != 2 || major * 10 + minor < 33) {
        error_ = std::string("OpenGL 3.3 is needed, the graphics driver offers ") + (version ? version : "none");
        return;
    }
    std::string missing;
    if (!m.gl.load(missing)) {
        error_ = "OpenGL functions missing: " + missing;
        return;
    }
    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
    if (m.W > maxSize || m.H > maxSize) {
        error_ = "the graphics card cannot hold a " + std::to_string(m.W) + " x " + std::to_string(m.H) + " picture";
        return;
    }
    std::string err;
    m.fbTex = m.makeTexture(kRgba8, GL_RGBA, GL_UNSIGNED_BYTE, m.W, m.H, GL_LINEAR);
    m.tmpTex = m.makeTexture(kRgba8, GL_RGBA, GL_UNSIGNED_BYTE, m.W, m.H, GL_NEAREST);
    m.vramTex = m.makeTexture(kR16ui, kRedInteger, GL_UNSIGNED_SHORT, 1024, 512, GL_NEAREST);
    m.fbFbo = m.makeFbo(m.fbTex, err);
    m.tmpFbo = m.makeFbo(m.tmpTex, err);
    m.drawProg = m.compile(kDrawVs, kDrawFs, err);
    m.uploadProg = m.compile(kQuadVs, kUploadFs, err);
    m.showProg = m.compile(kQuadVs, kShowFs, err);
    if (!err.empty()) {
        error_ = err;
        m.restore();
        return;
    }
    m.gl.UseProgram(m.drawProg);
    m.gl.Uniform1i(m.gl.GetUniformLocation(m.drawProg, "u_vram"), 0);
    m.gl.Uniform1i(m.gl.GetUniformLocation(m.drawProg, "u_hi"), 1);
    m.uDrawScale = m.gl.GetUniformLocation(m.drawProg, "u_scale");
    m.gl.Uniform1i(m.uDrawScale, scale);
    m.uPass = m.gl.GetUniformLocation(m.drawProg, "u_pass");
    m.gl.UseProgram(m.uploadProg);
    m.gl.Uniform1i(m.gl.GetUniformLocation(m.uploadProg, "u_vram"), 0);
    m.uUploadScale = m.gl.GetUniformLocation(m.uploadProg, "u_scale");
    m.gl.Uniform1i(m.uUploadScale, scale);
    m.uUploadSrc = m.gl.GetUniformLocation(m.uploadProg, "u_src");
    m.gl.UseProgram(m.showProg);
    m.gl.Uniform1i(m.gl.GetUniformLocation(m.showProg, "u_fb"), 0);
    m.uShowSrc = m.gl.GetUniformLocation(m.showProg, "u_src");
    m.uShowKey = m.gl.GetUniformLocation(m.showProg, "u_key");
    m.uShowInside = m.gl.GetUniformLocation(m.showProg, "u_inside");

    // the triangles' vertex layout
    m.gl.GenVertexArrays(1, &m.vao);
    m.gl.GenBuffers(1, &m.vbo);
    m.gl.BindVertexArray(m.vao);
    m.gl.BindBuffer(kArrayBuffer, m.vbo);
    const GLsizei st = sizeof(Vert);
    m.gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, reinterpret_cast<void*>(offsetof(Vert, x)));
    m.gl.VertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, st, reinterpret_cast<void*>(offsetof(Vert, r)));
    m.gl.VertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, st, reinterpret_cast<void*>(offsetof(Vert, u)));
    m.gl.VertexAttribIPointer(3, 4, GL_SHORT, st, reinterpret_cast<void*>(offsetof(Vert, tex)));
    m.gl.VertexAttribIPointer(4, 4, GL_SHORT, st, reinterpret_cast<void*>(offsetof(Vert, win)));
    m.gl.VertexAttribIPointer(5, 1, GL_INT, st, reinterpret_cast<void*>(offsetof(Vert, flags)));
    m.gl.VertexAttribIPointer(6, 4, GL_SHORT, st, reinterpret_cast<void*>(offsetof(Vert, box)));
    for (GLuint i = 0; i < 7; ++i) m.gl.EnableVertexAttribArray(i);
    // the full-target quad
    const float quad[12] = {-1, -1, 1, -1, -1, 1, -1, 1, 1, -1, 1, 1};
    m.gl.GenVertexArrays(1, &m.quadVao);
    m.gl.GenBuffers(1, &m.quadVbo);
    m.gl.BindVertexArray(m.quadVao);
    m.gl.BindBuffer(kArrayBuffer, m.quadVbo);
    m.gl.BufferData(kArrayBuffer, sizeof quad, quad, 0x88E4 /* GL_STATIC_DRAW */);
    m.gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    m.gl.EnableVertexAttribArray(0);
    m.verts.reserve(1 << 16);
    m.dirtyY1 = 0;
    m.dirtyY2 = 511;
    m.restore();
    ok_ = true;
}

GlRenderer::~GlRenderer() = default;

void GlRenderer::setModelStyle(const ModelStyle& s) { impl_->style = s; }

const void* GlRenderer::createMesh(const std::uint8_t* d, size_t size, const std::uint16_t* lookFaces, const std::uint8_t* lookWeights,
                                   const float* lookNormals, std::uint32_t lookVerts, std::string& err) {
    Impl& m = *impl_;
    m.flush();
    if (!m.meshInit(err)) return nullptr;
    // "FE2HM01": counts (vertices, indices, extra 16-byte records, materials,
    // original faces), then the vertices, the indices and per material its
    // index range and RGBA texture
    if (size < 28 || std::memcmp(d, "FE2HM01", 8) != 0) {
        err = "not a .hm file";
        return nullptr;
    }
    std::uint32_t cnt[5];
    std::memcpy(cnt, d + 8, 20);
    size_t o = 28 + static_cast<size_t>(cnt[2]) * 16;
    const size_t vbytes = static_cast<size_t>(cnt[0]) * sizeof(HmVert);
    if (o + vbytes + static_cast<size_t>(cnt[1]) * 4 > size) {
        err = "truncated .hm file";
        return nullptr;
    }
    auto mesh = std::make_unique<Impl::Mesh>();
    mesh->nverts = cnt[0];
    const std::uint32_t nidx = cnt[1];
    std::vector<HmVert> v(mesh->nverts);
    std::memcpy(v.data(), d + o, vbytes);
    for (HmVert& q : v)
        for (int k = 0; k < 4; ++k)
            if (q.joints[k] >= fe::HwMeshDraw::kMaxBones) q.weights[k] = 0;
    // outline normals: averaged over every vertex at the same place, so the shell stays closed at seams
    std::vector<float> ink(static_cast<size_t>(mesh->nverts) * 3);
    {
        std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> at;
        at.reserve(mesh->nverts);
        for (std::uint32_t i = 0; i < mesh->nverts; ++i) {
            std::uint64_t k = 1469598103934665603ull;
            for (int a = 0; a < 3; ++a) k = (k ^ static_cast<std::uint64_t>(std::lround(v[i].pos[a] * 1000.0f))) * 1099511628211ull;
            at[k].push_back(i);
        }
        for (auto& entry : at) {
            float s3[3] = {0, 0, 0};
            for (std::uint32_t i : entry.second)
                for (int a = 0; a < 3; ++a) s3[a] += v[i].nrm[a];
            const float l = std::sqrt(s3[0] * s3[0] + s3[1] * s3[1] + s3[2] * s3[2]);
            for (std::uint32_t i : entry.second)
                for (int a = 0; a < 3; ++a) ink[i * 3 + a] = l > 1e-6f ? s3[a] / l : v[i].nrm[a];
        }
    }
    auto& g = m.gl;
    g.GenVertexArrays(1, &mesh->vao);
    g.BindVertexArray(mesh->vao);
    GLuint buf[5];
    g.GenBuffers(5, buf);
    g.BindBuffer(kArrayBuffer, buf[0]);
    g.BufferData(kArrayBuffer, static_cast<GLsizeiptr>(vbytes), v.data(), kStaticDraw);
    g.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 44, reinterpret_cast<void*>(0));
    g.VertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 44, reinterpret_cast<void*>(12));
    g.VertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 44, reinterpret_cast<void*>(24));
    g.VertexAttribIPointer(3, 4, GL_UNSIGNED_BYTE, 44, reinterpret_cast<void*>(32));
    g.VertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, 44, reinterpret_cast<void*>(36));
    g.VertexAttribIPointer(5, 1, GL_UNSIGNED_SHORT, 44, reinterpret_cast<void*>(40));
    g.BindBuffer(kArrayBuffer, buf[1]);
    g.BufferData(kArrayBuffer, static_cast<GLsizeiptr>(ink.size() * 4), ink.data(), kStaticDraw);
    g.VertexAttribPointer(6, 3, GL_FLOAT, GL_FALSE, 12, nullptr);
    for (GLuint i = 0; i < 7; ++i) g.EnableVertexAttribArray(i);
    if (lookFaces && lookWeights && lookNormals && lookVerts == mesh->nverts) {
        std::vector<std::uint8_t> lb(static_cast<size_t>(mesh->nverts) * 12);
        for (size_t i = 0; i < mesh->nverts; ++i) {
            std::memcpy(&lb[i * 12], lookFaces + i * 4, 8);
            std::memcpy(&lb[i * 12 + 8], lookWeights + i * 4, 4);
        }
        g.BindBuffer(kArrayBuffer, buf[2]);
        g.BufferData(kArrayBuffer, static_cast<GLsizeiptr>(lb.size()), lb.data(), kStaticDraw);
        g.VertexAttribIPointer(7, 4, GL_UNSIGNED_SHORT, 12, nullptr);
        g.VertexAttribPointer(8, 4, GL_UNSIGNED_BYTE, GL_TRUE, 12, reinterpret_cast<void*>(8));
        g.BindBuffer(kArrayBuffer, buf[3]);
        g.BufferData(kArrayBuffer, static_cast<GLsizeiptr>(mesh->nverts) * 12, lookNormals, kStaticDraw);
        g.VertexAttribPointer(9, 3, GL_FLOAT, GL_FALSE, 12, nullptr);
        for (GLuint i = 7; i < 10; ++i) g.EnableVertexAttribArray(i);
        mesh->hasLook = true;
    }
    o += vbytes;
    g.BindBuffer(kElementArrayBuffer, buf[4]);
    g.BufferData(kElementArrayBuffer, static_cast<GLsizeiptr>(nidx) * 4, d + o, kStaticDraw);
    o += static_cast<size_t>(nidx) * 4;
    g.BindVertexArray(0);
    for (std::uint32_t i = 0; i < cnt[3]; ++i) {
        std::uint32_t h[4];
        if (o + 16 > size) break;
        std::memcpy(h, d + o, 16);
        o += 16;
        const size_t bytes = static_cast<size_t>(h[2]) * h[3] * 4;
        if (o + bytes > size || h[0] + h[1] > nidx) break;
        Impl::Mesh::Mat mat{h[0], h[1], 0};
        glGenTextures(1, &mat.tex);
        glBindTexture(GL_TEXTURE_2D, mat.tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexImage2D(GL_TEXTURE_2D, 0, kRgba8, static_cast<GLsizei>(h[2]), static_cast<GLsizei>(h[3]), 0, GL_RGBA, GL_UNSIGNED_BYTE, d + o);
        // filtered with mipmaps: the remodels' textures are drawn smaller than their size
        g.GenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameterf(GL_TEXTURE_2D, 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY */, 16.0f);
        while (glGetError() != GL_NO_ERROR) {
        }
        o += bytes;
        mesh->mats.push_back(mat);
    }
    m.restore();
    m.meshes.push_back(std::move(mesh));
    return m.meshes.back().get();
}

void GlRenderer::mesh(const fe::HwMeshDraw& d) {
    Impl& m = *impl_;
    const auto* mesh = static_cast<const Impl::Mesh*>(d.mesh);
    if (!mesh || !m.meshProg || d.h < 1.0f || d.nbones < 1) return;
    if (d.areaX2 < d.areaX1 || d.areaY2 < d.areaY1) return;
    m.flush();
    m.sendVram();
    auto& g = m.gl;
    const GLuint target = m.target();
    const int S = m.S;
    const int x1 = d.areaX1, y1 = d.areaY1, aw = (d.areaX2 - d.areaX1 + 1) * S, ah = (d.areaY2 - d.areaY1 + 1) * S;
    if (d.shadow && m.style.shadows) m.shadow(d, mesh, target);
    const bool aa = m.style.aa > 1 && m.aaTarget(aw, ah, m.style.aa);
    const fe::u64 depthKey = d.pass;
    auto clearDepth = [&]() {
        glDisable(GL_SCISSOR_TEST);
        glDepthMask(GL_TRUE);
        glStencilMask(0xFF);
        glClearDepth(1.0);
        glClearStencil(0);
        glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    };
    if (aa) {
        // the same mapping of video memory as the picture, shifted to the area
        g.BindFramebuffer(kFramebuffer, m.aaFbo);
        glViewport(-x1 * S, -y1 * S, m.W, m.H);
        if (m.aaDepthPass != depthKey || m.aaDepthTarget != target) {  // one depth buffer per linked list
            m.aaDepthPass = depthKey;
            m.aaDepthTarget = target;
            clearDepth();
        }
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, aw, ah);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
    } else {
        g.BindFramebuffer(kFramebuffer, target);
        if (m.depthOn[0] != target && m.depthOn[1] != target) {
            g.FramebufferRenderbuffer(kFramebuffer, kDepthStencilAttachment, kRenderbuffer, m.depthRb);
            (m.depthOn[0] ? m.depthOn[1] : m.depthOn[0]) = target;
        }
        glViewport(0, 0, m.W, m.H);
        if (m.depthPass != depthKey || m.depthTarget != target) {
            m.depthPass = depthKey;
            m.depthTarget = target;
            clearDepth();
        }
        glEnable(GL_SCISSOR_TEST);
        glScissor(x1 * S, y1 * S, aw, ah);
    }
    const float alpha = aa ? 1.0f : 0.0f;  // coverage into the anti-aliasing target; the mask bit (0) into the picture
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    g.UseProgram(m.meshProg);
    float ub[fe::HwMeshDraw::kMaxBones * 12] = {};
    const int nb = std::min(d.nbones, fe::HwMeshDraw::kMaxBones);
    std::memcpy(ub, d.bones, sizeof(float) * 12 * static_cast<size_t>(nb));
    g.Uniform4fv(m.umBones, fe::HwMeshDraw::kMaxBones * 3, ub);
    // the y squash of the GTE's view (512-wide mode): row 1 against row 0 of the root part
    const float* b = d.bones;
    const float r0 = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]), r1 = std::sqrt(b[4] * b[4] + b[5] * b[5] + b[6] * b[6]);
    const float ys = r0 > 0.01f && r1 > 0.01f ? r1 / r0 : 0.625f;
    const auto& st = m.style;
    g.Uniform4f(m.umProj, d.h, d.ofx, d.ofy, ys);
    g.Uniform4f(m.umOff, static_cast<float>(d.offX), static_cast<float>(d.offY), 0, 0);
    g.Uniform1f(m.umShade, st.shade);
    g.Uniform4f(m.umFix, mesh->hasLook && st.light ? 1.0f : 0.0f, mesh->hasLook && st.normals ? 1.0f : 0.0f, 0, 0);
    g.Uniform4f(m.umFix2, 0, st.sheenOn ? st.sheen : 0.0f, 1, 0);
    g.ActiveTexture(kTexture0 + 1);
    glBindTexture(GL_TEXTURE_2D, m.colorsTex);
    const int nc = std::min<int>(static_cast<int>(d.colors.size()), 2048);
    if (nc > 0) glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, nc, 1, GL_RGBA, GL_UNSIGNED_BYTE, d.colors.data());
    g.ActiveTexture(kTexture0);
    g.BindVertexArray(mesh->vao);
    auto drawAll = [&](bool textured) {
        for (const auto& mat : mesh->mats) {
            if (!mat.count) continue;
            if (textured) glBindTexture(GL_TEXTURE_2D, mat.tex);
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mat.count), GL_UNSIGNED_INT,
                           reinterpret_cast<void*>(static_cast<size_t>(mat.first) * 4));
        }
    };
    g.Uniform4f(m.umInk, 0, 0, 0, alpha);
    const bool ink2 = st.ink && st.outlinePx > 0;
    if (ink2) {  // the bodies mark the stencil: the silhouette is drawn only outside them
        glEnable(GL_STENCIL_TEST);
        glStencilMask(0xFF);
        glStencilFunc(GL_ALWAYS, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    }
    drawAll(true);
    if (ink2) {
        // inner lines thin; the silhouette thicker, only where no body is;
        // both at least ~1.5 pixels of an 8x picture wide
        const float minpx = st.inkMin / 8.0f;
        glStencilMask(0x00);
        glDisable(GL_STENCIL_TEST);
        g.Uniform4f(m.umFix2, minpx, 0, 0, 0);
        g.Uniform4f(m.umInk, st.outlinePx * st.inkInner, st.outlineDepth, st.outlineWorld * st.inkInner, alpha);
        drawAll(false);
        glEnable(GL_STENCIL_TEST);
        glStencilFunc(GL_EQUAL, 0, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
        g.Uniform4f(m.umFix2, minpx * 1.4f, 0, 0, 0);
        g.Uniform4f(m.umInk, st.outlinePx * st.inkSil, st.outlineDepth, st.outlineWorld * st.inkSil, alpha);
        drawAll(false);
        glDisable(GL_STENCIL_TEST);
        glStencilMask(0xFF);
    } else if (st.outlinePx > 0) {
        g.Uniform4f(m.umInk, st.outlinePx, st.outlineDepth, st.outlineWorld, alpha);
        drawAll(false);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    if (aa) {
        // resolve, then lay it over the picture premultiplied by coverage (the picture's alpha, the mask bit, kept)
        g.BindFramebuffer(kReadFramebuffer, m.aaFbo);
        g.BindFramebuffer(kDrawFramebuffer, m.aaResFbo);
        g.BlitFramebuffer(0, 0, aw, ah, 0, 0, aw, ah, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        g.BindFramebuffer(kFramebuffer, target);
        glViewport(x1 * S, y1 * S, aw, ah);
        g.UseProgram(m.compProg);
        g.Uniform2i(m.ucOrigin, x1 * S, y1 * S);
        g.ActiveTexture(kTexture0);
        glBindTexture(GL_TEXTURE_2D, m.aaResTex);
        glEnable(GL_BLEND);
        g.BlendEquation(kFuncAdd);
        g.BlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        g.BindVertexArray(m.quadVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    m.restore();
}

void GlRenderer::dirty(int y1, int y2) {
    Impl& m = *impl_;
    m.dirtyY1 = std::min(m.dirtyY1, y1);
    m.dirtyY2 = std::max(m.dirtyY2, y2);
}

void GlRenderer::triangle(const fe::HwVertex v[3], const fe::HwState& s) {
    Impl& m = *impl_;
    if (s.areaX2 < s.areaX1 || s.areaY2 < s.areaY1) return;
    float x1 = v[0].x, x2 = v[0].x, y1 = v[0].y, y2 = v[0].y;
    for (int k = 1; k < 3; ++k) {
        x1 = std::min(x1, v[k].x);
        x2 = std::max(x2, v[k].x);
        y1 = std::min(y1, v[k].y);
        y2 = std::max(y2, v[k].y);
    }
    const int bx1 = std::max(static_cast<int>(x1), s.areaX1), by1 = std::max(static_cast<int>(y1), s.areaY1);
    const int bx2 = std::min(static_cast<int>(x2) + 1, s.areaX2), by2 = std::min(static_cast<int>(y2) + 1, s.areaY2);
    if (bx2 < bx1 || by2 < by1) return;
    if (s.textured && s.depth >= 2) {
        // a 15-bit texture: read from the picture, so what this batch has
        // drawn there must be in it first
        const int tx1 = s.tpx, ty1 = s.tpy, tx2 = s.tpx + 255, ty2 = s.tpy + 255;
        if (m.drawn.meets(tx1, ty1, tx2, ty2)) m.flush();
        m.hiRead.add(tx1, ty1, std::min(tx2, 1023), std::min(ty2, 511));
    }
    m.drawn.add(bx1, by1, bx2, by2);
    const int flags = (s.textured ? 1 : 0) | (s.raw ? 2 : 0) | (s.depth << 2) | (s.semi ? 16 : 0) | (s.setMask ? 32 : 0) |
                      (s.precise ? 64 : 0);
    const std::int16_t box[4] = {static_cast<std::int16_t>(std::min({v[0].u, v[1].u, v[2].u})),
                                 static_cast<std::int16_t>(std::min({v[0].v, v[1].v, v[2].v})),
                                 static_cast<std::int16_t>(std::max({v[0].u, v[1].u, v[2].u})),
                                 static_cast<std::int16_t>(std::max({v[0].v, v[1].v, v[2].v}))};
    auto push = [&]() {
        const GLint first = static_cast<GLint>(m.verts.size());
        for (int k = 0; k < 3; ++k) {
            Vert q;
            q.x = v[k].x;
            q.y = v[k].y;
            q.w = v[k].w > 0 ? v[k].w : 1.0f;
            q.r = v[k].r;
            q.g = v[k].g;
            q.b = v[k].b;
            q.a = 255;
            q.u = v[k].u;
            q.v = v[k].v;
            q.tex[0] = static_cast<std::int16_t>(s.tpx);
            q.tex[1] = static_cast<std::int16_t>(s.tpy);
            q.tex[2] = static_cast<std::int16_t>(s.clutX);
            q.tex[3] = static_cast<std::int16_t>(s.clutY);
            q.win[0] = static_cast<std::int16_t>(s.twMaskX);
            q.win[1] = static_cast<std::int16_t>(s.twMaskY);
            q.win[2] = static_cast<std::int16_t>(s.twOffX);
            q.win[3] = static_cast<std::int16_t>(s.twOffY);
            q.flags = flags;
            std::memcpy(q.box, box, sizeof box);
            m.verts.push_back(q);
        }
        return first;
    };
    if (!s.semi) {
        m.addCmd(push(), -1, 0, s);
    } else if (!s.textured) {
        m.addCmd(push(), s.blend, 0, s);
    } else {
        // textured and semi-transparent: the opaque texels, then the others blended
        m.addCmd(push(), -1, 1, s);
        m.addCmd(push(), s.blend, 2, s);
    }
    if (m.verts.size() > (1u << 20)) m.flush();
}

void GlRenderer::fill(int x, int y, int w, int h, fe::u16 colour) {
    Impl& m = *impl_;
    m.flush();
    m.gl.BindFramebuffer(kFramebuffer, m.target());
    glEnable(GL_SCISSOR_TEST);
    glScissor(x * m.S, y * m.S, w * m.S, h * m.S);
    glClearColor((colour & 31) / 31.0f, ((colour >> 5) & 31) / 31.0f, ((colour >> 10) & 31) / 31.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    m.restore();
}

void GlRenderer::copy(int sx, int sy, int dx, int dy, int w, int h) {
    Impl& m = *impl_;
    m.flush();
    m.blit(m.target(), m.tmpFbo, sx, sy, w, h, sx, sy);
    m.blit(m.tmpFbo, m.target(), sx, sy, w, h, dx, dy);
    m.restore();
}

void GlRenderer::upload(int x, int y, int w, int h) {
    Impl& m = *impl_;
    m.flush();
    m.sendVram();
    m.gl.BindFramebuffer(kFramebuffer, m.target());
    glViewport(0, 0, m.W, m.H);
    glEnable(GL_SCISSOR_TEST);
    glScissor(x * m.S, y * m.S, w * m.S, h * m.S);
    m.gl.UseProgram(m.uploadProg);
    m.gl.ActiveTexture(kTexture0);
    glBindTexture(GL_TEXTURE_2D, m.vramTex);
    m.gl.BindVertexArray(m.quadVao);
    m.gl.Uniform4f(m.uUploadSrc, 0, 0, 1, 1);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    m.restore();
}

void GlRenderer::uploadHires(int x, int y, int w, int h, const fe::u16* pixels, size_t stride) {
    Impl& m = *impl_;
    m.flush();
    // the console's colour layout (red in the low bits, bit 15 the mask) is
    // OpenGL's RGBA 1-5-5-5 reversed
    glBindTexture(GL_TEXTURE_2D, m.fbTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    glPixelStorei(kUnpackRowLength, static_cast<GLint>(stride));
    glTexSubImage2D(GL_TEXTURE_2D, 0, x * m.S, y * m.S, w * m.S, h * m.S, GL_RGBA, kUnsignedShort1555Rev, pixels);
    glPixelStorei(kUnpackRowLength, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void GlRenderer::snapshot(int x1, int y1, int x2, int y2) {
    Impl& m = *impl_;
    m.flush();
    if (!m.snapTex) {
        std::string err;
        m.snapTex = m.makeTexture(kRgba8, GL_RGBA, GL_UNSIGNED_BYTE, m.W, m.H, GL_NEAREST);
        m.snapFbo = m.makeFbo(m.snapTex, err);
        m.mixTex = m.makeTexture(kRgba8, GL_RGBA, GL_UNSIGNED_BYTE, m.W, m.H, GL_LINEAR);
        m.mixFbo = m.makeFbo(m.mixTex, err);
    }
    m.blit(m.fbFbo, m.snapFbo, x1, y1, x2 - x1 + 1, y2 - y1 + 1, x1, y1);
    m.restore();
}

void GlRenderer::beginBetween(int x1, int y1, int x2, int y2) {
    Impl& m = *impl_;
    m.flush();
    if (!m.mixFbo) return;
    m.blit(m.snapFbo, m.mixFbo, x1, y1, x2 - x1 + 1, y2 - y1 + 1, x1, y1);
    m.restore();
    m.between = true;
}

void GlRenderer::endBetween() {
    Impl& m = *impl_;
    m.flush();
    m.between = false;
}

void GlRenderer::flush() { impl_->flush(); }

void GlRenderer::show(bool between, int x, int y, int w, int h, int vx, int vy, int vw, int vh, bool key) {
    Impl& m = *impl_;
    m.flush();
    m.gl.BindFramebuffer(kFramebuffer, 0);
    glViewport(vx, vy, vw, vh);
    glDisable(GL_SCISSOR_TEST);
    m.gl.UseProgram(m.showProg);
    m.gl.ActiveTexture(kTexture0);
    glBindTexture(GL_TEXTURE_2D, between && m.mixTex ? m.mixTex : m.fbTex);
    m.gl.Uniform4f(m.uShowSrc, x / 1024.0f, y / 512.0f, w / 1024.0f, h / 512.0f);
    const float hx = 0.5f / m.W, hy = 0.5f / m.H;
    m.gl.Uniform4f(m.uShowInside, x / 1024.0f + hx, y / 512.0f + hy, (x + w) / 1024.0f - hx, (y + h) / 512.0f - hy);
    m.gl.Uniform1i(m.uShowKey, key ? 1 : 0);
    m.gl.BindVertexArray(m.quadVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    m.restore();
}

void GlRenderer::read(bool between, int x, int y, int w, int h, std::vector<std::uint8_t>& rgb, int& outW, int& outH) {
    Impl& m = *impl_;
    m.flush();
    outW = w * m.S;
    outH = h * m.S;
    rgb.resize(static_cast<size_t>(outW) * outH * 3);
    m.gl.BindFramebuffer(kReadFramebuffer, between && m.mixFbo ? m.mixFbo : m.fbFbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(x * m.S, y * m.S, outW, outH, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());  // video memory row order: top first
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    m.restore();
}

}  // namespace app
