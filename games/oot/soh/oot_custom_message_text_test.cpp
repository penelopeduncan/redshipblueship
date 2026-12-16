/**
 * @file oot_custom_message_text_test.cpp
 * #1187 locks: the message-text halves of SoH 983d04d36 that PR #1181 left out.
 *
 * ROW CustomMessageReplace (redship tier, no bring-up: CustomMessage is plain strings).
 *   THE DEFECT. CustomMessage::Replace searched again from position 0 after each
 *   replacement, so a replacement that contains the search string matched itself
 *   forever and the call never returned. AutoFormat(ItemID) is one such caller in
 *   production: it replaces WAIT_FOR_INPUT with WAIT_FOR_INPUT + the item icon, so
 *   any item text long enough to need a second page hung the game.
 *   R1. "banana", "a" -> "aa" reads "baanaanaa" in every language (the string overload).
 *   R2. the same through the CustomMessage overload.
 *   R3. a two-page message through AutoFormat(ITEM_DUNGEON_MAP) returns, and both
 *       pages open with the map icon.
 *   Each call runs on a worker thread under a watchdog: the defect never returns,
 *   so a call still running after the deadline is reported and the process exits
 *   with a failure code at once (the runaway thread would otherwise keep growing
 *   its string until the process ends).
 *   #1746 (SoH c9491183f, c9414b4d4), on the same plain strings:
 *   K1. Capitalize capitalises the first letter of every language (it looped over
 *       copies and changed nothing, so the altar text kept "the Lost Woods").
 *   K2. InsertNames capitalises only the names its capital flags ask for and leaves
 *       the flags as given (it tested capital[a] with an assignment).
 *   K3. GetAllMessages(MF_CLEAN) returns cleaned text (it looped over copies).
 *
 * ROW OoTItemText (redship tier; bring-up: the ROM-free item and hint tables, no
 * Rando::Context left behind). #1746 (SoH 86dea7d1b, 52a08daf0, 451820cac):
 *   T0. Text::IsMissing knows TODO_TRANSLATE's spelling.
 *   T1. anti-vacuity: 300+ named rows, 40+ missing German/French name slots,
 *       150+ French articles.
 *   T2. every named row reads a real name in English, German and French, and that
 *       name maps back to the row through itemNameToEnum (RG_SHADOW_SILVER_BLADES
 *       in German reads its English name).
 *   T3. "TranslateThis" is no item's key in itemNameToEnum.
 *   T4. FillMissingTranslations copies English into empty and placeholder slots.
 *   A1. no row has a German article in its French slot or a French one in its
 *       German slot.
 *   A2. untrimmed, every non-empty English, French and German article ends with a
 *       space or an apostrophe and does not begin with a space (#1793).
 *   CC1. every colour is empty or a %-code; the Water Temple Boss Key's is "%b".
 *   H1. every area and trial name, as the spoiler writes it, reads back through a
 *       fresh translation map (GetAllMessages formats now; its callers ask for
 *       MF_CLEAN).
 *   TN. THE ICE TRAP TRICK NAME TABLE'S ARTICLES (SoH 404ec05fc, upstream PR 7044), over
 *       every entry GetIceTrapNames gives (the table itself, not a copy):
 *       TN1 anti-vacuity: 700+ entries over 200+ items; no name or article slot is
 *           "TranslateThis".
 *       TN2 a raw English "a " never stands before a vowel letter and "an " never
 *           before a consonant letter; exceptions by sound: One, Uni, Hour.
 *       TN3 every non-empty raw article slot ends with a space or an apostrophe and
 *           does not begin with a space (no article glued to its name).
 *       TN4 no name begins with the article it is given ("the The ...").
 *       TN5 no French article slot holds a German article, nor the reverse.
 *       TN6 GetIceTrapArticle (a file with no stored article) gives every entry's name
 *           back that entry's raw article.
 *       TN7 TrickNameInSentence reads an empty article slot as no article: "Gilded
 *           Sword" is "the Gilded Sword", "Excalibur" (not "the Excalibur") and "die
 *           Schmirgelklinge", stored or looked up.
 *   #1749 texts: E1. both Spirit Temple sun fairies have hint text of their own
 *       (719bb87ed). E2. "Hyrule Field", not "Hyrle Field" (1a46d2ec9). E3. Malon's
 *       obstacle-course choice has no blank line on either side of its code, in all
 *       three languages (69ef35d25).
 *
 * ROW MapCompassText (rando tier: it generates for the context BuildMapMessage reads).
 *   M1. a dungeon map's get-item text names the map ("Great Deku Tree Map"), never
 *       the "[[name]]" placeholder (BuildMapMessage never replaced it).
 *   M2. it is auto-formatted for the map: it opens with the map's item icon and
 *       ends with the message end code (BuildMapMessage never called AutoFormat).
 *   C1. every compass row of the item table opens TEXT_ITEM_COMPASS and every map
 *       row TEXT_ITEM_DUNGEON_MAP (the Great Deku Tree Compass opened the map's).
 *
 * RED: without the Replace fix R1-R3 time out; without the BuildMapMessage half M1
 * and M2 fail; without the item_list.cpp half C1 fails on RG_DEKU_TREE_COMPASS.
 * Without the #1746 fixes: K1-K3 fail on the by-value loops and the assignment;
 * T2 and T3 fail without the getter fallback or the getter-built keys; A1 fails on
 * any swapped article; A2 on the Zora's Sapphire's French " le" or the Deku Tree
 * Map's English "the" (#1793); CC1 on the Water Temple Boss Key's "b"; H1 when a
 * caller of GetAllMessages takes its MF_FORMATTED default. TN2 fails on upstream's own
 * "a Ice Cavern Small Keese", "a Eldin Temple Salmon Koi" and "a Onox's Castle Small
 * Key"; TN7 when any reader of an article goes through GetFrench() / GetGerman().
 */

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "soh/Enhancements/custom-message/CustomMessageManager.h"
#include "soh/Enhancements/custom-message/CustomMessageTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/3drando/shops.hpp" // the ice trap trick name table (SoH 404ec05fc, TN)

