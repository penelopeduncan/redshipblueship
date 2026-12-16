/**
 * @file oot_audio_font_ids_test.cpp
 * Helpers for the ROM-free row AudioFontIds (#1743, #1467 item 1): one registers the one AudioSequence
 * factory pair both games read their sequences through (binary V2 and XML V0, as OTRGlobals.cpp does at boot), so
 * the row's resource legs in src/common/tests/test_audio_font_ids.c parse real resources through production code,
 * and one gives Ocarina of Time's GetFontsForSequence an Audio Editor collection to ask (#1973). They live in the
 * Ocarina of Time tree because the factory and collection headers are Ship of Harkinian's.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include <ship/Context.h>
#include <ship/resource/File.h>
#include <ship/resource/ResourceLoader.h>
#include <ship/resource/ResourceManager.h>

#include "soh/Enhancements/audio/AudioCollection.h"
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

// OoT_AudioLoad_GetFontsForSequence asks the Audio Editor for a replacement first (AudioEditor_GetReplacementSeq,
// which reads AudioCollection::Instance), and the display-free bring-up builds no collection. install != 0 puts a
// collection built by the production constructor in place when there is none; install == 0 puts back what was
// there. A collection answers an id it does not hold with the id itself, so ids 0 and 1 (not in it) are unchanged.
extern "C" void OoT_AudioFontIdsTest_UseCollection(int install) {
    static AudioCollection* sOwn = nullptr;
    static AudioCollection* sSaved = nullptr;
    if (install != 0) {
        sSaved = AudioCollection::Instance;
        if (sSaved == nullptr) {
            sOwn = new AudioCollection();
            AudioCollection::Instance = sOwn;
        }
    } else {
        AudioCollection::Instance = sSaved;
        delete sOwn;
        sOwn = nullptr;
        sSaved = nullptr;
    }
}

#endif // RSBS_SINGLE_EXECUTABLE
