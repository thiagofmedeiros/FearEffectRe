// Remaster character models: the Fear Effect Remaster project's remodelled
// characters, weapons and props (its asset pack, data\fe1\models) drawn in
// place of the game's own low-polygon models, on the graphics card.
//
// Ported from project-helix's models.c (MIT, see third_party/helix). The
// game draws a model part by part: one call per part (0x80025EDC; 0x80025FF0
// for the skin, polygons between parts) loads the part's matrix into the
// geometry engine and fills the part's GPU packets. Each part is recognised
// once by its packets and vertices (the pack's .fp tables), its matrix kept
// as a bone; when the GPU reaches the model's packets, the whole remodel is
// skinned to those bones and drawn there, and the game's own polygons are
// left out of the high-resolution picture (video memory still has them).
#pragma once

#include <memory>
#include <string>

#include "psx/Machine.h"

namespace app {

class GlRenderer;

class Models {
public:
    // dir: the pack's game folder (the one with models\swap.txt)
    Models(fe::Machine& m, GlRenderer& gl, const std::string& dir);
    ~Models();
    Models(const Models&) = delete;
    Models& operator=(const Models&) = delete;
    // false when there is nothing to draw (no tables found): it installs nothing then
    bool ok() const;
    int tables() const;    // part tables read
    int remodels() const;  // of them, with a mesh
    const std::string& error() const;
    // the hooks on the game's part drawing and on the GPU's linked lists
    void install();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace app
