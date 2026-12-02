/* The unused mask, for the NPCs' third amiibo mask line (unusedmask.h).
 *
 * From the event scripts and the disassembly of 1.1.1 (v131072); being tried in game.
 *
 * NpcCommon's CheckEquipmentMask / Sub_Mask_Talk_OtherTruthMask_Message give Mask_Amiibo02_Talk (message Mask_103)
 * when Link wears a mask that is none of the nine they know. They ask two things of the player (Player.event.root):
 *   - PlayerIsEquipArmor(name, slot 0): QueryCheckActorFileName (main+0x835210) compares the name at +0x260 of
 *     the equipment actor on his head;
 *   - PlayerIsEquipMask: QueryPlayerGetSelectedHeadArmor (main+0x2AC3ED0), the s32 at +0x7F4 of his player
 *     component ([[actor+0x270]+0x358]).
 * The player recomputes that number every frame (main+0x4B7B20) from the name at +0x20 of the same head actor:
 * Armor_GlassTruth 1, the shop masks Keaton 2, Skull 3, Spooky 4, Bunny 5, Truth 6, Goron 7, Zora 8, Gerudo 9,
 * Item_AgonyStone 10, Armor_Child_Mask_Amiibo0 11, Amiibo1 12, Amiibo2 13, anything else 0. Amiibo2 is a third
 * amiibo mask whose actor isn't in the game, and Mask_103 is its line. Holding the number at 13 doesn't work (in
 * game the recompute wins and Link takes the mask off), so this renames a worn amiibo mask instead: the last
 * character of both names, '0' or '1', becomes '2' (the same length), and goes back when it's turned off.
 *
 * The head actor, as main+0x4B7B20 finds it: the equipment component [[link+0x270]+0x200]; its head slot's
 * holder [+0xE8] and id [+0xF0] (-1 for none); the actor [holder+0x40] when [holder+0x48] is that id. */
#include "unusedmask.h"

#include "age.h"
#include "gfx.h"
#include "link.h"
#include "sys.h"

#define ACTOR_COMPONENTS 0x270
#define COMPONENTS_PLAYER 0x358
#define COMPONENTS_EQUIPMENT 0x200
#define PLAYER_ACTOR 0x18
#define PLAYER_HEAD_ARMOR 0x7F4 /* s32 */
#define EQUIP_HEAD_HOLDER 0xE8
#define EQUIP_HEAD_ID 0xF0      /* s32 */
#define HOLDER_ACTOR 0x40
#define HOLDER_ID 0x48          /* s32 */
#define ACTOR_NAME 0x20         /* char *: what the head armor number is worked out from */
#define ACTOR_FILE_NAME 0x260   /* char *: what PlayerIsEquipArmor compares */

static const char amiibo_prefix[] = "Armor_Child_Mask_Amiibo";
#define AMIIBO_PREFIX_LEN (sizeof(amiibo_prefix) - 1)
#define AMIIBO_NAME_LEN (AMIIBO_PREFIX_LEN + 1)

static bool enabled;
static uintptr_t renamed_actor;
static char *renamed[2];  /* the name characters changed, 0 when not */
static char original[2];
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

/* the equipment actor on Link's head, or 0 */
static uintptr_t head_actor(void)
{
  uintptr_t link = link_actor();
  uintptr_t components = link ? sys_ptr(link + ACTOR_COMPONENTS) : 0;
  uintptr_t equip = components ? sys_ptr(components + COMPONENTS_EQUIPMENT) : 0;
  if (!equip || !sys_mapped(equip + EQUIP_HEAD_HOLDER, EQUIP_HEAD_ID + 4 - EQUIP_HEAD_HOLDER, SYS_PERM_R))
    return 0;
  int32_t id = *(const volatile int32_t *)(equip + EQUIP_HEAD_ID);
  uintptr_t holder = sys_ptr(equip + EQUIP_HEAD_HOLDER);
  if (id == -1 || !holder || !sys_mapped(holder + HOLDER_ACTOR, HOLDER_ID + 4 - HOLDER_ACTOR, SYS_PERM_R) ||
      *(const volatile int32_t *)(holder + HOLDER_ID) != id)
    return 0;
  uintptr_t actor = sys_ptr(holder + HOLDER_ACTOR);
  if (!actor || (actor & 7) || !sys_mapped(actor, ACTOR_FILE_NAME + 8, SYS_PERM_R))
    return 0;
  return actor;
}

