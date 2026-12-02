#include "Models.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <unordered_map>
#include <vector>

#include "GlRenderer.h"
#include "RemasterPack.h"
#include "psx/Cdrom.h"
#include "psx/Gpu.h"

extern "C" {
#include "mlook.h"
}

namespace app {

namespace {

constexpr int kMaxParts = fe::HwMeshDraw::kMaxBones;
constexpr int kMaxInst = 32;
constexpr int kMaxFaces = 2048;

// FE1 (USA, all four discs): the part and skin part drawers, and the word
// telling which of the two packet buffers is being filled
constexpr fe::u32 kPartFn = 0x80025EDC, kSkinFn = 0x80025FF0, kBufWord = 0x80087188;

// look fixes (helix mlook.h)
constexpr int kFixStale = MFIX_STALE, kFixSteady = MFIX_STEADY;

struct Face {
    fe::u32 off;
    fe::u8 code, nv;
    fe::s16 duv[6];
};
struct Part {
    int parent = -1, joint[3]{};
    float jw[3]{};  // the joint in model space (the sum down from the root)
    std::vector<std::array<fe::s16, 3>> verts;
    std::vector<Face> faces;
    fe::u32 primsLen = 0, primsA = 0, primsB = 0, faceBase = 0;
};
struct Model {
    std::string name;
    int nparts = 0, totalFaces = 0;
    Part parts[kMaxParts];
    std::vector<std::string> mats;  // the RMD's TIM names: tell twins with one mesh apart
    std::string hmFile;
    bool shadow = false;  // the blob under every character (SHADOW.RMD): no mesh, replaced by the soft shadow
    fe::u32 keepParts = 0;  // skin parts the mesh cannot pose: their polygons stay drawn
    // the mesh: read on a thread, made on the main thread
    std::atomic<int> state{0};  // 0 not asked, 1 reading, 2 bytes ready, 3 made, 4 failed
    std::vector<fe::u8> file;
    MLook* look = nullptr;
    const void* mesh = nullptr;
};

struct Inst {
    int model = -1;
    fe::u32 rec[kMaxParts]{};
    fe::u32 P[2][kMaxParts]{};
    fe::u64 stamp[2]{};
    fe::u64 drawnIn[2]{};  // linked list in which the mesh was drawn
    float bones[2][kMaxParts][12]{};
    fe::u8 has[2][kMaxParts]{};
    float rel[kMaxParts][12]{};
    fe::u8 relOk[kMaxParts]{};
    fe::s8 relTo[kMaxParts]{};
    float h[2]{}, ofx[2]{}, ofy[2]{};
    float steady[kMaxParts][3]{};
    fe::u64 steadyFrame = 0;
    fe::u64 linkFrame[2]{};  // a blob: the character it lies under (actor index + 1), found once per frame
    int link[2]{};
    fe::u32 prevcol[kMaxFaces]{};
    fe::u64 prevcolFrame = 0;
};

const fe::u8* uvOffsets(fe::u8 code, int& n) {
    static const fe::u8 FT3[3] = {12, 20, 28}, FT4[4] = {12, 20, 28, 36}, GT3[3] = {12, 24, 36}, GT4[4] = {12, 24, 36, 48};
    switch (code & 0xFC) {
        case 0x24: n = 3; return FT3;
        case 0x2C: n = 4; return FT4;
        case 0x34: n = 3; return GT3;
        case 0x3C: n = 4; return GT4;
        default: n = 0; return nullptr;
    }
}

void affineMul(const float* a, const float* b, float* o) {
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 4; c++) o[r * 4 + c] = a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c];
        o[r * 4 + 3] += a[r * 4 + 3];
    }
}

bool affineInverse(const float* m, float* o) {
    float a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
    float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (std::fabs(det) < 1e-9f) return false;
    float k = 1.0f / det;
    float r[9] = {(e * i - f * h) * k, (c * h - b * i) * k, (b * f - c * e) * k, (f * g - d * i) * k, (a * i - c * g) * k,
                  (c * d - a * f) * k, (d * h - e * g) * k, (b * g - a * h) * k, (a * e - b * d) * k};
    for (int rr = 0; rr < 3; rr++) {
        o[rr * 4] = r[rr * 3];
        o[rr * 4 + 1] = r[rr * 3 + 1];
        o[rr * 4 + 2] = r[rr * 3 + 2];
        o[rr * 4 + 3] = -(r[rr * 3] * m[3] + r[rr * 3 + 1] * m[7] + r[rr * 3 + 2] * m[11]);
    }
    return true;
}

void boneApply(const float* b, const float* v, float* o) {
    for (int r = 0; r < 3; r++) o[r] = b[r * 4] * v[0] + b[r * 4 + 1] * v[1] + b[r * 4 + 2] * v[2] + b[r * 4 + 3];
}

}  // namespace

struct Models::Impl {
    fe::Machine& m;
    GlRenderer& gl;
    std::string dir, modelsDir, error;
    std::vector<std::unique_ptr<Model>> models;
    Inst insts[kMaxInst];
    int ninst = 0;
    std::vector<fe::u8> owner;  // per RAM word: the actor (index + 1) whose packets are there
    fe::u32 lastPkt[kMaxInst + 1]{};
    fe::u64 lastSerial = ~0ull;
    int fix = MFIX_DEFAULT;
    // soft shadows (swap_props.txt SHADOW_* lines)
    float shadowStrength = 1.3f, shadowBlur = 18.0f, shadowTilt = 0.7f, shadowFade = 0.8f;
    // identification cache
    static constexpr int kCache = 512;
    struct CacheEntry {
        fe::u32 P = 0, hdr = 0;
        fe::s16 model = -1, part = -1;
        fe::u64 when = 0;
    } cache[kCache];
    // the current run of parts
    Inst* runInst = nullptr;
    int runModel = -1, runPart = 0;
    fe::u32 runBuf = 0;
    fe::u64 runFrame = 0;
    int logs = 0;

    // ---- moving cameras (the pack's cam_tracks.txt) --------------------------------
    // Which background movie frame is on screen: libcd's StGetNext gives each
    // STR frame's number and first disc sector; when the game puts a frame
    // into one of its two movie buffers (video memory), the frame number it
    // reads tells the sector, and the pack's <movie>.idx files (the last
    // sector of every STR frame) the movie and frame. cam_tracks.txt has the
    // camera of every frame of the movies whose camera moves.
    static constexpr fe::u32 kStGetNext = 0x80061D3C, kStrFrameNo = 0x800A4FB4, kBufStruct[2] = {0x80092F58, 0x80092F5C};
    struct Movie {
        std::string name;
        fe::u32 lba0 = 0, lba1 = 0;
        std::vector<fe::u32> idx;
    };
    std::vector<Movie> discMovies[4];
    struct Track {
        std::vector<std::array<float, 8>> frames;  // eye xyz, target xyz, roll, fov
        std::vector<bool> have;
    };
    std::unordered_map<std::string, Track> tracks;
    struct Recent {
        fe::u32 frameNo = 0, lba = 0;
    } recent[32];
    unsigned recentPos = 0;
    int bufMovie[2] = {-1, -1}, bufFrame[2] = {0, 0}, bufDisc[2] = {0, 0};
    int bgBuf = -1;
    fe::u64 bgList = ~0ull;

