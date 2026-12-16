#include "item_category_adj.h"
#include "randomizer_hint_tracker.h"
#include "soh/OTRGlobals.h"
#include "soh/SaveManager.h"
#include "soh/SohGui/SohGui.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio> // RSBS: fprintf in RandoTest_HintTrackerArrivalLock
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include <libultraship/controller/controldeck/ControlDeck.h>
#include <ship/window/gui/IconsFontAwesome4.h>

#ifdef RSBS_SINGLE_EXECUTABLE
// src/common, outside the extern "C" block below: it manages its own linkage.
#include "combo_hint_view.h"  // the combined Hint Tracker's OoT adapter (#1475 lane H2)
#include "foreign_items.h"    // SharedItem
#include "shared_resources.h" // #1561: Combo_SharedSongOffGiveBecomesJunk / Combo_SharedFamiliesHeldNow
#endif

extern "C" {
#include <z64.h>
#include "macros.h"
#include "variables.h"
#include "functions.h"
extern PlayState* OoT_gPlayState;
}
// RSBS: cross-game arrival guard (#482, #441 shape). Defined in src/common/entrance.cpp.
extern "C" bool Combo_HasStartupEntranceForGame(const char* gameId);
extern "C" void Combo_SetStartupEntrance(uint16_t entrance);
extern "C" void Combo_ClearStartupEntrance(void);
#ifdef RSBS_SINGLE_EXECUTABLE
// ForeignItemsSingleExe.cpp (#575 H3b): the MM item OoT check `rc` yields for the
// text of a hint that names it (the crossed item the hint names), else NULL.
extern "C" const SharedItem* OoT_Combo_HintTextCrossingAt(int rc);
// ForeignItemsSingleExe.cpp (#1475 lane H2): open that gate for the suspended
// world the combined Hint Tracker's OoT pane reads while Majora's Mask plays;
// returns the previous setting.
extern "C" int OoT_Combo_SetHintingSuspendedWorld(int on);
// ForeignItemsSingleExe.cpp (#577 M5, #862): the item category a chest at OoT check
// `rc` is dressed by: the crossed MM item's own grade at a crossing host, else
// `coverCategory`.
extern "C" int OoT_Rando_Foreign_ChestCategory(uint16_t rc, int coverCategory);
// TrackerAdapterSingleExe.cpp (#1475 lane H2): whether OoT's suspended heap is the
// randomizer world it departed from, and the Seen an MM hint gives the OoT host it
// names, written there while Majora's Mask plays the paired file.
extern "C" int OoT_TrackerAdapter_SuspendedRandoWorld(void);
extern "C" bool OoT_TrackerAdapter_MarkHintedSeen(uint16_t checkId);
#endif

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/randomizer/hint.h"
#include "soh/Enhancements/randomizer/randomizer_check_objects.h"
#include "soh/Enhancements/randomizer/randomizer_check_tracker.h"
#include "soh/Enhancements/randomizer/randomizer_entrance_tracker.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"

using namespace UIWidgets;

// Defined in debugSaveEditor.cpp.
char z2ASCII(int code);
std::string decodeNTSCPlayerNameChar(int code);

extern "C" GetItemCategory Randomizer_AdjustItemCategory(GetItemEntry item) {
    GetItemCategory category = item.getItemCategory;

    // Downgrade bombchus to lesser if the player already has bombchus
    if (INV_CONTENT(ITEM_BOMBCHU) == ITEM_BOMBCHU &&
        ((item.modIndex == MOD_RANDOMIZER && item.getItemId == RG_PROGRESSIVE_BOMBCHU_BAG) ||
         (item.modIndex == MOD_NONE &&
          (item.getItemId == GI_BOMBCHUS_5 || item.getItemId == GI_BOMBCHUS_10 || item.getItemId == GI_BOMBCHUS_20)))) {
        category = ITEM_CATEGORY_LESSER;
    }

    // Downgrade bottles to lesser if the player already has a bottle
    if ((item.modIndex == MOD_RANDOMIZER && item.getItemId >= RG_BOTTLE_WITH_RED_POTION &&
         item.getItemId <= RG_BOTTLE_WITH_POE) ||
        (item.modIndex == MOD_NONE && (item.getItemId == GI_BOTTLE || item.getItemId == GI_MILK_BOTTLE))) {
        if (gSaveContext.inventory.items[SLOT_BOTTLE_1] != ITEM_NONE) {
            category = ITEM_CATEGORY_LESSER;
        }
    }

    // Downgrade keys to junk if the player already has skeleton key
    if (category == ITEM_CATEGORY_SMALL_KEY && Flags_GetRandomizerInf(RAND_INF_HAS_SKELETON_KEY)) {
        category = ITEM_CATEGORY_JUNK;
    }

    return category;
}

namespace HintTracker {

static Color_RGBA8 Color_Background = { 0, 0, 0, 255 };

// Guards readHints: it is written from the game thread (via the
// OnRandoHintRevealed hook) and read by SaveManager's save thread.
static std::mutex readHintsMutex;
static std::set<RandomizerHint> readHints;
static int sectionId = -1;
static RandomizerCheckArea currentArea = RCAREA_INVALID;
static bool doAreaScroll = false;

// Formatted hint text is cached per hint; invalidated on file load/init and
// when the game language changes. Only touched from the draw thread.
static std::unordered_map<RandomizerHint, std::string> hintTextCache;
static uint8_t cachedLanguage = 0xFF;
#ifdef RSBS_SINGLE_EXECUTABLE
static uint32_t sCachedSharedSongsHeld = 0xFFFFFFFFu;

static void OoTHintTrackerRefreshSharedSongCache(bool live) {
    uint32_t held = Combo_SharedFamiliesHeldNow() & RSBS_XITEM_SHARED_SONGS_MASK;
    if (live) {
        if (CHECK_QUEST_ITEM(QUEST_SONG_EPONA) != 0) {
            held |= RSBS_XITEM_SHARED_SONG_EPONA;
        }
        if (CHECK_QUEST_ITEM(QUEST_SONG_STORMS) != 0) {
            held |= RSBS_XITEM_SHARED_SONG_STORMS;
        }
        if (CHECK_QUEST_ITEM(QUEST_SONG_TIME) != 0) {
            held |= RSBS_XITEM_SHARED_SONG_TIME;
        }
    }
    if (held != sCachedSharedSongsHeld) {
        hintTextCache.clear();
        sCachedSharedSongsHeld = held;
    }
}
#endif

static WidgetInfo backgroundColorWidget;
static WidgetInfo windowTypeWidget;
static WidgetInfo readTextColorWidget;
static WidgetInfo unreadColorWidget;
static WidgetInfo wothColorWidget;
static WidgetInfo foolishColorWidget;
static WidgetInfo foundColorWidget;
static WidgetInfo draggableWidget;
static WidgetInfo showOnlyPausedWidget;
static WidgetInfo expandCollapseWidget;
static WidgetInfo searchInputWidget;
static WidgetInfo hintTotalsWidget;
static WidgetInfo hideFoundWidget;

static const Color_RGBA8 Color_ReadText_Default = { 179, 179, 179, 255 };
static const Color_RGBA8 Color_Unread_Default = { 128, 128, 128, 255 };
// Defaults match the in-game textbox colors these hint phrases are shown in:
// "the way of the hero" renders light blue, "a foolish choice" pink.
static const Color_RGBA8 Color_Woth_Default = { 100, 180, 255, 255 };
static const Color_RGBA8 Color_Foolish_Default = { 255, 150, 180, 255 };
// Dimmed grey for hints whose item has already been collected.
static const Color_RGBA8 Color_Found_Default = { 110, 110, 110, 255 };
static Color_RGBA8 Color_ReadText = Color_ReadText_Default;
static Color_RGBA8 Color_Unread = Color_Unread_Default;
static Color_RGBA8 Color_Woth = Color_Woth_Default;
static Color_RGBA8 Color_Foolish = Color_Foolish_Default;
static Color_RGBA8 Color_Found = Color_Found_Default;

static const CustomMessage locationsTabLabel = CustomMessage("Locations", "Orte", "Lieux");
static const CustomMessage journalTabLabel = CustomMessage("Journal", "Tagebuch", "Journal");
static const CustomMessage junkLabel = CustomMessage("Junk", "Ramsch", "Inutile");
static const CustomMessage itemsLabel = CustomMessage("Items", "Gegenstände", "Objets");
static const CustomMessage majorItemsLabel = CustomMessage("Major Items", "Wichtige Gegenstände", "Objets majeurs");
static const CustomMessage bossKeysLabel = CustomMessage("Boss Keys", "Master-Schlüssel", "Clés d'Or");
static const CustomMessage smallKeysLabel = CustomMessage("Small Keys", "Kleine Schlüssel", "Petites Clés");
static const CustomMessage skulltulaTokensLabel =
    CustomMessage("Skulltula Tokens", "Skulltula-Symbole", "Symboles de Skulltula");
static const CustomMessage heartsLabel = CustomMessage("Hearts", "Herzen", "Cœurs");
static const CustomMessage lesserItemsLabel = CustomMessage("Lesser Items", "Kleinere Gegenstände", "Objets mineurs");
static const CustomMessage junkItemsLabel = CustomMessage("Junk Items", "Nutzlose Gegenstände", "Objets inutiles");
static const CustomMessage otherHintsLabel = CustomMessage("Other Hints", "Sonstige Hinweise", "Autres indices");
static const CustomMessage hintsReadLabel = CustomMessage("Hints Read", "Hinweise gelesen", "Indices lus");
static const CustomMessage noHintsMessage =
    CustomMessage("No hints are available for this seed.", "Für diesen Seed sind keine Hinweise verfügbar.",
                  "Aucun indice n'est disponible pour cette seed.");
static const CustomMessage randoOnlyMessage =
    CustomMessage("Hint Tracker is only available on randomizer saves.",
                  "Der Hint Tracker ist nur in Randomizer-Spielständen verfügbar.",
                  "Le Hint Tracker n'est disponible que pour les parties randomizer.");
static const CustomMessage waitingMessage =
    CustomMessage("Waiting for file load...", "Warte auf Spielstand...", "En attente du chargement...");
static const CustomMessage journalEmptyMessage =
    CustomMessage("Hints you read will appear here.", "Gelesene Hinweise erscheinen hier.",
                  "Les indices que tu lis apparaîtront ici.");

static bool IsHintRead(RandomizerHint hintKey) {
    std::lock_guard<std::mutex> lock(readHintsMutex);
    return readHints.contains(hintKey);
}

static void MarkHintAsRead(RandomizerHint hintKey) {
    if (hintKey == RH_NONE || !OTRGlobals::Instance->gRandoContext->GetHint(hintKey)->IsEnabled()) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(readHintsMutex);
        if (!readHints.insert(hintKey).second) {
            return;
        }
    }
    if (sectionId >= 0) {
        SaveManager::Instance->SaveSection(gSaveContext.fileNum, sectionId, true);
    }
}

