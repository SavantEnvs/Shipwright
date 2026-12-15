// Headless libultraship Context shared by the Shipwright resource fuzz harnesses.
//
// Mirrors how Ship of Harkinian boots its resource layer (soh/soh/OTRGlobals.cpp): a Context with
// logging, configuration and console variables, a ResourceManager (no window, audio or controllers),
// and the libultraship resource factories SoH registers (OTRGlobals.cpp, the Fast3D + Blob block).
// State kept across inputs: the Context, its ResourceManager and the factory table. All are set up
// once and never changed by an input; each harness removes whatever it added before returning.
#pragma once

#include <cstdlib>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/ResourceLoader.h>
#include <ship/resource/factory/BlobFactory.h>
#include <ship/resource/ResourceType.h>
#include <ship/resource/File.h>
#include <fast/resource/ResourceType.h>
#include <fast/resource/factory/DisplayListFactory.h>
#include <fast/resource/factory/LightFactory.h>
#include <fast/resource/factory/MatrixFactory.h>
#include <fast/resource/factory/TextureFactory.h>
#include <fast/resource/factory/VertexFactory.h>
#include <spdlog/spdlog.h>

static inline std::string ShipFuzzTmpDir() {
    const char* t = getenv("TMPDIR");
    return (t != nullptr && *t != '\0') ? std::string(t) : std::string("/tmp");
}

static inline Ship::Context* ShipFuzzInitContext() {
    std::string dir = ShipFuzzTmpDir() + "/shipfuzz-" + std::to_string(getpid());
    mkdir(dir.c_str(), 0700);
    auto ctx = Ship::Context::CreateUninitializedInstance("Ship of Harkinian", "soh", dir + "/shipofharkinian.json");
    ctx->InitLogging(spdlog::level::off, spdlog::level::off);
    spdlog::set_level(spdlog::level::off);
    ctx->InitConfiguration();
    ctx->InitConsoleVariables();
    // A path that holds no archive: the fuzzed archive/resource is added per input.
    ctx->InitResourceManager({ dir + "/none" }, {}, 1, true);

    auto loader = ctx->GetResourceManager()->GetResourceLoader();
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryTextureV0>(), RESOURCE_FORMAT_BINARY,
                                    "Texture", static_cast<uint32_t>(Fast::ResourceType::Texture), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryTextureV1>(), RESOURCE_FORMAT_BINARY,
                                    "Texture", static_cast<uint32_t>(Fast::ResourceType::Texture), 1);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryVertexV0>(), RESOURCE_FORMAT_BINARY,
                                    "Vertex", static_cast<uint32_t>(Fast::ResourceType::Vertex), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryXMLVertexV0>(), RESOURCE_FORMAT_XML, "Vertex",
                                    static_cast<uint32_t>(Fast::ResourceType::Vertex), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryDisplayListV0>(),
                                    RESOURCE_FORMAT_BINARY, "DisplayList",
                                    static_cast<uint32_t>(Fast::ResourceType::DisplayList), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryXMLDisplayListV0>(), RESOURCE_FORMAT_XML,
                                    "DisplayList", static_cast<uint32_t>(Fast::ResourceType::DisplayList), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryMatrixV0>(), RESOURCE_FORMAT_BINARY,
                                    "Matrix", static_cast<uint32_t>(Fast::ResourceType::Matrix), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryLightV0>(), RESOURCE_FORMAT_BINARY,
                                    "Light", static_cast<uint32_t>(Fast::ResourceType::Light), 0);
    loader->RegisterResourceFactory(std::make_shared<Ship::ResourceFactoryBinaryBlobV0>(), RESOURCE_FORMAT_BINARY,
                                    "Blob", static_cast<uint32_t>(Ship::ResourceType::Blob), 0);
    return ctx;
}