    void loadTracks(const std::string& dataDir) {
        if (FILE* f = std::fopen((modelsDir + "/cam_tracks.txt").c_str(), "r")) {
            char line[512];
            while (std::fgets(line, sizeof line, f)) {
                char mv[64];
                int fr;
                std::array<float, 8> c;
                if (line[0] == '#' || std::sscanf(line, "%63s %d %f %f %f %f %f %f %f %f", mv, &fr, &c[0], &c[1], &c[2], &c[3], &c[4], &c[5],
                                                  &c[6], &c[7]) != 10 || fr < 0 || fr > 100000)
                    continue;
                Track& t = tracks[mv];
                if (t.frames.size() <= static_cast<size_t>(fr)) {
                    t.frames.resize(fr + 1);
                    t.have.resize(fr + 1, false);
                }
                t.frames[fr] = c;
                t.have[fr] = true;
            }
            std::fclose(f);
        }
        for (int disc = 0; disc < 4; ++disc) {
            const std::string d = dataDir + "/movies/disc" + std::to_string(disc + 1);
            FILE* f = std::fopen((d + "/movies.txt").c_str(), "r");
            if (!f) continue;
            char line[512];
            while (std::fgets(line, sizeof line, f)) {
                char name[64], file[256];
                unsigned a, b, origin;
                if (line[0] == '#' || std::sscanf(line, "%63s %u %u %u %255s", name, &a, &b, &origin, file) < 5) continue;
                if (!tracks.count(name) && !std::getenv("FE_DBG_CAMFIX")) continue;  // only movies with a moving camera matter here
                Movie mv{name, a, b, {}};
                if (FILE* fi = std::fopen((d + "/" + name + ".idx").c_str(), "rb")) {
                    fe::u32 v;
                    while (std::fread(&v, 4, 1, fi) == 1) mv.idx.push_back(v);
                    std::fclose(fi);
                }
                if (!mv.idx.empty()) discMovies[disc].push_back(std::move(mv));
            }
            std::fclose(f);
        }
    }
    int discIndex() {
        if (!m.cd || !m.cd->disc) return -1;
        const std::string& v = m.cd->disc->volumeId();
        return v == "SLUS-00920" ? 0 : v == "SLUS-01056" ? 1 : v == "SLUS-01057" ? 2 : v == "SLUS-01058" ? 3 : -1;
    }
    // StGetNext returned a frame: its number and first sector
    void streamFrame(fe::u32 hdrOut) {
        const fe::u32 hdr = r32(hdrOut);
        auto bcd = [](fe::u8 v) { return (v >> 4) * 10 + (v & 15); };
        const int lba = (bcd(r8(hdr + 0x1C)) * 60 + bcd(r8(hdr + 0x1D))) * 75 + bcd(r8(hdr + 0x1E)) - 150;
        recent[recentPos & 31] = {r32(hdr + 8), static_cast<fe::u32>(lba)};
        ++recentPos;
    }
    // the rectangle of movie buffer s's main part (256 x 160) in video memory
    bool bufRect(int s, int& rx, int& ry, int& rw, int& rh) {
        const fe::u32 st = r32(kBufStruct[s]);
        if ((st >> 24) != 0x80) return false;
        const fe::u32 ra = r32(st);
        if ((ra >> 24) != 0x80) return false;
        rx = static_cast<fe::s16>(r16(ra));
        ry = static_cast<fe::s16>(r16(ra + 2));
        rw = static_cast<fe::s16>(r16(ra + 4));
        rh = static_cast<fe::s16>(r16(ra + 6));
        return rw > 0 && rh > 0;
    }
    // a movie picture's first slice put into a buffer: which movie frame it is
    void upload(int x, int y, int w, int h) {
        if (w != 16 || h != 160) return;
        for (int s = 0; s < 2; ++s) {
            int rx, ry, rw, rh;
            if (!bufRect(s, rx, ry, rw, rh) || x != rx || y != ry) continue;
            bufMovie[s] = -1;
            const int disc = discIndex();
            if (disc < 0) return;
            const fe::u32 frameNo = r32(kStrFrameNo);
            for (int k = 1; k <= 32; ++k) {
                const Recent& r = recent[(recentPos - k) & 31];
                if (r.frameNo != frameNo || !r.lba) continue;
                const auto& list = discMovies[disc];
                for (size_t i = 0; i < list.size(); ++i) {
                    const Movie& mv = list[i];
                    if (r.lba < mv.lba0 || r.lba >= mv.lba1) continue;
                    const auto it = std::lower_bound(mv.idx.begin(), mv.idx.end(), r.lba);  // first frame ending at or after it
                    if (it == mv.idx.end()) continue;
                    bufMovie[s] = static_cast<int>(i);
                    bufFrame[s] = static_cast<int>(it - mv.idx.begin());
                    bufDisc[s] = disc;
                    break;
                }
                break;
            }
            return;
        }
    }
    // a background piece drawn from a movie buffer (a 15-bit textured quad): this list shows that buffer
    void backgroundPacket(fe::u32 a, fe::u32 hdr) {
        const fe::u32 code = r8(a + 7);
        if ((code & 0xFC) != 0x2C || (hdr >> 24) < 9) return;
        const fe::u32 tp = r32(a + 20) >> 16;
        if (((tp >> 7) & 3) != 2) return;
        const int tx = static_cast<int>(tp & 15) * 64, ty = static_cast<int>((tp >> 4) & 1) * 256;
        for (int s = 0; s < 2; ++s) {
            int rx, ry, rw, rh;
            if (bufRect(s, rx, ry, rw, rh) && tx >= rx && tx < rx + rw && ty >= ry && ty < ry + rh) {
                bgBuf = s;
                bgList = m.gpu->listSerial;
                return;
            }
        }
    }
    // the camera (view rows with the GTE's y scale, eye) of the background on screen, when its movie has a track
    bool backgroundCamera(float* V, float* E) {
        if (bgList != m.gpu->listSerial || bgBuf < 0 || bufMovie[bgBuf] < 0) return false;
        const Movie& mv = discMovies[bufDisc[bgBuf]][bufMovie[bgBuf]];
        const auto t = tracks.find(mv.name);
        const int f = bufFrame[bgBuf];
        if (t == tracks.end() || f >= static_cast<int>(t->second.have.size()) || !t->second.have[f]) return false;
        const auto& c = t->second.frames[f];
        float fw[3] = {c[3] - c[0], c[4] - c[1], c[5] - c[2]}, r[3] = {fw[2], 0, -fw[0]}, up[3];
        const float fl = std::sqrt(fw[0] * fw[0] + fw[1] * fw[1] + fw[2] * fw[2]), rl = std::sqrt(r[0] * r[0] + r[2] * r[2]);
        if (fl < 1.0f || rl < 1e-4f) return false;
        for (int i = 0; i < 3; i++) {
            fw[i] /= fl;
            r[i] /= rl;
        }
        up[0] = fw[1] * r[2] - fw[2] * r[1];
        up[1] = fw[2] * r[0] - fw[0] * r[2];
        up[2] = fw[0] * r[1] - fw[1] * r[0];
        const float ang = c[6] * 6.2831853f / 4096.0f, cs = std::cos(ang), sn = std::sin(ang);
        for (int i = 0; i < 3; i++) {
            V[i] = cs * r[i] - sn * up[i];
            V[3 + i] = -0.625f * (sn * r[i] + cs * up[i]);
            V[6 + i] = fw[i];
            E[i] = c[i];
        }
        return true;
    }

