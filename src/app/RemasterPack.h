// The Fear Effect Remaster asset pack (downloaded by the user from the
// Remaster project, never shipped here): installing the parts this program
// uses, and reading its meshes.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace app {

// --install-remaster: extracts data\fe1\models and the movies' index
// files (not the movies) from the pack's .7z into `target` (remaster\ next
// to the program), with Windows' own tar.exe, then compresses every mesh
// (.hm, 35-50 MB each) into a .hmz (a few MB). Returns a process exit code.
int installRemasterPack(const std::filesystem::path& archive, const std::filesystem::path& target);

// A mesh's bytes: `path` (.hm) as it is, or its compressed .hmz next to it.
bool readRemasterMesh(const std::string& path, std::vector<std::uint8_t>& out);
// The mesh is there, either way.
bool remasterMeshExists(const std::string& path);

}  // namespace app
