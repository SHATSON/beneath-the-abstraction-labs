/* vfs.c - path lookup over a tree of vnodes, tmpfs (files in kernel memory), a console
 * device, and the file system calls. */
#include "kernel.h"
#include "process.h"
#include "spinlock.h"
#include "vfs.h"

#define ENOENT 2
#define EBADF  9
#define EEXIST 17
#define ENOTDIR 20
#define EISDIR 21
#define EINVAL 22
#define EMFILE 24
#define ENOTEMPTY 39
#define EFAULT 14
#define EBUSY 16

static struct vnode *root;
static spinlock_t vfs_lock;

/* ---- tmpfs: contents in a kmalloc'd buffer that doubles as it grows ---- */
static int64_t tmpfs_read(struct vnode *v, uint64_t off, void *buf, uint64_t len)
{
    if (off >= v->size) return 0;
    if (len > v->size - off) len = v->size - off;
    memcpy(buf, (uint8_t *)v->data + off, len);
    return len;
}
static int64_t tmpfs_write(struct vnode *v, uint64_t off, const void *buf, uint64_t len)
{
    if (off + len > v->cap) {
        uint64_t cap = v->cap ? v->cap : 256;
        while (cap < off + len) cap *= 2;
        void *n = kmalloc(cap);
        if (!n) return -12;
        memcpy(n, v->data, v->size);
        kfree(v->data);
        v->data = n; v->cap = cap;
    }
    if (off > v->size) memset((uint8_t *)v->data + v->size, 0, off - v->size);   /* a hole reads as zeros */
    memcpy((uint8_t *)v->data + off, buf, len);
    if (off + len > v->size) v->size = off + len;
    return len;
}
static int64_t tmpfs_truncate(struct vnode *v) { v->size = 0; return 0; }
static const struct vnode_ops tmpfs_ops = { tmpfs_read, tmpfs_write, tmpfs_truncate };

/* ---- the console: same interface, completely different implementation ---- */
int64_t console_read_line(char *buf, uint64_t len);
static int64_t console_read(struct vnode *v, uint64_t off, void *buf, uint64_t len)
{ (void)v; (void)off; return console_read_line(buf, len); }
static int64_t console_write(struct vnode *v, uint64_t off, const void *buf, uint64_t len)
{ (void)v; (void)off; for (uint64_t i = 0; i < len; i++) kprintf("%c", ((const char *)buf)[i]); return len; }
static const struct vnode_ops console_ops = { console_read, console_write, NULL };

/* ---- the tree ---- */
static struct vnode *new_vnode(struct vnode *dir, const char *name, enum vtype type)
{
    struct vnode *v = kmalloc(sizeof *v);
    memset(v, 0, sizeof *v);
    strncpy0(v->name, name, sizeof v->name);
    v->type = type;
    v->ops = &tmpfs_ops;
    v->parent = dir;
    if (dir) { v->sibling = dir->children; dir->children = v; }
    return v;
}

/* Walk an absolute path one component at a time. With want_parent, stop one level early
 * and return the last component's name in *last. */
static struct vnode *walk(const char *path, bool want_parent, char *last)
{
    if (path[0] != '/') return NULL;
    struct vnode *v = root;
    while (*path) {
        while (*path == '/') path++;
        if (!*path) break;
        char comp[32];
        int n = 0;
        while (*path && *path != '/' && n < 31) comp[n++] = *path++;
        comp[n] = 0;
        while (*path && *path != '/') path++;                      /* over-long name: truncated */
        bool final = true;
        for (const char *q = path; *q; q++) if (*q != '/') { final = false; break; }
        if (want_parent && final) { strncpy0(last, comp, 32); return v; }
        if (v->type != V_DIR) return NULL;
        if (!strcmp(comp, "..")) { if (v->parent) v = v->parent; continue; }
        if (!strcmp(comp, ".")) continue;
        struct vnode *c = v->children;
        while (c && strcmp(c->name, comp)) c = c->sibling;
        if (!c) return NULL;
        v = c;
    }
    return want_parent ? NULL : v;
}

struct vnode *vfs_lookup(const char *path) { return walk(path, false, NULL); }

