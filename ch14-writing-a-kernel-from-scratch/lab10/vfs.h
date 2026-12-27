/* vfs.h - a small virtual file system: vnodes with operations, open files, descriptors */
#pragma once
#include <stdint.h>
#include <stdbool.h>

enum vtype { V_FILE, V_DIR, V_DEV };
struct vnode;
struct vnode_ops {                         /* what a file system implements */
    int64_t (*read)(struct vnode *v, uint64_t off, void *buf, uint64_t len);
    int64_t (*write)(struct vnode *v, uint64_t off, const void *buf, uint64_t len);
    int64_t (*truncate)(struct vnode *v);
};
struct vnode {
    char name[32];
    enum vtype type;
    uint64_t size;
    const struct vnode_ops *ops;
    struct vnode *parent, *children, *sibling;     /* the directory tree */
    void *data;                                    /* file system private: tmpfs keeps contents here */
    uint64_t cap;
    int refs;                                      /* open files pointing at this vnode */
};
struct file {
    struct vnode *vn;
    uint64_t off;
    int flags;
    int refs;                                      /* descriptors sharing this open file */
};

#define O_ACCMODE 3
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_CREAT  0x40
#define O_TRUNC  0x200
#define O_APPEND 0x400

struct vnode *vfs_lookup(const char *path);
struct vnode *vfs_create(const char *path, enum vtype type);
const void *vfs_contents(struct vnode *v);         /* tmpfs: contiguous data, for exec */