    Impl(fe::Machine& mm, GlRenderer& g, const std::string& d) : m(mm), gl(g), dir(d) {}
    ~Impl() {
        for (auto& md : models)
            if (md->look) mlook_free(md->look);
    }

    // ---- guest memory ---------------------------------------------------------
    const fe::u8* at(fe::u32 a) {
        if ((a & 0x1FFFFC00u) == 0x1F800000u) return m.scratch.data() + (a & 0x3FF);
        return m.ramPtr(a & 0x1FFFFF);
    }
    fe::u8 r8(fe::u32 a) { return *at(a); }
    fe::u16 r16(fe::u32 a) {
        fe::u16 v;
        std::memcpy(&v, at(a), 2);
        return v;
    }
    fe::u32 r32(fe::u32 a) {
        fe::u32 v;
        std::memcpy(&v, at(a), 4);
        return v;
    }
    fe::u64 frame() const { return m.frame; }

    // ---- tables ----------------------------------------------------------------
    bool loadTable(const std::string& path, Model& md) {
        FILE* f = std::fopen(path.c_str(), "r");
        if (!f) return false;
        char line[512];
        Part* p = nullptr;
        while (std::fgets(line, sizeof line, f)) {
            if (line[0] == '#' || line[0] == '\n') continue;
            if (!std::strncmp(line, "model ", 6)) {
                char n[32] = "";
                std::sscanf(line + 6, "%31s", n);
                md.name = n;
            } else if (!std::strncmp(line, "mat ", 4)) {
                char n[16] = "";
                std::sscanf(line + 4, "%15s", n);
                md.mats.push_back(n);
            } else if (!std::strncmp(line, "part ", 5)) {
                if (md.nparts >= kMaxParts) break;
                p = &md.parts[md.nparts++];
                unsigned idx, nverts, nfaces, plen, seam, pool, pa, pb;
                char word[16];
                std::sscanf(line + 5, "%u %15s %d %d %d %d %u %u %u %u %u %u %u", &idx, word, &p->parent, &p->joint[0], &p->joint[1],
                            &p->joint[2], &nverts, &nfaces, &plen, &seam, &pool, &pa, &pb);
                p->primsLen = plen;
                p->primsA = pa;
                p->primsB = pb;
            } else if (line[0] == 'v' && line[1] == ' ' && p) {
                int x, y, z;
                std::sscanf(line + 2, "%d %d %d", &x, &y, &z);
                p->verts.push_back({static_cast<fe::s16>(x), static_cast<fe::s16>(y), static_cast<fe::s16>(z)});
            } else if (line[0] == 'f' && line[1] == ' ' && p) {
                Face fc{};
                unsigned off, len, code, n;
                int c = 0;
                std::sscanf(line + 2, "%u %u %u %u%n", &off, &len, &code, &n, &c);
                const char* s = line + 2 + c;
                for (unsigned k = 0; k < 2 * (n - 1) && k < 6; k++) fc.duv[k] = static_cast<fe::s16>(std::strtol(s, const_cast<char**>(&s), 10));
                fc.off = off;
                fc.code = static_cast<fe::u8>(code);
                fc.nv = static_cast<fe::u8>(n);
                p->faces.push_back(fc);
            }
        }
        std::fclose(f);
        if (!md.nparts) return false;
        int fb = 0;
        for (int i = 0; i < md.nparts; i++) {
            md.parts[i].faceBase = static_cast<fe::u32>(fb);
            fb += static_cast<int>(md.parts[i].faces.size());
            float j[3] = {0, 0, 0};
            for (int k = i; k >= 0 && k < md.nparts; k = md.parts[k].parent)
                for (int a = 0; a < 3; a++) j[a] += static_cast<float>(md.parts[k].joint[a]);
            std::memcpy(md.parts[i].jw, j, sizeof j);
        }
        md.totalFaces = fb;
        return true;
    }

    // swap.txt / swap_props.txt: "<table> <file.hm>" lines and the look settings
    void loadSwaps(const char* file, GlRenderer::ModelStyle& st) {
        FILE* f = std::fopen((modelsDir + "/" + file).c_str(), "r");
        if (!f) return;
        char line[512];
        while (std::fgets(line, sizeof line, f)) {
            char a[64] = "", b[300] = "";
            if (line[0] == '#' || std::sscanf(line, "%63s %299s", a, b) < 1) continue;
            if (!std::strcmp(a, "OUTLINE")) {
                std::sscanf(line + 7, "%f %f %f", &st.outlinePx, &st.outlineDepth, &st.outlineWorld);
                continue;
            }
            if (!std::strcmp(a, "SHEEN")) { st.sheen = static_cast<float>(std::atof(b)); continue; }
            if (!std::strcmp(a, "SHADOW_STRENGTH")) { shadowStrength = static_cast<float>(std::atof(b)); continue; }
            if (!std::strcmp(a, "SHADOW_BLUR")) { shadowBlur = static_cast<float>(std::atof(b)); continue; }
            if (!std::strcmp(a, "SHADOW_TILT")) { shadowTilt = static_cast<float>(std::atof(b)); continue; }
            if (!std::strcmp(a, "SHADOW_FADE")) { shadowFade = static_cast<float>(std::atof(b)); continue; }
            if (!std::strcmp(a, "INK")) { std::sscanf(line + 3, "%f %f %f", &st.inkSil, &st.inkInner, &st.inkMin); continue; }
            if (!std::strcmp(a, "SHADE")) {
                if (const char* sm = std::strstr(line, "smooth")) {
                    float v = 0.45f;
                    std::sscanf(sm + 6, "%f", &v);
                    st.shade = -v;
                } else {
                    std::sscanf(line + 5, "%f", &st.shade);
                }
                continue;
            }
            // "SHADOW props/SHADOW.shadow": the blob's table, no mesh
            const bool shadow = std::strstr(b, ".shadow") != nullptr;
            if (!b[0] || !(std::strstr(b, ".hm") || shadow)) continue;
            std::string sub;
            if (const char* slash = std::strrchr(b, '/')) sub.assign(b, slash - b + 1);
            Model* md = find(a);
            if (!md) {
                auto nm = std::make_unique<Model>();
                if (!loadTable(modelsDir + "/" + sub + a + ".fp", *nm)) continue;
                models.push_back(std::move(nm));
                md = models.back().get();
            }
            if (shadow) md->shadow = true;
            else md->hmFile = modelsDir + "/" + b;
        }
        std::fclose(f);
    }
    // swap_look.txt: an improved mesh of a table (same rig and vertices), used instead
    void loadLookSwaps() {
        FILE* f = std::fopen((modelsDir + "/swap_look.txt").c_str(), "r");
        if (!f) return;
        char line[512];
        while (std::fgets(line, sizeof line, f)) {
            char a[300] = "", b[300] = "";
            if (line[0] == '#' || std::sscanf(line, "%299s %299s", a, b) < 2 || !std::strstr(b, ".hm") || std::strstr(a, ".hm")) continue;
            Model* md = find(a);
            const std::string file = modelsDir + "/" + b;
            if (md && remasterMeshExists(file)) md->hmFile = file;
        }
        std::fclose(f);
    }
    Model* find(const char* name) {
        for (auto& md : models)
            if (md->name == name) return md.get();
        return nullptr;
    }

