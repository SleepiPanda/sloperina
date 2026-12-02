/* Force SeqQueryHasAoCMQ to return true (1.1.1, read from main.elf).
 *
 * SeqQueryHasAoCMQ::calc (main+0x32FA710) checks a retail-version guard and then reads byte +0xD8 of the
 * 0x100-byte singleton at [main+0x4E77E48] (vtable main+0x4BD86D0, constructed at main+0xECFDB0). That byte
 * starts at 0 and is only set to 1 at main+0x3372BAC when nn::aoc::ListAddOnContent reports index 1.
 *
 * While enabled, we save the original byte once per manager instance and hold +0xD8 at 1. Turning it off
 * restores the saved byte. Absent on 1.0.0 (SeqQueryHasAoCMQ does not exist in 1.0.0's Sequence node table). */
#include "aocmq.h"

#include "sys.h"
#include "z64hd.h"

#define AOC_MGR_SIZE 0x100u
#define AOC_HAS_MQ   0xD8u

bool aocmq_enabled;

static uintptr_t tracked_mgr;
static bool orig_saved;
static uint8_t orig_value;
static bool applied;

bool aocmq_available(void)
{
  return z64hd_game && z64hd_game->aoc_mgr_ptr && z64hd_game->vt_aoc_mgr;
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

static void aocmq_apply(void)
{
  uintptr_t mgr = aoc_mgr();
  if (!mgr) {
    if (tracked_mgr) {
      tracked_mgr = 0;
      orig_saved = false;
      applied = false;
    }
    return;
  }
  if (mgr != tracked_mgr) {
    tracked_mgr = mgr;
    orig_saved = false;
    applied = false;
  }
  volatile uint8_t *flag = (volatile uint8_t *)(mgr + AOC_HAS_MQ);
  if (aocmq_enabled) {
    if (!orig_saved) {
      orig_value = *flag;
      orig_saved = true;
    }
    if (*flag != 1) {
      *flag = 1;
      log_printf("aocmq: set HasAoCMQ to true (was %u)", (unsigned)orig_value);
    }
    applied = true;
  } else if (applied && orig_saved) {
    *flag = orig_value;
    applied = false;
    log_printf("aocmq: restored HasAoCMQ to %u", (unsigned)orig_value);
  }
}

void aocmq_set(bool on)
{
  aocmq_enabled = on && aocmq_available();
  aocmq_apply();
}

void aocmq_frame(void)
{
  if (aocmq_enabled || applied)
    aocmq_apply();
}
