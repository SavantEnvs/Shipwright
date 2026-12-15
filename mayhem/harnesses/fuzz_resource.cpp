// One custom resource from a mod, loaded the way Ship of Harkinian loads an asset a mod overrides:
// the mod ships `<path>.meta` (JSON naming type/format/version) next to the body file it points at,
// and ResourceManager::LoadResourceProcess(<path>) resolves the alias, positions the reader and hands
// the body to the factory registered for that type (Texture v0/v1, Vertex, DisplayList, Matrix,
// Light, Blob, Json, Shader; binary or XML).
//
// Input layout: byte 0 picks one of the fixed .meta descriptors below (one per registered factory);
// the rest is the body file. Both files are served from an in-memory archive mounted in the Context's
// ArchiveManager for this input only, then unmounted and the resource cache cleared.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <ship/resource/archive/Archive.h>
#include <ship/resource/archive/ArchiveManager.h>
#include <ship/utils/StrHash64.h>
#include "lus_context.h"

namespace {

class RamArchive final : public Ship::Archive {
  public:
    RamArchive(const std::string& path, std::unordered_map<std::string, std::vector<char>> files)
        : Ship::Archive(path), mFiles(std::move(files)) {
    }
    bool Open() override {
        for (const auto& [p, _] : mFiles) {
            IndexFile(p);
        }
        return true;
    }
    bool Close() override {
        return true;
    }
    bool WriteFile(const std::string&, const std::vector<uint8_t>&) override {
        return false;
    }
    std::shared_ptr<Ship::File> LoadFile(const std::string& filePath) override {
        auto it = mFiles.find(filePath);
        if (it == mFiles.end()) {
            return nullptr;
        }
        auto file = std::make_shared<Ship::File>();
        file->Buffer = std::make_shared<std::vector<char>>(it->second);
        file->IsLoaded = true;
        return file;
    }
    std::shared_ptr<Ship::File> LoadFile(uint64_t hash) override {
        for (const auto& [p, _] : mFiles) {
            if (CRC64(p.c_str()) == hash) {
                return LoadFile(p);
            }
        }
        return nullptr;
    }

  private:
    std::unordered_map<std::string, std::vector<char>> mFiles;
};

const char* const kMeta[] = {
    R"({"path":"mod/body","type":"Texture","version":0})",
    R"({"path":"mod/body","type":"Texture","version":1})",
    R"({"path":"mod/body","type":"Vertex","version":0})",
    R"({"path":"mod/body","type":"Vertex","version":0,"format":"XML"})",
    R"({"path":"mod/body","type":"DisplayList","version":0})",
    R"({"path":"mod/body","type":"DisplayList","version":0,"format":"XML"})",
    R"({"path":"mod/body","type":"Matrix","version":0})",
    R"({"path":"mod/body","type":"Light","version":0})",
    R"({"path":"mod/body","type":"Blob","version":0})",
    R"({"path":"mod/body","type":"Json","version":0})",
    R"({"path":"mod/body","type":"Shader","version":0})",
};
constexpr size_t kNumMeta = sizeof(kMeta) / sizeof(kMeta[0]);

Ship::Context* gCtx;

} // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    gCtx = ShipFuzzInitContext();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 1) {
        return -1;
    }
    if (gCtx == nullptr) {
        gCtx = ShipFuzzInitContext();
    }
    const char* meta = kMeta[data[0] % kNumMeta];
    std::unordered_map<std::string, std::vector<char>> files;
    // ReadResourceInitData reads the .meta with BinaryReader::ReadCString, so it carries its NUL.
    files["mod/res.meta"] = std::vector<char>(meta, meta + strlen(meta) + 1);
    files["mod/body"] = std::vector<char>(data + 1, data + size);

    auto rm = gCtx->GetResourceManager();
    auto am = rm->GetArchiveManager();
    auto archive = std::make_shared<RamArchive>("ram://mod", std::move(files));
    archive->Load();
    if (am->AddArchive(archive) != nullptr) {
        try {
            auto res = rm->LoadResourceProcess("mod/res", true);
            if (res != nullptr) {
                (void)res->GetRawPointer();
                (void)res->GetPointerSize();
            }
        } catch (const std::exception&) {
            // Malformed resources are reported by throwing (BinaryReader / nlohmann::json).
        }
    }
    rm->UnloadResources("*");
    am->RemoveArchive("ram://mod");
    return 0;
}