    // ---- identification ----------------------------------------------------------
    bool packetMatches(fe::u32 addr, const Face& f) {
        if (r8(addr + 7) != f.code) return false;
        int n;
        const fe::u8* uv = uvOffsets(f.code, n);
        if (!uv) return true;
        int u0 = r8(addr + uv[0]), v0 = r8(addr + uv[0] + 1);
        for (int k = 1; k < n; k++)
            if (static_cast<int>(r8(addr + uv[k])) - u0 != f.duv[2 * (k - 1)] ||
                static_cast<int>(r8(addr + uv[k] + 1)) - v0 != f.duv[2 * (k - 1) + 1])
                return false;
        return true;
    }
    // every face's packet (at most 24 sampled) looks like the table's
    bool partMatches(fe::u32 P, const Part& p) {
        const int nf = static_cast<int>(p.faces.size());
        if (nf < 1) return false;
        const int step = nf / 24 + 1;
        for (int i = 0; i < nf; i += step)
            if (!packetMatches(P + p.faces[i].off, p.faces[i])) return false;
        return true;
    }
    // the part's own vertices in RAM (part header +3Ch) are the table's: tells mirrored parts apart
    bool vertsMatch(fe::u32 mesh, const Part& p) {
        if (p.verts.empty()) return true;
        if ((mesh >> 24) != 0x80) return false;
        fe::u32 v = r32(mesh + 0x3C);
        if ((v >> 24) != 0x80) return false;
        const int n = std::min<int>(static_cast<int>(p.verts.size()), 6);
        for (int i = 0; i < n; i++)
            for (int a = 0; a < 3; a++)
                if (static_cast<fe::s16>(r16(v + 8 * i + 2 * a)) != p.verts[i][a]) return false;
        return true;
    }
    // twins (tables whose parts look the same): the RMD in RAM tells them apart
    fe::u32 rmdEntry(fe::u32 A, int r) {
        fe::u32 e = r32(A + 0x60 + 8 * r);
        return (e >> 24) == 0x80 ? e : A + e;
    }
    bool rmdHas(fe::u32 A, fe::u32 hdr) {
        if (r32(A) != 1 || r32(A + 4) != 1) return false;
        fe::u32 np = r32(A + 8);
        if (np < 1 || np > kMaxParts || r32(A + 12) > 256) return false;
        for (fe::u32 r = 0; r < np; r++)
            if (rmdEntry(A, static_cast<int>(r)) == hdr) return true;
        return false;
    }
    fe::u32 rmdBaseOf(fe::u32 hdr) {
        if ((hdr >> 24) != 0x80) return 0;
        for (fe::u32 A = hdr & ~3u; A + 0x20000 > hdr && A >= 0x80000000u; A -= 4) {
            if (!rmdHas(A, hdr)) continue;
            while (rmdHas(A - 4, hdr)) A -= 4;
            return A;
        }
        return 0;
    }
    bool rmdMatsMatch(fe::u32 A, const Model& md) {
        if (md.mats.empty() || static_cast<int>(r32(A + 12)) != static_cast<int>(md.mats.size())) return false;
        fe::u32 t = r32(A + 16);
        t = (t >> 24) == 0x80 ? t : A + t;
        for (size_t k = 0; k < md.mats.size(); k++)
            for (size_t c = 0; c < 16; c++) {
                int a = r8(t + 32 * static_cast<fe::u32>(k) + static_cast<fe::u32>(c));
                int b = c < md.mats[k].size() ? static_cast<unsigned char>(md.mats[k][c]) : 0;
                if (a >= 'a' && a <= 'z') a -= 32;
                if (b >= 'a' && b <= 'z') b -= 32;
                if (a != b) return false;
                if (!a) break;
            }
        return true;
    }
    int rmdScore(fe::u32 A, const Model& md) {
        if (static_cast<int>(r32(A + 8)) != md.nparts) return 0;
        int s = 0;
        for (int r = 0; r < md.nparts; r++)
            if (!md.parts[r].verts.empty() && vertsMatch(rmdEntry(A, r), md.parts[r])) s += 2;
        return s + (rmdMatsMatch(A, md) ? 1 : 0);
    }
    static fe::u32 primsOf(const Part& p, int buf) { return buf ? p.primsB : p.primsA; }

    int identify(fe::u32 P, int buf, fe::u32 mesh, bool skin, int& part) {
        const unsigned h = (P >> 2) * 2654435761u % kCache;
        for (int k = 0; k < 8; k++) {
            CacheEntry& e = cache[(h + k) % kCache];
            if (e.P != P || e.hdr != mesh) continue;
            if (e.model >= 0) {
                const Part& p = models[e.model]->parts[e.part];
                if (p.faces.empty() ? vertsMatch(mesh, p) : packetMatches(P + p.faces[0].off, p.faces[0]) && (skin || vertsMatch(mesh, p))) {
                    part = e.part;
                    return e.model;
                }
            } else if (frame() - e.when < 60) {
                return -1;
            }
            e.P = 0;
            break;
        }
        int found = -1, fpart = -1, best = 0;
        int tieM[8], tieQ[8], nties = 0;
        const int nm = static_cast<int>(models.size());
        for (int mi = 0; mi < nm; mi++) {
            const Model& md = *models[mi];
            for (int q = 0; q < md.nparts; q++) {
                const Part& pq = md.parts[q];
                if (skin ? !pq.verts.empty() : (pq.verts.empty() || !vertsMatch(mesh, pq))) continue;
                if (!partMatches(P, pq)) continue;
                const fe::u32 bs = P - primsOf(pq, buf);
                int score = 1;
                for (int r = 0; r < md.nparts; r++) score += partMatches(bs + primsOf(md.parts[r], buf), md.parts[r]) ? 1 : 0;
                if (score > best) {
                    best = score;
                    found = mi;
                    fpart = q;
                    nties = 0;
                } else if (score == best && mi != found && nties < 8) {
                    tieM[nties] = mi;
                    tieQ[nties++] = q;
                }
            }
        }
        // a faceless part: its own vertices in RAM name it
        if (found < 0 && !skin)
            for (int mi = 0; mi < nm; mi++) {
                const Model& md = *models[mi];
                for (int q = 0; q < md.nparts; q++) {
                    const Part& pq = md.parts[q];
                    if (!pq.faces.empty() || pq.verts.empty() || !vertsMatch(mesh, pq)) continue;
                    if (found < 0) {
                        found = mi;
                        fpart = q;
                    } else if (mi != found && nties < 8) {
                        tieM[nties] = mi;
                        tieQ[nties++] = q;
                    }
                }
            }
        if (nties) {
            const fe::u32 A = rmdBaseOf(mesh);
            int s0 = A ? rmdScore(A, *models[found]) : 0;
            for (int i = 0; A && i < nties; i++) {
                const int s = rmdScore(A, *models[tieM[i]]);
                if (s > s0) {
                    s0 = s;
                    found = tieM[i];
                    fpart = tieQ[i];
                }
            }
        }
        unsigned slot = h;
        for (int k = 0; k < 8; k++)
            if (!cache[(h + k) % kCache].P) {
                slot = (h + k) % kCache;
                break;
            }
        CacheEntry& e = cache[slot];
        e.P = P;
        e.hdr = mesh;
        e.model = static_cast<fe::s16>(found);
        e.part = static_cast<fe::s16>(fpart);
        e.when = frame();
        part = fpart;
        return found;
    }

