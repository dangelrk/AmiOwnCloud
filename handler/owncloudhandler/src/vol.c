/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ronny Krueger
 */
#include "vol.h"
#include "util.h"
#include "backend.h"

#include <exec/memory.h>
#include <devices/timer.h>
#include <proto/timer.h>
#include <dos/dosextens.h>
#include <proto/exec.h>

CNode *g_root;

static ULONG g_seq = 0;
static LONG  g_now = 0; /* see vol_note_now() */
static LONG  g_lookup_err = 0; /* see vol_lookup_error() */
static int   g_offline = 0;    /* see vol_set_offline() */

/* The handler's own clock for the directory cache lifetime. It used to
 * be the worker's clock from the last reply only -- with no requests
 * going out, time stood still, a listed directory stayed "fresh"
 * forever and a file another client added never showed up. timer.device
 * is opened once in vol_init() (startup, see handler.c) and never closed;
 * GetSysTime() is a plain library call, no messages, safe from the
 * packet loop. */
struct Device *TimerBase;
static struct timerequest *g_treq;

static void clock_init(void)
{
    struct MsgPort *port = CreateMsgPort();
    if (!port) return;
    g_treq = (struct timerequest *)CreateIORequest(port, sizeof(struct timerequest));
    if (g_treq && OpenDevice((CONST_STRPTR)TIMERNAME, UNIT_VBLANK, (struct IORequest *)g_treq, 0) == 0)
        TimerBase = g_treq->tr_node.io_Device;
}

static LONG clock_now(void)
{
    TimeVal_Type tv;
    if (!TimerBase) return g_now > backend_now() ? g_now : backend_now();
    GetSysTime(&tv);
    return (LONG)tv.tv_secs;
}
static int   g_would_block = 0;

ULONG vol_next_seq(void)
{
    return ++g_seq;
}

int vol_init(const struct DateStamp *boot_date)
{
    clock_init();
    g_root = (CNode *)AllocVec(sizeof(CNode), MEMF_PUBLIC | MEMF_CLEAR);
    if (!g_root) return 0;

    g_root->type = CN_DIR;
    g_root->name[0] = '\0';
    if (boot_date) u_memcpy(&g_root->date, boot_date, sizeof(struct DateStamp));
    g_root->seq = vol_next_seq();
    return 1;
}

CNode *vol_new_node(CNode *parent, const char *name, CNodeType type, const struct DateStamp *date)
{
    CNode *n;
    CNode **pp;

    n = (CNode *)AllocVec(sizeof(CNode), MEMF_PUBLIC | MEMF_CLEAR);
    if (!n) return (CNode *)0;

    u_strncpy(n->name, name, sizeof(n->name));
    n->type = type;
    if (date) u_memcpy(&n->date, date, sizeof(struct DateStamp));
    n->seq = vol_next_seq();
    n->parent = parent;

    if (parent) {
        pp = &parent->children;
        while (*pp) pp = &(*pp)->next;
        *pp = n;
    }
    return n;
}

void vol_unlink(CNode *node)
{
    CNode **pp;

    if (!node->parent) return;
    pp = &node->parent->children;
    while (*pp && *pp != node) pp = &(*pp)->next;
    if (*pp == node) *pp = node->next;
    node->next = (CNode *)0;
    node->parent = (CNode *)0;
}

static CNode *g_unsent = (CNode *)0; /* nodes with unsent == 2 */

/* The upload that failed last, see vol_upload_error(). The pointer is
 * only compared, never followed. */
static CNode *g_failed_dir = (CNode *)0;
static char   g_failed_name[CNODE_MAXNAME + 1];
static LONG   g_failed_err = 0;
static LONG   g_failed_time = 0;

static int node_in_use(CNode *n)
{
    return n->lock_count != 0 || n->excl_lock || n->open_count != 0;
}

/* The same for n and everything below it: freeing a directory while a file
 * in it is still open would leave that file with a dangling parent. */
static int tree_in_use(CNode *top)
{
    CNode *n = top;

    for (;;) {
        if (node_in_use(n)) return 1;
        if (n->children) { n = n->children; continue; }
        while (n != top && !n->next) n = n->parent;
        if (n == top) return 0;
        n = n->next;
    }
}

