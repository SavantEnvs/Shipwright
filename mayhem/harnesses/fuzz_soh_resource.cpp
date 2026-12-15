// One custom Ship of Harkinian resource from a mod, through SoH's own resource factories
// (soh/soh/resource/importer: Scene/Room + scene commands, CollisionHeader, Skeleton, SkeletonLimb,
// Animation, PlayerAnimation, Path, Cutscene, Text, Array, Background, AudioSoundFont, AudioSequence;
// binary and XML), registered exactly as soh/soh/OTRGlobals.cpp does at boot.
//
// Like fuzz_resource: the mod ships `<path>.meta` (JSON naming type/format/version) next to the body
// file; ResourceManager::LoadResourceProcess(<path>) resolves the alias and hands the body to the
// factory for that type. Byte 0 of the input picks one of the fixed .meta descriptors below; the rest
// is the body. Both files are served from an in-memory archive mounted for this input only, then
// unmounted and the resource cache cleared. (AudioSample is left out: its factory needs dr_libs.)
//
// Two shallow upstream bugs are kept out of the way so that the fuzzer gets past them into the
// factories' parsing logic (fuzz_resource and fuzz_o2r still reach both):
//  - libultraship's MemoryStream::Read has no bounds check, so EVERY binary factory overreads a
//    truncated body, and BinaryReader::ReadCString runs off a body without a NUL. The body is
//    followed by kPad zero bytes, the way a resource padded out in its archive would be: a
//    truncated field reads as 0, while a size/count field that points past the padding still
//    overflows and is reported.
//  - Every SoH XML factory dereferences FirstChildElement() unchecked, so an empty or rootless XML
//    body crashes in each of them. XML bodies that tinyxml2 rejects or that have no root element
//    are dropped before loading.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <tinyxml2.h>

#include <ship/resource/archive/Archive.h>
#include <ship/resource/archive/ArchiveManager.h>
#include <ship/utils/StrHash64.h>
#include "lus_context.h"
#include "soh/resource/type/SohResourceType.h"
#include "soh/resource/importer/ArrayFactory.h"
#include "soh/resource/importer/AnimationFactory.h"
#include "soh/resource/importer/AudioSequenceFactory.h"
#include "soh/resource/importer/AudioSoundFontFactory.h"
#include "soh/resource/importer/CollisionHeaderFactory.h"
#include "soh/resource/importer/CutsceneFactory.h"
#include "soh/resource/importer/PathFactory.h"
#include "soh/resource/importer/PlayerAnimationFactory.h"
#include "soh/resource/importer/SceneFactory.h"
#include "soh/resource/importer/SkeletonFactory.h"
#include "soh/resource/importer/SkeletonLimbFactory.h"
#include "soh/resource/importer/TextFactory.h"
#include "soh/resource/importer/BackgroundFactory.h"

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
    // Binary factories first, XML second (index 10, the "\n" libFuzzer tries first, is a binary type).
    R"({"path":"mod/body","type":"Array","version":0})",
    R"({"path":"mod/body","type":"Animation","version":0})",
    R"({"path":"mod/body","type":"PlayerAnimation","version":0})",
    R"({"path":"mod/body","type":"Room","version":0})",
    R"({"path":"mod/body","type":"CollisionHeader","version":0})",
    R"({"path":"mod/body","type":"Skeleton","version":0})",
    R"({"path":"mod/body","type":"SkeletonLimb","version":0})",
    R"({"path":"mod/body","type":"Path","version":0})",
    R"({"path":"mod/body","type":"Cutscene","version":0})",
    R"({"path":"mod/body","type":"Text","version":0})",
    R"({"path":"mod/body","type":"AudioSoundFont","version":2})",
    R"({"path":"mod/body","type":"Background","version":0})",
    R"({"path":"mod/body","type":"AudioSequence","version":2})",
    R"({"path":"mod/body","type":"Room","version":0,"format":"XML"})",
    R"({"path":"mod/body","type":"CollisionHeader","version":0,"format":"XML"})",
    R"({"path":"mod/body","type":"Skeleton","version":0,"format":"XML"})",
    R"({"path":"mod/body","type":"SkeletonLimb","version":0,"format":"XML"})",
    R"({"path":"mod/body","type":"Path","version":0,"format":"XML"})",
    R"({"path":"mod/body","type":"Text","version":0,"format":"XML"})",
    R"({"path":"mod/body","type":"SoundFont","version":0,"format":"XML"})",
    R"({"path":"mod/body","type":"Sequence","version":0,"format":"XML"})",
};
constexpr size_t kNumMeta = sizeof(kMeta) / sizeof(kMeta[0]);
constexpr size_t kPad = 4096;
// Smaller inputs are dropped: no real resource is this short, and a few-byte body is just the
// truncated-read bug above again, in every factory (it would stop a fresh, seedless fuzzer at once).
constexpr size_t kMinSize = 16;

