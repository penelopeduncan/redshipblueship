#include "ActorBehavior.h"
#include "2s2h/CustomMessage/CustomMessage.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipUtils.h"
#include "2s2h/Rando/HintArea.h" // #575 H2: a hint names the check's area (scene name outside single-exe)
#ifdef RSBS_SINGLE_EXECUTABLE
#include "2s2h/Rando/HintSources.h" // #1475: the hint tracker's resolver and read hook
#endif

extern "C" {
#include "variables.h"
}

void ApplyRemainsHint(u16* textId, bool* loadFromMessageTable) {
    static int remainsHintIndex = 0;

    if (remainsHintIndex > 4) {
        remainsHintIndex = 0;
    }

    u8 icon = 0xFE;
    std::string msg;
    RandoItemId randoItemId = RI_NONE;

    if (remainsHintIndex == 0) {
        msg = "        Witcher Wanted:\n"
              "These monsters are tormenting the "
              "local townfolk, will pay good money "
              "for their remains.";
    } else {
#ifdef RSBS_SINGLE_EXECUTABLE
        // #1475: the combined Hint Tracker's resolver builds this page's text
        // (Rando/HintSources.h, upstream's expression moved there), so the
        // tracker shows exactly this; showing it records the poster as read.
        const uint16_t source = (uint16_t)(RSBS_MM_HINT_SRC_REMAINS_ODOLWA + remainsHintIndex - 1);
        msg = Rando::HintSources::FixedText(source, RANDO_SAVE_CHECKS, nullptr);
        randoItemId = Rando::HintSources::FixedItem(source);
        icon = Rando::StaticData::GetIconForZMessage(randoItemId);
        Rando::HintSources::MarkRead(source);
#else
        msg = "         %g{{boss}}%w:\n"
              "Last seen " RANDO_HINT_PREPOS("in near") " %y{{location}}%w.";

        switch (remainsHintIndex) {
            case 1:
                CustomMessage::Replace(&msg, "{{boss}}", " Odolwa");
                randoItemId = RI_REMAINS_ODOLWA;
                break;
            case 2:
                CustomMessage::Replace(&msg, "{{boss}}", "  Goht");
                randoItemId = RI_REMAINS_GOHT;
                break;
            case 3:
                CustomMessage::Replace(&msg, "{{boss}}", "  Gyorg");
                randoItemId = RI_REMAINS_GYORG;
                break;
            case 4:
                CustomMessage::Replace(&msg, "{{boss}}", "Twinmold");
                randoItemId = RI_REMAINS_TWINMOLD;
                break;
        }

        icon = Rando::StaticData::GetIconForZMessage(randoItemId);
        Rando::HintArea::ReplaceItemLocation(&msg, "{{location}}", randoItemId);
#endif
    }

    CustomMessage::Entry entry = {
        .icon = icon,
        .nextMessageID = remainsHintIndex >= 4 ? (u16)0xFFFF : (u16)0x1C06,
        .msg = msg,
    };

    CustomMessage::LoadCustomMessageIntoFont(entry);
    *loadFromMessageTable = false;
    remainsHintIndex++;
}

void ApplyTransformationHints(u16* textId, bool* loadFromMessageTable) {
    static std::string placeholderMsg = "Last seen in";
    static int transformHintIndex = 0;
    RSBS_SINGLE_EXE_REQUIRE(MM_gPlayState != nullptr);

    if (transformHintIndex > 3) {
        transformHintIndex = 0;
    }

    u8 icon = 0xFE;
    std::string msg;
    RandoItemId randoItemId = RI_NONE;

    if (transformHintIndex == 0) {
        msg = "   %yDeparted Soul Alert%w!\n"
              "The souls of the departed lay restless, "
              "find and heal them!";
    } else {
#ifdef RSBS_SINGLE_EXECUTABLE
        const uint16_t transformSource = (uint16_t)(RSBS_MM_HINT_SRC_TRANSFORM_DEKU + transformHintIndex - 1);
        msg = Rando::HintSources::FixedText(transformSource, RANDO_SAVE_CHECKS, nullptr);
        randoItemId = Rando::HintSources::FixedItem(transformSource);
        icon = Rando::StaticData::GetIconForZMessage(randoItemId);
        Rando::HintSources::MarkRead(transformSource);
#else
        msg = "%g{{mask}}%w:\n"
              "%y{{locations}}%w.";

        switch (transformHintIndex) {
            case 1:
                CustomMessage::Replace(&msg, "{{mask}}", " Butler's Son");
                randoItemId = RI_MASK_DEKU;
                break;
            case 2:
                CustomMessage::Replace(&msg, "{{mask}}", "  Darmani");
                randoItemId = RI_MASK_GORON;
                break;
            case 3:
                CustomMessage::Replace(&msg, "{{mask}}", "  Mikau");
                randoItemId = RI_MASK_ZORA;
                break;
            default:
                break;
        }

        icon = Rando::StaticData::GetIconForZMessage(randoItemId);
        std::vector<RandoCheckId> itemPlacements = Rando::FindMultiItemPlacement(randoItemId);
        std::string locationStr = "";
        if (!itemPlacements.empty()) {
            for (int i = 0; i < itemPlacements.size(); i++) {
                if (RANDO_SAVE_CHECKS[itemPlacements[i]].obtained) {
                    itemPlacements[i] = RC_UNKNOWN;
                }
            }
            for (auto& location : itemPlacements) {
                if (location == RC_UNKNOWN) {
                    locationStr = "%gLink's pocket%w";
                    break;
                }

                if (locationStr != "") {
                    locationStr += " %w&%y\n";
                }

                locationStr += Ship_GetSceneName(Rando::StaticData::Checks[location].sceneId);
            }
            CustomMessage::Replace(&msg, "{{locations}}", locationStr);
        } else {
            CustomMessage::Replace(&msg, "{{locations}}", "%gLink's pocket%w");
        }
#endif
    }

    CustomMessage::Entry entry = {
        .icon = icon,
        .nextMessageID = transformHintIndex >= 3 ? (u16)0xFFFF : (u16)0x1C18,
        .msg = msg,
    };

    CustomMessage::LoadCustomMessageIntoFont(entry);
    *loadFromMessageTable = false;
    transformHintIndex++;
}

void Rando::ActorBehavior::InitEnTalkBehavior() {
    // "Recruiting Soldiers..." Posters around Clock Town
    COND_ID_HOOK(OnOpenText, 0x1C06, IS_RANDO && RANDO_SAVE_OPTIONS[RO_HINTS_BOSS_REMAINS], ApplyRemainsHint);

    COND_ID_HOOK(OnOpenText, 0x1C18, IS_RANDO && RANDO_SAVE_OPTIONS[RO_HINTS_TRANSFORMATIONS],
                 ApplyTransformationHints);
}