void InitHintTrackerData(bool isDebug) {
    std::lock_guard<std::mutex> lock(readHintsMutex);
    // RSBS (#482 class): a switch INTO OoT runs this initFunc from the arrival
    // title chain (Opening_SetupTitleScreen -> OoT_Sram_InitDebugSave ->
    // Save_InitFile(true)), but the frozen OoT save is restored afterwards at
    // Play_ConsumeStartupEntrance without Save_LoadFile, so LoadHintTrackerData
    // never runs to rehydrate readHints (a module static, outside gSaveContext).
    // Clearing it there would forget every read hint on each round trip, and the
    // next save would write the empty set over the file's hintTrackerData. A
    // genuine boot or return-to-title still clears, and the file load refills it.
    if (!Combo_HasStartupEntranceForGame("oot")) {
        readHints.clear();
    }
    hintTextCache.clear();
#ifdef RSBS_SINGLE_EXECUTABLE
    sCachedSharedSongsHeld = 0xFFFFFFFFu;
#endif
}

void SaveHintTrackerData(const SaveContext& saveContext, int sectionID, bool fullSave) {
    std::vector<RandomizerHint> hints;
    {
        std::lock_guard<std::mutex> lock(readHintsMutex);
        hints.assign(readHints.begin(), readHints.end());
    }
    // Hints are stored by canonical name rather than enum value so saved
    // flags survive hints being added to or removed from the enum. find()
    // rather than operator[] so a missing name can't mutate the shared table
    // from the save thread.
    SaveManager::Instance->SaveArray("readHints", hints.size(), [&](size_t i) {
        auto name = Rando::StaticData::hintNames.find(hints[i]);
        if (name != Rando::StaticData::hintNames.end()) {
            SaveManager::Instance->SaveData("", name->second.GetEnglish(MF_CLEAN));
        }
    });
}

void LoadHintTrackerData() {
    std::set<RandomizerHint> loaded;
    SaveManager::Instance->LoadArray("readHints", RH_MAX, [&](size_t i) {
        // Read type-agnostically and skip anything that isn't a known hint
        // name, so malformed or outdated entries can't abort the save load.
        nlohmann::json value;
        SaveManager::Instance->LoadData("", value, nlohmann::json());
        if (!value.is_string()) {
            return;
        }
        auto it = Rando::StaticData::hintNameToEnum.find(value.get<std::string>());
        if (it != Rando::StaticData::hintNameToEnum.end()) {
            loaded.insert(static_cast<RandomizerHint>(it->second));
        }
    });
    std::lock_guard<std::mutex> lock(readHintsMutex);
    readHints = std::move(loaded);
}

// Decodes the current save's player name, for substituting the '@' player
// name marker that the in-game textbox resolves at draw time.
static std::string GetPlayerName() {
    std::string name;
    for (int i = 0; i < 8; i++) {
        if (gSaveContext.ship.filenameLanguage == NAME_LANGUAGE_PAL) {
            name += z2ASCII(gSaveContext.playerName[i]);
        } else {
            name += decodeNTSCPlayerNameChar(gSaveContext.playerName[i]);
        }
    }
    while (!name.empty() && name.back() == ' ') {
        name.pop_back();
    }
    return name;
}

// Variants that differ only in punctuation or whitespace carry the same
// information; compare on lowercased alphanumeric content only.
static std::string NormalizeForCompare(const std::string& text) {
    std::string key;
    for (unsigned char c : text) {
        if (std::isalnum(c)) {
            key += static_cast<char>(std::tolower(c));
        }
    }
    return key;
}

// The language CustomMessage::GetForCurrentLanguage picks (JPN reads English).
static uint8_t CurrentHintLanguage() {
    return ((Language)gSaveContext.language == LANGUAGE_JPN) ? (uint8_t)LANGUAGE_ENG : (uint8_t)gSaveContext.language;
}

// Assembles the full text of a hint, joining multi-message hints into one
// entry. The "Buy" replacements mirror BuildHintStoneMessage
// (GossipStoneHints.cpp) and must stay in sync with it. RSBS (#1475): in
// `language`, with `playerName` for the '@' marker, so the combined window's OoT
// pane can build it while Majora's Mask owns gSaveContext; the cache is the one
// SoH's draw keeps, cleared on a language change by whichever reader sees it.
static const std::string& GetJoinedHintText(RandomizerHint hintKey, uint8_t language, const std::string& playerName) {
    auto cached = hintTextCache.find(hintKey);
    if (cached != hintTextCache.end()) {
        return cached->second;
    }
    Rando::Hint* hint = Rando::Context::GetInstance()->GetHint(hintKey);
    std::vector<std::string> parts;
    std::vector<std::string> keys;
    size_t numMessages = hint->GetNumberOfMessages();
    for (size_t i = 0; i < numMessages; i++) {
        CustomMessage msg = hint->GetHintMessage(MF_CLEAN, i);
        msg.Replace("Buy ", "");
        msg.Replace("Acheter: ", "");
        msg.Replace(" kaufen ", "");
        msg.Replace(" kaufen", "");
        msg.Replace("@", playerName);
        std::string part = msg.GetForLanguage(language, MF_CLEAN);
        // Variants of a hint often share the same wording give or take
        // punctuation (e.g. Saria's in-person and ocarina messages); show
        // each distinct wording once.
        std::string key = NormalizeForCompare(part);
        if (std::find(keys.begin(), keys.end(), key) == keys.end()) {
            keys.push_back(key);
            parts.push_back(part);
        }
    }
    std::string text;
    for (const std::string& part : parts) {
        if (!text.empty()) {
            text += "\n";
        }
        text += part;
    }
    return hintTextCache[hintKey] = text;
}

static const std::string& GetJoinedHintText(RandomizerHint hintKey) {
    return GetJoinedHintText(hintKey, CurrentHintLanguage(), GetPlayerName());
}

struct HintEntry {
    RandomizerHint hintKey;
    std::string name;
    // Compact entries are a bare location/area line with no hint text below.
    bool compact = false;
    // Entries sort by rank first (lower first), then by name.
    int sortRank = 0;
    // Optional color for the name line (points at one of the color statics).
    const Color_RGBA8* nameColor = nullptr;
    // True once every location this hint points at has been collected. Found
    // entries sink to the bottom of their group and render dimmed with a tick.
    bool found = false;
};