void vol_free_node(CNode *node)
{
    CNode **pp = &g_unsent;

    while (*pp && *pp != node) pp = &(*pp)->next_unsent;
    if (*pp) *pp = node->next_unsent;
    FreeVec(node);
}

/* Seconds after a failed upload in which it still explains an error. */
#define FAILED_FRESH 30

LONG vol_now(void)
{
    return clock_now();
}

LONG vol_upload_error(CNode *dir, const char *leaf, LONG when)
{
    if (g_failed_err && dir == g_failed_dir && when - g_failed_time <= FAILED_FRESH
        && u_stricmp_latin1(leaf, g_failed_name) == 0)
        return g_failed_err;
    return 0;
}

void vol_upload_done(CNode *node)
{
    node->unsent = 0;
    if (node->parent == g_failed_dir && u_stricmp_latin1(node->name, g_failed_name) == 0)
        g_failed_err = 0;
}

int vol_detached(CNode *node)
{
    while (node->parent) node = node->parent;
    return node != g_root;
}

/* Removes n with everything below it. Nothing of it may be in use. */
static void free_tree(CNode *n)
{
    CNode *top = n, *up;

    vol_unlink(top);
    for (;;) {
        while (n->children) n = n->children;
        up = (n == top) ? (CNode *)0 : n->parent;
        if (up) up->children = n->next;
        vol_free_node(n);
        if (!up) return;
        n = up;
    }
}

void vol_upload_failed(CNode *node, LONG err)
{
    g_failed_dir = node->parent;
    u_strncpy(g_failed_name, node->name, sizeof(g_failed_name));
    g_failed_err = err;
    g_failed_time = clock_now();
    if (node->unsent != 1) return; /* on the server, or listed already */
    node->unsent = 2;
    node->next_unsent = g_unsent;
    g_unsent = node;
}

void vol_drop_unsent(void)
{
    CNode **pp = &g_unsent;
    CNode *n;

    while ((n = *pp) != (CNode *)0) {
        if (n->unsent == 2 && node_in_use(n)) { pp = &n->next_unsent; continue; }
        *pp = n->next_unsent;
        n->next_unsent = (CNode *)0;
        if (n->unsent != 2) continue; /* reached the server after all */
        vol_unlink(n);
        vol_free_node(n);
    }
}

/* Plain by-name search over dir's existing children, no refresh side
 * effect. Needed as its own function (not just vol_find_child()'s body)
 * because vol_refresh()'s own merge loop below must search without
 * triggering vol_ensure_fresh() again -- calling vol_find_child() from
 * there used to re-enter vol_refresh() on the same dir (dir->listed isn't
 * set to 1 until the merge loop finishes, so vol_ensure_fresh() saw it as
 * still stale on every single entry of the very first listing of any
 * directory) -- unbounded recursion, one more backend_send() round trip
 * and stack frame per entry, straight into a stack overflow. Reported as
 * a full system freeze on the very first `Dir OWNCLOUD:` after mount. */
static CNode *vol_find_child_raw(CNode *dir, const char *name)
{
    CNode *c;

    for (c = dir->children; c; c = c->next)
        if (u_stricmp_latin1(c->name, name) == 0) return c;
    return (CNode *)0;
}

CNode *vol_find_child(CNode *dir, const char *name)
{
    g_lookup_err = 0;
    if (!dir) return (CNode *)0;
    g_lookup_err = vol_ensure_fresh(dir);
    if (g_lookup_err) return (CNode *)0;
    return vol_find_child_raw(dir, name);
}

LONG vol_lookup_error(void)
{
    return g_lookup_err;
}

int vol_is_ancestor(CNode *maybe_ancestor, CNode *node)
{
    CNode *p;

    for (p = node; p; p = p->parent)
        if (p == maybe_ancestor) return 1;
    return 0;
}

/* Room for the next writes when memory is too short for doubling: this or
 * an eighth of the file, so that a big one isn't copied for every 64 KB. */
#define GROW_SPARE 65536L

