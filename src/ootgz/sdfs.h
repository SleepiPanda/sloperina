/* File access through the SDK, with a private SD fallback using kaiHEN's homebrew API. */
#ifndef SDFS_H
#define SDFS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint32_t nn_result_t;
typedef struct { void *handle; } fs_file_t;
typedef struct { int32_t flags; } fs_write_option_t;
enum { FS_READ = 1, FS_WRITE = 2, FS_ALLOW_APPEND = 4, FS_WRITE_FLUSH = 1 };

bool sdfs_mount(void);
nn_result_t fs_create_dir(const char *path);
nn_result_t fs_create_file(const char *path, int64_t size);
nn_result_t fs_delete_file(const char *path);
nn_result_t fs_open(fs_file_t *out, const char *path, int mode);
nn_result_t fs_size(int64_t *out, fs_file_t f);
nn_result_t fs_read(size_t *read, fs_file_t f, int64_t offset, void *buf, size_t size);
nn_result_t fs_write(fs_file_t f, int64_t offset, const void *buf, size_t size, const fs_write_option_t *opt);
void fs_close(fs_file_t f);

#define SD_MOUNT "ootgz"
#define SD_DIR SD_MOUNT ":/sloperinaGZ"
#define SD_OLD_DIR SD_MOUNT ":/ootgz" /* before the rename: read if the new folder has nothing yet */

/* Directory ABI shared with nn::fs and the FS service. */
typedef struct { void *handle; } fs_dir_t;
typedef struct {
  char name[769]; uint8_t pad0[3]; int8_t type; uint8_t pad1[3]; int64_t size;
} fs_dir_entry_t;
enum { FS_ENTRY_DIRECTORY = 0, FS_ENTRY_FILE = 1, FS_OPEN_DIR_ALL = 3 };
uintptr_t sdfs_sdk_module(void);
bool sdfs_directory_init(void);
bool sdfs_can_delete_tree(void);
nn_result_t fs_open_dir(fs_dir_t *out, const char *path, int mode);
nn_result_t fs_read_dir(int64_t *count, fs_dir_entry_t *entries, fs_dir_t dir, int64_t max);
void fs_close_dir(fs_dir_t dir);
nn_result_t fs_delete_tree(const char *path);
#endif
