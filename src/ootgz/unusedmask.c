/* The unused mask, for the NPCs' third amiibo mask line (unusedmask.h).
 *
 * From the event scripts and the disassembly of 1.1.1 (v131072); being tried in game.
 *
 * NpcCommon's CheckEquipmentMask / Sub_Mask_Talk_OtherTruthMask_Message give Mask_Amiibo02_Talk (message Mask_103)
 * when Link wears a mask that is none of the nine they know. They ask two things of the player (Player.event.root):
 *   - PlayerIsEquipArmor(name, slot 0): QueryCheckActorFileName on the equipment actor on his head;
 *   - PlayerIsEquipMask: QueryPlayerGetSelectedHeadArmor (main+0x2AC3ED0), the s32 at +0x7F4 of his player
 *     component ([[actor+0x270]+0x358]).
 * The player recomputes that number every frame from the head actor's name (main+0x4B7B20): Armor_GlassTruth 1,
 * the shop masks Keaton 2, Skull 3, Spooky 4, Bunny 5, Truth 6, Goron 7, Zora 8, Gerudo 9, Item_AgonyStone 10,
 * Armor_Child_Mask_Amiibo0 11, Amiibo1 12, Amiibo2 13, anything else 0 (+0x7F8 keeps the last frame's; a
 * difference starts the mask-change animation). Amiibo2 is a third amiibo mask whose actor isn't in the game,
 * and Mask_103 is its line. So with nothing on his head, this holds the number at 13. Whether the NPCs' query
 * sees it depends on when it runs against the player's own update; changes are logged ("unused mask:"). */
#include "unusedmask.h"

#include "age.h"
#include "gfx.h"
#include "link.h"
#include "sys.h"

#define ACTOR_COMPONENTS 0x270
#define COMPONENTS_PLAYER 0x358
#define PLAYER_ACTOR 0x18
#define PLAYER_HEAD_ARMOR 0x7F4 /* s32 */
#define HEAD_ARMOR_AMIIBO2 13

static bool enabled;
static bool logged;
static int32_t logged_value;

static int32_t *head_armor_number(void)
{
  uintptr_t actor = link_actor();
  uintptr_t components = actor ? sys_ptr(actor + ACTOR_COMPONENTS) : 0;
  uintptr_t player = components ? sys_ptr(components + COMPONENTS_PLAYER) : 0;
  if (!player || (player & 7) || player > UINTPTR_MAX - (PLAYER_HEAD_ARMOR + 4) ||
      sys_ptr(player + PLAYER_ACTOR) != actor || !sys_mapped(player + PLAYER_HEAD_ARMOR, 4, SYS_PERM_R | SYS_PERM_W))
    return 0;
  return (int32_t *)(player + PLAYER_HEAD_ARMOR);
}

bool unusedmask_on(void)
{
  return enabled;
}

void unusedmask_set(bool on)
{
  if (on && age_current() != AGE_CHILD) {
    gfx_notice("only young Link wears masks");
    return;
  }
  int32_t *number = head_armor_number();
  if (on && number && *number != 0) {
    gfx_notice("take the mask off first");
    return;
  }
  enabled = on;
  log_printf("unused mask: %s (selected head armor %d)", on ? "on, holding 13" : "off", number ? (int)*number : -1);
  gfx_notice(on ? "unused mask on" : "unused mask off");
}

void unusedmask_frame(void)
{
  int32_t *number = head_armor_number();
  if (!number)
    return;
  if (!logged || *number != logged_value) {
    log_printf("unused mask: selected head armor %d%s", (int)*number, enabled ? " (unused mask on)" : "");
    logged = true;
    logged_value = *number;
  }
  if (enabled && (*number == 0 || *number == HEAD_ARMOR_AMIIBO2))
    *number = HEAD_ARMOR_AMIIBO2; /* not over a real mask put on since */
}
