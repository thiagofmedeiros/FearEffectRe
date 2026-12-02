#include "RemasterPack.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0602
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0602  // the compression API: Windows 8
#endif
#include <windows.h>
#include <compressapi.h>

#include <cstdio>
#include <cstring>
#include <fstream>

namespace fs = std::filesystem;

namespace app {

namespace {

// .hmz: this header, the uncompressed size, then a Windows compression API
// buffer (LZMS: the meshes' textures are enlarged pictures and compress ~20x)
constexpr char kMagic[8] = {'F', 'E', 'H', 'M', 'Z', '1', 0, 0};

bool readFile(const fs::path& p, std::vector<std::uint8_t>& out) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const auto size = static_cast<size_t>(f.tellg());
    out.resize(size);
    f.seekg(0);
    return static_cast<bool>(f.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size)));
}

bool compressFile(const fs::path& in, const fs::path& out, size_t& before, size_t& after) {
    std::vector<std::uint8_t> raw;
    if (!readFile(in, raw)) return false;
    COMPRESSOR_HANDLE c = nullptr;
    if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &c)) return false;
    SIZE_T need = 0;
    Compress(c, raw.data(), raw.size(), nullptr, 0, &need);
    std::vector<std::uint8_t> packed(need);
    SIZE_T got = 0;
    const bool ok = Compress(c, raw.data(), raw.size(), packed.data(), packed.size(), &got);
    CloseCompressor(c);
    if (!ok) return false;
    const fs::path tmp = out.string() + ".part";
    {
        std::ofstream f(tmp, std::ios::binary);
        const std::uint64_t size = raw.size();
        f.write(kMagic, 8);
        f.write(reinterpret_cast<const char*>(&size), 8);
        f.write(reinterpret_cast<const char*>(packed.data()), static_cast<std::streamsize>(got));
        if (!f) return false;
    }
    std::error_code ec;
    fs::rename(tmp, out, ec);
    if (ec) return false;
    before = raw.size();
    after = got + 16;
    return true;
}

}  // namespace

bool readRemasterMesh(const std::string& path, std::vector<std::uint8_t>& out) {
    if (readFile(path, out)) return true;
    std::vector<std::uint8_t> z;
    if (!readFile(path + "z", z) || z.size() < 16 || std::memcmp(z.data(), kMagic, 8) != 0) return false;
    std::uint64_t size;
    std::memcpy(&size, z.data() + 8, 8);
    DECOMPRESSOR_HANDLE d = nullptr;
    if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &d)) return false;
    out.resize(static_cast<size_t>(size));
    SIZE_T got = 0;
    const bool ok = Decompress(d, z.data() + 16, z.size() - 16, out.data(), out.size(), &got) && got == size;
    CloseDecompressor(d);
    if (!ok) out.clear();
    return ok;
}

bool remasterMeshExists(const std::string& path) {
    std::error_code ec;
    return fs::is_regular_file(path, ec) || fs::is_regular_file(path + "z", ec);
}

int installRemasterPack(const fs::path& archive, const fs::path& target) {
    std::error_code ec;
    if (!fs::is_regular_file(archive, ec)) {
        std::printf("remaster: no file %s\n", archive.string().c_str());
        return 1;
    }
    fs::create_directories(target, ec);
    // Windows' own tar (libarchive) reads .7z
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    const fs::path tar = fs::path(sys) / L"tar.exe";
    if (!fs::is_regular_file(tar, ec)) {
        std::printf("remaster: %s is missing (Windows 10 1803 or later has it); extract data\\fe1\\models and movies by hand\n",
                    tar.string().c_str());
        return 1;
    }
    std::printf("remaster: extracting the models and movie indexes of %s into %s\n(the pack is large: this "
                "reads all of it and can take several minutes)\n",
                archive.filename().string().c_str(), target.string().c_str());
    std::fflush(stdout);
    std::wstring cmd = L"\"" + tar.wstring() + L"\" -x -f \"" + archive.wstring() + L"\" -C \"" + target.wstring() +
                       L"\" --exclude *.mp4 data/fe1/models data/fe1/movies";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        std::printf("remaster: could not start tar.exe\n");
        return 1;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    const fs::path models = target / "data" / "fe1" / "models";
    if (code != 0 || !fs::is_regular_file(models / "swap.txt", ec)) {
        std::printf("remaster: extracting failed (tar exit code %lu); is it the Fear Effect (fe1) asset pack?\n",
                    static_cast<unsigned long>(code));
        return 1;
    }
    // the meshes, compressed
    std::vector<fs::path> meshes;
    for (const auto& e : fs::recursive_directory_iterator(models, ec))
        if (e.is_regular_file() && e.path().extension() == ".hm") meshes.push_back(e.path());
    size_t before = 0, after = 0, done = 0;
    for (const fs::path& p : meshes) {
        size_t b = 0, a = 0;
        if (!compressFile(p, p.string() + "z", b, a)) {
            std::printf("remaster: compressing %s failed; left as it is\n", p.filename().string().c_str());
            continue;
        }
        fs::remove(p, ec);
        before += b;
        after += a;
        std::printf("remaster: %zu/%zu %s: %.1f -> %.1f MB\n", ++done, meshes.size(), p.filename().string().c_str(), b / 1e6, a / 1e6);
        std::fflush(stdout);
    }
    std::printf("remaster: installed; %zu meshes, %.0f MB -> %.0f MB. Turn on \"Remastered characters\" in the launcher.\n", done,
                before / 1e6, after / 1e6);
    // everything used is out of the pack: it is not needed any more (only when all went well)
    if (done == meshes.size()) {
        const auto size = fs::file_size(archive, ec);
        if (fs::remove(archive, ec))
            std::printf("remaster: deleted %s (%.1f GB)\n", archive.filename().string().c_str(), size / 1e9);
        else
            std::printf("remaster: could not delete %s: %s\n", archive.string().c_str(), ec.message().c_str());
    } else {
        std::printf("remaster: %s kept (some meshes could not be compressed)\n", archive.filename().string().c_str());
    }
    return 0;
}

}  // namespace app