/* an amiibo mask's name in writable memory: the character to change, or 0 */
static char *amiibo_char(uintptr_t actor, uint32_t field)
{
  uintptr_t name = sys_ptr(actor + field);
  if (!name || !sys_mapped(name, AMIIBO_NAME_LEN + 1, SYS_PERM_R))
    return 0;
  const char *s = (const char *)name;
  for (unsigned i = 0; i < AMIIBO_PREFIX_LEN; i++)
    if (s[i] != amiibo_prefix[i])
      return 0;
  if ((s[AMIIBO_PREFIX_LEN] < '0' || s[AMIIBO_PREFIX_LEN] > '2') || s[AMIIBO_NAME_LEN])
    return 0;
  if (!sys_mapped(name + AMIIBO_PREFIX_LEN, 1, SYS_PERM_R | SYS_PERM_W))
    return (char *)-1;
  return (char *)(name + AMIIBO_PREFIX_LEN);
}

static void restore(const char *why)
{
  if (!enabled)
    return;
  bool same_actor = renamed_actor && head_actor() == renamed_actor;
  for (int i = 0; i < 2; i++) {
    if (renamed[i] && same_actor && sys_mapped((uintptr_t)renamed[i], 1, SYS_PERM_R | SYS_PERM_W))
      *renamed[i] = original[i];
    renamed[i] = 0;
  }
  log_printf("unused mask: off (%s)%s", why, same_actor ? ", names put back" : "");
  enabled = false;
  renamed_actor = 0;
}

bool unusedmask_on(void)
{
  return enabled;
}

void unusedmask_set(bool on)
{
  if (!on) {
    restore("menu");
    gfx_notice("unused mask off");
    return;
  }
  if (age_current() != AGE_CHILD) {
    gfx_notice("only young Link wears masks");
    return;
  }
  uintptr_t actor = head_actor();
  char *name = actor ? amiibo_char(actor, ACTOR_NAME) : 0;
  char *file = actor ? amiibo_char(actor, ACTOR_FILE_NAME) : 0;
  log_printf("unused mask: head actor %p, name %p \"%s\", file name %p \"%s\"", (void *)actor,
             actor ? (void *)sys_ptr(actor + ACTOR_NAME) : 0, name && name != (char *)-1 ? name - AMIIBO_PREFIX_LEN : "",
             actor ? (void *)sys_ptr(actor + ACTOR_FILE_NAME) : 0, file && file != (char *)-1 ? file - AMIIBO_PREFIX_LEN : "");
  if (!name || !file) {
    gfx_notice("wear the fairy-kid or princess mask first");
    return;
  }
  if (name == (char *)-1 || file == (char *)-1) {
    gfx_notice("can't: the mask's name is read-only");
    return;
  }
  renamed_actor = actor;
  renamed[0] = name;
  original[0] = *name;
  renamed[1] = file == name ? 0 : file;
  original[1] = *file;
  *name = '2';
  *file = '2';
  enabled = true;
  log_printf("unused mask: on, \"%s\" now \"%s\"", original[0] == '0' ? "Amiibo0" : "Amiibo1", name - AMIIBO_PREFIX_LEN);
  gfx_notice("unused mask on");
}

void unusedmask_frame(void)
{
  int32_t *number = head_armor_number();
  if (number && (!logged || *number != logged_value)) {
    log_printf("unused mask: selected head armor %d%s", (int)*number, enabled ? " (unused mask on)" : "");
    logged = true;
    logged_value = *number;
  }
  if (enabled && head_actor() != renamed_actor)
    restore("the mask came off");
}
