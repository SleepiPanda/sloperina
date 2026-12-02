/* The unused mask, for the NPCs' third amiibo mask line (unusedmask.h).
 *
 * From the event scripts and the disassembly of 1.1.1 (v131072); not yet working in game.
 *
 * NpcCommon's CheckEquipmentMask / Sub_Mask_Talk_OtherTruthMask_Message give Mask_Amiibo02_Talk (message Mask_103)
 * when Link wears a mask that is none of the nine they know. They ask two things of the player (Player.event.root):
 *   - PlayerIsEquipArmor(name, slot 0): the file name of the equipment actor on his head (static equipment slot 0);
 *   - PlayerIsEquipMask: QueryPlayerGetSelectedHeadArmor (main+0x2AC3ED0), the s32 at +0x7F4 of his player
 *     component ([[actor+0x270]+0x358]), which a mask put on from an item button sets.
 * No item is such a mask, but Armor_Mask_Base (the masks' template, model Dummy, so unseen) is an actor. On load
 * the game equips the head armor PlayerStatus.EquipHeadArmor names (main+0x2DF6C80), unless a mask worn from a
 * button wins. So: learn the number while a real mask is worn, name Armor_Mask_Base and reload with no mask on,
 * then keep the number set while it's the head armor. Every change is logged ("unused mask:").
 * In game (1.1.1): the Fairy-Kid Mask on gives 11 and off 0, while EquipHeadArmor still names it; with
 * Armor_Mask_Base the game sets 11 itself after a while (it recomputes the number every frame). */
#include "unusedmask.h"

#include "age.h"
#include "gamedata.h"
#include "gfx.h"
#include "link.h"
#include "sys.h"

#define GD_STR_HEAD_ARMOR 0x59D9C7B3u /* PlayerStatus.EquipHeadArmor */
#define ACTOR_COMPONENTS 0x270
#define COMPONENTS_PLAYER 0x358
#define PLAYER_ACTOR 0x18
#define PLAYER_HEAD_ARMOR 0x7F4 /* s32 */

static const char unused_mask[] = "Armor_Mask_Base";
static const char real_mask_prefix[] = "Armor_Child_Mask_";

static bool enabled;
static bool learned; /* a number seen while a real mask was on (0 is no mask) */
static int32_t mask_value;
static bool logged;
static int32_t logged_value;
static char logged_head[64];

static bool starts_with(const char *s, const char *prefix)
{
  for (; *prefix; s++, prefix++)
    if (*s != *prefix)
      return false;
  return true;
}

static bool same(const char *a, const char *b)
{
  for (; *a == *b; a++, b++)
    if (!*a)
      return true;
  return false;
}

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
  const char *head = gd_get_str(GD_STR_HEAD_ARMOR);
  return head && same(head, unused_mask);
}

void unusedmask_set(bool on)
{
  if (age_current() != AGE_CHILD) {
    gfx_notice("only young Link wears masks");
    return;
  }
  if (on && !learned) {
    gfx_notice("first wear any mask from a button, then take it off");
    return;
  }
  if (!gd_set_str(GD_STR_HEAD_ARMOR, on ? unused_mask : "")) {
    gfx_notice("can't: game data not found");
    return;
  }
  enabled = on;
  log_printf("unused mask: %s, head armor set to \"%s\", number %d, reloading the map", on ? "on" : "off",
             on ? unused_mask : "", (int)mask_value);
  gfx_logf(on ? "unused mask on: reloading" : "unused mask off: reloading");
  age_reload_map();
}

void unusedmask_frame(void)
{
  int32_t *number = head_armor_number();
  const char *head = gd_get_str(GD_STR_HEAD_ARMOR);
  if (!number || !head)
    return;
  if (!logged || *number != logged_value || !same(head, logged_head)) {
    log_printf("unused mask: head armor \"%s\", selected head armor %d%s", head, (int)*number,
               enabled ? " (unused mask on)" : "");
    logged = true;
    logged_value = *number;
    snprintf(logged_head, sizeof(logged_head), "%s", head);
  }
  /* not 0: the head armor name stays after the mask comes off, the number goes back to 0 */
  if (starts_with(head, real_mask_prefix) && *number != 0 && (!learned || mask_value != *number)) {
    learned = true;
    mask_value = *number;
    log_printf("unused mask: learned %d from %s", (int)mask_value, head);
  }
  if (enabled && same(head, unused_mask) && *number != mask_value)
    *number = mask_value;
}