struct vnode *vfs_create(const char *path, enum vtype type)
{
    char name[32];
    struct vnode *dir = walk(path, true, name);
    if (!dir || dir->type != V_DIR) return NULL;
    for (struct vnode *c = dir->children; c; c = c->sibling) if (!strcmp(c->name, name)) return c;
    return new_vnode(dir, name, type);
}

const void *vfs_contents(struct vnode *v) { return v->data; }

/* exec reads programs from the VFS from now on (Lab 9 read them from the tar file). */
const void *exec_lookup(const char *path, uint64_t *size)
{
    struct vnode *v = vfs_lookup(path);
    if (!v || v->type != V_FILE) return NULL;
    *size = v->size;
    return v->data;
}

/* Copy every file of the ramdisk into tmpfs. */
static void add_from_initrd(const char *name, const void *data, uint64_t size, bool dir)
{
    char path[128] = "/";
    strncpy0(path + 1, name, sizeof path - 1);
    size_t n = strlen(path);
    if (n > 1 && path[n - 1] == '/') path[n - 1] = 0;
    struct vnode *v = vfs_create(path, dir ? V_DIR : V_FILE);
    if (v && !dir) tmpfs_write(v, 0, data, size);
}

void vfs_init(void)
{
    root = new_vnode(NULL, "/", V_DIR);
    initrd_foreach(add_from_initrd);
    vfs_create("/tmp", V_DIR);
    vfs_create("/dev", V_DIR);
    struct vnode *con = vfs_create("/dev/console", V_DEV);
    con->ops = &console_ops;
    int nfiles = 0;
    uint64_t bytes = 0;
    for (struct vnode *d = root->children; d; d = d->sibling)
        for (struct vnode *c = d->children; c; c = c->sibling) if (c->type == V_FILE) { nfiles++; bytes += c->size; }
    kprintf("vfs: tmpfs root with %d files (%lu bytes) from the initrd, /tmp, /dev/console\n", nfiles, bytes);
}

/* ---- open files and descriptors ---- */
static struct file *file_open(struct vnode *v, int flags)
{
    struct file *f = kmalloc(sizeof *f);
    *f = (struct file){ v, 0, flags, 1 };
    v->refs++;
    return f;
}
static void file_put(struct file *f) { if (--f->refs == 0) { f->vn->refs--; kfree(f); } }

void process_inherit_fds(struct process *c, struct process *parent)
{
    if (!parent) {                                     /* the first process: 0, 1, 2 = console */
        struct file *f = file_open(vfs_lookup("/dev/console"), O_RDWR);
        f->refs = 3;
        c->fds[0] = c->fds[1] = c->fds[2] = f;
        return;
    }
    for (int i = 0; i < MAX_FDS; i++)                  /* children share the parent's open files */
        if ((c->fds[i] = parent->fds[i])) c->fds[i]->refs++;
}

void file_close_all(struct process *p)
{
    for (int i = 0; i < MAX_FDS; i++) if (p->fds[i]) { file_put(p->fds[i]); p->fds[i] = NULL; }
}

static int fetch_path(const char *u, char *k)
{
    for (int i = 0; i < 128; i++) {
        if (!user_range_ok(u + i, 1, false)) return -EFAULT;
        if (!(k[i] = u[i])) return 0;
    }
    return -EINVAL;
}

enum { SYS_EXIT, SYS_WRITE, SYS_READ, SYS_GETPID, SYS_SLEEP, SYS_SPAWN, SYS_WAIT,
       SYS_OPEN, SYS_CLOSE, SYS_SBRK, SYS_READDIR, SYS_PS, SYS_UNLINK, SYS_DUP, SYS_DUP2 };