// Most valuable first, mirroring the ordering implied by chest size & color
// matches contents.
static int ItemCategoryRank(GetItemCategory category) {
    switch (category) {
        case ITEM_CATEGORY_MAJOR:
            return 0;
        case ITEM_CATEGORY_BOSS_KEY:
            return 1;
        case ITEM_CATEGORY_SMALL_KEY:
            return 2;
        case ITEM_CATEGORY_SKULLTULA_TOKEN:
            return 3;
        case ITEM_CATEGORY_HEALTH:
            return 4;
        case ITEM_CATEGORY_LESSER:
            return 5;
#ifdef RSBS_SINGLE_EXECUTABLE
        // RSBS (#1172): Majora's Mask's two extra classes, which only an OoT check
        // hosting an MM item presents (OoT_Rando_Foreign_ChestCategory). A mask is
        // major, as the hint pass grades it (OoT_Combo_HintPassCrossingIsMajor) and
        // as OoTMM grades masks. A stray fairy is not major there, and the Journal
        // has no fairy group, so it ranks with the lesser items.
        case ITEM_CATEGORY_MM_MASK:
            return 0;
        case ITEM_CATEGORY_MM_STRAY_FAIRY:
            return 5;
#endif
        case ITEM_CATEGORY_JUNK:
        default:
            return 6;
    }
}

// Group label for each ItemCategoryRank value, in rank order. Callers clamp
// the unresolved-item fallback rank (JUNK + 1) into the Junk group first.
static std::string ItemCategoryRankName(int rank, uint8_t language) {
    static const CustomMessage* const rankLabels[] = {
        &majorItemsLabel,      // ITEM_CATEGORY_MAJOR
        &bossKeysLabel,        // ITEM_CATEGORY_BOSS_KEY
        &smallKeysLabel,       // ITEM_CATEGORY_SMALL_KEY
        &skulltulaTokensLabel, // ITEM_CATEGORY_SKULLTULA_TOKEN
        &heartsLabel,          // ITEM_CATEGORY_HEALTH
        &lesserItemsLabel,     // ITEM_CATEGORY_LESSER
        &junkItemsLabel,       // ITEM_CATEGORY_JUNK
    };
    return rankLabels[rank]->GetForLanguage(language, MF_CLEAN);
}

static std::string ItemCategoryRankName(int rank) {
    return ItemCategoryRankName(rank, CurrentHintLanguage());
}

// RSBS: the group slot after the seven category groups (DrawHintList's
// kCategorySlots leaves room for it). An item hint none of whose checks holds an
// OoT item to grade is filed there, under the type's plain "Items" name, rather
// than under Junk Items.
static constexpr int kItemSlotUngraded = 7;

// The rank one check an item hint points at gives the hint (an ItemCategoryRank),
// or -1 when the check holds no OoT item to grade (RSBS).
// RSBS (#1475): `live` false grades the placed item as it is, without SoH's
// downgrades, which read OoT's inventory and flags from gSaveContext (MM's
// while Majora's Mask is played).
static int HintedCheckRank(const std::shared_ptr<Rando::Context>& ctx, RandomizerCheck rc, bool live = true) {
#ifdef RSBS_SINGLE_EXECUTABLE
    // RSBS: an OoT item placed in Termina sits at no OoT check (RC_UNKNOWN_CHECK),
    // and that slot's vanilla item is not the hinted item.
    if (rc == RC_UNKNOWN_CHECK) {
        return -1;
    }
    // RSBS (#1366): a crossing host holds OoT's junk cover (RG_BLUE_RUPEE) while
    // the hint names the MM item it yields (hint.cpp, CrossedItemHintName). Rank
    // it by that item's grade, the category its chest is dressed by, under the
    // same gate as the hint text.
    if (OoT_Combo_HintTextCrossingAt(static_cast<int>(rc)) != nullptr) {
        return ItemCategoryRank(static_cast<GetItemCategory>(
            OoT_Rando_Foreign_ChestCategory(static_cast<uint16_t>(rc), static_cast<int>(ITEM_CATEGORY_JUNK))));
    }
    // #1561: an uncollected Off vanilla shared-song check that will now give a Blue
    // Rupee ranks as junk, matching Hint::GetItemHintText.
    if (!ctx->GetItemLocation(rc)->HasObtained()) {
        const RandomizerGet rg = ctx->GetItemLocation(rc)->GetPlacedRandomizerGet();
        const bool ootOwns = live && ((rg == RG_EPONAS_SONG && CHECK_QUEST_ITEM(QUEST_SONG_EPONA) != 0) ||
                                      (rg == RG_SONG_OF_TIME && CHECK_QUEST_ITEM(QUEST_SONG_TIME) != 0) ||
                                      (rg == RG_SONG_OF_STORMS && CHECK_QUEST_ITEM(QUEST_SONG_STORMS) != 0));
        if (Combo_SharedSongOffGiveBecomesJunk(GAME_OOT, static_cast<uint16_t>(rg),
                                               static_cast<uint32_t>(ctx->GetOption(RSK_SHUFFLE_SONGS).Get()),
                                               ootOwns)) {
            return ItemCategoryRank(ITEM_CATEGORY_JUNK);
        }
    }
#endif
    // Pass checkObtainability = false: we want the true placed item's value,
    // otherwise a genuine major item that isn't reachable yet (e.g. Anju's Lens of
    // Truth as adult) gets masked to a blue rupee and wrongly sinks to junk rank.
    GetItemEntry itemEntry = ctx->GetFinalGIEntry(rc, false, GI_NONE);
    return ItemCategoryRank(live ? Randomizer_AdjustItemCategory(itemEntry) : itemEntry.getItemCategory);
}

// Files an item hint in the Journal. Returns its group slot: an ItemCategoryRank
// (0 Major Items .. 6 Junk Items), or kItemSlotUngraded. Sets the entry's sort
// rank and whether every location it points at has been collected.
static int ItemHintSlot(const std::shared_ptr<Rando::Context>& ctx, Rando::Hint* hint, int& sortRank, bool& found,
                        bool live = true) {
    sortRank = ItemCategoryRank(ITEM_CATEGORY_JUNK) + 1;
    bool ungraded = false;
    std::vector<RandomizerCheck> hintedLocations = hint->GetHintedLocations();
    // "Found" means every location this hint points at is collected;
    // a multi-location hint still matters while any part is uncollected.
    found = !hintedLocations.empty();
    for (RandomizerCheck rc : hintedLocations) {
        const int rank = HintedCheckRank(ctx, rc, live);
        if (rank >= 0) {
            sortRank = std::min(sortRank, rank);
        } else {
            ungraded = true;
        }
        if (!ctx->GetItemLocation(rc)->HasObtained()) {
            found = false;
        }
    }
    if (ungraded && sortRank > ItemCategoryRank(ITEM_CATEGORY_JUNK)) {
        return kItemSlotUngraded;
    }
    // The unresolved-item fallback rank shares the Junk group.
    return std::min(sortRank, ItemCategoryRank(ITEM_CATEGORY_JUNK));
}

static void DrawHintEntry(const HintEntry& entry) {
    // A collected hint is dimmed and prefixed with a tick; the dim colour wins
    // over any per-type name colour (Way of the Hero / Foolish).
    const Color_RGBA8* nameColor = entry.found ? &Color_Found : entry.nameColor;
    std::string name = entry.found ? (ICON_FA_CHECK " " + entry.name) : entry.name;
    if (nameColor != nullptr) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(nameColor->r / 255.0f, nameColor->g / 255.0f, nameColor->b / 255.0f,
                                                    nameColor->a / 255.0f));
        ImGui::TextUnformatted(name.c_str());
        ImGui::PopStyleColor();
    } else {
        ImGui::TextUnformatted(name.c_str());
    }
    if (entry.compact) {
        return;
    }
    ImGui::Indent();
    if (IsHintRead(entry.hintKey)) {
        const Color_RGBA8& textColor = entry.found ? Color_Found : Color_ReadText;
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(textColor.r / 255.0f, textColor.g / 255.0f, textColor.b / 255.0f,
                                                    textColor.a / 255.0f));
        ImGui::TextWrapped("%s", GetJoinedHintText(entry.hintKey).c_str());
        ImGui::PopStyleColor();
    } else {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(Color_Unread.r / 255.0f, Color_Unread.g / 255.0f,
                                                    Color_Unread.b / 255.0f, Color_Unread.a / 255.0f));
        ImGui::TextUnformatted("???");
        ImGui::PopStyleColor();
    }
    ImGui::Unindent();
    Spacer(0);
}

// Draws a tree node header labeled "<name> (read/total)" — or just
// "<name> (read)" when the total would spoil how many hints of a kind exist —
// with an identity that stays stable as the counts change.
static bool DrawGroupHeader(const std::string& name, size_t read, size_t total, uint8_t nextTreeState, bool showTotal) {
    if (nextTreeState) {
        ImGui::SetNextItemOpen(nextTreeState == 2, ImGuiCond_Always);
    } else {
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    }
    std::string label =
        name + " (" + std::to_string(read) + (showTotal ? "/" + std::to_string(total) : "") + ")###HintTracker" + name;
    return ImGui::TreeNodeEx(label.c_str());
}