extern "C" {
#include <variables.h>
extern PlayState* OoT_gPlayState;
}

// 3drando/menu.cpp: the headless generation bridge every rando row uses.
extern "C" int Rando_HeadlessSeedTest(const char* seedStr);
// Messages/ItemMessages.cpp: dungeon map `rg`'s get-item text, raw English.
extern "C" int OoT_Rando_MapMessageText(uint16_t rg, char* out, size_t cap);
// Messages/ItemMessages.cpp: TEXT_RANDOMIZER_CUSTOM_ITEM OnOpenText handler.
void BuildItemMessage(u16* textId, bool* loadFromMessageTable);
// ComboLogicEngineOoT.cpp: the item table and itemNameToEnum, leaving no Rando::Context behind.
extern "C" int OoT_ComboLogic_TestEnsureItemTableTransient(void);
// HintAreaOoT.cpp: the hint text table without a ROM or a Rando::Context.
extern "C" int OoT_HintArea_TestInitStaticData(void);

namespace {

constexpr auto kCmtDeadline = std::chrono::seconds(10);

/**
 * Runs `work` on a worker thread and returns what it produced. When it has not
 * returned by the deadline the defect is the infinite loop: report it and exit the
 * process with a failure code, since the thread cannot be stopped.
 */
std::string CmtRunGuarded(const char* leg, std::function<std::string()> work) {
    struct State {
        std::mutex mutex;
        std::condition_variable done;
        bool finished = false;
        std::string result;
    };
    auto state = std::make_shared<State>();
    std::thread worker([state, work]() {
        std::string result = work();
        std::lock_guard<std::mutex> lock(state->mutex);
        state->result = std::move(result);
        state->finished = true;
        state->done.notify_one();
    });
    std::unique_lock<std::mutex> lock(state->mutex);
    if (!state->done.wait_for(lock, kCmtDeadline, [&state]() { return state->finished; })) {
        printf("[TEST] FAIL %s: CustomMessage::Replace did not return within %lld s; a replacement that contains "
               "the search string is matched again forever (#1187)\n",
               leg, (long long)kCmtDeadline.count());
        fflush(stdout);
        fflush(stderr);
        std::_Exit(1);
    }
    lock.unlock();
    worker.join();
    return state->result;
}

/** The three languages' raw text, joined with '|'. */
std::string CmtAllRaw(const CustomMessage& msg) {
    return msg.GetEnglish(MF_RAW) + "|" + msg.GetGerman(MF_RAW) + "|" + msg.GetFrench(MF_RAW);
}

/** Printable form of a raw message: control bytes as \xNN. */
std::string CmtPrintable(const std::string& raw) {
    std::string out;
    for (const unsigned char c : raw) {
        if (c < 0x20 || c >= 0x7F) {
            char hex[8];
            snprintf(hex, sizeof(hex), "\\x%02X", (unsigned)c);
            out += hex;
        } else {
            out += (char)c;
        }
    }
    return out;
}

size_t CmtCount(const std::string& haystack, const std::string& needle) {
    size_t count = 0;
    for (size_t at = haystack.find(needle); at != std::string::npos; at = haystack.find(needle, at + needle.size())) {
        count++;
    }
    return count;
}

} // namespace