    Inst* findByRec(int model, int part, fe::u32 rec) {
        for (int i = 0; i < ninst; i++)
            if (insts[i].model == model && insts[i].rec[part] == rec) return &insts[i];
        return nullptr;
    }
    Inst* newInstance(int model) {
        Inst* fr = nullptr;
        for (int i = 0; i < ninst && !fr; i++)
            if (frame() - insts[i].stamp[0] > 120 && frame() - insts[i].stamp[1] > 120) fr = &insts[i];
        if (!fr) {
            if (ninst >= kMaxInst) return nullptr;
            fr = &insts[ninst++];
        } else {
            const int id = static_cast<int>(fr - insts) + 1;
            for (auto& o : owner)
                if (o == id) o = 0;
        }
        *fr = Inst{};
        fr->model = model;
        return fr;
    }

    // ---- the game draws a part ----------------------------------------------------
    void recordPart(fe::Cpu& c, fe::u32 rec, bool skin) {
        const int buf = static_cast<int>(r32(kBufWord) & 1);
        const fe::u32 P = r32(rec + 0x1C + 4 * buf) & 0x1FFFFF;
        int part = -1;
        const int mi = identify(P, buf, r32(rec + 0x18), skin, part);
        if (mi < 0) return;
        Model& md = *models[mi];
        const Part& p = md.parts[part];
        // An actor's parts come as one descending run, then the skin parts of all actors.
        Inst* in = nullptr;
        if (skin) {
            in = findByRec(mi, part, rec);
            // the skin's buffer follows its actor's part buffers in RAM
            for (int i = 0; i < ninst && !in; i++) {
                Inst& q = insts[i];
                if (q.model != mi || q.stamp[buf] != frame()) continue;
                for (int k = 0; k < md.nparts; k++)
                    if (k != part && q.P[buf][k] && q.P[buf][k] + md.parts[k].primsLen == P) {
                        in = &q;
                        break;
                    }
            }
            if (!in && runInst && runModel == mi) in = runInst;
        } else {
            if (runInst && runModel == mi && runBuf == static_cast<fe::u32>(buf) && runFrame == frame() && part < runPart) in = runInst;
            else in = findByRec(mi, part, rec);
            runPart = part;
        }
        if (!in) in = newInstance(mi);
        if (!in) return;
        if (!skin) {
            runInst = in;
            runModel = mi;
            runBuf = static_cast<fe::u32>(buf);
            runFrame = frame();
        }
        in->rec[part] = rec;
        requestMesh(md);
        if (in->stamp[buf] != frame()) {
            std::memset(in->has[buf], 0, sizeof in->has[buf]);
            in->stamp[buf] = frame();
        }
        const int id = static_cast<int>(in - insts) + 1;
        const fe::u32 old = in->P[buf][part];
        if (old && old != P)
            for (fe::u32 a = old; a < old + p.primsLen && a < fe::kRamSize; a += 4)
                if (owner[a >> 2] == id) owner[a >> 2] = 0;
        in->P[buf][part] = P;
        for (fe::u32 a = P; a < P + p.primsLen && a < fe::kRamSize; a += 4) owner[a >> 2] = static_cast<fe::u8>(id);
        if (skin) return;
        // the part's matrix (rotation 3x3 s16 / 4096, translation 3 s32)
        const fe::u32 mat = r32(r32(rec + 0x14) + 4);
        float r[9], t[3];
        for (int i = 0; i < 9; i++) r[i] = static_cast<float>(static_cast<fe::s16>(r16(mat + 2 * i))) / 4096.0f;
        for (int i = 0; i < 3; i++) t[i] = static_cast<float>(static_cast<fe::s32>(r32(mat + 20 + 4 * i)));
        float* bm = in->bones[buf][part];
        for (int i = 0; i < 3; i++) {
            bm[i * 4 + 0] = r[i * 3 + 0];
            bm[i * 4 + 1] = r[i * 3 + 1];
            bm[i * 4 + 2] = r[i * 3 + 2];
            bm[i * 4 + 3] = t[i] - (r[i * 3] * p.jw[0] + r[i * 3 + 1] * p.jw[1] + r[i * 3 + 2] * p.jw[2]);
        }
        in->has[buf][part] = 1;
        in->h[buf] = static_cast<float>(c.gteCtrl[26] & 0xFFFF);
        in->ofx[buf] = static_cast<float>(static_cast<fe::s32>(c.gteCtrl[24])) / 65536.0f;
        in->ofy[buf] = static_cast<float>(static_cast<fe::s32>(c.gteCtrl[25])) / 65536.0f;
    }

    // ---- meshes ---------------------------------------------------------------------
    void requestMesh(Model& md) {
        int expected = 0;
        if (md.hmFile.empty() || !md.state.compare_exchange_strong(expected, 1)) return;
        // .hm files are 35-50 MB: read on a thread (the game's own model is drawn meanwhile)
        std::thread([&md] {
            std::vector<fe::u8> d;
            if (!readRemasterMesh(md.hmFile, d)) d.clear();  // the .hm, or its compressed .hmz
            if (!d.empty()) md.look = mlook_build(d.data(), static_cast<long>(d.size()), 14.0f, 6.0f, 12.0f);
            md.file = std::move(d);
            md.state.store(md.file.empty() ? 4 : 2, std::memory_order_release);
        }).detach();
    }
    // Mesh vertices weighted to a skin part (no matrix of its own) cannot be
    // posed: folded onto one point, and the skin's own polygons stay drawn.
    void meshUnposable(Model& md) {
        auto& d = md.file;
        if (d.size() < 28 || std::memcmp(d.data(), "FE2HM01", 8) != 0) return;
        fe::u32 nv, nu;
        std::memcpy(&nv, d.data() + 8, 4);
        std::memcpy(&nu, d.data() + 16, 4);
        const size_t o = 28 + 16 * static_cast<size_t>(nu);
        if (o + 44 * static_cast<size_t>(nv) > d.size()) return;
        for (fe::u32 i = 0; i < nv; i++) {
            fe::u8 *v = d.data() + o + 44 * static_cast<size_t>(i), *j = v + 32, *w = v + 36;
            bool skin = false;
            for (int k = 0; k < 4; k++)
                if (w[k] && j[k] < md.nparts && md.parts[j[k]].verts.empty() && !md.parts[j[k]].faces.empty()) {
                    md.keepParts |= 1u << j[k];
                    skin = true;
                }
            if (!skin) continue;
            std::memset(v, 0, 12);
            j[0] = j[1] = j[2] = j[3] = 0;
            w[0] = 255;
            w[1] = w[2] = w[3] = 0;
        }
    }
    bool meshReady(Model& md) {
        if (md.state.load(std::memory_order_acquire) == 2) {
            meshUnposable(md);
            std::string err;
            const MLook* lk = md.look;
            md.mesh = gl.createMesh(md.file.data(), md.file.size(), lk ? mlook_vfaces(lk) : nullptr, lk ? mlook_vweights(lk) : nullptr,
                                    lk ? mlook_vnormals(lk) : nullptr, mlook_nverts(lk), err);
            md.file.clear();
            md.file.shrink_to_fit();
            md.state = md.mesh ? 3 : 4;
            std::printf("models  %s: %s%s\n", md.name.c_str(), md.mesh ? "remodel loaded" : "remodel failed: ", md.mesh ? "" : err.c_str());
        }
        return md.state == 3;
    }

