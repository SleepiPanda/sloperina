/* Minimal non-domain CMIF client for kaiHEN's existing homebrew/SD interfaces.
 * Wire layouts follow libnx sf/hipc.h and services/fs.c (switchbrew/libnx).
 * No service registration, policy changes or access to raw storage. */
#ifndef SD_IPC_H
#define SD_IPC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define SD_IPC_BAD 0xF601u
typedef struct {
  uint32_t command;
  const void *input;
  size_t input_size;
  void *output;
  size_t output_size;
  const char *path; /* zero-filled 0x301-byte filesystem path */
  void *buffer;
  size_t buffer_size;
  bool receive, nonsecure, pid;
  uint32_t copy_handle;
  uint32_t *out_handle;
  bool copy_out; /* HEN returns copied handles; filesystem objects are moved */
} sd_ipc_request_t;
uint32_t sd_ipc_call(uint32_t session, const sd_ipc_request_t *request);
void sd_ipc_close(uint32_t handle);
#endif
