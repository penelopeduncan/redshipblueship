#ifndef RANDO_WALLET_CHU_GATE_H
#define RANDO_WALLET_CHU_GATE_H

/*
 * #1702 stage C2: Majora's Mask's questions about the pair's Child's Wallet and
 * Bombchu Bag (src/common/shared_resources.h, "THE PAIR'S POSSESSION"). Each
 * reads the FROZEN record only, never a CVar, a fileNum or a play state, so the
 * give, the logic engine, the HUD and a ROM-free row all reach the same answer.
 * Every answer is 0 on every released file (none holds the Shared Child's Wallet
 * rule or comboFlags 0x80), while nothing is frozen (an unpaired boot, the title
 * screen), and on every file a C2 build can create. Stage C3 is their
 * first consumer (CAN_AFFORD, the HUD, the tracker and every rupee writer read
 * MM_Combo_WalletGated or MM_Combo_RupeeCapacity, never
 * RANDO_INF_OBTAINED_CHILD_WALLET alone), and it ORs MM's own frozen Shuffle
 * Child's Wallet (RO_SHUFFLE_CHILD_WALLET, the half's RANDO_SAVE_OPTIONS) into the
 * shuffle. That slot is 0 in every file created before C3, so those stay ungated.
 *
 * Defined in games/mm/2s2h/GameExports_SingleExe.cpp; included there and by
 * every caller, so each signature is checked against the definition.
 * C-compatible: z_parameter.c is a C caller.
 */

#ifdef __cplusplus
extern "C" {
#endif

/** 1 while MM's first wallet is a Child's Wallet to be found: the frozen Shared
 *  Child's Wallet rule (RSBS_XITEM2_SHARED_CHILD_WALLET, C2), or (C3) MM's own
 *  frozen Shuffle Child's Wallet in a randomizer file
 *  (Rando::Foreign::ShuffleChildWalletForWorld over RANDO_SAVE_OPTIONS). 0
 *  otherwise. */
int MM_Combo_ChildWalletShuffled(void);

/** 1 while MM must act as if it held no wallet: MM_Combo_ChildWalletShuffled and
 *  MM's RANDO_INF_OBTAINED_CHILD_WALLET is clear. 0 whenever the shuffle is off,
 *  whatever the flag holds (released files may hold it set or clear). The one
 *  predicate stage C3's consumers read. */
int MM_Combo_WalletGated(void);

/** #1702 C3: 1 while MM holds a wallet, the exact complement of
 *  MM_Combo_WalletGated, written POSITIVELY for the logic (MM_HAS_WALLET,
 *  Rando/Logic/Logic.h; ADR 0010 section 2.3 bans a negated player-state term).
 *  Monotone: the shuffle is frozen at creation, and once
 *  RANDO_INF_OBTAINED_CHILD_WALLET is set by the give it stays set; a file that
 *  does not shuffle the Child's Wallet always holds one. */
int MM_Combo_HasWallet(void);

/** #1702 C3: the most rupees MM may hold now: 0 while MM_Combo_WalletGated, else
 *  CUR_CAPACITY(UPG_WALLET). Every MM rupee writer that could bypass the gate
 *  caps with it (the harvest, the apply, the cycle snapshot, the cheats and
 *  enhancements that write rupees directly). */
int MM_Combo_RupeeCapacity(void);

/** #1702 C3: the birth of an MM file whose Child's Wallet is shuffled: no rupees,
 *  nothing pending, and RANDO_INF_OBTAINED_CHILD_WALLET clear. Does nothing while
 *  MM_Combo_ChildWalletShuffled is 0. Run after the options reach the save and
 *  before the starting grant, paired and solo alike. */
void MM_Combo_ApplyChildWalletBirth(void);

/** #1702 C3: the give of RI_WALLET_CHILD (Rando/GiveItem.cpp). Sets
 *  RANDO_INF_OBTAINED_CHILD_WALLET. In a paired file (Combo_ComboSettingsFrozen),
 *  and only in live MM play (never during a generation, whose gives touch only the
 *  save the fill snapshots), it then settles the shared rupees under the opened cap
 *  (harvest, then apply), and fills to the capacity only under the pair's Fill
 *  Wallets rule (Combo_SharedWalletFillRule). A solo file fills unconditionally, as
 *  2Ship's own wallet gives do. */
void MM_Combo_GiveChildWallet(void);
/** #1702 C4: the give of RI_WALLET_TYCOON (Rando/GiveItem.cpp): the wallet tier
 *  steps to 3 (999 Rupees). It fills to the capacity never while MM_Combo_WalletGated,
 *  in a paired file (Combo_ComboSettingsFrozen) only under the pair's Fill Wallets
 *  rule (Combo_SharedWalletFillRule), and always in a solo file. */
void MM_Combo_GiveTycoonWallet(void);
/** 1 while this file shares one Bombchu Bag between the two games (the frozen
 *  comboFlags RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG, Combo_ComboBombchuBagShared,
 *  written since stage C8 when Shared Bombchu is on and OoT's Bombchu Bag is not
 *  None). 0 in every file created before C8. */
int MM_Combo_ChuBagShared(void);

/** #1702 C8: THE ONE ANSWER to "how many Bombchus may MM hold now". Without
 *  MM_Combo_ChuBagShared, MM's own Bomb Bag's capacity, exactly as before C8. With
 *  it, the pair's one Bombchu Bag over MM's thermometer flags (81-83): 0 without
 *  the bag, 50 for a Single bag, 20 / 30 / 50 by level for Progressive
 *  (src/common's Combo_SharedChuBagCapacityFor). Every MM site that capped
 *  Bombchus by the Bomb Bag reads this (the gives, Inventory_ChangeAmmo, the HUD
 *  and pause colours, the vanilla shelf, the shared transport, the cheat). */
int MM_Combo_BombchuCapacity(void);

/** #1702 C8: THE ONE LICENCE: 1 while MM must refuse Bombchus, i.e. the file shares
 *  one Bombchu Bag and the pair has not found it (MM's thermometer at tier 0). 0
 *  in every other file, whatever flag 81 holds. The give, the conversion, the
 *  chests and both shelves read it. */
int MM_Combo_ChuGated(void);

#ifdef __cplusplus
}
#endif

#endif // RANDO_WALLET_CHU_GATE_H