extern "C" int OoT_CustomMessageReplaceTest_Run(void) {
    printf("[TEST] custom-message-replace: CustomMessage::Replace returns when the replacement contains the search "
           "string (#1187)\n");
    int failures = 0;

    // R1. The string overload.
    const std::string r1 = CmtRunGuarded("R1", []() {
        CustomMessage msg("banana", "banana", "banana");
        msg.Replace("a", "aa");
        return CmtAllRaw(msg);
    });
    if (r1 != "baanaanaa|baanaanaa|baanaanaa") {
        printf("[TEST] FAIL R1: \"banana\" with \"a\" -> \"aa\" reads \"%s\", not \"baanaanaa\" in each language\n",
               r1.c_str());
        failures++;
    }

    // R2. The CustomMessage overload.
    const std::string r2 = CmtRunGuarded("R2", []() {
        CustomMessage msg("banana", "banana", "banana");
        msg.Replace("a", CustomMessage("aa", "aa", "aa"));
        return CmtAllRaw(msg);
    });
    if (r2 != "baanaanaa|baanaanaa|baanaanaa") {
        printf("[TEST] FAIL R2: the CustomMessage overload reads \"%s\", not \"baanaanaa\" in each language\n",
               r2.c_str());
        failures++;
    }

    // R3. AutoFormat(ItemID), the production caller: two pages, each opening with the icon.
    const std::string icon = CustomMessage::ITEM_OBTAINED(ITEM_DUNGEON_MAP);
    const std::string r3 = CmtRunGuarded("R3", []() {
        CustomMessage msg("You found the map!^It shows the whole dungeon.", TEXTBOX_TYPE_BLUE);
        msg.AutoFormat(ITEM_DUNGEON_MAP);
        return msg.GetEnglish(MF_RAW);
    });
    const std::string page = CustomMessage::WAIT_FOR_INPUT();
    if (r3.rfind(icon, 0) != 0 || CmtCount(r3, page + icon) != 1 || CmtCount(r3, icon) != 2) {
        printf("[TEST] FAIL R3: a two-page AutoFormat(ITEM_DUNGEON_MAP) reads \"%s\"; each page must open with the "
               "map icon exactly once\n",
               CmtPrintable(r3).c_str());
        failures++;
    }

    // R4. BuildItemMessage for RG_CRAWL auto-formats its custom message in all three languages (ends with MESSAGE_END
    // 0x02 and expands color/newline codes instead of leaving raw %r/%w/& without a MESSAGE_END terminator).
    {
        auto play = std::make_unique<PlayState>();
        auto player = std::make_unique<Player>();
        play->actorCtx.actorLists[ACTORCAT_PLAYER].head = &player->actor;
        player->getItemEntry.getItemId = RG_CRAWL;

        PlayState* prevPlay = OoT_gPlayState;
        const u8 prevLang = gSaveContext.language;
        OoT_gPlayState = play.get();

        const u8 langs[] = { LANGUAGE_ENG, LANGUAGE_GER, LANGUAGE_FRA };
        using namespace std::literals::string_literals;
        const std::string end = CustomMessage::MESSAGE_END();
        const std::string red = CustomMessage::COLOR(QM_RED);
        const std::string white = CustomMessage::COLOR(QM_WHITE);
        for (const u8 lang : langs) {
            gSaveContext.language = lang;
            u16 textId = TEXT_RANDOMIZER_CUSTOM_ITEM;
            bool loadFromMessageTable = true;
            BuildItemMessage(&textId, &loadFromMessageTable);
            const std::string raw(play->msgCtx.font.msgBuf, static_cast<size_t>(play->msgCtx.msgLength));
            if (loadFromMessageTable || raw.size() < end.size() ||
                raw.compare(raw.size() - end.size(), end.size(), end) != 0 || raw.find('%') != std::string::npos ||
                raw.find('&') != std::string::npos || raw.find(red) == std::string::npos ||
                raw.find(white) == std::string::npos) {
                printf("[TEST] FAIL R4 (lang=%u): RG_CRAWL BuildItemMessage produced \"%s\" (missing AutoFormat / "
                       "MESSAGE_END terminator)\n",
                       (unsigned)lang, CmtPrintable(raw).c_str());
                failures++;
            }
        }

        gSaveContext.language = prevLang;
        OoT_gPlayState = prevPlay;
    }

    // K1. Capitalize changes the strings themselves, in every language (#1746, SoH c9491183f).
    {
        CustomMessage msg("the Lost Woods", "in den Verlorenen Wäldern", "les Bois Perdus");
        msg.Capitalize();
        const std::string k1 = CmtAllRaw(msg);
        if (k1 != "The Lost Woods|In den Verlorenen Wäldern|Les Bois Perdus") {
            printf("[TEST] FAIL K1: Capitalize left \"%s\"; it must capitalise the first letter of each language "
                   "(#1746)\n",
                   k1.c_str());
            failures++;
        }
    }

    // K2. InsertNames capitalises only the names its flags ask for, and keeps the flags (#1746, SoH c9414b4d4).
    {
        CustomMessage msg("[[1]] / [[2]]", "[[1]] / [[2]]", "[[1]] / [[2]]", std::vector<std::string>{},
                          std::vector<bool>{ false, true });
        msg.InsertNames({ CustomMessage("the market", "der markt", "le marché"),
                          CustomMessage("the graveyard", "der friedhof", "le cimetière") });
        const std::string k2 = CmtAllRaw(msg);
        const std::vector<bool>& flags = msg.GetCapital();
        if (k2 != "the market / The graveyard|der markt / Der friedhof|le marché / Le cimetière" || flags.size() != 2 ||
            flags[0] || !flags[1]) {
            printf("[TEST] FAIL K2: InsertNames with flags {false, true} reads \"%s\" (flags %zu); only the second "
                   "name may be capitalised and the flags must stay as given (#1746)\n",
                   k2.c_str(), flags.size());
            failures++;
        }
    }

    // K3. GetAllMessages applies its format to what it returns (#1746, SoH c9491183f).
    {
        const CustomMessage msg("#Kokiri# Forest^", "#Kokiri#-Wald^", "#Forêt# Kokiri^");
        const std::vector<std::string> all = msg.GetAllMessages(MF_CLEAN);
        if (all.size() < 3 || all[LANGUAGE_ENG] != "Kokiri Forest " || all[LANGUAGE_GER] != "Kokiri-Wald " ||
            all[LANGUAGE_FRA] != "Forêt Kokiri ") {
            printf("[TEST] FAIL K3: GetAllMessages(MF_CLEAN) returned \"%s\"; it must clean each language's text "
                   "(#1746)\n",
                   all.empty() ? "" : all[LANGUAGE_ENG].c_str());
            failures++;
        }
    }

    if (failures != 0) {
        printf("[TEST] FAIL: custom-message-replace: %d assertion(s) failed\n", failures);
        return 1;
    }
    printf("[TEST] PASS: Replace returns and replaces every occurrence once, in both overloads and through "
           "AutoFormat(ItemID); Capitalize, InsertNames' flags and GetAllMessages' format take effect\n");
    return 0;
}