int64_t sys_file(int n, uint64_t a, uint64_t b, uint64_t c)
{
    struct process *p = current()->proc;
    char path[128];
    int64_t ret;
    spin_lock(&vfs_lock);
    switch (n) {
    case SYS_OPEN: {
        if ((ret = fetch_path((const char *)a, path)) < 0) break;
        int flags = (int)b;
        struct vnode *v = vfs_lookup(path);
        if (!v && (flags & O_CREAT)) v = vfs_create(path, V_FILE);
        if (!v) { ret = -ENOENT; break; }
        if (v->type == V_DIR && (flags & O_ACCMODE) != O_RDONLY) { ret = -EISDIR; break; }
        int fd = 0;
        while (fd < MAX_FDS && p->fds[fd]) fd++;
        if (fd == MAX_FDS) { ret = -EMFILE; break; }
        if ((flags & O_TRUNC) && v->ops->truncate) v->ops->truncate(v);
        p->fds[fd] = file_open(v, flags);
        ret = fd;
        break;
    }
    case SYS_CLOSE:
        if (a >= MAX_FDS || !p->fds[a]) { ret = -EBADF; break; }
        file_put(p->fds[a]); p->fds[a] = NULL; ret = 0;
        break;
    case SYS_READ: case SYS_WRITE: {
        struct file *f = a < MAX_FDS ? p->fds[a] : NULL;
        if (!f) { ret = -EBADF; break; }
        int acc = f->flags & O_ACCMODE;
        if ((n == SYS_READ && acc == O_WRONLY) || (n == SYS_WRITE && acc == O_RDONLY)) { ret = -EBADF; break; }
        if (f->vn->type == V_DIR) { ret = -EISDIR; break; }
        if (n == SYS_WRITE && (f->flags & O_APPEND)) f->off = f->vn->size;
        if (f->vn->type == V_DEV) spin_unlock(&vfs_lock);  /* console reads block: don't hold the lock */
        ret = n == SYS_READ ? f->vn->ops->read(f->vn, f->off, (void *)b, c)
                            : f->vn->ops->write(f->vn, f->off, (const void *)b, c);
        if (f->vn->type == V_DEV) return ret;
        if (ret > 0) f->off += ret;
        break;
    }
    case SYS_READDIR: {                    /* readdir(dir, index, name[32]) -> size, or -ENOENT past the end */
        if ((ret = fetch_path((const char *)a, path)) < 0) break;
        struct vnode *d = vfs_lookup(path);
        if (!d) { ret = -ENOENT; break; }
        if (d->type != V_DIR) { ret = -ENOTDIR; break; }
        if (!user_range_ok((void *)c, 32, true)) { ret = -EFAULT; break; }
        struct vnode *e = d->children;
        for (uint64_t i = 0; e && i < b; i++) e = e->sibling;
        if (!e) { ret = -ENOENT; break; }
        strncpy0((char *)c, e->name, 31);
        if (e->type == V_DIR) { uint64_t l = strlen((char *)c); ((char *)c)[l] = '/'; ((char *)c)[l + 1] = 0; }
        ret = e->size;
        break;
    }
    case SYS_UNLINK: {
        if ((ret = fetch_path((const char *)a, path)) < 0) break;
        struct vnode *v = vfs_lookup(path);
        if (!v || v == root) { ret = -ENOENT; break; }
        if (v->type == V_DIR && v->children) { ret = -ENOTEMPTY; break; }
        if (v->refs) { ret = -EBUSY; break; }     /* simplification: Unix would defer the free */
        struct vnode **q = &v->parent->children;
        while (*q != v) q = &(*q)->sibling;
        *q = v->sibling;
        kfree(v->data); kfree(v);
        ret = 0;
        break;
    }
    case SYS_DUP: case SYS_DUP2: {           /* dup(old) / dup2(old, new): share an open file */
        if (a >= MAX_FDS || !p->fds[a]) { ret = -EBADF; break; }
        int nfd = (int)b;
        if (n == SYS_DUP) { nfd = 0; while (nfd < MAX_FDS && p->fds[nfd]) nfd++; }
        if (nfd < 0 || nfd >= MAX_FDS) { ret = n == SYS_DUP ? -EMFILE : -EBADF; break; }
        if ((uint64_t)nfd == a) { ret = nfd; break; }
        if (p->fds[nfd]) file_put(p->fds[nfd]);
        p->fds[nfd] = p->fds[a];
        p->fds[nfd]->refs++;
        ret = nfd;
        break;
    }
    default: ret = -38;
    }
    spin_unlock(&vfs_lock);
    return ret;
}