// Draws the Locations/Journal tab bar and returns the active view mode,
// persisted in a CVar so the selection survives restarts.
static HintTrackerViewMode DrawViewTabs() {
    HintTrackerViewMode viewMode =
        static_cast<HintTrackerViewMode>(CVarGetInteger(CVAR_TRACKER_HINT("ViewMode"), HINT_TRACKER_VIEW_LOCATIONS));
    // Force the saved tab selection once per session; afterwards ImGui owns it.
    static bool tabRestored = false;
    auto drawTab = [&](const CustomMessage& label, const char* id, HintTrackerViewMode mode, const char* tooltip) {
        ImGuiTabItemFlags flags = (!tabRestored && viewMode == mode) ? ImGuiTabItemFlags_SetSelected : 0;
        if (ImGui::BeginTabItem((label.GetForCurrentLanguage(MF_CLEAN) + id).c_str(), nullptr, flags)) {
            if (viewMode != mode && tabRestored) {
                viewMode = mode;
                CVarSetInteger(CVAR_TRACKER_HINT("ViewMode"), mode);
                Ship::Context::GetInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", tooltip);
        }
    };
    if (ImGui::BeginTabBar("##HintTrackerViewTabs")) {
        drawTab(locationsTabLabel, "###HintTrackerLocationsTab", HINT_TRACKER_VIEW_LOCATIONS,
                "Every hint location grouped by area, with unread hints masked as \"???\"");
        drawTab(journalTabLabel, "###HintTrackerJournalTab", HINT_TRACKER_VIEW_JOURNAL,
                "Hints you have already read, grouped by hint type with the most valuable first");
        tabRestored = true;
        ImGui::EndTabBar();
    }
    return viewMode;
}

// The Journal group a hint type files under (DrawHintList's typeGroupKey).
static size_t TypeGroupKey(HintType type) {
    // Item and item-area hints share one "Items" group in the Journal.
    if (type == HINT_TYPE_ITEM_AREA) {
        type = HINT_TYPE_ITEM;
    }
    // High-value hint types first, junk lines last.
    static const std::vector<HintType> priority = {
        HINT_TYPE_WOTH,  HINT_TYPE_FOOLISH,     HINT_TYPE_ITEM,        HINT_TYPE_AREA,    HINT_TYPE_ENTRANCE,
        HINT_TYPE_TRIAL, HINT_TYPE_ALTAR_CHILD, HINT_TYPE_ALTAR_ADULT, HINT_TYPE_MESSAGE, HINT_TYPE_HINT_KEY,
    };
    // Keys are scaled so the "Items" slot can fan out into the item
    // categories (+0..+6) without colliding with the next hint type.
    // RSBS: +7 is kItemSlotUngraded.
    constexpr size_t kCategorySlots = 8;
    auto rank = std::find(priority.begin(), priority.end(), type);
    if (rank == priority.end()) {
        // Unranked types each get their own group after the ranked ones.
        return (priority.size() + static_cast<size_t>(type)) * kCategorySlots;
    }
    return static_cast<size_t>(rank - priority.begin()) * kCategorySlots;
}

// The Journal group's name for a hint type (DrawHintList's typeGroupName), in `language`.
static std::string TypeGroupName(HintType type, uint8_t language) {
    if (type == HINT_TYPE_ITEM || type == HINT_TYPE_ITEM_AREA) {
        return itemsLabel.GetForLanguage(language, MF_CLEAN);
    }
    // Upstream calls the junk hint type "Message"; "Junk" is clearer here.
    if (type == HINT_TYPE_HINT_KEY) {
        return junkLabel.GetForLanguage(language, MF_CLEAN);
    }
    return Rando::StaticData::hintTypeNames[type].GetForLanguage(language, MF_CLEAN);
}

static void DrawHintList() {
    auto ctx = OTRGlobals::Instance->gRandoContext;

    static ImGuiTextFilter hintSearch;
    uint8_t nextTreeState = 0;

    HintTrackerViewMode viewMode = DrawViewTabs();

    Color_ReadText = CVarGetColor(CVAR_TRACKER_HINT("ReadTextColor.Value"), Color_ReadText_Default);
    Color_Unread = CVarGetColor(CVAR_TRACKER_HINT("UnreadColor.Value"), Color_Unread_Default);
    Color_Woth = CVarGetColor(CVAR_TRACKER_HINT("WothColor.Value"), Color_Woth_Default);
    Color_Foolish = CVarGetColor(CVAR_TRACKER_HINT("FoolishColor.Value"), Color_Foolish_Default);
    Color_Found = CVarGetColor(CVAR_TRACKER_HINT("FoundColor.Value"), Color_Found_Default);

    bool showExpandCollapse = CVarGetInteger(CVAR_TRACKER_HINT("ExpandCollapseButtonsVisible"), 1);
    bool showSearch = CVarGetInteger(CVAR_TRACKER_HINT("SearchInputVisible"), 1);
    bool showTotals = CVarGetInteger(CVAR_TRACKER_HINT("HintTotalsVisible"), 1);

    if (showExpandCollapse) {
        if (Button("Collapse All",
                   ButtonOptions({ { .tooltip = "Collapse all areas" } }).Color(THEME_COLOR).Size(Sizes::Inline))) {
            nextTreeState = 1;
        }
        ImGui::SameLine();
        if (Button("Expand All",
                   ButtonOptions({ { .tooltip = "Expand all areas" } }).Color(THEME_COLOR).Size(Sizes::Inline))) {
            nextTreeState = 2;
        }
    }
    if (showSearch) {
        if (showExpandCollapse) {
            ImGui::SameLine();
        }
        if (Button("Clear",
                   ButtonOptions({ { .tooltip = "Clear the search field" } }).Color(THEME_COLOR).Size(Sizes::Inline))) {
            hintSearch.Clear();
        }

        PushStyleCombobox(THEME_COLOR);
        if (hintSearch.Draw()) {
            nextTreeState = 2;
        }
        PopStyleCombobox();
    } else if (hintSearch.IsActive()) {
        // Don't leave the list invisibly filtered by a search box that is
        // no longer shown.
        hintSearch.Clear();
    }

    if (gSaveContext.language != cachedLanguage) {
        hintTextCache.clear();
        cachedLanguage = gSaveContext.language;
    }
#ifdef RSBS_SINGLE_EXECUTABLE
    OoTHintTrackerRefreshSharedSongCache(true);
#endif

    const std::string otherHintsName = otherHintsLabel.GetForCurrentLanguage(MF_CLEAN);
    bool journalView = viewMode == HINT_TRACKER_VIEW_JOURNAL;

    struct HintGroup {
        std::string name;
        size_t read = 0;
        size_t total = 0;
        RandomizerCheckArea area = RCAREA_INVALID;
        std::vector<HintEntry> entries;
    };
    // Groups render in key order: area enum order in the Locations view (with
    // "Other Hints" forced last), hint type value priority in the Journal.
    std::map<size_t, HintGroup> groups;
    size_t totalHints = 0;
    size_t readCount = 0;

    auto addHint = [&](RandomizerHint hintKey, size_t groupKey, const std::string& groupName,
                       RandomizerCheckArea area) {
        bool read = IsHintRead(hintKey);
        totalHints++;
        if (read) {
            readCount++;
        }
        // The journal view only lists hints the player has already read:
        // showing which stones hold unread Way of the Hero or Foolish hints
        // would spoil exactly which stones are worth visiting.
        if (journalView && !read) {
            return;
        }
        // Way of the Hero / Foolish hints are just area statements, so in the
        // journal the hinted area name alone says everything the hint did.
        bool compact = false;
        int sortRank = 0;
        bool found = false;
        const Color_RGBA8* nameColor = nullptr;
        std::string hintName;
        // The group this hint lands in. Item hints override it with their
        // item category once it is known below.
        size_t effectiveKey = groupKey;
        std::string effectiveName = groupName;
        if (journalView) {
            Rando::Hint* hint = ctx->GetHint(hintKey);
            HintType type = hint->GetHintType();
            if (type == HINT_TYPE_WOTH || type == HINT_TYPE_FOOLISH) {
                size_t numAreas = hint->GetHintedAreas().size();
                for (size_t slot = 0; slot < numAreas; slot++) {
                    if (!hintName.empty()) {
                        hintName += ", ";
                    }
                    hintName += hint->GetAreaName(static_cast<uint8_t>(slot)).GetForCurrentLanguage(MF_CLEAN);
                }
                compact = !hintName.empty();
                if (compact) {
                    nameColor = type == HINT_TYPE_WOTH ? &Color_Woth : &Color_Foolish;
                }
            } else if ((type == HINT_TYPE_ITEM || type == HINT_TYPE_ITEM_AREA) &&
                       !CVarGetInteger(CVAR_RANDOMIZER_ENHANCEMENT("MysteriousShuffle"), 0)) {
                // Rank item hints by their adjusted item category, so ice trap
                // disguises rank as their cover item. Mysterious Shuffle disables
                // the ranking. RSBS: the ranking (ItemHintSlot) is split out so
                // the crossing-host lock drives the code the Journal runs.
                int slot = ItemHintSlot(ctx, hint, sortRank, found);
                // Fan the single "Items" group out into the item categories.
                effectiveKey = groupKey + static_cast<size_t>(slot);
                if (slot != kItemSlotUngraded) {
                    effectiveName = ItemCategoryRankName(slot);
                }
            }
        }
        if (hintName.empty()) {
            hintName = Rando::StaticData::hintNames[hintKey].GetForCurrentLanguage(MF_CLEAN);
        }
        HintGroup& group = groups[effectiveKey];
        if (group.name.empty()) {
            group.name = effectiveName;
            group.area = area;
        }
        group.total++;
        if (read) {
            group.read++;
        }
        // "Hide found" only removes fully-collected hints from the journal view
        // (found is never set in the locations view).
        bool hideFound = found && CVarGetInteger(CVAR_TRACKER_HINT("HideFound"), 0);
        std::string search = hintName + " " + effectiveName;
        if (read && !compact) {
            std::string hintText = GetJoinedHintText(hintKey);
            std::replace(hintText.begin(), hintText.end(), '\n', ' ');
            search += " " + hintText;
        }
        if (!hideFound && hintSearch.PassFilter(search.c_str())) {
            group.entries.push_back({ hintKey, hintName, compact, sortRank, nameColor, found });
        }
    };
    // RSBS (#1475): the two decisions are TypeGroupKey / TypeGroupName, shared
    // with the combined window's OoT adapter.
    auto typeGroupKey = [](HintType type) { return TypeGroupKey(type); };
    auto typeGroupName = [](HintType type) { return TypeGroupName(type, CurrentHintLanguage()); };

    std::set<RandomizerHint> stoneHintKeys;
    for (auto& [rc, hintKey] : Rando::StaticData::gossipStoneCheckToHint) {
        stoneHintKeys.insert(hintKey);
        if (!ctx->GetHint(hintKey)->IsEnabled()) {
            continue;
        }
        if (journalView) {
            HintType type = ctx->GetHint(hintKey)->GetHintType();
            addHint(hintKey, typeGroupKey(type), typeGroupName(type), RCAREA_INVALID);
        } else {
            RandomizerCheckArea area = Rando::StaticData::GetLocation(rc)->GetArea();
            addHint(hintKey, area, RandomizerCheckObjects::GetRCAreaName(area), area);
        }
    }

    // Non-stone hints the seed has enabled (Ganondorf, Sheik, altar, warp
    // songs, NPC hints, ...). When grouping by area they form one "Other
    // Hints" group at the bottom; when grouping by type they join their type.
    for (int i = RH_NONE + 1; i < RH_MAX; i++) {
        RandomizerHint hintKey = static_cast<RandomizerHint>(i);
        if (stoneHintKeys.contains(hintKey) || !ctx->GetHint(hintKey)->IsEnabled()) {
            continue;
        }
        if (journalView) {
            HintType type = ctx->GetHint(hintKey)->GetHintType();
            addHint(hintKey, typeGroupKey(type), typeGroupName(type), RCAREA_INVALID);
        } else {
            addHint(hintKey, RCAREA_INVALID, otherHintsName, RCAREA_INVALID);
        }
    }

    if (showTotals) {
        ImGui::Text("%zu / %zu %s", readCount, totalHints, hintsReadLabel.GetForCurrentLanguage(MF_CLEAN).c_str());
    }

    if (totalHints == 0) {
        ImGui::TextWrapped("%s", noHintsMessage.GetForCurrentLanguage(MF_CLEAN).c_str());
        return;
    }
    if (journalView && readCount == 0) {
        ImGui::TextWrapped("%s", journalEmptyMessage.GetForCurrentLanguage(MF_CLEAN).c_str());
        return;
    }

    ImGui::BeginChild("ChildHintTrackerHints", ImVec2(0, -8));
    ImGui::SetWindowFontScale(CVarGetFloat(CVAR_TRACKER_HINT("FontSize"), 1.0f));
    for (auto& [groupKey, group] : groups) {
        if (group.entries.empty() && hintSearch.IsActive()) {
            continue;
        }
        std::sort(group.entries.begin(), group.entries.end(), [](const auto& left, const auto& right) {
            // Collected hints sink to the bottom of their group.
            if (left.found != right.found) {
                return !left.found;
            }
            if (left.sortRank != right.sortRank) {
                return left.sortRank < right.sortRank;
            }
            return left.name < right.name;
        });
        bool groupOpen = DrawGroupHeader(group.name, group.read, group.total, nextTreeState, !journalView);
        if (group.area != RCAREA_INVALID && group.area == currentArea && doAreaScroll) {
            ImGui::SetScrollHereY(0.0f);
            doAreaScroll = false;
        }
        if (groupOpen) {
            for (auto& entry : group.entries) {
                DrawHintEntry(entry);
            }
            ImGui::TreePop();
        }
    }
    ImGui::EndChild();
}

void HintTrackerWindow::Draw() {
    if (!IsVisible()) {
        return;
    }
    DrawElement();
    // Sync up the IsVisible flag if it was changed by ImGui
    SyncVisibilityConsoleVariable();
}

void HintTrackerWindow::DrawElement() {
    Color_Background = CVarGetColor(CVAR_TRACKER_HINT("BgColor.Value"), Color_Bg_Default);
    if (CVarGetInteger(CVAR_TRACKER_HINT("WindowType"), TRACKER_WINDOW_WINDOW) == TRACKER_WINDOW_FLOATING) {
        if (CVarGetInteger(CVAR_TRACKER_HINT("ShowOnlyPaused"), 0) &&
            (OoT_gPlayState == nullptr || OoT_gPlayState->pauseCtx.state == 0)) {
            return;
        }

        if (CVarGetInteger(CVAR_TRACKER_HINT("DisplayType"), TRACKER_DISPLAY_ALWAYS) == TRACKER_DISPLAY_COMBO_BUTTON) {
            int comboButton1Mask = buttons[CVarGetInteger(CVAR_TRACKER_HINT("ComboButton1"), TRACKER_COMBO_BUTTON_L)];
            int comboButton2Mask = buttons[CVarGetInteger(CVAR_TRACKER_HINT("ComboButton2"), TRACKER_COMBO_BUTTON_R)];
            OSContPad* trackerButtonsPressed =
                std::dynamic_pointer_cast<LUS::ControlDeck>(Ship::Context::GetInstance()->GetControlDeck())->GetPads();
            bool comboButtonsHeld = trackerButtonsPressed != nullptr &&
                                    trackerButtonsPressed[0].button & comboButton1Mask &&
                                    trackerButtonsPressed[0].button & comboButton2Mask;
            if (!comboButtonsHeld) {
                return;
            }
        }
    }

    ImGui::SetNextWindowSize(ImVec2(500, 600), ImGuiCond_FirstUseEver);
    if (Trackers::BeginFloatWindows(
            "Hint Tracker", mIsVisible, Color_Background,
            static_cast<TrackerWindowType>(CVarGetInteger(CVAR_TRACKER_HINT("WindowType"), TRACKER_WINDOW_WINDOW)),
            CVarGetInteger(CVAR_TRACKER_HINT("Draggable"), 1))) {
        ImGui::SetWindowFontScale(CVarGetFloat(CVAR_TRACKER_HINT("FontSize"), 1.0f));
        if (!GameInteractor::IsSaveLoaded()) {
            ImGui::TextUnformatted(waitingMessage.GetForCurrentLanguage(MF_CLEAN).c_str());
        } else if (!IS_RANDO) {
            ImGui::TextWrapped("%s", randoOnlyMessage.GetForCurrentLanguage(MF_CLEAN).c_str());
        } else {
            DrawHintList();
        }
    }
    Trackers::EndFloatWindows();
}

void HintTrackerWindow::InitElement() {
    SaveManager::Instance->AddInitFunction(InitHintTrackerData);
    sectionId =
        SaveManager::Instance->AddSaveFunction("hintTrackerData", 1, SaveHintTrackerData, true, SECTION_PARENT_NONE);
    SaveManager::Instance->AddLoadFunction("hintTrackerData", 1, LoadHintTrackerData);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnRandoHintRevealed>(MarkHintAsRead);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnTransitionEnd>([](uint32_t sceneNum) {
        if (!GameInteractor::IsSaveLoaded()) {
            return;
        }
        currentArea = CheckTracker::GetCheckArea();
        doAreaScroll = true;
    });
}

void HintTrackerSettingsWindow::DrawElement() {
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, { 8.0f, 8.0f });
    if (!ImGui::BeginTable("HintTrackerSettingsTable", 2, ImGuiTableFlags_BordersH | ImGuiTableFlags_BordersV)) {
        ImGui::PopStyleVar();
        return;
    }
    ImGui::TableSetupColumn("General settings", ImGuiTableColumnFlags_WidthStretch, 200.0f);
    ImGui::TableSetupColumn("Colors", ImGuiTableColumnFlags_WidthStretch, 200.0f);
    ImGui::TableHeadersRow();
    ImGui::TableNextRow();
    ImGui::TableNextColumn();

    SohGui::GetSohMenu()->MenuDrawItem(backgroundColorWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);

    SohGui::GetSohMenu()->MenuDrawItem(windowTypeWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);

    CVarSliderFloat("Font Size", CVAR_TRACKER_HINT("FontSize"),
                    FloatSliderOptions()
                        .Tooltip("Sets the font size used in the hint tracker.")
                        .Format("%.1f")
                        .Step(0.1f)
                        .Min(0.3f)
                        .Max(2.0f)
                        .Color(THEME_COLOR)
                        .DefaultValue(1.0f));

    if (CVarGetInteger(CVAR_TRACKER_HINT("WindowType"), TRACKER_WINDOW_WINDOW) == TRACKER_WINDOW_FLOATING) {
        SohGui::GetSohMenu()->MenuDrawItem(draggableWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                           THEME_COLOR);
        SohGui::GetSohMenu()->MenuDrawItem(showOnlyPausedWidget,
                                           static_cast<uint32_t>(ImGui::GetContentRegionAvail().x), THEME_COLOR);
        CVarCombobox("Display Mode", CVAR_TRACKER_HINT("DisplayType"), showMode,
                     ComboboxOptions()
                         .LabelPosition(LabelPositions::Far)
                         .ComponentAlignment(ComponentAlignments::Right)
                         .Color(THEME_COLOR)
                         .DefaultIndex(0));
        if (CVarGetInteger(CVAR_TRACKER_HINT("DisplayType"), TRACKER_DISPLAY_ALWAYS) == TRACKER_DISPLAY_COMBO_BUTTON) {
            CVarCombobox("Combo Button 1", CVAR_TRACKER_HINT("ComboButton1"), buttonStrings,
                         ComboboxOptions()
                             .LabelPosition(LabelPositions::Far)
                             .ComponentAlignment(ComponentAlignments::Right)
                             .Color(THEME_COLOR)
                             .DefaultIndex(TRACKER_COMBO_BUTTON_L));
            CVarCombobox("Combo Button 2", CVAR_TRACKER_HINT("ComboButton2"), buttonStrings,
                         ComboboxOptions()
                             .LabelPosition(LabelPositions::Far)
                             .ComponentAlignment(ComponentAlignments::Right)
                             .Color(THEME_COLOR)
                             .DefaultIndex(TRACKER_COMBO_BUTTON_R));
        }
    }

    ImGui::SeparatorText("Tracker Header Visibility");
    SohGui::GetSohMenu()->MenuDrawItem(expandCollapseWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);
    SohGui::GetSohMenu()->MenuDrawItem(searchInputWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);
    SohGui::GetSohMenu()->MenuDrawItem(hintTotalsWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);

    ImGui::SeparatorText("Journal");
    SohGui::GetSohMenu()->MenuDrawItem(hideFoundWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);

    ImGui::TableNextColumn();

    SohGui::GetSohMenu()->MenuDrawItem(readTextColorWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);
    SohGui::GetSohMenu()->MenuDrawItem(unreadColorWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);
    SohGui::GetSohMenu()->MenuDrawItem(wothColorWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);
    SohGui::GetSohMenu()->MenuDrawItem(foolishColorWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);
    SohGui::GetSohMenu()->MenuDrawItem(foundColorWidget, static_cast<uint32_t>(ImGui::GetContentRegionAvail().x),
                                       THEME_COLOR);

    ImGui::EndTable();
    ImGui::PopStyleVar();
}