int vol_grow_buf(UBYTE **data, LONG *alloc, LONG cur_size, LONG need_size)
{
    LONG newalloc;
    UBYTE *newdata;

    if (need_size <= *alloc) return 1;

    newalloc = *alloc ? *alloc : 16384L;
    /* not past 1 GB: the shift would overflow and never end */
    while (newalloc < need_size && newalloc < 0x40000000L) newalloc <<= 1;
    if (newalloc < need_size) newalloc = need_size;

    newdata = (UBYTE *)AllocVec((ULONG)newalloc, MEMF_PUBLIC);
    if (!newdata && newalloc - need_size > need_size / 8 && need_size / 8 > GROW_SPARE) {
        newalloc = need_size + need_size / 8;
        newdata = (UBYTE *)AllocVec((ULONG)newalloc, MEMF_PUBLIC);
    }
    if (!newdata && newalloc - need_size > GROW_SPARE) {
        newalloc = need_size + GROW_SPARE;
        newdata = (UBYTE *)AllocVec((ULONG)newalloc, MEMF_PUBLIC);
    }
    if (!newdata) return 0;

    if (*data) {
        if (cur_size > 0) u_memcpy(newdata, *data, (ULONG)cur_size);
        FreeVec(*data);
    }
    *data  = newdata;
    *alloc = newalloc;
    return 1;
}

/* ---- path <-> tree ------------------------------------------------- */

void vol_build_path(CNode *node, char *out, ULONG outsz)
{
    CNode *stack[64];
    int n = 0;
    CNode *p = node;
    ULONG pos = 0;

    while (p && p->parent && n < 64) { stack[n++] = p; p = p->parent; }

    if (!outsz) return;
    if (n == 0) { u_strncpy(out, "/", outsz); return; }

    out[0] = '\0';
    while (n > 0) {
        ULONG len;
        n--;
        if (pos + 1 < outsz) { out[pos++] = '/'; out[pos] = '\0'; }
        len = u_strlen(stack[n]->name);
        if (pos + len < outsz) {
            u_memcpy(out + pos, stack[n]->name, len);
            pos += len;
            out[pos] = '\0';
        }
    }
}

void vol_child_path(CNode *dir, const char *leaf, char *out, ULONG outsz)
{
    ULONG len;

    vol_build_path(dir, out, outsz);
    len = u_strlen(out);
    if (len > 0 && out[len - 1] != '/' && len + 1 < outsz) {
        out[len] = '/';
        out[len + 1] = '\0';
        len++;
    }
    u_strncpy(out + len, leaf, outsz > len ? outsz - len : 0);
}

/* ---- directory listing cache (Stage 2) -------------------------------- */

void vol_note_now(LONG server_now)
{
    if (server_now > g_now) g_now = server_now;
}

void vol_invalidate(CNode *dir)
{
    if (dir) dir->listed = 0;
}

LONG vol_refresh(CNode *dir)
{
    char path[512];
    LONG err;
    WorkerMsg *reply;
    int i;
    CNode *c, *next;

    if (dir->type != CN_DIR) return 0;

    vol_build_path(dir, path, sizeof(path));
    err = backend_send(WREQ_LIST, path, (const char *)0, (UBYTE *)0, 0, (const struct DateStamp *)0, 0, (const char *)0, &reply);
    if (err) return err; /* leave the existing cache as-is; next access retries */

    vol_note_now(reply->server_now);

    for (c = dir->children; c; c = c->next) c->seen = 0;

    for (i = 0; i < reply->n_entries; i++) {
        WEntry *e = &reply->entries[i];
        CNodeType t = e->is_dir ? CN_DIR : CN_FILE;
        CNode *ch = vol_find_child_raw(dir, e->name);

        if (ch && ch->unsent) { /* the server has it after all */
            ch->unsent = 0;
            ch->size = e->size;
        }
        if (ch && (node_in_use(ch) || (ch->type != t && tree_in_use(ch)))) {
            /* In use locally right now -- keep it exactly as-is, just
             * don't let the cull pass below remove it. */
            ch->seen = 1;
            continue;
        }

        if (ch && ch->type != t) {
            free_tree(ch);
            ch = (CNode *)0;
        }

        if (!ch) {
            ch = vol_new_node(dir, e->name, t, (const struct DateStamp *)0);
            if (!ch) continue; /* out of memory -- skip, retried next refresh */
        }
        else if (u_strcmp(ch->name, e->name) != 0) {
            /* same name apart from case: the server's spelling counts --
             * the path to the server is built from it, and since
             * cs_list_dir() a "_2" name may have moved to another file */
            u_strncpy(ch->name, e->name, sizeof(ch->name));
        }

        ch->seen = 1;
        ch->size = (t == CN_DIR) ? 0 : e->size;
        ch->protection = e->protection;
        u_strncpy(ch->comment, e->comment, sizeof(ch->comment));
        u_memcpy(&ch->date, &e->mtime, sizeof(struct DateStamp)); /* already
            * converted worker-side, see worker.c epoch_to_datestamp() */
    }

    c = dir->children;
    while (c) {
        next = c->next;
        if (!c->seen && !tree_in_use(c)) {
            free_tree(c);
        }
        c = next;
    }

    dir->listed = 1;
    dir->ever_listed = 1;
    dir->cache_time = clock_now();

    if (reply->entries) FreeVec(reply->entries);
    return 0;
}

