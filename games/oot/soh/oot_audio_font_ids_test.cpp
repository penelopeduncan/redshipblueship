/**
 * @file oot_audio_font_ids_test.cpp
 * One helper for the ROM-free row AudioFontIds (#1743, #1467 item 1): it registers the one AudioSequence
 * factory pair both games read their sequences through (binary V2 and XML V0, as OTRGlobals.cpp does at boot), so
 * the row's resource legs in src/common/tests/test_audio_font_ids.c parse real resources through production code.
 * It lives in the Ocarina of Time tree because the factory headers are Ship of Harkinian's.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include <ship/Context.h>
#include <ship/resource/File.h>
#include <ship/resource/ResourceLoader.h>
#include <ship/resource/ResourceManager.h>

#include "soh/resource/importer/AudioSequenceFactory.h"
#include "soh/resource/type/SohResourceType.h"

#include <memory>

// Returns 0 when both factories are registered after the call (a second call, or a context that already has them,
// is fine: RegisterResourceFactory refuses a duplicate and the one already there is the same production class).
extern "C" int OoT_AudioFontIdsTest_RegisterSequenceFactories(void) {
    auto ctx = Ship::Context::GetInstance();
    auto rm = ctx ? ctx->GetResourceManager() : nullptr;
    auto loader = rm ? rm->GetResourceLoader() : nullptr;
    if (loader == nullptr) {
        return -1;
    }
    const uint32_t type = static_cast<uint32_t>(SOH::ResourceType::SOH_AudioSequence);
    // A refused duplicate is not an error here (see above); a refused name/type conflict shows in the check below.
    loader->RegisterResourceFactory(std::make_shared<SOH::ResourceFactoryBinaryAudioSequenceV2>(),
                                    RESOURCE_FORMAT_BINARY, "AudioSequence", type, 2);
    loader->RegisterResourceFactory(std::make_shared<SOH::ResourceFactoryXMLAudioSequenceV0>(), RESOURCE_FORMAT_XML,
                                    "Sequence", type, 0);
    return (loader->GetResourceType("AudioSequence") == type && loader->GetResourceType("Sequence") == type) ? 0 : -1;
}

#endif // RSBS_SINGLE_EXECUTABLE
