/* Master Quest mode toggle (1.1.1, read from main.elf).
 *
 * 1.1.1's title screen sequences don't wire up a Master Quest button, but SeqOneShotSetMQMode (main+0x32E5480)
 * IS present and called at boot / title / new game with GameData bool IsLastSelectedMQMode (0x605E5DF8).
 *
 * When IsLastSelectedMQMode is true, SeqOneShotSetMQMode checks byte +0xD8 of the 0x100-byte AoC singleton at
 * [main+0x4E77E48] (vtable main+0x4BD86D0; also read by SeqQueryHasAoCMQ at main+0x32FA710). If +0xD8 is 1,
 * it enables MQ mode across all four subsystems:
 *   1. Scene component 12: +0x150 = 1, +0x151 = 1
 *   2. CaptionMgr ([main+caption_mgr_ptr]): +0x91 = 1 (shows MQ save slots slot_06..slot_11)
 *   3. Display ([[[main+disp_ptr]]+0x1E8]+0xE20): bit 23 (world mirroring)
 *   4. Reverse manager ([main+0x4E766E8]): +0x4C9 = 1 and "Reverse" update (main+0x3361400)
 *
 * Enabling this toggle holds aoc_mgr+0xD8 at 1, sets IsLastSelectedMQMode to true, and calls
 * SeqOneShotSetMQMode(true) directly (re-applying if a scene change or reset clears it). Turning it off calls
 * SeqOneShotSetMQMode(false), clears IsLastSelectedMQMode, and restores aoc_mgr+0xD8. Absent on 1.0.0. */
#include "aocmq.h"

#include "gamedata.h"
#include "sys.h"
#include "z64hd.h"

#define HASH_LAST_SELECTED_MQ 0x605E5DF8u /* IsLastSelectedMQMode (account save bool) */
#define AOC_MGR_SIZE          0x100u
#define AOC_HAS_MQ            0xD8u
#define CAPTION_MQ_MODE       0x91u
#define DISP_SUB_OFF          0x1E8u
#define DISP_MQ_FLAGS         0xE20u
#define DISP_MQ_BIT           (1ULL << 23)
#define REV_MQ_STATE          0x4C9u
#define SCENE_CURRENT_OFF     0x1F0u

typedef void (*mq_set_mode_t)(void *node);

bool aocmq_enabled;

static uintptr_t tracked_mgr;
static bool orig_saved;
static uint8_t orig_value;
static bool aoc_applied;
static bool mq_applied;
static uintptr_t last_scene;

bool aocmq_available(void)
{
  return z64hd_game && z64hd_game->aoc_mgr_ptr && z64hd_game->vt_aoc_mgr && z64hd_game->mq_set_mode &&
         z64hd_game->mq_reverse_ptr && z64hd_game->caption_mgr_ptr && z64hd_game->disp_ptr;
}

static uintptr_t aoc_mgr(void)
{
  if (!aocmq_available())
    return 0;
  uintptr_t slot = MAIN(z64hd_game->aoc_mgr_ptr);
  if (!sys_mapped(slot, sizeof(uintptr_t), SYS_PERM_R))
    return 0;
  uintptr_t mgr = sys_ptr(slot);
  if (!mgr || (mgr & 7u) || !sys_mapped(mgr, AOC_MGR_SIZE, SYS_PERM_R | SYS_PERM_W))
    return 0;
  if (sys_ptr(mgr) != MAIN(z64hd_game->vt_aoc_mgr))
    return 0;
  return mgr;
}

/* Validate the pointers SeqOneShotSetMQMode dereferences without null checks. */
static bool mq_targets(uintptr_t *cap_out, uintptr_t *disp_sub_out, uintptr_t *rev_out)
{
  if (!gd_ready())
    return false;
  uintptr_t cap = sys_ptr(MAIN(z64hd_game->caption_mgr_ptr));
  if (!cap || (cap & 7u) || !sys_mapped(cap + CAPTION_MQ_MODE, 1, SYS_PERM_R | SYS_PERM_W))
    return false;
  uintptr_t disp_slot = sys_ptr(MAIN(z64hd_game->disp_ptr));
  uintptr_t disp = disp_slot ? sys_ptr(disp_slot) : 0;
  uintptr_t disp_sub = disp && sys_mapped(disp + DISP_SUB_OFF, sizeof(uintptr_t), SYS_PERM_R) ?
                       sys_ptr(disp + DISP_SUB_OFF) : 0;
  if (!disp_sub || (disp_sub & 7u) || !sys_mapped(disp_sub + DISP_MQ_FLAGS, 8, SYS_PERM_R | SYS_PERM_W))
    return false;
  uintptr_t rev = sys_ptr(MAIN(z64hd_game->mq_reverse_ptr));
  if (!rev || (rev & 7u) || !sys_mapped(rev + REV_MQ_STATE, 1, SYS_PERM_R | SYS_PERM_W))
    return false;
  *cap_out = cap;
  *disp_sub_out = disp_sub;
  *rev_out = rev;
  return true;
}

