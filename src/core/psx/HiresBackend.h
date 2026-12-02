// Where the high-resolution picture is drawn when it is not drawn by the CPU:
// the Gpu draws everything into video memory at the console's resolution
// (what the game sees), and hands each primitive to a backend as well, which
// draws it at the render scale (on the graphics card). Positions are in
// native pixels; the backend scales them.
#pragma once

#include <vector>

#include "psx/Machine.h"

namespace fe {

struct HwVertex {
    float x, y;       // native pixels, drawing offset included; fractional where known precisely
    float w;          // perspective: depth relative to the triangle's nearest point (1 = flat, as the console draws)
    u8 r, g, b;       // colour (or texture modulation, 128 = unchanged)
    u8 pad;
    float u, v;       // texture coordinates, 0..255 within the texture page
};

struct HwState {
    bool textured = false, semi = false, raw = false;
    int blend = 0;            // semi-transparency: 0 B/2+F/2, 1 B+F, 2 B-F, 3 B+F/4
    int depth = 0;            // texture colours: 0 4-bit, 1 8-bit, 2 15-bit
    int tpx = 0, tpy = 0;     // texture page
    int clutX = 0, clutY = 0;
    int twMaskX = 0, twMaskY = 0, twOffX = 0, twOffY = 0;  // texture window
    bool setMask = false;
    bool precise = false;     // placed at precise positions: keep texture reads inside its own texture rectangle
    int areaX1 = 0, areaY1 = 0, areaX2 = 1023, areaY2 = 511;  // drawing area (inclusive)
};

// A remaster character model (app/Models.cpp): a skinned mesh drawn in the
// geometry engine's view space, projected as the game projects.
struct HwMeshDraw {
    static constexpr int kMaxBones = 20;
    const void* mesh = nullptr;  // the backend's own mesh (made by it)
    u32 actor = 0;               // which actor: the frames in between blend its pose with the one before
    int nbones = 0;
    float bones[kMaxBones * 12]{};  // per part: 3x4 row-major, model space -> view space
    std::vector<u32> colors;        // the game's lit colour per original face (0x00BBGGRR)
    float h = 0, ofx = 0, ofy = 0;  // projection plane distance and screen offset (GTE H, OFX, OFY)
    // its soft shadow, drawn first: the floor (point, unit normal up), the
    // light's direction, the fade height, blur radius (native pixels) and darkness
    // the camera of the background picture it was drawn over (a moving camera
    // with a known track): the frames in between take the pose before into
    // this camera before blending
    bool hasCam = false;
    float camV[9]{}, camE[3]{};
    bool shadow = false;
    float plane[6]{}, light[3]{}, fade = 1, blur = 0, strength = 0;
    // set by the Gpu
    int areaX1 = 0, areaY1 = 0, areaX2 = 0, areaY2 = 0, offX = 0, offY = 0;
    u64 pass = 0;  // the depth buffer is shared by the meshes of one pass
};

class HiresBackend {
public:
    virtual ~HiresBackend() = default;
    virtual void triangle(const HwVertex v[3], const HwState& s) = 0;
    // Native rectangles; they never wrap (the Gpu splits them).
    virtual void fill(int x, int y, int w, int h, u16 colour) = 0;
    virtual void copy(int sx, int sy, int dx, int dy, int w, int h) = 0;
    // Pixels written to video memory by the CPU: drawn from video memory, enlarged.
    virtual void upload(int x, int y, int w, int h) = 0;
    // An enlarged picture (AI upscaling) for a native rectangle: `pixels` at
    // the render scale, `stride` pixels per row, 15-bit like video memory.
    virtual void uploadHires(int x, int y, int w, int h, const u16* pixels, size_t stride) = 0;
    // Rows of native video memory that changed (textures and palettes are read from it).
    virtual void dirty(int y1, int y2) = 0;
    // 60 fps: keep the high-resolution picture of a native rectangle aside
    // (snapshot), and later draw a frame starting from it; in between,
    // primitives go to that frame instead of the picture.
    virtual void snapshot(int x1, int y1, int x2, int y2) = 0;
    virtual void beginBetween(int x1, int y1, int x2, int y2) = 0;
    virtual void endBetween() = 0;
    virtual void mesh(const HwMeshDraw&) {}
};

}  // namespace fe