extern "C" int OoT_ItemTextTest_Run(void) {
    printf("[TEST] oot-item-text: missing translations fall back to English and round-trip through the name table; "
           "articles sit in their language's slot; colour codes are well-formed; area and trial names read back "
           "(#1746)\n");
    if (OoT_ComboLogic_TestEnsureItemTableTransient() != 0 || OoT_HintArea_TestInitStaticData() != 0) {
        printf("[TEST] FAIL: OoT's item or hint table could not be brought up without a ROM\n");
        return 1;
    }
    int failures = 0;

    // T0. Text::IsMissing (text.cpp, which compares against z64.h's TODO_TRANSLATE) treats the placeholder and ""
    // as missing, and a real word as present.
    if (!Text::IsMissing(TODO_TRANSLATE) || !Text::IsMissing("") || Text::IsMissing("Bomb")) {
        printf("[TEST] FAIL T0: Text::IsMissing does not recognise TODO_TRANSLATE (\"%s\") and \"\" only\n",
               TODO_TRANSLATE);
        failures++;
    }

    // T1-T3 over every named row of the item table; A1 and CC1 over the same rows.
    static const char* const kOitGermanArticles[] = { "der", "die",  "das",   "den",   "dem",
                                                      "ein", "eine", "einen", "einem", "einer" };
    static const char* const kOitFrenchArticles[] = { "le", "la", "les", "l'", "un", "une", "du" };
    const auto oitTrimmedIn = [](const std::string& raw, const char* const* set, size_t count) {
        const size_t first = raw.find_first_not_of(' ');
        const std::string word =
            first == std::string::npos ? "" : raw.substr(first, raw.find_last_not_of(' ') - first + 1);
        for (size_t i = 0; i < count; i++) {
            if (word == set[i]) {
                return true;
            }
        }
        return false;
    };
    const uint8_t langs[] = { LANGUAGE_ENG, LANGUAGE_GER, LANGUAGE_FRA };
    int named = 0;
    int missingSlots = 0;
    int frenchArticles = 0;
    int t2Failures = 0;
    for (int rg = RG_NONE + 1; rg < RG_MAX; rg++) {
        const Rando::Item& item = Rando::StaticData::RetrieveItem(static_cast<RandomizerGet>(rg));
        const Text& name = item.GetName();
        if (name.english.empty()) {
            continue;
        }
        named++;
        missingSlots += (Text::IsMissing(name.german) ? 1 : 0) + (Text::IsMissing(name.french) ? 1 : 0);
        for (const uint8_t lang : langs) {
            const std::string& shown = name.GetForLanguage(lang);
            const auto found = Rando::StaticData::itemNameToEnum.find(shown);
            if (shown.empty() || shown == TODO_TRANSLATE || found == Rando::StaticData::itemNameToEnum.end() ||
                found->second != static_cast<RandomizerGet>(rg)) {
                if (t2Failures++ < 5) {
                    printf("[TEST] FAIL T2: \"%s\" (%d) reads \"%s\" in language %u, which does not map back to it\n",
                           name.english.c_str(), rg, shown.c_str(), (unsigned)lang);
                }
            }
        }
        // A1. The raw French slot holds no German article and the raw German slot no French one.
        const Text& article = item.GetArticle();
        if (!article.french.empty() && article.french != TODO_TRANSLATE) {
            frenchArticles++;
        }
        if (oitTrimmedIn(article.french, kOitGermanArticles, std::size(kOitGermanArticles)) ||
            oitTrimmedIn(article.german, kOitFrenchArticles, std::size(kOitFrenchArticles))) {
            printf("[TEST] FAIL A1: \"%s\" (%d) has the article {\"%s\", \"%s\", \"%s\"}: French and German are "
                   "swapped\n",
                   name.english.c_str(), rg, article.english.c_str(), article.french.c_str(), article.german.c_str());
            failures++;
        }
        // A2. Untrimmed: the text puts an article straight before the name, so a non-empty article must end with
        // a space or an apostrophe and must not begin with a space (#1793: the Sapphire's French " le" and the
        // Deku Tree Map's English "the" read "leSaphir Zora" and "theGreat Deku Tree Map").
        for (const std::string* slot : { &article.english, &article.french, &article.german }) {
            if (slot->empty() || *slot == TODO_TRANSLATE) {
                continue;
            }
            if (slot->front() == ' ' || (slot->back() != ' ' && slot->back() != '\'')) {
                printf("[TEST] FAIL A2: \"%s\" (%d) has the article \"%s\": it must end with a space or an "
                       "apostrophe and not begin with a space\n",
                       name.english.c_str(), rg, slot->c_str());
                failures++;
            }
        }
        // CC1. A colour is empty or a two-character %-code.
        const std::string& color = item.GetColor();
        if (!color.empty() && (color.size() != 2 || color[0] != '%')) {
            printf("[TEST] FAIL CC1: \"%s\" (%d) has the colour code \"%s\"\n", name.english.c_str(), rg,
                   color.c_str());
            failures++;
        }
    }
    failures += t2Failures;
    printf("[TEST] oot-item-text: %d named row(s), %d missing German/French name slot(s), %d French article(s)\n",
           named, missingSlots, frenchArticles);
    // T1. Anti-vacuity: the table is there, and missing translations remain to fall back from.
    if (named < 300 || missingSlots < 40 || frenchArticles < 150) {
        printf("[TEST] FAIL T1: too few rows to prove anything (need 300 named, 40 missing slots, 150 French "
               "articles)\n");
        failures++;
    }
    // T2, the case the issue names.
    const std::string blades = Rando::StaticData::RetrieveItem(RG_SHADOW_SILVER_BLADES).GetName().GetGerman();
    const auto bladesFound = Rando::StaticData::itemNameToEnum.find(blades);
    if (blades != "Shadow Silver: Blades" || bladesFound == Rando::StaticData::itemNameToEnum.end() ||
        bladesFound->second != RG_SHADOW_SILVER_BLADES) {
        printf("[TEST] FAIL T2: RG_SHADOW_SILVER_BLADES reads \"%s\" in German; it must fall back to its English "
               "name and map back to itself\n",
               blades.c_str());
        failures++;
    }
    // T3. The placeholder is not a key for any item (RG_NONE: an earlier spoiler parse may have asked for it).
    const auto placeholder = Rando::StaticData::itemNameToEnum.find(TODO_TRANSLATE);
    if (placeholder != Rando::StaticData::itemNameToEnum.end() && placeholder->second != RG_NONE) {
        printf("[TEST] FAIL T3: \"%s\" is a key of itemNameToEnum for item %d\n", TODO_TRANSLATE,
               (int)placeholder->second);
        failures++;
    }
    // T4. FillMissingTranslations copies English into empty and placeholder slots.
    {
        Text text{ "Bomb", TODO_TRANSLATE, "" };
        text.spanish = TODO_TRANSLATE;
        text.FillMissingTranslations();
        if (text.french != "Bomb" || text.german != "Bomb" || text.spanish != "Bomb") {
            printf("[TEST] FAIL T4: FillMissingTranslations left {\"%s\", \"%s\", \"%s\"}, not \"Bomb\" in each\n",
                   text.french.c_str(), text.german.c_str(), text.spanish.c_str());
            failures++;
        }
    }
    // CC1, the row the fix names.
    if (Rando::StaticData::RetrieveItem(RG_WATER_TEMPLE_BOSS_KEY).GetColor() != "%b") {
        printf("[TEST] FAIL CC1: the Water Temple Boss Key's colour is \"%s\", not \"%%b\"\n",
               Rando::StaticData::RetrieveItem(RG_WATER_TEMPLE_BOSS_KEY).GetColor().c_str());
        failures++;
    }

    // H1. Every area and trial name, as the spoiler writes it (clear text, MF_CLEAN), reads back through a fresh
    // translation map to an entry with that very name (#1746: GetAllMessages now formats, so its callers ask for
    // MF_CLEAN).
    int names = 0;
    const struct {
        const char* label;
        const std::unordered_map<uint32_t, RandomizerHintTextKey>* table;
    } kOitTables[] = { { "area", &Rando::StaticData::areaNames }, { "trial", &Rando::StaticData::trialData } };
    for (const auto& entry : kOitTables) {
        const std::unordered_map<std::string, uint32_t> map = Rando::StaticData::PopulateTranslationMap(*entry.table);
        for (const auto& [key, rht] : *entry.table) {
            const CustomMessage clear = Rando::StaticData::hintTextTable[rht].GetClear();
            for (const uint8_t lang : langs) {
                const std::string written = clear.GetForLanguage(lang, MF_CLEAN);
                names++;
                const auto found = map.find(written);
                const bool same =
                    found != map.end() &&
                    Rando::StaticData::hintTextTable[entry.table->at(found->second)].GetClear().GetForLanguage(
                        lang, MF_CLEAN) == written;
                if (!same) {
                    printf("[TEST] FAIL H1: the %s name \"%s\" (key %u, language %u) does not read back\n", entry.label,
                           written.c_str(), (unsigned)key, (unsigned)lang);
                    failures++;
                }
            }
        }
    }
    if (names < 90) {
        printf("[TEST] FAIL H1: only %d area and trial names checked\n", names);
        failures++;
    }

    // #1749 texts (SoH 719bb87ed, 1a46d2ec9, 69ef35d25), read raw from the static hint table.
    const auto oitRaw = [](RandomizerHintTextKey key, uint8_t lang) {
        return Rando::StaticData::hintTextTable[key].GetClear().GetForLanguage(lang, MF_RAW);
    };
    // E1. the two Spirit Temple sun fairies have hint text of their own (upstream PR 6544), in all three languages.
    if (oitRaw(RHT_SPIRIT_TEMPLE_BOULDER_ROOM_SUN_FAIRY, LANGUAGE_ENG).find("rolling boulders") == std::string::npos ||
        oitRaw(RHT_SPIRIT_TEMPLE_ARMOS_ROOM_SUN_FAIRY, LANGUAGE_ENG).find("spotlight") == std::string::npos ||
        oitRaw(RHT_SPIRIT_TEMPLE_BOULDER_ROOM_SUN_FAIRY, LANGUAGE_GER).find("Felsbrocken") == std::string::npos ||
        oitRaw(RHT_SPIRIT_TEMPLE_ARMOS_ROOM_SUN_FAIRY, LANGUAGE_FRA).find("statues") == std::string::npos) {
        printf("[TEST] FAIL E1: a Spirit Temple sun fairy has no hint text of its own\n");
        failures++;
    }
    // E2. the Hyrule Field bush is spelled right (upstream PR 6574).
    const std::string bush = oitRaw(RHT_BUSH_HYRULE_FIELD, LANGUAGE_ENG);
    if (bush.find("Hyrule Field") == std::string::npos || bush.find("Hyrle") != std::string::npos) {
        printf("[TEST] FAIL E2: the Hyrule Field bush hint reads \"%s\"\n", bush.c_str());
        failures++;
    }
    // E3. Malon's obstacle course question opens its choice right after the question, with no blank line before
    // the two-choice code or between it and the first choice (upstream PR 6479), in every language.
    for (const uint8_t lang : langs) {
        const std::string malon = oitRaw(RHT_MALON_HINT_OBSTICLE_COURSE, lang);
        if (malon.find("\x1B#") == std::string::npos || malon.find("&\x1B") != std::string::npos ||
            malon.find("\x1B&") != std::string::npos) {
            printf("[TEST] FAIL E3: Malon's obstacle course text (language %u) still breaks around its choice\n",
                   (unsigned)lang);
            failures++;
        }
    }

    // TN. The ice trap trick name table's articles (SoH 404ec05fc, upstream PR 7044), read from the table itself.
    {
        const auto oitAsciiLower = [](std::string text) {
            for (char& c : text) {
                if (c >= 'A' && c <= 'Z') {
                    c = static_cast<char>(c - 'A' + 'a');
                }
            }
            return text;
        };
        const auto oitSlot = [](const Text& text, int lang) -> const std::string& {
            return lang == 0 ? text.english : (lang == 1 ? text.french : text.german);
        };
        int trickEntries = 0;
        int trickIds = 0;
        int tnFailures = 0;
        for (int id = 0; id < RG_MAX; id++) {
            const std::vector<Rando::Traps::TrickName>& entries = GetIceTrapNames(static_cast<uint16_t>(id));
            trickIds += entries.empty() ? 0 : 1;
            for (const Rando::Traps::TrickName& entry : entries) {
                trickEntries++;
                Text filled = entry.name; // as GetIceTrapName stores it
                filled.FillMissingTranslations();
                for (int lang = 0; lang < 3; lang++) {
                    const std::string& article = oitSlot(entry.article, lang);
                    const std::string& name = oitSlot(filled, lang);
                    // TN1: no placeholder in a name or an article. The name is read from its RAW slot:
                    // FillMissingTranslations would already have replaced a French or German placeholder.
                    if (article == TODO_TRANSLATE || oitSlot(entry.name, lang) == TODO_TRANSLATE) {
                        printf("[TEST] FAIL TN1: trick name \"%s\" (item %d) has a placeholder in slot %d\n",
                               entry.name.english.c_str(), id, lang);
                        tnFailures++;
                    }
                    if (article.empty()) {
                        continue;
                    }
                    // TN3: untrimmed, the article ends with a space or an apostrophe and begins with no space.
                    if (article.front() == ' ' || (article.back() != ' ' && article.back() != '\'')) {
                        printf("[TEST] FAIL TN3: trick name \"%s\" (item %d) has the article \"%s\" in slot %d\n",
                               name.c_str(), id, article.c_str(), lang);
                        tnFailures++;
                    }
                    // TN4: the name does not begin with its own article ("the The ...", "l'l'...").
                    const std::string lowerName = oitAsciiLower(name);
                    const std::string lowerArticle = oitAsciiLower(article);
                    const size_t last = lowerArticle.find_last_not_of(' ');
                    const std::string word = last == std::string::npos ? "" : lowerArticle.substr(0, last + 1);
                    if (lowerName.rfind(lowerArticle, 0) == 0 ||
                        (!word.empty() && lowerName.rfind(word + " ", 0) == 0)) {
                        printf("[TEST] FAIL TN4: trick name \"%s\" (item %d) begins with its article \"%s\"\n",
                               name.c_str(), id, article.c_str());
                        tnFailures++;
                    }
                }
                // TN2: English "a " / "an " by the first letter, with the exceptions by sound.
                const std::string& english = entry.article.english;
                const std::string lowerEnglish = oitAsciiLower(filled.english);
                const char first = lowerEnglish.empty() ? '\0' : lowerEnglish[0];
                if ((english == "a " || english == "an ") && first >= 'a' && first <= 'z') {
                    const bool vowelLetter =
                        first == 'a' || first == 'e' || first == 'i' || first == 'o' || first == 'u';
                    const bool consonantSound =
                        lowerEnglish.rfind("one", 0) == 0 || lowerEnglish.rfind("uni", 0) == 0; // "a one", "a unicorn"
                    const bool vowelSound = lowerEnglish.rfind("hour", 0) == 0;                 // "an hour"
                    const bool startsWithVowelSound = (vowelLetter && !consonantSound) || vowelSound;
                    if ((english == "a ") == startsWithVowelSound) {
                        printf("[TEST] FAIL TN2: trick name \"%s\" (item %d) has the English article \"%s\"\n",
                               filled.english.c_str(), id, english.c_str());
                        tnFailures++;
                    }
                }
                // TN5: the raw French slot holds no German article and the raw German slot no French one.
                if (oitTrimmedIn(entry.article.french, kOitGermanArticles, std::size(kOitGermanArticles)) ||
                    oitTrimmedIn(entry.article.german, kOitFrenchArticles, std::size(kOitFrenchArticles))) {
                    printf("[TEST] FAIL TN5: trick name \"%s\" (item %d) has the article {\"%s\", \"%s\", \"%s\"}\n",
                           entry.name.english.c_str(), id, entry.article.english.c_str(), entry.article.french.c_str(),
                           entry.article.german.c_str());
                    tnFailures++;
                }
                // TN6: a file with no stored article gets this entry's article back from its name.
                Text lookedUp;
                const bool found = GetIceTrapArticle(static_cast<uint16_t>(id), filled, &lookedUp);
                if (!found || lookedUp.english != entry.article.english || lookedUp.french != entry.article.french ||
                    lookedUp.german != entry.article.german) {
                    printf("[TEST] FAIL TN6: trick name \"%s\" (item %d) looks up {\"%s\", \"%s\", \"%s\"}, not its "
                           "own {\"%s\", \"%s\", \"%s\"}\n",
                           entry.name.english.c_str(), id, lookedUp.english.c_str(), lookedUp.french.c_str(),
                           lookedUp.german.c_str(), entry.article.english.c_str(), entry.article.french.c_str(),
                           entry.article.german.c_str());
                    tnFailures++;
                }
            }
        }
        printf("[TEST] oot-item-text: %d trick name(s) over %d item(s)\n", trickEntries, trickIds);
        // TN1: anti-vacuity.
        if (trickEntries < 700 || trickIds < 200) {
            printf("[TEST] FAIL TN1: too few trick names to prove anything (need 700 over 200 items)\n");
            tnFailures++;
        }
#ifdef RSBS_SINGLE_EXECUTABLE
        // TN7: an empty article slot is no article, stored or looked up.
        bool gildedSeen = false;
        for (const Rando::Traps::TrickName& entry : GetIceTrapNames(static_cast<uint16_t>(RG_MASTER_SWORD))) {
            if (entry.name.english != "Gilded Sword") {
                continue;
            }
            Text filled = entry.name;
            filled.FillMissingTranslations();
            for (int stored = 0; stored < 2; stored++) {
                Rando::ItemOverride trap(RC_UNKNOWN_CHECK, RG_MASTER_SWORD);
                trap.SetTrickName(filled);
                if (stored == 1) {
                    trap.SetTrickArticle(entry.article);
                }
                const Text sentence = Rando::TrickNameInSentence(trap);
                if (sentence.english != "the Gilded Sword" || sentence.french != "Excalibur" ||
                    sentence.german != "die Schmirgelklinge") {
                    printf("[TEST] FAIL TN7: \"Gilded Sword\" (article %s) reads {\"%s\", \"%s\", \"%s\"}\n",
                           stored == 1 ? "stored" : "looked up", sentence.english.c_str(), sentence.french.c_str(),
                           sentence.german.c_str());
                    tnFailures++;
                }
            }
            gildedSeen = true;
        }
        if (!gildedSeen) {
            printf("[TEST] FAIL TN7: the Master Sword has no trick name \"Gilded Sword\"\n");
            tnFailures++;
        }
#endif
        failures += tnFailures;
    }

    if (failures != 0) {
        printf("[TEST] FAIL: oot-item-text: %d assertion(s) failed\n", failures);
        return 1;
    }
    printf("[TEST] PASS: missing translations fall back to English and round-trip; articles and colours are "
           "well-formed; area and trial names read back\n");
    return 0;
}