static uintptr_t current_scene(void)
{
  if (!z64hd_game || !z64hd_game->scene_mgr_ptr)
    return 0;
  uintptr_t sm = sys_ptr(MAIN(z64hd_game->scene_mgr_ptr));
  if (!sm || (sm & 7u) || !sys_mapped(sm + SCENE_CURRENT_OFF, sizeof(uintptr_t), SYS_PERM_R))
    return 0;
  return sys_ptr(sm + SCENE_CURRENT_OFF);
}

/* SeqOneShotSetMQMode::work reads *(u8 *)[node+0x28] and marks [node+0x18] bit 31 done. */
static void call_set_mq_mode(bool on)
{
  uint8_t value = on ? 1u : 0u;
  uint64_t node[8] = { 0 };
  node[5] = (uint64_t)(uintptr_t)&value; /* +0x28: Bool input */
  MAIN_FN(mq_set_mode_t, z64hd_game->mq_set_mode)(node);
}

static void aocmq_apply(void)
{
  uintptr_t mgr = aoc_mgr();
  if (!mgr) {
    if (tracked_mgr) {
      tracked_mgr = 0;
      orig_saved = false;
      aoc_applied = false;
      mq_applied = false;
      last_scene = 0;
    }
    return;
  }
  if (mgr != tracked_mgr) {
    tracked_mgr = mgr;
    orig_saved = false;
    aoc_applied = false;
    mq_applied = false;
    last_scene = 0;
  }
  volatile uint8_t *aoc_flag = (volatile uint8_t *)(mgr + AOC_HAS_MQ);
  uintptr_t cap = 0, disp_sub = 0, rev = 0;
  bool ready = mq_targets(&cap, &disp_sub, &rev);
  uintptr_t scene = current_scene();

  if (aocmq_enabled) {
    if (!orig_saved) {
      orig_value = *aoc_flag;
      orig_saved = true;
    }
    if (*aoc_flag != 1)
      *aoc_flag = 1;
    aoc_applied = true;
    if (gd_ready()) {
      bool gd_mq = false;
      if (gd_get_bool(HASH_LAST_SELECTED_MQ, &gd_mq) && !gd_mq)
        gd_set_bool(HASH_LAST_SELECTED_MQ, true);
    }
    if (ready) {
      bool cap_on = *(const volatile uint8_t *)(cap + CAPTION_MQ_MODE) != 0;
      bool disp_on = (*(const volatile uint64_t *)(disp_sub + DISP_MQ_FLAGS) & DISP_MQ_BIT) != 0;
      bool rev_on = *(const volatile uint8_t *)(rev + REV_MQ_STATE) != 0;
      if (!mq_applied || !cap_on || !disp_on || !rev_on || (scene && scene != last_scene)) {
        call_set_mq_mode(true);
        mq_applied = true;
        last_scene = scene;
        log_printf("aocmq: enabled Master Quest mode");
      }
    }
  } else {
    if (mq_applied) {
      if (gd_ready()) {
        bool gd_mq = false;
        if (gd_get_bool(HASH_LAST_SELECTED_MQ, &gd_mq) && gd_mq)
          gd_set_bool(HASH_LAST_SELECTED_MQ, false);
      }
      if (ready) {
        call_set_mq_mode(false);
        mq_applied = false;
        last_scene = 0;
        log_printf("aocmq: disabled Master Quest mode");
      }
    }
    if (aoc_applied && orig_saved && !mq_applied) {
      *aoc_flag = orig_value;
      aoc_applied = false;
    }
  }
}

void aocmq_set(bool on)
{
  aocmq_enabled = on && aocmq_available();
  aocmq_apply();
}

void aocmq_frame(void)
{
  if (aocmq_enabled || aoc_applied || mq_applied)
    aocmq_apply();
}
