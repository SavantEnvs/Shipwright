// A whole .o2r mod archive (a zip) mounted the way Ship of Harkinian mounts a mod: libzip opens it,
// the ArchiveManager indexes it and reads its `version` / `manifest.json`, then every file in it is
// loaded through the ResourceManager (header parsing, .meta aliases, the registered factories).
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <string>
#include <unistd.h>

#include <ship/resource/archive/ArchiveManager.h>
#include "lus_context.h"

static Ship::Context* gCtx;
static std::string gPath;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    gCtx = ShipFuzzInitContext();
    gPath = ShipFuzzTmpDir() + "/shipfuzz-" + std::to_string(getpid()) + "/mod.o2r";
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (gCtx == nullptr) {
        LLVMFuzzerInitialize(nullptr, nullptr);
    }
    FILE* f = fopen(gPath.c_str(), "wb");
    if (f == nullptr) {
        return 0;
    }
    fwrite(data, 1, size, f);
    fclose(f);

    auto rm = gCtx->GetResourceManager();
    auto am = rm->GetArchiveManager();
    auto archive = am->AddArchive(gPath);
    if (archive != nullptr) {
        auto files = am->ListFiles();
        size_t n = 0;
        for (const auto& path : *files) {
            if (++n > 256) {
                break;
            }
            // `version` and `manifest.json` are archive metadata, already parsed by Archive::Load above,
            // and `<path>.meta` files are alias descriptors the loader reads while loading `<path>`;
            // the game never loads any of them as a resource of its own.
            if (path == "version" || path == "manifest.json" ||
                (path.size() > 5 && path.compare(path.size() - 5, 5, ".meta") == 0)) {
                continue;
            }
            try {
                auto res = rm->LoadResourceProcess(path, true);
                (void)res;
            } catch (const std::exception&) {
                // Malformed resources are reported by throwing (BinaryReader / nlohmann::json).
            }
        }
    }
    // Leave the manager as Initialize left it: drop the cached resources and the archive.
    rm->UnloadResources("*");
    am->RemoveArchive(gPath);
    unlink(gPath.c_str());
    return 0;
}