int vol_is_fresh(CNode *dir)
{
    LONG now = clock_now();
    LONG ttl = backend_cache_ttl() > 0 ? backend_cache_ttl() : CACHE_TTL;

    if (dir->type != CN_DIR) return 1;
    return dir->listed && (now - dir->cache_time) <= ttl;
}

void vol_set_offline(int on)
{
    g_offline = on;
    if (on) g_would_block = 0; /* still asked for after switching off */
}

int vol_would_block(void)
{
    return g_would_block;
}

int vol_need_network(void)
{
    if (!g_offline) return 1;
    g_would_block = 1;
    return 0;
}

LONG vol_ensure_fresh(CNode *dir)
{
    int never_listed;
    LONG err;

    if (vol_is_fresh(dir)) return 0;
    if (g_offline) {
        g_would_block = 1;
        return ERROR_OBJECT_NOT_FOUND; /* result is discarded, see vol.h */
    }
    never_listed = !dir->ever_listed;
    err = vol_refresh(dir);
    return never_listed ? err : 0;
}

/* ---- locks ------------------------------------------------------------ */

CNode *vol_node_from_lock(BPTR lock)
{
    struct FileLock *fl;

    if (!lock) return g_root;
    fl = (struct FileLock *)BADDR(lock);
    return (CNode *)fl->fl_Key;
}

BPTR vol_lock_create(CNode *node, LONG access, struct MsgPort *task, BPTR volume_bptr, LONG *err)
{
    struct FileLock *fl;

    if (access == EXCLUSIVE_LOCK) {
        if (node == g_root || node->lock_count != 0 || node->excl_lock || node->open_count != 0) {
            *err = ERROR_OBJECT_IN_USE;
            return 0;
        }
    } else {
        /* RKRM DOS 14.2.1: values other than EXCLUSIVE_LOCK are treated as
         * SHARED_LOCK, since some callers pass garbage in dp_Arg3. */
        access = SHARED_LOCK;
        if (node->excl_lock) {
            *err = ERROR_OBJECT_IN_USE;
            return 0;
        }
    }

    fl = (struct FileLock *)AllocVec(sizeof(struct FileLock), MEMF_PUBLIC | MEMF_CLEAR);
    if (!fl) { *err = ERROR_NO_FREE_STORE; return 0; }

    fl->fl_Link   = 0;
    fl->fl_Key    = (LONG)node;
    fl->fl_Access = access;
    fl->fl_Task   = task;
    fl->fl_Volume = volume_bptr;

    if (access == EXCLUSIVE_LOCK) node->excl_lock = 1;
    else node->lock_count++;

    *err = 0;
    return MKBADDR(fl);
}

void vol_lock_release(BPTR lock)
{
    struct FileLock *fl;
    CNode *node;

    if (!lock) return;
    fl = (struct FileLock *)BADDR(lock);
    node = (CNode *)fl->fl_Key;

    /* RKRM DOS 14.2.9: zero fl_Task first as a precaution against a
     * double-unlock racing us (dos.library ignores locks with no task). */
    fl->fl_Task = (struct MsgPort *)0;

    if (fl->fl_Access == EXCLUSIVE_LOCK) node->excl_lock = 0;
    else if (node->lock_count > 0) node->lock_count--;

    FreeVec(fl);
}
