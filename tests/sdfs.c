/* Real SD adapter against mocked SDK and filesystem service, no disk writes. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/ootgz/sdfs.c"
static unsigned calls, closes, native_calls, normal_mounts, debug_mounts, service_lookups;
static uint32_t fail_command = UINT32_MAX, native_mount = 7, debug_mount = 7;
static bool exists, have_sdk = true, have_service = true;
static unsigned char contents[256];
static size_t file_size;
static char last_path[0x301];
void sys_sleep_ns(int64_t ns) { assert(0 && "unexpected recursive lock"); }
void log_printf(const char *fmt, ...) { (void)fmt; }
uintptr_t got_module_of(uintptr_t address) { assert(address == (uintptr_t)&sdk_fs_open); return have_sdk; }
static uint32_t get_service(uint32_t *out, const char *name, size_t length)
{ assert(!strcmp(name,"ldr:ro") && length==6); *out=10; return 0; }
static nn_result_t native_open_dir(fs_dir_t *d, const char *path, int mode)
{ native_calls++; d->handle = (void *)3; return 0; }
static nn_result_t native_read_dir(int64_t *count, fs_dir_entry_t *e, fs_dir_t d, int64_t max)
{ assert(d.handle == (void *)3); native_calls++; *count = 1; e->type = FS_ENTRY_DIRECTORY; return 0; }
static void native_close_dir(fs_dir_t d) { assert(d.handle == (void *)3); native_calls++; }
static nn_result_t native_delete_tree(const char *path) { native_calls++; return 123; }
void *got_export(uintptr_t module, const char *symbol)
{
  assert(module == 1);
  if (strstr(symbol,"GetServiceHandle")) { service_lookups++; return have_service ? (void *)get_service : 0; }
  if (strstr(symbol,"OpenDirectory")) return (void *)native_open_dir;
  if (strstr(symbol,"ReadDirectory")) return (void *)native_read_dir;
  if (strstr(symbol,"CloseDirectory")) return (void *)native_close_dir;
  if (strstr(symbol,"DeleteDirectoryRecursively")) return (void *)native_delete_tree;
  return 0;
}
void sd_ipc_close(uint32_t handle) { if(handle) closes++; }
uint32_t sd_ipc_call(uint32_t h, const sd_ipc_request_t *r)
{
  calls++;
  if (r->command==fail_command) return 99;
  if (h==10) {
    assert(r->pid && r->input_size==8);
    if(r->command==4) { assert(r->copy_handle==0xffff8001); return 0; }
    assert(r->command==65004 && r->copy_out); *r->out_handle=11; return 0;
  }
  if(h==11) { assert(r->command==16 && r->copy_out); *r->out_handle=12; return 0; }
  if(h==12) { assert(r->command==18 && !r->copy_out); *r->out_handle=13; return 0; }
  if(h==13) {
    assert(r->path && strlen(r->path)<sizeof(last_path));
    snprintf(last_path,sizeof(last_path),"%s",r->path);
    if(r->command==0) {
      if(exists) return 88;
      memcpy(&file_size,(const char *)r->input+8,8); assert(file_size<=sizeof(contents));
      exists=true; return 0;
    }
    if(r->command==1) { exists=false; return 0; }
    if(r->command==2 || r->command==4) return 0;
    assert(r->command==8 || r->command==9);
    *r->out_handle = r->command==8 ? 14 : 15; return 0;
  }
  if(h==14) {
    if(r->command==4) { *(int64_t *)r->output=file_size; return 0; }
    uint64_t offset; memcpy(&offset,(const char *)r->input+8,8);
    assert(r->buffer_size+offset<=sizeof(contents) && r->nonsecure);
    if(r->command==1) { assert(!r->receive); memcpy(contents+offset,r->buffer,r->buffer_size); }
    else {
      assert(r->command==0 && r->receive);
      memcpy(r->buffer,contents+offset,r->buffer_size);
      *(size_t *)r->output=r->buffer_size;
    }
    return 0;
  }
  assert(h==15 && r->receive && !r->nonsecure);
  assert(r->buffer_size==sizeof(fs_dir_entry_t));
  *(int64_t *)r->output=1;
  fs_dir_entry_t *entry=r->buffer; memset(entry,0,sizeof(*entry));
  strcpy(entry->name,"settings.ini"); entry->type=FS_ENTRY_FILE; entry->size=12;
  return 0;
}
nn_result_t sdk_fs_mount_sd(const char *s) { assert(!strcmp(s, SD_MOUNT)); normal_mounts++; return native_mount; }
nn_result_t sdk_fs_mount_sd_debug(const char *s) { assert(!strcmp(s, SD_MOUNT)); debug_mounts++; return debug_mount; }
nn_result_t sdk_fs_create_dir(const char *p) { native_calls++; return 123; }
nn_result_t sdk_fs_create_file(const char *p, int64_t n) { native_calls++; return 123; }
nn_result_t sdk_fs_delete_file(const char *p) { native_calls++; return 123; }
nn_result_t sdk_fs_open(fs_file_t *f, const char *p, int m) { native_calls++; return 123; }
nn_result_t sdk_fs_size(int64_t *n, fs_file_t f) { native_calls++; return 123; }
nn_result_t sdk_fs_read(size_t *n, fs_file_t f, int64_t o, void *b, size_t s) { native_calls++; return 123; }
nn_result_t sdk_fs_write(fs_file_t f,int64_t o,const void *b,size_t s,const fs_write_option_t *v) { native_calls++; return 123; }
void sdk_fs_close(fs_file_t f) { native_calls++; }
int main(void)
{
  assert(sizeof(fs_dir_entry_t)==0x310);
  native_mount=0;
  assert(sdfs_mount() && normal_mounts==1 && !debug_mounts && !service_lookups && !calls && !session());
  fs_dir_t d={0}; fs_dir_entry_t entry; int64_t count=0;
  assert(sdfs_directory_init() && sdfs_can_delete_tree());
  assert(!fs_open_dir(&d,SD_DIR,FS_OPEN_DIR_ALL));
  assert(!fs_read_dir(&count,&entry,d,1) && count==1 && entry.type==FS_ENTRY_DIRECTORY);
  fs_close_dir(d);
  assert(fs_delete_tree(SD_DIR "/save-archives/a")==123);
  size_t got=77;
  assert(fs_read(&got,(fs_file_t){(void *)3},0,0,0)==123 && got==77);
  fs_close((fs_file_t){(void *)3});
  assert(native_calls==6 && !calls); native_calls=0;

  native_mount=7; debug_mount=0;
  assert(sdfs_mount() && normal_mounts==2 && debug_mounts==1 && !service_lookups && !calls && !session());
  assert(fs_create_file(SD_DIR "/settings.ini",0)==123 && native_calls==1 && !calls);
  native_calls=0;
  debug_mount=7; have_sdk=false;
  assert(!sdfs_mount() && !service_lookups && !calls && !session());
  have_sdk=true; have_service=false;
  assert(!sdfs_mount() && service_lookups==1 && !calls && !session());
  have_service=true; fail_command=65004;
  assert(!sdfs_mount() && !session() && closes==1);
  fail_command=UINT32_MAX;
  assert(sdfs_mount() && session()==13 && closes==4);
  unsigned before=calls;
  assert(sdfs_mount() && calls==before);
  const char *bad[]={"ootgz:/other", "ootgz:/sloperinaGZ/../save", "ootgz:/sloperinaGZ/./x",
    "ootgz:/sloperinaGZ//x", "ootgz:/sloperinaGZ/x:y", "ootgz:/sloperinaGZ\\x", "ootgz:/sloperinaGZevil/x"};
  before=calls; for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++) assert(fs_delete_file(bad[i])==SD_IPC_BAD);
  assert(calls==before && native_calls==0);
  assert(fs_delete_file("save:/slot_00/test")==123 && native_calls==1);
  assert(fs_open(&(fs_file_t){0},"content:/asset",FS_READ)==123 && native_calls==2 && calls==before);
  assert(!fs_create_dir("ootgz:/ootgz/lang"));
  const char *path=SD_DIR "/settings.ini";
  const char payload[]="input_display=1";
  assert(!fs_create_file(path,sizeof(payload)) && exists);
  assert(fs_create_file(path,sizeof(payload))==88 && exists);
  fs_file_t writer={0};
  assert(!fs_open(&writer,path,FS_WRITE));
  assert(!fs_write(writer,0,payload,sizeof(payload),&(fs_write_option_t){FS_WRITE_FLUSH}));
  fs_close(writer);
  fs_file_t f={0}; assert(!fs_open(&f,SD_DIR "/settings.ini",FS_READ));
  int64_t size=0; assert(!fs_size(&size,f) && size==sizeof(payload));
  char back[sizeof(payload)];
  assert(!fs_read(&got,f,0,back,sizeof(back)) && got==sizeof(back) && !memcmp(back,payload,sizeof(back)));
  fs_file_t stale=f; fs_close(f); assert(fs_size(&size,stale)==SD_IPC_BAD);
  assert(!fs_open(&f,SD_DIR "/settings.ini",FS_READ)); assert(f.handle!=stale.handle);
  assert(fs_size(&size,stale)==SD_IPC_BAD); fs_close(f);
  assert(!fs_open_dir(&d,SD_DIR,FS_OPEN_DIR_ALL));
  assert(!fs_read_dir(&count,&entry,d,1) && count==1 && !strcmp(entry.name,"settings.ini"));
  assert(fs_size(&size,(fs_file_t){d.handle})==SD_IPC_BAD); fs_close_dir(d);
  fs_file_t all[64]; for(unsigned i=0;i<64;i++) assert(!fs_open(&all[i],SD_DIR "/x",FS_READ));
  before=closes; assert(fs_open(&f,SD_DIR "/x",FS_READ)==SD_IPC_BAD && closes==before+1);
  for(unsigned i=0;i<64;i++) fs_close(all[i]);
  fail_command=1;
  assert(fs_delete_file(path)==99 && exists);
  fail_command=UINT32_MAX;
  assert(!fs_delete_file(path) && !exists);
  assert(!fs_delete_tree(SD_DIR "/save-archives/a"));
  puts("PASS: native and debug mounts, missing services, SD routing and persistence, directory ABI, stale handles and exhaustion");
}