    // ---- drawing ----------------------------------------------------------------------
    void drawInstance(Inst& in, int buf) {
        Model& md = *models[in.model];
        float bones[kMaxParts][12];
        fe::u8 ok[kMaxParts];
        std::memcpy(bones, in.bones[buf], sizeof bones);
        std::memcpy(ok, in.has[buf], sizeof ok);
        // the reference for root parts: the first part drawn
        int ref = -1;
        for (int p = 0; p < md.nparts && ref < 0; p++)
            if (ok[p] && !md.parts[p].verts.empty()) ref = p;
        if (ref < 0) return;
        for (int p = 0; p < md.nparts; p++) {
            const int q = md.parts[p].parent >= 0 ? md.parts[p].parent : ref;
            if (ok[p] && ok[q] && q != p) {
                float inv[12];
                if (affineInverse(bones[q], inv)) {
                    affineMul(inv, bones[p], in.rel[p]);
                    in.relOk[p] = 1;
                    in.relTo[p] = static_cast<fe::s8>(q);
                }
            }
        }
        // a part not drawn follows its parent with the last relative pose seen (or the rest pose)
        for (int pass = 0; pass < 8; pass++)
            for (int p = 0; p < md.nparts; p++) {
                const int q = md.parts[p].parent >= 0 ? md.parts[p].parent : ref;
                if (ok[p] || !ok[q]) continue;
                if (in.relOk[p] && in.relTo[p] == q) affineMul(bones[q], in.rel[p], bones[p]);
                else std::memcpy(bones[p], bones[q], sizeof bones[p]);
                ok[p] = 1;
            }
        // every part's translation is in whole units: low-passed while it moves slowly (no shiver)
        if (fix & kFixSteady) {
            const bool reset = !in.steadyFrame || frame() - in.steadyFrame > 6;
            const bool step = frame() != in.steadyFrame;
            for (int p = 0; p < md.nparts; p++) {
                float g[3];
                boneApply(bones[p], md.parts[p].jw, g);
                float* f = in.steady[p];
                const float dl = std::fabs(g[0] - f[0]) + std::fabs(g[1] - f[1]) + std::fabs(g[2] - f[2]);
                if (reset || dl > 3.0f) std::memcpy(f, g, sizeof g);
                else if (step) {
                    const float k = 0.35f + 0.65f * std::fmin(std::fmax((dl - 1.0f) / 1.5f, 0.0f), 1.0f);
                    for (int r = 0; r < 3; r++) f[r] += k * (g[r] - f[r]);
                }
                for (int r = 0; r < 3; r++) bones[p][r * 4 + 3] += f[r] - g[r];
            }
            in.steadyFrame = frame();
        }
        // the lit colour of every original face, from its packet (word 1)
        auto d = std::make_shared<fe::HwMeshDraw>();
        const int nf = std::min(md.totalFaces, kMaxFaces);
        d->colors.assign(static_cast<size_t>(nf), 0);
        fe::u32* colors = d->colors.data();
        for (int p = 0; p < md.nparts; p++) {
            const fe::u32 P = in.P[buf][p];
            if (!P) continue;
            fe::u32 sum[3] = {0, 0, 0}, n = 0;
            const Part& pp = md.parts[p];
            for (size_t f = 0; f < pp.faces.size(); f++) {
                const fe::u32 gi = pp.faceBase + static_cast<fe::u32>(f);
                if (gi >= static_cast<fe::u32>(nf)) continue;
                const fe::u32 c = r32(P + pp.faces[f].off + 4) & 0xFFFFFF;
                colors[gi] = c;
                if (c) {
                    for (int k = 0; k < 3; k++) sum[k] += (c >> (8 * k)) & 0xFF;
                    n++;
                }
            }
            // faces not drawn yet (culled back faces): the mean of the part's others
            const fe::u32 fill = n ? (sum[0] / n) | ((sum[1] / n) << 8) | ((sum[2] / n) << 16) : 0;
            for (size_t f = 0; f < pp.faces.size(); f++) {
                const fe::u32 gi = pp.faceBase + static_cast<fe::u32>(f);
                if (gi < static_cast<fe::u32>(nf) && !colors[gi]) colors[gi] = fill;
            }
        }
        {  // parts this actor never had packets for: its mean colour
            fe::u32 s[3] = {0, 0, 0}, n = 0;
            for (int p = 0; p < md.nparts; p++)
                for (size_t f = 0; in.P[buf][p] && f < md.parts[p].faces.size(); f++) {
                    const fe::u32 gi = md.parts[p].faceBase + static_cast<fe::u32>(f);
                    if (gi < static_cast<fe::u32>(nf) && colors[gi]) {
                        for (int k = 0; k < 3; k++) s[k] += (colors[gi] >> (8 * k)) & 0xFF;
                        n++;
                    }
                }
            const fe::u32 mean = n ? (s[0] / n) | ((s[1] / n) << 8) | ((s[2] / n) << 16) : 0x808080;
            for (int p = 0; p < md.nparts; p++)
                for (size_t f = 0; !in.P[buf][p] && f < md.parts[p].faces.size(); f++) {
                    const fe::u32 gi = md.parts[p].faceBase + static_cast<fe::u32>(f);
                    if (gi < static_cast<fe::u32>(nf)) colors[gi] = mean;
                }
        }
        if ((fix & kFixStale) && md.look) {  // faces the game culled: their neighbours' colour
            static fe::u32 raw[kMaxFaces];
            std::memcpy(raw, colors, sizeof(fe::u32) * static_cast<size_t>(nf));
            const bool have = in.prevcolFrame && frame() != in.prevcolFrame && frame() - in.prevcolFrame <= 4;
            mlook_fix_colors(md.look, &bones[0][0], md.nparts, colors, nf, have ? in.prevcol : nullptr);
            if (frame() != in.prevcolFrame) {
                std::memcpy(in.prevcol, raw, sizeof(fe::u32) * static_cast<size_t>(nf));
                in.prevcolFrame = frame();
            }
        }
        d->mesh = md.mesh;
        d->actor = static_cast<fe::u32>(&in - insts) | static_cast<fe::u32>(in.model) << 8;
        d->nbones = md.nparts;
        std::memcpy(d->bones, bones, sizeof(float) * 12 * static_cast<size_t>(md.nparts));
        d->h = in.h[buf];
        d->ofx = in.ofx[buf];
        d->ofy = in.ofy[buf];
        if (shadowStrength > 0) shadowOf(in, buf, bones, *d);
        d->hasCam = backgroundCamera(d->camV, d->camE);
        static const bool dbgCam = std::getenv("FE_DBG_CAMFIX") != nullptr;
        if (dbgCam && bgBuf >= 0)
            std::printf("camfix  frame %llu %s: buffer %d %s frame %d%s, eye %.0f %.0f %.0f\n", static_cast<unsigned long long>(frame()),
                        md.name.c_str(), bgBuf,
                        bufMovie[bgBuf] >= 0 ? discMovies[bufDisc[bgBuf]][bufMovie[bgBuf]].name.c_str() : "(no track)", bufFrame[bgBuf],
                        d->hasCam ? "" : " (no camera)", d->camE[0], d->camE[1], d->camE[2]);
        m.gpu->drawMesh(std::move(d));
    }