void RegisterHintTrackerWidgets() {
    backgroundColorWidget = { .name = "Background Color##HintTracker", .type = WidgetType::WIDGET_CVAR_COLOR_PICKER };
    backgroundColorWidget.CVar(CVAR_TRACKER_HINT("BgColor"))
        .Options(
            ColorPickerOptions().Color(THEME_COLOR).DefaultValue(Color_Bg_Default).UseAlpha().ShowReset().ShowRandom());
    SohGui::GetSohMenu()->AddSearchWidget({ backgroundColorWidget, "Randomizer", "Hint Tracker", "General Settings" });

    windowTypeWidget = { .name = "Window Type##HintTracker", .type = WidgetType::WIDGET_CVAR_COMBOBOX };
    windowTypeWidget.CVar(CVAR_TRACKER_HINT("WindowType"))
        .Options(ComboboxOptions()
                     .DefaultIndex(TRACKER_WINDOW_WINDOW)
                     .ComponentAlignment(ComponentAlignments::Right)
                     .LabelPosition(LabelPositions::Far)
                     .Color(THEME_COLOR)
                     .ComboMap(windowType));
    SohGui::GetSohMenu()->AddSearchWidget({ windowTypeWidget, "Randomizer", "Hint Tracker", "General Settings" });

    readTextColorWidget = { .name = "Read Hint Text##HintTracker", .type = WidgetType::WIDGET_CVAR_COLOR_PICKER };
    readTextColorWidget.CVar(CVAR_TRACKER_HINT("ReadTextColor"))
        .Options(ColorPickerOptions().Color(THEME_COLOR).DefaultValue(Color_ReadText_Default).UseAlpha().ShowReset());
    SohGui::GetSohMenu()->AddSearchWidget({ readTextColorWidget, "Randomizer", "Hint Tracker", "General Settings" });

    unreadColorWidget = { .name = "Unread (?\?\?)##HintTracker", .type = WidgetType::WIDGET_CVAR_COLOR_PICKER };
    unreadColorWidget.CVar(CVAR_TRACKER_HINT("UnreadColor"))
        .Options(ColorPickerOptions().Color(THEME_COLOR).DefaultValue(Color_Unread_Default).UseAlpha().ShowReset());
    SohGui::GetSohMenu()->AddSearchWidget({ unreadColorWidget, "Randomizer", "Hint Tracker", "General Settings" });

    wothColorWidget = { .name = "Way of the Hero##HintTracker", .type = WidgetType::WIDGET_CVAR_COLOR_PICKER };
    wothColorWidget.CVar(CVAR_TRACKER_HINT("WothColor"))
        .Options(ColorPickerOptions().Color(THEME_COLOR).DefaultValue(Color_Woth_Default).UseAlpha().ShowReset());
    SohGui::GetSohMenu()->AddSearchWidget({ wothColorWidget, "Randomizer", "Hint Tracker", "General Settings" });

    foolishColorWidget = { .name = "Foolish##HintTracker", .type = WidgetType::WIDGET_CVAR_COLOR_PICKER };
    foolishColorWidget.CVar(CVAR_TRACKER_HINT("FoolishColor"))
        .Options(ColorPickerOptions().Color(THEME_COLOR).DefaultValue(Color_Foolish_Default).UseAlpha().ShowReset());
    SohGui::GetSohMenu()->AddSearchWidget({ foolishColorWidget, "Randomizer", "Hint Tracker", "General Settings" });

    foundColorWidget = { .name = "Found (collected)##HintTracker", .type = WidgetType::WIDGET_CVAR_COLOR_PICKER };
    foundColorWidget.CVar(CVAR_TRACKER_HINT("FoundColor"))
        .Options(ColorPickerOptions().Color(THEME_COLOR).DefaultValue(Color_Found_Default).UseAlpha().ShowReset());
    SohGui::GetSohMenu()->AddSearchWidget({ foundColorWidget, "Randomizer", "Hint Tracker", "General Settings" });

    draggableWidget = { .name = "Enable Dragging##HintTracker", .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    draggableWidget.CVar(CVAR_TRACKER_HINT("Draggable")).Options(CheckboxOptions().Color(THEME_COLOR));
    SohGui::GetSohMenu()->AddSearchWidget({ draggableWidget, "Randomizer", "Hint Tracker", "General Settings" });

    showOnlyPausedWidget = { .name = "Only Enable While Paused##HintTracker",
                             .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    showOnlyPausedWidget.CVar(CVAR_TRACKER_HINT("ShowOnlyPaused")).Options(CheckboxOptions().Color(THEME_COLOR));
    SohGui::GetSohMenu()->AddSearchWidget({ showOnlyPausedWidget, "Randomizer", "Hint Tracker", "General Settings" });

    expandCollapseWidget = { .name = "Expand/Collapse Buttons##HintTracker", .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    expandCollapseWidget.CVar(CVAR_TRACKER_HINT("ExpandCollapseButtonsVisible"))
        .Options(CheckboxOptions().Color(THEME_COLOR).DefaultValue(true));
    SohGui::GetSohMenu()->AddSearchWidget({ expandCollapseWidget, "Randomizer", "Hint Tracker", "General Settings" });

    searchInputWidget = { .name = "Search Input##HintTracker", .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    searchInputWidget.CVar(CVAR_TRACKER_HINT("SearchInputVisible"))
        .Options(CheckboxOptions().Color(THEME_COLOR).DefaultValue(true));
    SohGui::GetSohMenu()->AddSearchWidget({ searchInputWidget, "Randomizer", "Hint Tracker", "General Settings" });

    hintTotalsWidget = { .name = "Hint Totals##HintTracker", .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    hintTotalsWidget.CVar(CVAR_TRACKER_HINT("HintTotalsVisible"))
        .Options(CheckboxOptions().Color(THEME_COLOR).DefaultValue(true));
    SohGui::GetSohMenu()->AddSearchWidget({ hintTotalsWidget, "Randomizer", "Hint Tracker", "General Settings" });

    hideFoundWidget = { .name = "Hide Found Items##HintTracker", .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    hideFoundWidget.CVar(CVAR_TRACKER_HINT("HideFound"))
        .Options(CheckboxOptions()
                     .Tooltip("Removes hints whose item you have already collected from the Journal, instead of "
                              "dimming them and sorting them to the bottom.")
                     .Color(THEME_COLOR)
                     .DefaultValue(false));
    SohGui::GetSohMenu()->AddSearchWidget({ hideFoundWidget, "Randomizer", "Hint Tracker", "General Settings" });
}

static RegisterMenuInitFunc menuInitFunc(RegisterHintTrackerWidgets);

#ifdef RSBS_SINGLE_EXECUTABLE
// ---- RSBS (#1475, lane H2): the combined Hint Tracker's OoT adapter. ------------
// The combined window (src/common/ComboHintTrackerWindow.cpp) draws DrawHintList
// for both games from game-neutral rows (combo_hint_view.h, ComboHintPaneRow).
// This is DrawHintList's walk, made once for both of its views: the gossip
// stones by area, then every other enabled hint under "Other Hints", each with
// the Journal group, label, colour, rank and found state DrawHintList's addHint
// gives it, and its text once read. Live while OoT plays; otherwise from the
// suspended heap, which a cross-game switch keeps, and the read set, which the
// arrival guard in InitHintTrackerData keeps: then gSaveContext is MM's, so the
// language is the setting OoT copies it from, the player's name is the one last
// read live, and the item ranks skip SoH's inventory downgrades (HintedCheckRank).

namespace {

struct PaneRowStore {
    RandomizerHint hintKey = RH_NONE;
    bool read = false;
    std::string name;
    bool hasText = false;
    std::string text;
    uint32_t locationKey = RSBS_HINT_GROUP_OTHER;
    std::string locationName;
    bool locationIsArea = false;
    uint32_t journalKey = 0;
    std::string journalName;
    std::string journalLabel;
    bool journalCompact = false;
    uint8_t journalColour = COMBO_HINT_COLOUR_NONE;
    int sortRank = 0;
    bool found = false;
};

// The last collect's rows; rowAt points into them until the next collect.
std::vector<PaneRowStore> sPaneRows;
// The '@' marker's name, read while OoT plays (GetPlayerName reads gSaveContext).
std::string sPanePlayerName;

/** The language the pane reads in: OoT's own while it plays, else the setting it copies it from at a load. */
uint8_t PaneLanguage(bool live) {
    const uint8_t language =
        live ? CurrentHintLanguage() : (uint8_t)CVarGetInteger(CVAR_SETTING("Languages"), LANGUAGE_ENG);
    // CustomMessage holds English, German and French (GetForLanguage indexes them).
    return language > (uint8_t)LANGUAGE_FRA ? (uint8_t)LANGUAGE_ENG : language;
}

void PaneAddRow(const std::shared_ptr<Rando::Context>& ctx, RandomizerHint hintKey, uint32_t locationKey,
                const std::string& locationName, bool locationIsArea, uint8_t language, bool live, bool ranked) {
    PaneRowStore r;
    r.hintKey = hintKey;
    r.read = IsHintRead(hintKey);
    const auto name = Rando::StaticData::hintNames.find(hintKey);
    r.name = name != Rando::StaticData::hintNames.end() ? name->second.GetForLanguage(language, MF_CLEAN) : "";
    r.locationKey = locationKey;
    r.locationName = locationName;
    r.locationIsArea = locationIsArea;
    Rando::Hint* hint = ctx->GetHint(hintKey);
    const HintType type = hint->GetHintType();
    r.journalKey = static_cast<uint32_t>(TypeGroupKey(type));
    r.journalName = TypeGroupName(type, language);
    // What only a read hint shows: its text, and the Journal's decisions (the
    // Journal lists read hints only).
    if (r.read) {
        r.hasText = true;
        r.text = GetJoinedHintText(hintKey, language, sPanePlayerName);
        if (type == HINT_TYPE_WOTH || type == HINT_TYPE_FOOLISH) {
            // Way of the Hero / Foolish hints are area statements: the area names
            // say everything the hint did.
            const size_t numAreas = hint->GetHintedAreas().size();
            for (size_t slot = 0; slot < numAreas; slot++) {
                if (!r.journalLabel.empty()) {
                    r.journalLabel += ", ";
                }
                r.journalLabel += hint->GetAreaName(static_cast<uint8_t>(slot)).GetForLanguage(language, MF_CLEAN);
            }
            r.journalCompact = !r.journalLabel.empty();
            if (r.journalCompact) {
                r.journalColour =
                    type == HINT_TYPE_WOTH ? (uint8_t)COMBO_HINT_COLOUR_WOTH : (uint8_t)COMBO_HINT_COLOUR_FOOLISH;
            }
        } else if ((type == HINT_TYPE_ITEM || type == HINT_TYPE_ITEM_AREA) && ranked) {
            int sortRank = 0;
            bool found = false;
            const int slot = ItemHintSlot(ctx, hint, sortRank, found, live);
            r.journalKey += static_cast<uint32_t>(slot);
            if (slot != kItemSlotUngraded) {
                r.journalName = ItemCategoryRankName(slot, language);
            }
            r.sortRank = sortRank;
            r.found = found;
        }
    }
    sPaneRows.push_back(std::move(r));
}

uint8_t PaneCollect(int* outCount) {
    if (outCount != nullptr) {
        *outCount = 0;
    }
    sPaneRows.clear();
    const bool live = Context_GetCurrentGame() == GAME_OOT;
    // HintTrackerWindow::DrawElement's states, live: both read gSaveContext,
    // which is OoT's only while it plays. Otherwise the world OoT departed from
    // while playing a randomizer file.
    if (live) {
        if (!GameInteractor::IsSaveLoaded()) {
            return (uint8_t)COMBO_HINT_PANE_WAITING;
        }
        if (!IS_RANDO) {
            return (uint8_t)COMBO_HINT_PANE_NOT_RANDO;
        }
    } else if (OoT_TrackerAdapter_SuspendedRandoWorld() == 0) {
        return (uint8_t)COMBO_HINT_PANE_WAITING;
    }
    const auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return (uint8_t)COMBO_HINT_PANE_WAITING;
    }
    const uint8_t language = PaneLanguage(live);
    if (language != cachedLanguage) {
        hintTextCache.clear();
        cachedLanguage = language;
    }
    OoTHintTrackerRefreshSharedSongCache(live);
    if (live) {
        sPanePlayerName = GetPlayerName();
    }
    // Off OoT, the crossed-item gate (OoT_Combo_HintTextCrossingAt) has no play
    // state to read, though the heap is the departed paired world: open it for
    // this walk, so a crossing host is ranked (HintedCheckRank) and named
    // (CrossedItemHintName) by its MM item, as it is while OoT plays.
    struct SuspendedGate {
        bool on;
        int was = 0;
        explicit SuspendedGate(bool open) : on(open) {
            if (on) {
                was = OoT_Combo_SetHintingSuspendedWorld(1);
            }
        }
        ~SuspendedGate() {
            if (on) {
                (void)OoT_Combo_SetHintingSuspendedWorld(was);
            }
        }
    } suspendedGate(!live);
    // Mysterious Shuffle disables the Journal's item ranking (DrawHintList).
    const bool ranked = !CVarGetInteger(CVAR_RANDOMIZER_ENHANCEMENT("MysteriousShuffle"), 0);

    std::set<RandomizerHint> stoneHintKeys;
    for (auto& [rc, hintKey] : Rando::StaticData::gossipStoneCheckToHint) {
        stoneHintKeys.insert(hintKey);
        if (!ctx->GetHint(hintKey)->IsEnabled()) {
            continue;
        }
        const RandomizerCheckArea area = Rando::StaticData::GetLocation(rc)->GetArea();
        PaneAddRow(ctx, hintKey, static_cast<uint32_t>(area), RandomizerCheckObjects::GetRCAreaName(area), true,
                   language, live, ranked);
    }
    const std::string otherHintsName = otherHintsLabel.GetForLanguage(language, MF_CLEAN);
    for (int i = RH_NONE + 1; i < RH_MAX; i++) {
        const RandomizerHint hintKey = static_cast<RandomizerHint>(i);
        if (stoneHintKeys.contains(hintKey) || !ctx->GetHint(hintKey)->IsEnabled()) {
            continue;
        }
        PaneAddRow(ctx, hintKey, RSBS_HINT_GROUP_OTHER, otherHintsName, false, language, live, ranked);
    }
    if (outCount != nullptr) {
        *outCount = static_cast<int>(sPaneRows.size());
    }
    return (uint8_t)COMBO_HINT_PANE_READY;
}

bool PaneRowAt(int index, ComboHintPaneRow* out) {
    if (out == nullptr || index < 0 || index >= static_cast<int>(sPaneRows.size())) {
        return false;
    }
    const PaneRowStore& r = sPaneRows[static_cast<size_t>(index)];
    out->source = static_cast<uint16_t>(r.hintKey);
    out->read = r.read;
    out->name = r.name.c_str();
    out->text = r.hasText ? r.text.c_str() : nullptr;
    out->locationKey = r.locationKey;
    out->locationName = r.locationName.c_str();
    out->locationIsArea = r.locationIsArea;
    out->journalKey = r.journalKey;
    out->journalName = r.journalName.c_str();
    out->journalLabel = r.journalLabel.empty() ? nullptr : r.journalLabel.c_str();
    out->journalCompact = r.journalCompact;
    out->journalColour = r.journalColour;
    out->sortRank = r.sortRank;
    out->found = r.found;
    return true;
}

} // namespace

const ComboOoTHintOps* PaneOps() {
    static const ComboOoTHintOps kOps = { PaneCollect, PaneRowAt, OoT_TrackerAdapter_MarkHintedSeen };
    return &kOps;
}
#endif // RSBS_SINGLE_EXECUTABLE
} // namespace HintTracker

#ifdef RSBS_SINGLE_EXECUTABLE
/** combo_hint_view.h: register the combined Hint Tracker's OoT adapter (Combo_TrackerWindow_Init calls it). */
extern "C" void OoT_HintAdapter_Register(void) {
    Combo_Hint_RegisterOoT(HintTracker::PaneOps());
}

/**
 * The departure's half for the OoT pane (#1475): the '@' marker's name, read while
 * gSaveContext is still OoT's. OoT_TrackerAdapter_CaptureAvailability calls it as
 * OoT departs from a randomizer file, whether or not the window is open, so the
 * pane's text built while Majora's Mask plays (and kept in the text cache) never
 * names an empty player.
 */
extern "C" void OoT_HintAdapter_CaptureDeparture(void) {
    HintTracker::sPanePlayerName = HintTracker::GetPlayerName();
}
#endif

// ---- RSBS: arrival-rehydration lock (#482), hint-tracker half. --------------
// Drives the REAL InitHintTrackerData (the init function the arrival title-demo
// Save_InitFile(true) dispatches) with the OoT arrival flag set -- the read set
// MUST survive -- and without it -- the clear MUST still fire, so the pass is not
// vacuous. Pure (no OTR/display/SaveManager): it touches only the read set and
// the text cache. Returns the failure count.
extern "C" int RandoTest_HintTrackerArrivalLock(void) {
    int failures = 0;
    const RandomizerHint kReadHint = RH_KF_DEKU_TREE_LEFT_GOSSIP_STONE; // any real hint

    {
        std::lock_guard<std::mutex> lock(HintTracker::readHintsMutex);
        HintTracker::readHints = { kReadHint };
    }

    // Arrival case: the init function must NOT clear the read set.
    Combo_SetStartupEntrance(0x0100); // any pending entrance -> "a switch into OoT is in flight"
    if (!Combo_HasStartupEntranceForGame("oot")) {
        fprintf(stderr, "[tracker-crossgame] hint: could not arm the OoT arrival flag; test setup is broken\n");
        Combo_ClearStartupEntrance();
        return 9;
    }
    HintTracker::InitHintTrackerData(true);
    if (!HintTracker::IsHintRead(kReadHint)) {
        fprintf(stderr, "[tracker-crossgame] hint: FAIL - readHints cleared by the arrival init\n");
        failures++;
    }

    // Control: without the arrival flag the clear MUST fire (non-vacuous).
    Combo_ClearStartupEntrance();
    HintTracker::InitHintTrackerData(true);
    if (HintTracker::IsHintRead(kReadHint)) {
        fprintf(stderr, "[tracker-crossgame] hint: FAIL - init did NOT clear readHints off the arrival path "
                        "(lock is vacuous)\n");
        failures++;
    }

    fprintf(stderr, "[tracker-crossgame] hint: %d failures\n", failures);
    return failures;
}

#ifdef RSBS_SINGLE_EXECUTABLE
// ---- RSBS: the Journal's crossing hosts (#1366, PR #1468). -----------------
// TEST BRIDGES for row TrackerOoTPanelList (OoT_HintTrackerCrossing_RunPaired in
// oot_tracker_reachability_test.cpp). The group slot DrawHintList files the
// enabled item or item-area hint `hintKey` under in the Journal with Mysterious
// Shuffle off, through the same ItemHintSlot: 0 Major Items .. 6 Junk Items, 7
// the ungraded "Items" group. -1 for any other hint.
extern "C" int RandoTest_HintTrackerJournalSlot(int hintKey) {
    if (OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext == nullptr || hintKey <= RH_NONE ||
        hintKey >= RH_MAX) {
        return -1;
    }
    auto ctx = OTRGlobals::Instance->gRandoContext;
    Rando::Hint* hint = ctx->GetHint(static_cast<RandomizerHint>(hintKey));
    if (hint == nullptr || !hint->IsEnabled() ||
        (hint->GetHintType() != HINT_TYPE_ITEM && hint->GetHintType() != HINT_TYPE_ITEM_AREA)) {
        return -1;
    }
    int sortRank = 0;
    bool found = false;
    return HintTracker::ItemHintSlot(ctx, hint, sortRank, found);
}

// The Journal group slot item category `category` (an ITEM_CATEGORY_* value)
// ranks at: ItemCategoryRank.
extern "C" int RandoTest_HintTrackerCategorySlot(int category) {
    return HintTracker::ItemCategoryRank(static_cast<GetItemCategory>(category));
}

// ---- RSBS: the combined Hint Tracker's OoT pane (#1475, lane H2). -----------------
// TEST BRIDGES for rows TrackerOoTPanelList (OoT_HintTrackerCrossing_RunPaired) and
// ComboHintTrackerWindow (test_combo_hint_tracker_window.c).

// Mark hint `hintKey` read (`read` nonzero) or unread, as the hint-revealed hook
// does without its save, and drop the text cache, so the pane's next collect
// builds the hint's text afresh. Returns whether it was read, or -1 for no hint.
extern "C" int RandoTest_HintTrackerSetRead(int hintKey, int read) {
    if (hintKey <= RH_NONE || hintKey >= RH_MAX) {
        return -1;
    }
    const RandomizerHint key = static_cast<RandomizerHint>(hintKey);
    int was = 0;
    {
        std::lock_guard<std::mutex> lock(HintTracker::readHintsMutex);
        was = HintTracker::readHints.contains(key) ? 1 : 0;
        if (read != 0) {
            HintTracker::readHints.insert(key);
        } else {
            HintTracker::readHints.erase(key);
        }
    }
    HintTracker::hintTextCache.clear();
    return was;
}

// The production pane ops' collect (the ops OoT_HintAdapter_Register registers),
// then its row for hint `hintKey`: how many rows in *outCount, that row's Journal
// group key in *outJournalKey (0xFFFFFFFF: no such row) and its text in `outText`
// ("" unread or no row). Returns the collect's ComboHintPaneState.
extern "C" int RandoTest_HintTrackerPaneRow(int hintKey, int* outCount, uint32_t* outJournalKey, char* outText,
                                            int textCap) {
    const ComboOoTHintOps* ops = HintTracker::PaneOps();
    int count = 0;
    const uint8_t state = ops->collect(&count);
    if (outCount != nullptr) {
        *outCount = count;
    }
    if (outJournalKey != nullptr) {
        *outJournalKey = 0xFFFFFFFFu;
    }
    if (outText != nullptr && textCap > 0) {
        outText[0] = '\0';
    }
    for (int i = 0; i < count; i++) {
        ComboHintPaneRow row = {};
        if (!ops->rowAt(i, &row) || static_cast<int>(row.source) != hintKey) {
            continue;
        }
        if (outJournalKey != nullptr) {
            *outJournalKey = row.journalKey;
        }
        if (outText != nullptr && textCap > 0 && row.text != nullptr) {
            snprintf(outText, static_cast<size_t>(textCap), "%s", row.text);
        }
        break;
    }
    return static_cast<int>(state);
}

// The Journal group key of an item hint before its rank slot is added (the
// pane's journalKey is this plus ItemHintSlot's slot).
extern "C" uint32_t RandoTest_HintTrackerItemGroupKey(void) {
    return static_cast<uint32_t>(HintTracker::TypeGroupKey(HINT_TYPE_ITEM));
}

// The pane's '@' name: with `clear` nonzero, replace it with a marker no save's
// name decodes to and return 0; otherwise 1 when it is the name gSaveContext holds
// now (GetPlayerName), else 0.
extern "C" int RandoTest_HintTrackerPaneName(int clear) {
    if (clear != 0) {
        HintTracker::sPanePlayerName = "\x01";
        return 0;
    }
    return HintTracker::sPanePlayerName == HintTracker::GetPlayerName() ? 1 : 0;
}
#endif
