#ifndef RANDO_ACTOR_BEHAVIOR_H
#define RANDO_ACTOR_BEHAVIOR_H

#include "Rando/Rando.h"
#include <string>

namespace Rando {

namespace ActorBehavior {

void Init();
void OnFileLoad();

RandoCheckId GetObjectRandoCheckId(void* actor);
void SetObjectRandoCheckId(const void* object, RandoCheckId rc);

// #1600, delivered means spent: check `rc` held a foreign (OoT) item and its
// crossing was delivered. Asked at each respawn gate (pots, crates, barrels,
// snowballs, grass, trees, hives, butterflies, freestanding items, the Treasure
// Chest Shop), which then goes back to what it does without the randomizer: the three-day
// reset clears `cycleObtained`, but a crossing is given once per file, so a
// respawned host would only show an item that gives nothing. Always false for a
// native check and outside a paired world.
bool IsSpentForeignHost(RandoCheckId rc);

// #1600 step 7: the item a world pickup (pot, crate, barrel, snowball, grass,
// tree, hive, butterfly, freestanding item, token, stray fairy, heart container)
// shows for check `rc`, under the caller's scale. A host of a foreign (OoT) item
// shows that item's own model, lit as a native item is (as a shop shelf does),
// or MM's model-less sparkle when it has none here; never the junk cover the
// save table holds. Every other check draws exactly as before.
void DrawCheckItem(RandoCheckId rc, Actor* actor);
// #1600 step 7: the RandoItemType a pot, crate, barrel or grass at check `rc` is
// dressed by under "Chest Size & Texture Matches Contents": its item's type, or,
// for a host of a foreign item, that item's class
// (Rando::Foreign::ChestItemTypeForCheck, as a chest is dressed); never the junk
// cover's.
RandoItemType DressingTypeForCheck(RandoCheckId rc);

void SpawnWonderItemSparkle(Vec3f* pos);
void DrawWonderItemSparkle(Actor* actor, PlayState* play);

// Record that check `rc` has been observed (`RCSEEN_SEEN`, e.g. on a shop shelf or
// named in dialogue without a price) or inspected (`RCSEEN_IDENTIFIED`, e.g. a shop
// or Tingle offer that shows its price). Monotonic: never downgrades an identified
// check back to seen, and ignores unshuffled or out-of-range checks.
void MarkCheckSeen(RandoCheckId rc, RandoCheckSeen level);

// #800: a shop slot may host a foreign (OoT) item while physically holding MM's
// junk cover. Both defined in EnGirlA.cpp; outside a paired world they are the
// native answers unchanged.
// The name a shop line gives the item slot `rc` sells: the hosted foreign item's
// (with its article when `withArticle`), else `nativeName`.
std::string ShopOfferedItemName(RandoCheckId rc, const std::string& nativeName, bool withArticle);
// A milk-counter slot (EnIn/EnTab) is sold for this cycle, or, hosting a foreign
// item whose crossing was delivered, for the rest of the game.
bool ShopCounterSlotSold(RandoCheckId rc);
// A shelf slot (EnGirlA) is sold out: a native one once its item is no longer
// obtainable (or, #1499, once it sold the junk its item resolves to; never while
// it is locked behind its bag, #1788), a foreign-hosting one once its crossing
// was delivered (it never restocks).
bool ShopShelfSlotSold(RandoCheckId rc);
// The Hags' mushroom line (text 0x884) may arm RC_HAGS_POTION_SHOP_ITEM_01 for
// CheckQueue's give: shuffled, not armed yet, not a foreign host whose crossing
// was already delivered on an earlier cycle, and (#1788) not locked behind its
// bag: such a slot is sold as a shelf instead, refused until the bag.
bool HagsMushroomSlotArmable();
// The 0x884 line's decision (#1228): true when it arms the slot (the hook then
// arms it and settles the cycle's free blue potion). When it does not arm a slot
// whose foreign item already crossed, the cycle's free blue potion must still be
// settled, or the next visit offers it through the shelf, which has no item.
bool HagsMushroomLineArms();
// Tingle's map slots (EnBal.cpp): the name his offer gives slot `rc`'s item, and
// whether a purchase of it is refused as "already have".
std::string TingleOfferedItemName(RandoCheckId rc);
bool TingleMapSlotSold(RandoCheckId rc);
#ifdef RSBS_SINGLE_EXECUTABLE
// #1788: shelf `rc` (EnGirlA) holds an item the pair's bag holds out (a native
// host: MM_Combo_ShelfItemLocked of its placed item; an OoT item's host:
// Foreign::ForeignShelfItemLocked). Such a shelf shows its real item, stays
// stocked, and refuses the sale until the bag (canBuy, then a defense in buy).
bool ShopShelfLocked(RandoCheckId rc);
// #1499: what the Bomb Shop owner holds (EnSob1.cpp), what shelf `rc` draws and
// the name its lines give it (EnGirlA.cpp): all ConvertItem's answer for the
// slot, except a locked shelf's (#1788), which is its placed item.
RandoItemId BombShopHandItem();
RandoItemId ShopShelfItem(RandoCheckId rc);
std::string ShopShelfItemName(RandoCheckId rc);
// #1499: a slot whose item now resolves to junk sells it once: it is spent once
// the check was collected (or, for Tingle, is waiting in CheckQueue).
bool JunkSlotSpent(RandoCheckId rc);
#endif
// The Beaver Bros (EnAz.cpp, #1216): a race reward offer `getItemId` stands in for
// one of the two race checks, so the hook replaces it instead of letting the
// vanilla give through.
bool EnAzOfferStandsInForCheck(GetItemId getItemId);
// The Marine Research Lab fish (EnFish2.cpp, #1220): a completed feeding spawns
// the pickup for RC_GREAT_BAY_COAST_MARINE_LAB_FISH_PIECE_OF_HEART.
bool Fish2ShouldOfferCheck();

void InitDmChar01Behavior();
void InitDmChar05Behavior();
void InitDmChar08Behavior();
void InitDmHinaBehavior();
void InitDmStkBehavior();
void InitDoorWarp1VBehavior();
void InitEnAkindonutsBehavior();
void InitEnAlBehavior();
void InitEnAnBehavior();
void InitEnAob01Behavior();
void InitEnAzBehavior();
void InitEnBabaBehavior();
void InitEnBalBehavior();
void InitEnBjtBehavior();
void InitEnBomBowlManBehavior();
void InitEnBoxBehavior();
void InitEnButteBehavior();
void InitEnCowBehavior();
void InitEnDaiBehavior();
void InitEnDnhBehavior();
void InitEnElfgrpBehavior();
void InitEnElforgBehavior();
void InitEnFish2Behavior();
void InitEnemyDropBehavior();
void InitEnFsnBehavior();
void InitEnFuBehavior();
void InitEnGamelupyBehavior();
void InitEnGb2Behavior();
void InitEnGegBehavior();
void InitEnGgBehavior();
void InitEnGinkoBehavior();
void InitEnGirlABehavior();
void InitEnGKBehavior();
void InitEnGoBehavior();
void InitEnGsBehavior();
void InitEnHgBehavior();
void InitEnInBehavior();
void InitEnInvadepohBehavior();
void InitEnItem00Behavior();
void InitEnJgameTsnBehavior();
void InitEnJgBehavior();
void InitEnJsBehavior();
void InitEnKgyBehavior();
void InitEnKitanBehavior();
void InitEnKnightBehavior();
void InitEnKujiyaBehavior();
void InitEnLiftNutsBehavior();
void InitEnMa4Behavior();
void InitEnMaYtoBehavior();
void InitEnMinifrogBehavior();
void InitEnMnkBehavior();
void InitEnNbBehavior();
void InitEnOsnBehavior();
void InitEnOtBehavior();
void InitEnOwlBehavior();
void InitEnPmBehavior();
void InitEnRuppecrowBehavior();
void InitEnRzBehavior();
void InitEnScopenutsBehavior();
void InitEnSellnutsBehavior();
void InitEnShnBehavior();
void InitEnSiBehavior();
void InitEnSob1Behavior();
void InitEnSshBehavior();
void InitEnStoneheishiBehavior();
void InitEnSyatekiManBehavior();
void InitEnTabBehavior();
void InitEnTakarayaBehavior();
void InitEnTalkBehavior();
void InitEnTimeTagBehavior();
void InitEnTotoBehavior();
void InitEnTrtBehavior();
void InitEnYbBehavior();
void InitEnZogBehavior();
void InitEnZotBehavior();
void InitEnZowBehavior();
void InitItemBHeartBehavior();
void InitItemGetBehavior();
void InitObjCombBehavior();
void InitObjKibakoBehavior();
void InitObjGrassBehavior();
void InitObjMoonStoneBehavior();
void InitObjSnowballBehavior();
void InitObjTaruBehavior();
void InitObjTreeBehavior();
void InitObjTsuboBehavior();
void InitObjWarpstoneBehavior();
void InitPlayerBehavior();
void InitSoulsBehavior();
void InitTrapsBehavior();
void InitWonderItemsBehavior();

} // namespace ActorBehavior

} // namespace Rando

#endif