    // a GPU linked list starts: each actor's last packet in it
    void listStart(fe::u32 addr) {
        if (!ninst) return;
        std::memset(lastPkt, 0, sizeof lastPkt);
        lastSerial = m.gpu->listSerial;
        fe::u32 a = addr & 0x1FFFFC;
        for (int guard = 0; guard < 1000000; guard++) {
            const fe::u32 hdr = r32(a);
            if (hdr >> 24)
                if (const int id = owner[a >> 2]) lastPkt[id] = a;
            if (hdr & 0x800000) break;
            a = hdr & 0x1FFFFC;
        }
    }

    // a packet is about to be drawn: true when a remodel stands in for it
    // ---- soft shadows ------------------------------------------------------------------
    // a blob's floor in view space: centre q, unit normal n (not yet turned up), radius
    bool shadowFloor(Inst& s, int buf, float* q, float* n, float& rad) {
        const Model& md = *models[s.model];
        const Part& p = md.parts[0];
        if (!s.has[buf][0] || p.verts.size() < 3) return false;
        float pt[8][3];
        const int nv = std::min<int>(static_cast<int>(p.verts.size()), 8);
        q[0] = q[1] = q[2] = 0;
        for (int k = 0; k < nv; k++) {
            const float v[3] = {p.verts[k][0] + p.jw[0], p.verts[k][1] + p.jw[1], p.verts[k][2] + p.jw[2]};
            boneApply(s.bones[buf][0], v, pt[k]);
            for (int i = 0; i < 3; i++) q[i] += pt[k][i] / static_cast<float>(nv);
        }
        float l = 0;
        for (int a = 1; a < nv; a++)
            for (int b = a + 1; b < nv; b++) {
                const float e[3] = {pt[a][0] - pt[0][0], pt[a][1] - pt[0][1], pt[a][2] - pt[0][2]};
                const float f[3] = {pt[b][0] - pt[0][0], pt[b][1] - pt[0][1], pt[b][2] - pt[0][2]};
                const float c[3] = {e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]};
                const float cl = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
                if (cl > l) {
                    l = cl;
                    n[0] = c[0];
                    n[1] = c[1];
                    n[2] = c[2];
                }
            }
        if (l < 1e-6f) return false;
        for (int i = 0; i < 3; i++) n[i] /= l;
        rad = 0;
        for (int k = 0; k < nv; k++) {
            const float dx = pt[k][0] - q[0], dy = pt[k][1] - q[1], dz = pt[k][2] - q[2];
            rad = std::max(rad, std::sqrt(dx * dx + dy * dy + dz * dz));
        }
        return true;
    }
    // a character's root joint in view space (its first drawn part's joint)
    bool charRoot(Inst& c, int buf, float* o) {
        const Model& md = *models[c.model];
        for (int p = 0; p < md.nparts; p++)
            if (c.has[buf][p] && !md.parts[p].verts.empty()) {
                boneApply(c.bones[buf][p], md.parts[p].jw, o);
                return true;
            }
        return false;
    }
    bool isCaster(Inst& c) {
        const Model& md = *models[c.model];
        return !md.shadow && !md.hmFile.empty() && md.nparts >= 8 && md.state == 3;  // characters and enemies
    }
    // the character a blob lies under: the nearest caster drawn in the same frame whose root stands over it
    int shadowLink(Inst& s, int buf) {
        if (s.linkFrame[buf] == s.stamp[buf] + 1) return s.link[buf];
        s.linkFrame[buf] = s.stamp[buf] + 1;
        s.link[buf] = 0;
        float q[3], n[3], rad;
        if (!shadowFloor(s, buf, q, n, rad)) return 0;
        float best = 0;
        for (int i = 0; i < ninst; i++) {
            Inst& c = insts[i];
            if (c.model < 0 || !isCaster(c) || c.stamp[buf] + 2 < s.stamp[buf] || c.stamp[buf] > s.stamp[buf] + 2) continue;
            float r[3];
            if (!charRoot(c, buf, r)) continue;
            const float v[3] = {r[0] - q[0], r[1] - q[1], r[2] - q[2]};
            const float up = v[0] * n[0] + v[1] * n[1] + v[2] * n[2];
            const float hx = v[0] - n[0] * up, hy = v[1] - n[1] * up, hz = v[2] - n[2] * up;
            const float dd = std::sqrt(hx * hx + hy * hy + hz * hz);
            if (dd > 2.5f * rad + 60.0f || std::fabs(up) > 2500.0f) continue;
            if (!s.link[buf] || dd < best) {
                best = dd;
                s.link[buf] = i + 1;
            }
        }
        return s.link[buf];
    }
    // the soft shadow of caster c, if a blob lies under it this frame
    void shadowOf(Inst& c, int buf, float (*bones)[12], fe::HwMeshDraw& d) {
        const int id = static_cast<int>(&c - insts) + 1;
        const Model& md = *models[c.model];
        if (!isCaster(c)) return;
        for (int i = 0; i < ninst; i++) {
            Inst& s = insts[i];
            if (s.model < 0 || !models[s.model]->shadow || frame() - s.stamp[buf] > 4 || shadowLink(s, buf) != id) continue;
            float pl[6], rad;
            if (models[s.model]->parts[0].verts.size() < 4 || !shadowFloor(s, buf, pl, pl + 3, rad)) continue;
            float r[3];
            if (!charRoot(c, buf, r)) continue;
            float* n = pl + 3;
            if ((r[0] - pl[0]) * n[0] + (r[1] - pl[1]) * n[1] + (r[2] - pl[2]) * n[2] < 0)
                for (int k = 0; k < 3; k++) n[k] = -n[k];
            // the light: from above, tilted so the shadow falls across the floor to the right and a little back
            const float g[3] = {1.0f, 0.0f, 0.5f}, gn = g[0] * n[0] + g[1] * n[1] + g[2] * n[2];
            const float f[3] = {g[0] - gn * n[0], g[1] - gn * n[1], g[2] - gn * n[2]};
            const float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
            for (int k = 0; k < 3; k++) d.light[k] = -n[k] + (fl > 1e-4f ? shadowTilt * f[k] / fl : 0.0f);
            // fading over a share of the character's height above the floor
            float top = 1.0f;
            for (int p = 0; p < md.nparts; p++) {
                if (md.parts[p].verts.empty()) continue;
                float j[3];
                boneApply(bones[p], md.parts[p].jw, j);
                top = std::max(top, (j[0] - pl[0]) * n[0] + (j[1] - pl[1]) * n[1] + (j[2] - pl[2]) * n[2]);
            }
            const float z = std::max(pl[2], 1.0f);
            std::memcpy(d.plane, pl, sizeof pl);
            d.fade = shadowFade * top;
            d.blur = shadowBlur * c.h[buf] / z;
            d.strength = shadowStrength;
            d.shadow = true;
            return;
        }
        // No blob under it (FE1's enemies have none): the floor's tilt from
        // any blob in this view (one camera, one floor), at the height of the
        // character's lowest point.
        for (int i = 0; i < ninst; i++) {
            Inst& s = insts[i];
            if (s.model < 0 || !models[s.model]->shadow || frame() - s.stamp[buf] > 4) continue;
            float q[3], n[3], rad;
            if (!shadowFloor(s, buf, q, n, rad)) continue;
            if (n[1] > 0)  // up: towards -y in the geometry engine's view
                for (int k = 0; k < 3; k++) n[k] = -n[k];
            float low = 1e30f, at[3] = {0, 0, 0};
            for (int p = 0; p < md.nparts; p++)
                for (const auto& v : md.parts[p].verts) {
                    const float mv[3] = {v[0] + md.parts[p].jw[0], v[1] + md.parts[p].jw[1], v[2] + md.parts[p].jw[2]};
                    float w[3];
                    boneApply(bones[p], mv, w);
                    const float u = w[0] * n[0] + w[1] * n[1] + w[2] * n[2];
                    if (u < low) {
                        low = u;
                        std::memcpy(at, w, sizeof at);
                    }
                }
            if (low > 1e29f) return;
            float pl[6] = {at[0], at[1], at[2], n[0], n[1], n[2]};
            const float g[3] = {1.0f, 0.0f, 0.5f}, gn = g[0] * n[0] + g[1] * n[1] + g[2] * n[2];
            const float f[3] = {g[0] - gn * n[0], g[1] - gn * n[1], g[2] - gn * n[2]};
            const float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
            for (int k = 0; k < 3; k++) d.light[k] = -n[k] + (fl > 1e-4f ? shadowTilt * f[k] / fl : 0.0f);
            float top = 1.0f;
            for (int p = 0; p < md.nparts; p++) {
                if (md.parts[p].verts.empty()) continue;
                float j[3];
                boneApply(bones[p], md.parts[p].jw, j);
                top = std::max(top, (j[0] - pl[0]) * n[0] + (j[1] - pl[1]) * n[1] + (j[2] - pl[2]) * n[2]);
            }
            std::memcpy(d.plane, pl, sizeof pl);
            d.fade = shadowFade * top;
            d.blur = shadowBlur * c.h[buf] / std::max(pl[2], 1.0f);
            d.strength = shadowStrength;
            d.shadow = true;
            return;
        }
    }

    bool packet(fe::u32 a) {
        a &= 0x1FFFFC;
        const int id = owner[a >> 2];
        if (!id) {
            if (!tracks.empty()) backgroundPacket(a, r32(a));
            return false;
        }
        Inst& in = insts[id - 1];
        Model& md = *models[in.model];
        if (md.shadow) {  // the blob: left out when its character draws a soft shadow
            if (shadowStrength <= 0) return false;
            for (int b = 0; b < 2; b++) {
                const fe::u32 P = in.P[b][0];
                if (P && a >= P && a < P + md.parts[0].primsLen) return frame() - in.stamp[b] <= 4 && shadowLink(in, b) != 0;
            }
            return false;
        }
        if (md.hmFile.empty()) return false;
        int buf = -1, part = -1;
        for (int p = 0; p < md.nparts && buf < 0; p++)
            for (int b = 0; b < 2; b++) {
                const fe::u32 P = in.P[b][p];
                if (P && a >= P && a < P + md.parts[p].primsLen) {
                    buf = b;
                    part = p;
                    break;
                }
            }
        if (buf < 0 || frame() - in.stamp[buf] > 4) return false;
        if (!meshReady(md)) return false;
        // drawn at the actor's nearest packet (the last in the ordering table)
        const bool here = lastSerial == m.gpu->listSerial && lastPkt[id] ? a == lastPkt[id] : true;
        if (here && in.drawnIn[buf] != m.gpu->listSerial) {
            in.drawnIn[buf] = m.gpu->listSerial;
            drawInstance(in, buf);
        }
        return !(md.keepParts >> part & 1);
    }
};

