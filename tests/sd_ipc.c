/* Protocol checked with libounce's independent CMIF/HIPC definitions. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <switch/sf/cmif.h>
#define SD_IPC_TEST
#include "../src/ootgz/sd_ipc.c"
static _Alignas(16) uint32_t tls[64];
static const sd_ipc_request_t *expected;
static unsigned mode, closed;
void *ipc_tls(void) { return tls; }
void sd_ipc_close(uint32_t handle) { if(handle) closed++; }
uint32_t ipc_send(uint32_t handle)
{
  assert(handle==77);
  HipcParsedRequest p=hipcParseRequest(tls);
  assert(p.meta.type==CmifCommandType_Request && p.meta.send_pid==expected->pid);
  assert(p.meta.num_copy_handles==!!expected->copy_handle);
  if(expected->copy_handle) assert(p.data.copy_handles[0]==expected->copy_handle);
  CmifInHeader *h=cmifGetAlignedDataStart(p.data.data_words,tls);
  assert(h->magic==CMIF_IN_HEADER_MAGIC && h->command_id==expected->command);
  if(expected->input_size) assert(!memcmp(h+1,expected->input,expected->input_size));
  if(expected->path) {
    assert(p.meta.num_send_statics==1);
    assert(hipcGetStaticSize(p.data.send_statics)==0x301);
    assert(hipcGetStaticAddress(p.data.send_statics)==expected->path);
  }
  if(expected->buffer_size) {
    const HipcBufferDescriptor *d=expected->receive?p.data.recv_buffers:p.data.send_buffers;
    assert(hipcGetBufferSize(d)==expected->buffer_size && hipcGetBufferAddress(d)==expected->buffer);
    assert(d->mode==(expected->nonsecure?HipcBufferMode_NonSecure:HipcBufferMode_Normal));
  }
  if(mode==4) return 98;
  memset(tls,0,sizeof(tls));
  HipcRequest reply=hipcMakeRequestInline(tls,.num_data_words=12,
    .num_copy_handles=expected->out_handle && expected->copy_out ? 1 : 0,
    .num_move_handles=expected->out_handle && !expected->copy_out ? 1 : 0);
  if(reply.copy_handles) reply.copy_handles[0]=88;
  if(reply.move_handles) reply.move_handles[0]=88;
  CmifOutHeader *out=cmifGetAlignedDataStart(reply.data_words,tls);
  *out=(CmifOutHeader){.magic=mode==1?0:CMIF_OUT_HEADER_MAGIC,.result=mode==2?99:0};
  if(mode==3) tls[1]=(tls[1]&~1023u)|1;
  if(expected->output_size) memset(out+1,0x5a,expected->output_size);
  return 0;
}
static uint32_t run(sd_ipc_request_t *r)
{
  memset(tls,0x39,sizeof(tls)); uint32_t before[64]; memcpy(before,tls,sizeof(tls));
  expected=r; uint32_t rc=sd_ipc_call(77,r);
  assert(!memcmp(before,tls,sizeof(tls))); return rc;
}
int main(void)
{
  uint64_t pid=0; uint32_t handle=0;
  sd_ipc_request_t r={.command=4,.input=&pid,.input_size=8,.pid=true,.copy_handle=0xffff8001};
  assert(!run(&r));
  r=(sd_ipc_request_t){.command=65004,.input=&pid,.input_size=8,.pid=true,.out_handle=&handle,.copy_out=true};
  assert(!run(&r) && handle==88);
  for(mode=1;mode<=4;mode++) { unsigned before=closed; assert(run(&r) && !handle); assert(closed==before+(mode!=4)); }
  mode=0;
  /* The IPC mock compares descriptor addresses without dereferencing them. A host stack
   * address can exceed Horizon's 42-bit send-static address field. */
  const char *path = (const char *)(uintptr_t)0x1ab12345678ull;
  char buffer[40];
  r=(sd_ipc_request_t){.command=8,.path=path,.input=&pid,.input_size=4,.out_handle=&handle};
  assert(!run(&r) && handle==88);
  r=(sd_ipc_request_t){.command=0,.input=&pid,.input_size=8,.buffer=buffer,.buffer_size=sizeof(buffer),
      .receive=true,.nonsecure=true,.output=&pid,.output_size=8};
  assert(!run(&r) && pid==0x5a5a5a5a5a5a5a5aull);
  r.receive=false; r.output_size=0; assert(!run(&r));
  puts("PASS: CMIF/HIPC requests match libounce, copied/moved handles, pointer/map buffers, malformed/error replies and TLS restoration");
}
