#include "sd_ipc.h"
#include "sys.h"

#ifndef SD_IPC_TEST
static void *ipc_tls(void)
{
  void *tls;
  __asm__ volatile("mrs %0, tpidrro_el0" : "=r"(tls));
  return tls;
}
static uint32_t ipc_send(uint32_t handle)
{
  register uint64_t x0 __asm__("x0") = handle;
  __asm__ volatile("svc 0x21" : "+r"(x0) : : "memory", "x1", "x2", "x3", "x4", "x5", "x6", "x7",
                   "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x18");
  return (uint32_t)x0;
}
void sd_ipc_close(uint32_t handle)
{
  if (!handle) return;
  register uint64_t x0 __asm__("x0") = handle;
  __asm__ volatile("svc 0x16" : "+r"(x0) : : "memory", "x1", "x2", "x3", "x4", "x5", "x6", "x7",
                   "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x18");
}
#else
void *ipc_tls(void);
uint32_t ipc_send(uint32_t handle);
#endif

static uint32_t parse_reply(uint32_t *w, const sd_ipc_request_t *r)
{
  unsigned at = 2, copies = 0, moves = 0;
  uint32_t handles[30] = {0};
  if (w[1] >> 31) {
    uint32_t special = w[at++];
    if (special & 1) at += 2;
    copies = special >> 1 & 15;
    moves = special >> 5 & 15;
    if (at + copies + moves > 64) return SD_IPC_BAD;
    for (unsigned i = 0; i < copies + moves; i++) handles[i] = w[at++];
  }
  unsigned descriptors = ((w[0] >> 16) & 15) * 2 +
                         (((w[0] >> 20) & 15) + ((w[0] >> 24) & 15) + (w[0] >> 28)) * 3;
  at += descriptors;
  unsigned end = at + (w[1] & 1023), raw = (at + 3) & ~3u;
  uint32_t result = SD_IPC_BAD;
  if (end <= 64 && raw + 4 <= end && w[raw] == 0x4f434653 && w[raw + 1] <= 1) {
    result = w[raw + 2];
    if (!result && (raw * 4 + 16 + r->output_size > end * 4 ||
        (r->out_handle ? (r->copy_out ? copies != 1 || moves : moves != 1 || copies) : copies || moves)))
      result = SD_IPC_BAD;
    if (!result) {
      if (r->output_size) memcpy(r->output, w + raw + 4, r->output_size);
      if (r->out_handle) {
        *r->out_handle = handles[0];
        handles[0] = 0;
        if (!*r->out_handle) result = SD_IPC_BAD;
      }
    }
  }
  for (unsigned i = 0; i < copies + moves; i++) sd_ipc_close(handles[i]);
  return result;
}

uint32_t sd_ipc_call(uint32_t session, const sd_ipc_request_t *r)
{
  if (r->out_handle) *r->out_handle = 0;
  if (!session || r->input_size > 64 || r->output_size > 64 ||
      (r->input_size && !r->input) || (r->output_size && !r->output) ||
      r->buffer_size > UINT32_MAX || (r->buffer_size && !r->buffer)) return SD_IPC_BAD;
  _Alignas(16) uint32_t saved[64];
  uint32_t *w = ipc_tls();
  memcpy(saved, w, sizeof(saved));
  memset(w, 0, sizeof(saved));
  w[0] = 4 | (r->path ? 1u << 16 : 0) |
         (r->buffer_size ? 1u << (r->receive ? 24 : 20) : 0);
  w[1] = (uint32_t)((32 + r->input_size + 3) / 4);
  unsigned at = 2;
  if (r->pid || r->copy_handle) {
    w[1] |= 1u << 31;
    w[at++] = (r->pid ? 1 : 0) | (r->copy_handle ? 2 : 0);
    if (r->pid) at += 2;
    if (r->copy_handle) w[at++] = r->copy_handle;
  }
  if (r->path) {
    uintptr_t p = (uintptr_t)r->path;
    w[at++] = 0x301u << 16 | (uint32_t)(p >> 36 & 63) << 6 | (uint32_t)(p >> 32 & 15) << 12;
    w[at++] = (uint32_t)p;
  }
  if (r->buffer_size) {
    uintptr_t p = (uintptr_t)r->buffer;
    w[at++] = (uint32_t)r->buffer_size;
    w[at++] = (uint32_t)p;
    w[at++] = (r->nonsecure ? 1u : 0) | (uint32_t)(p >> 36 & 0x3fffff) << 2 |
              (uint32_t)(p >> 32 & 15) << 28;
  }
  at = (at + 3) & ~3u;
  w[at] = 0x49434653;
  w[at + 2] = r->command;
  if (r->input_size) memcpy(w + at + 4, r->input, r->input_size);
  uint32_t rc = ipc_send(session);
  if (!rc) rc = parse_reply(w, r);
  memcpy(w, saved, sizeof(saved)); /* don't retain request bytes in the game's TLS */
  return rc;
}