bool IsXml(const char* meta) {
    return strstr(meta, "\"format\":\"XML\"") != nullptr;
}

// What the XML factories get: the body up to its first NUL, parsed by tinyxml2.
bool XmlHasRoot(const uint8_t* data, size_t size) {
    std::string text(reinterpret_cast<const char*>(data), strnlen(reinterpret_cast<const char*>(data), size));
    tinyxml2::XMLDocument doc;
    return doc.Parse(text.c_str()) == tinyxml2::XML_SUCCESS && doc.FirstChildElement() != nullptr;
}

Ship::Context* gCtx;

template <typename F> void Reg(const char* name, SOH::ResourceType t, uint32_t fmt, uint32_t ver) {
    gCtx->GetResourceManager()->GetResourceLoader()->RegisterResourceFactory(std::make_shared<F>(), fmt, name,
                                                                             static_cast<uint32_t>(t), ver);
}

void Init() {
    gCtx = ShipFuzzInitContext();
    using T = SOH::ResourceType;
    Reg<SOH::ResourceFactoryBinaryArrayV0>("Array", T::SOH_Array, RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryBinaryAnimationV0>("Animation", T::SOH_Animation, RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryBinaryPlayerAnimationV0>("PlayerAnimation", T::SOH_PlayerAnimation,
                                                     RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryBinarySceneV0>("Room", T::SOH_Room, RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryXMLSceneV0>("Room", T::SOH_Room, RESOURCE_FORMAT_XML, 0);
    Reg<SOH::ResourceFactoryBinaryCollisionHeaderV0>("CollisionHeader", T::SOH_CollisionHeader,
                                                     RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryXMLCollisionHeaderV0>("CollisionHeader", T::SOH_CollisionHeader, RESOURCE_FORMAT_XML, 0);
    Reg<SOH::ResourceFactoryBinarySkeletonV0>("Skeleton", T::SOH_Skeleton, RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryXMLSkeletonV0>("Skeleton", T::SOH_Skeleton, RESOURCE_FORMAT_XML, 0);
    Reg<SOH::ResourceFactoryBinarySkeletonLimbV0>("SkeletonLimb", T::SOH_SkeletonLimb, RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryXMLSkeletonLimbV0>("SkeletonLimb", T::SOH_SkeletonLimb, RESOURCE_FORMAT_XML, 0);
    Reg<SOH::ResourceFactoryBinaryPathV0>("Path", T::SOH_Path, RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryXMLPathV0>("Path", T::SOH_Path, RESOURCE_FORMAT_XML, 0);
    Reg<SOH::ResourceFactoryBinaryCutsceneV0>("Cutscene", T::SOH_Cutscene, RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryBinaryTextV0>("Text", T::SOH_Text, RESOURCE_FORMAT_BINARY, 0);
    Reg<SOH::ResourceFactoryXMLTextV0>("Text", T::SOH_Text, RESOURCE_FORMAT_XML, 0);
    Reg<SOH::ResourceFactoryBinaryAudioSoundFontV2>("AudioSoundFont", T::SOH_AudioSoundFont, RESOURCE_FORMAT_BINARY,
                                                    2);
    Reg<SOH::ResourceFactoryXMLSoundFontV0>("SoundFont", T::SOH_AudioSoundFont, RESOURCE_FORMAT_XML, 0);
    Reg<SOH::ResourceFactoryBinaryAudioSequenceV2>("AudioSequence", T::SOH_AudioSequence, RESOURCE_FORMAT_BINARY,
                                                   2);
    Reg<SOH::ResourceFactoryXMLAudioSequenceV0>("Sequence", T::SOH_AudioSequence, RESOURCE_FORMAT_XML, 0);
    Reg<SOH::ResourceFactoryBinaryBackgroundV0>("Background", T::SOH_Background, RESOURCE_FORMAT_BINARY, 0);
}

} // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    Init();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < kMinSize) {
        return -1;
    }
    if (gCtx == nullptr) {
        Init();
    }
    const char* meta = kMeta[data[0] % kNumMeta];
    if (IsXml(meta) && !XmlHasRoot(data + 1, size - 1)) {
        return -1;
    }
    std::unordered_map<std::string, std::vector<char>> files;
    // ReadResourceInitData reads the .meta with BinaryReader::ReadCString, so it carries its NUL.
    files["mod/res.meta"] = std::vector<char>(meta, meta + strlen(meta) + 1);
    std::vector<char> body(data + 1, data + size);
    body.resize(body.size() + kPad, 0);
    files["mod/body"] = std::move(body);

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
            // Malformed resources are reported by throwing (BinaryReader / nlohmann::json / tinyxml2).
        }
    }
    rm->UnloadResources("*");
    am->RemoveArchive("ram://mod");
    return 0;
}