extern "C" int RandoTest_MapCompassText(void) {
    printf("[TEST] map-compass-text: a dungeon map's text names the map and is formatted; every compass opens the "
           "compass text (#1187)\n");
    if (Rando_HeadlessSeedTest("RSBSMAPTEXT1") != 0) {
        printf("[TEST] FAIL: headless generation failed, so there is no context to read the map text from\n");
        return 1;
    }
    int failures = 0;

    // M1 / M2: the Great Deku Tree Map's get-item text.
    // The raw text holds zero bytes (the default colour is "\x05\x00"), so it is read
    // by length, not as a C string.
    char text[2048] = {};
    const int length = OoT_Rando_MapMessageText(static_cast<uint16_t>(RG_DEKU_TREE_MAP), text, sizeof(text));
    if (length < 0) {
        printf("[TEST] FAIL: the map text bridge refused RG_DEKU_TREE_MAP\n");
        return 1;
    }
    const std::string raw(text, static_cast<size_t>(length));
    // The layout may break the name across lines: compare with each line break as a space.
    std::string words = raw;
    std::replace(words.begin(), words.end(), CustomMessage::NEWLINE()[0], ' ');
    const std::string name = Rando::StaticData::RetrieveItem(RG_DEKU_TREE_MAP).GetName().GetEnglish();
    printf("[TEST] map-compass-text: the Great Deku Tree Map reads \"%s\"\n", CmtPrintable(raw).c_str());
    if (name.empty() || words.find(name) == std::string::npos || raw.find("[[name]]") != std::string::npos) {
        printf("[TEST] FAIL M1: the map's text does not name \"%s\" (or still carries [[name]])\n", name.c_str());
        failures++;
    }
    const std::string icon = CustomMessage::ITEM_OBTAINED(ITEM_DUNGEON_MAP);
    const std::string end = CustomMessage::MESSAGE_END();
    if (raw.rfind(icon, 0) != 0 || raw.size() < end.size() ||
        raw.compare(raw.size() - end.size(), end.size(), end) != 0) {
        printf("[TEST] FAIL M2: the map's text is not auto-formatted: it must open with the map icon and end with "
               "the message end code\n");
        failures++;
    }

    // C1: every map and compass row of the item table.
    int maps = 0;
    int compasses = 0;
    for (int rg = RG_NONE + 1; rg < RG_MAX; rg++) {
        const Rando::Item& item = Rando::StaticData::RetrieveItem(static_cast<RandomizerGet>(rg));
        const ItemType type = item.GetItemType();
        if (type != ITEMTYPE_MAP && type != ITEMTYPE_COMPASS) {
            continue;
        }
        const uint16_t want = type == ITEMTYPE_MAP ? TEXT_ITEM_DUNGEON_MAP : TEXT_ITEM_COMPASS;
        const uint16_t got = item.GetGIEntry_Copy().textId;
        (type == ITEMTYPE_MAP ? maps : compasses)++;
        if (got != want) {
            printf("[TEST] FAIL C1: \"%s\" (%d) opens text 0x%04X; a %s opens 0x%04X\n",
                   item.GetName().GetEnglish().c_str(), rg, (unsigned)got, type == ITEMTYPE_MAP ? "map" : "compass",
                   (unsigned)want);
            failures++;
        }
    }
    printf("[TEST] map-compass-text: %d map row(s), %d compass row(s) checked\n", maps, compasses);
    if (maps == 0 || compasses == 0) {
        printf("[TEST] FAIL C1: the item table has no map or no compass row, so C1 proves nothing\n");
        failures++;
    }

    if (failures != 0) {
        printf("[TEST] FAIL: map-compass-text: %d assertion(s) failed\n", failures);
        return 1;
    }
    printf("[TEST] PASS: the map's text names the map and opens with its icon; every compass opens the compass "
           "text\n");
    return 0;
}