Models::Models(fe::Machine& m, GlRenderer& gl, const std::string& dir) : impl_(new Impl(m, gl, dir)) {
    Impl& s = *impl_;
    s.modelsDir = dir + "/models";
    GlRenderer::ModelStyle st;
    s.loadSwaps("swap.txt", st);
    s.loadSwaps("swap_props.txt", st);
    s.loadLookSwaps();
    s.loadTracks(dir);
    gl.setModelStyle(st);
    if (s.models.empty()) s.error = "no part tables in " + s.modelsDir + " (models\\swap.txt)";
    s.owner.assign(fe::kRamSize / 4, 0);
}

Models::~Models() {
    // mesh readers may still be running: wait for them (they own nothing else)
    for (auto& md : impl_->models)
        while (md->state.load() == 1) std::this_thread::yield();
}

bool Models::ok() const { return !impl_->models.empty(); }
int Models::tables() const { return static_cast<int>(impl_->models.size()); }
int Models::remodels() const {
    int n = 0;
    for (auto& md : impl_->models) n += md->hmFile.empty() ? 0 : 1;
    return n;
}
const std::string& Models::error() const { return impl_->error; }

void Models::install() {
    Impl& s = *impl_;
    fe::Machine& m = s.m;
    m.wrap(kPartFn, [&s](fe::Cpu& c) {
        const fe::u32 rec = c.r[5];
        s.m.callOriginal(c, kPartFn);
        s.recordPart(c, rec, false);
    });
    m.wrap(kSkinFn, [&s](fe::Cpu& c) {
        const fe::u32 rec = c.r[5];
        s.m.callOriginal(c, kSkinFn);
        s.recordPart(c, rec, true);
    });
    m.gpuListStart = [&s](fe::u32 addr) { s.listStart(addr); };
    m.gpuPacket = [&s](fe::u32 addr) { return s.packet(addr); };
    if (!s.tracks.empty()) {
        // moving cameras: which movie frame is in each movie buffer
        m.wrap(Impl::kStGetNext, [&s](fe::Cpu& c) {
            const fe::u32 hdrOut = c.r[5];
            s.m.callOriginal(c, Impl::kStGetNext);
            if (c.r[2] == 0) s.streamFrame(hdrOut);
        });
        m.gpu->onUpload = [&s](int x, int y, int w, int h) { s.upload(x, y, w, h); };
        int n = 0;
        for (const auto& d : s.discMovies) n += static_cast<int>(d.size());
        std::printf("models  %zu camera tracks, %d of their movies found\n", s.tracks.size(), n);
    }
}

}  // namespace app
