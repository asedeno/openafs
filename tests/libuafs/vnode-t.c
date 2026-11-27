/*
 * Copyright (c) 2026 Alejandro R. Sedeno. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR "AS IS" AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <afsconfig.h>
#include <afs/param.h>

#include <tests/tap/basic.h>

#if defined(BUILD_LIBUAFS)

# include <errno.h>
# include <fcntl.h>
# include <limits.h>
# include <pthread.h>
# include <stdio.h>
# include <stdlib.h>
# include <string.h>
# include <sys/stat.h>
# include <sys/statvfs.h>
# include <unistd.h>

# include <afs/sysincludes.h>
# include <afs/vice.h>
# include <afs/venus.h>
# include <afs_usrops.h>

struct thread_pag_arg {
    unsigned int initial_pag;
    unsigned int new_pag;
    unsigned int after_clear;
    int set_cred_rc;
    int new_pag_rc;
    int clear_pag_rc;
};

struct inval_state {
    int count;
    struct uafs_fid last_fid;
};

static void
write_file_or_bail(const char *path, const char *contents)
{
    FILE *fp;

    fp = fopen(path, "w");
    if (fp == NULL) {
	sysbail("cannot create %s", path);
    }
    if (fputs(contents, fp) == EOF || fclose(fp) != 0) {
	sysbail("cannot write %s", path);
    }
}

static void *
pag_worker(void *arg)
{
    struct thread_pag_arg *st = (struct thread_pag_arg *)arg;
    gid_t groups[2] = { 100, 200 };

    uafs_InitThread();
    st->initial_pag = uafs_GetThreadPag();
    st->set_cred_rc = uafs_SetThreadCred(1234, 5678, groups, 2);
    st->new_pag_rc = uafs_NewThreadPag(&st->new_pag);
    st->clear_pag_rc = uafs_ClearThreadPag();
    st->after_clear = uafs_GetThreadPag();
    return NULL;
}

static void
inval_callback(const struct uafs_fid *fid, void *rock)
{
    struct inval_state *st = (struct inval_state *)rock;

    st->count++;
    if (fid != NULL) {
	st->last_fid = *fid;
    }
}

static void
test_thread_cred_and_pag(void)
{
    gid_t groups[2] = { 42, 43 };
    unsigned int pag1 = UAFS_NOPAG;
    unsigned int pag2 = UAFS_NOPAG;
    pthread_t thr;
    struct thread_pag_arg warg;

    is_hex(UAFS_NOPAG, uafs_GetThreadPag(),
	   "initial thread has no PAG");
    is_int(EINVAL, uafs_SetThreadCred(1000, 1000, NULL, -1),
	   "uafs_SetThreadCred rejects negative ngroups");
    is_int(EINVAL, uafs_SetThreadCred(1000, 1000, NULL, 1),
	   "uafs_SetThreadCred rejects NULL groups with ngroups > 0");
    is_int(0, uafs_SetThreadCred(1000, 1000, groups, 2),
	   "uafs_SetThreadCred succeeds with valid groups");

    is_int(0, uafs_NewThreadPag(&pag1), "uafs_NewThreadPag succeeds");
    ok(pag1 != UAFS_NOPAG, "allocated PAG is not UAFS_NOPAG");
    is_hex(pag1, uafs_GetThreadPag(),
	   "uafs_GetThreadPag returns allocated PAG");

    is_int(0, uafs_SetThreadCred(2000, 2000, groups, 2),
	   "uafs_SetThreadCred succeeds while PAG is active");
    is_hex(pag1, uafs_GetThreadPag(),
	   "uafs_SetThreadCred preserves active PAG");

    is_int(EINVAL, uafs_SetThreadPag(UAFS_NOPAG),
	   "uafs_SetThreadPag rejects UAFS_NOPAG");
    is_int(0, uafs_ClearThreadPag(), "uafs_ClearThreadPag succeeds");
    is_hex(UAFS_NOPAG, uafs_GetThreadPag(),
	   "PAG is cleared after uafs_ClearThreadPag");

    is_int(0, uafs_SetThreadPag(pag1), "uafs_SetThreadPag restores PAG");
    is_hex(pag1, uafs_GetThreadPag(),
	   "uafs_GetThreadPag returns restored PAG");

    memset(&warg, 0, sizeof(warg));
    if (pthread_create(&thr, NULL, pag_worker, &warg) != 0) {
	sysbail("pthread_create failed");
    }
    if (pthread_join(thr, NULL) != 0) {
	sysbail("pthread_join failed");
    }

    is_hex(UAFS_NOPAG, warg.initial_pag,
	   "new thread starts without parent PAG");
    is_int(0, warg.set_cred_rc, "worker uafs_SetThreadCred succeeds");
    is_int(0, warg.new_pag_rc, "worker uafs_NewThreadPag succeeds");
    ok(warg.new_pag != UAFS_NOPAG && warg.new_pag != pag1,
       "worker gets distinct PAG");
    is_int(0, warg.clear_pag_rc, "worker uafs_ClearThreadPag succeeds");
    is_hex(UAFS_NOPAG, warg.after_clear,
	   "worker PAG is cleared");

    pag2 = uafs_GetThreadPag();
    is_hex(pag1, pag2, "main thread PAG unaffected by worker");

    is_int(0, uafs_ClearThreadPag(), "cleanup main thread PAG");
    is_int(0, uafs_SetThreadCred(0, 0, NULL, 0),
	   "restore root cred on main thread");
}

static void
test_vnode_readonly(struct usr_vnode **out_root)
{
    struct usr_vnode *root = NULL;
    struct usr_vnode *vp = NULL;
    struct uafs_fid root_fid;
    struct uafs_fid fid2;
    struct stat st;
    struct uafs_dirent entries[UAFS_GETDENTS_MIN_ENTRIES];
    off_t offset = 0;
    size_t count = 0;
    size_t i;
    size_t n = 0;
    char buf[64];
    int found_dot = 0;
    int found_dotdot = 0;
    int found_cell = 0;

    is_int(EINVAL, uafs_vnode_root(NULL), "uafs_vnode_root(NULL) -> EINVAL");
    is_int(0, uafs_vnode_root(&root), "uafs_vnode_root succeeds");
    ok(root != NULL, "root vnode is non-NULL");

    uafs_vnode_hold(NULL);
    uafs_vnode_rele(NULL);
    uafs_vnode_hold(root);
    uafs_vnode_rele(root);

    is_int(EINVAL, uafs_vnode_getattr(NULL, &st),
	   "uafs_vnode_getattr(NULL, st) -> EINVAL");
    is_int(EINVAL, uafs_vnode_getattr(root, NULL),
	   "uafs_vnode_getattr(root, NULL) -> EINVAL");
    is_int(0, uafs_vnode_getattr(root, &st),
	   "uafs_vnode_getattr(root) succeeds");
    ok(S_ISDIR(st.st_mode), "root vnode is a directory");

    is_int(EINVAL, uafs_vnode_fid(NULL, &root_fid),
	   "uafs_vnode_fid(NULL, fid) -> EINVAL");
    is_int(EINVAL, uafs_vnode_fid(root, NULL),
	   "uafs_vnode_fid(root, NULL) -> EINVAL");
    is_int(0, uafs_vnode_fid(root, &root_fid),
	   "uafs_vnode_fid(root) succeeds");
    is_int(1, (int)root_fid.vnode_id, "root FID vnode_id is 1");
    is_int(1, (int)root_fid.unique, "root FID unique is 1");

    is_int(EINVAL, uafs_vnode_by_fid(NULL, &vp),
	   "uafs_vnode_by_fid(NULL, &vp) -> EINVAL");
    is_int(0, uafs_vnode_by_fid(&root_fid, &vp),
	   "uafs_vnode_by_fid(root_fid) succeeds");
    is_int(0, uafs_vnode_fid(vp, &fid2), "uafs_vnode_fid on looked-up vnode");
    ok(fid2.cell == root_fid.cell && fid2.volume == root_fid.volume
       && fid2.vnode_id == root_fid.vnode_id
       && fid2.unique == root_fid.unique,
       "uafs_vnode_by_fid returns matching FID");
    uafs_vnode_rele(vp);
    vp = NULL;

    is_int(EINVAL, uafs_vnode_volume_root(NULL, "", 0, &vp),
	   "uafs_vnode_volume_root rejects empty volname");
    is_int(ENOENT, uafs_vnode_volume_root("no-such-cell.invalid", "root.afs",
					  0, &vp),
	   "uafs_vnode_volume_root returns ENOENT for unknown cell");

    is_int(EINVAL, uafs_vnode_lookup(root, "", &vp, NULL),
	   "uafs_vnode_lookup rejects empty name");
    is_int(EINVAL, uafs_vnode_lookup(root, "a/b", &vp, NULL),
	   "uafs_vnode_lookup rejects slash in name");
    is_int(0, uafs_vnode_lookup(root, "..", &vp, &st),
	   "uafs_vnode_lookup(root, \"..\") succeeds");
    is_int(0, uafs_vnode_fid(vp, &fid2), "parent of root has valid FID");
    ok(fid2.vnode_id == root_fid.vnode_id && fid2.volume == root_fid.volume,
       "parent of root is root");
    uafs_vnode_rele(vp);
    vp = NULL;

    is_int(ENOENT, uafs_vnode_lookup(root, "no-such-cell.invalid", &vp, NULL),
	   "uafs_vnode_lookup returns ENOENT for nonexistent dynroot entry");

    is_int(EINVAL, uafs_vnode_readlink(root, buf, sizeof(buf), &n),
	   "uafs_vnode_readlink on directory returns EINVAL");
    is_int(EINVAL, uafs_vnode_pread(root, buf, sizeof(buf), -1, 0, &n),
	   "uafs_vnode_pread rejects negative offset");
    is_int(EINVAL, uafs_vnode_pread(root, buf, sizeof(buf), 0, 0x2, &n),
	   "uafs_vnode_pread rejects unknown flags");
    is_int(0, uafs_vnode_pread(root, buf, 0, 0, 0, &n),
	   "uafs_vnode_pread with len=0 returns 0");
    is_int(0, (int)n, "uafs_vnode_pread with len=0 sets out_len=0");

    is_int(EINVAL, uafs_vnode_getdents(root, &offset, entries, 1, &count),
	   "uafs_vnode_getdents rejects max_entries < UAFS_GETDENTS_MIN_ENTRIES");
    is_int(0, uafs_vnode_getdents(root, &offset, entries,
				  UAFS_GETDENTS_MIN_ENTRIES, &count),
	   "uafs_vnode_getdents(root) succeeds");
    for (i = 0; i < count; i++) {
	if (strcmp(entries[i].name, ".") == 0) {
	    found_dot = 1;
	} else if (strcmp(entries[i].name, "..") == 0) {
	    found_dotdot = 1;
	} else if (strcmp(entries[i].name, "test.example") == 0) {
	    found_cell = 1;
	}
    }
    ok(found_dot && found_dotdot && found_cell,
       "dynroot listing contains '.', '..', and 'test.example'");

    is_int(EINVAL, uafs_vnode_open(NULL, O_RDONLY),
	   "uafs_vnode_open(NULL) -> EINVAL");
    is_int(EINVAL, uafs_vnode_open(root, O_WRONLY | O_TRUNC),
	   "uafs_vnode_open rejects O_TRUNC");
    is_int(EINVAL, uafs_vnode_close(NULL, O_RDONLY),
	   "uafs_vnode_close(NULL) -> EINVAL");
    is_int(0, uafs_vnode_open(root, O_RDONLY),
	   "uafs_vnode_open(root, O_RDONLY) succeeds");
    is_int(0, uafs_vnode_close(root, O_RDONLY),
	   "uafs_vnode_close(root, O_RDONLY) succeeds");

    is_int(EINVAL, uafs_vnode_access(NULL, R_OK),
	   "uafs_vnode_access(NULL) -> EINVAL");
    is_int(EINVAL, uafs_vnode_access(root, ~(R_OK | W_OK | X_OK)),
	   "uafs_vnode_access rejects unknown mode bits");
    is_int(0, uafs_vnode_access(root, F_OK),
	   "uafs_vnode_access(root, F_OK) succeeds");
    is_int(0, uafs_vnode_access(root, R_OK | X_OK),
	   "uafs_vnode_access(root, R_OK|X_OK) succeeds");
    is_int(EROFS, uafs_vnode_access(root, W_OK),
	   "uafs_vnode_access(root, W_OK) on dynroot returns EROFS");

    *out_root = root;
}

static void
test_vnode_mutating(struct usr_vnode *root)
{
    struct usr_vnode *vp = NULL;
    struct uafs_setattr sa;
    struct stat st;
    char linkbuf[64];
    size_t n = 0;
    const char payload[] = "hello";

    is_int(EINVAL, uafs_vnode_pwrite(NULL, payload, 5, 0, O_WRONLY, &n),
	   "uafs_vnode_pwrite(NULL) -> EINVAL");
    is_int(EINVAL, uafs_vnode_pwrite(root, payload, 5, -1, O_WRONLY, &n),
	   "uafs_vnode_pwrite negative offset -> EINVAL");
    is_int(0, uafs_vnode_pwrite(root, payload, 0, 0, O_WRONLY, &n),
	   "uafs_vnode_pwrite len=0 -> 0");
    is_int(0, (int)n, "uafs_vnode_pwrite len=0 sets out_len=0");

    is_int(EINVAL, uafs_vnode_fsync(NULL), "uafs_vnode_fsync(NULL) -> EINVAL");

    memset(&sa, 0, sizeof(sa));
    sa.mask = UAFS_SETATTR_SIZE;
    sa.size = -1;
    is_int(EINVAL, uafs_vnode_setattr(root, &sa, NULL),
	   "uafs_vnode_setattr rejects negative size");
    sa.mask = (1U << 30);
    is_int(EINVAL, uafs_vnode_setattr(root, &sa, NULL),
	   "uafs_vnode_setattr rejects unknown mask bits");
    sa.mask = UAFS_SETATTR_MTIME;
    sa.mtime_nsec = 1000000000L;
    is_int(EINVAL, uafs_vnode_setattr(root, &sa, NULL),
	   "uafs_vnode_setattr rejects out-of-range mtime_nsec");

    is_int(EINVAL, uafs_vnode_create(root, "a/b", 0644, O_RDWR, &vp, NULL),
	   "uafs_vnode_create rejects slash in name");
    is_int(EROFS, uafs_vnode_create(root, "f", 0644, O_RDWR, &vp, NULL),
	   "uafs_vnode_create in dynroot returns EROFS");
    is_int(EINVAL, uafs_vnode_mkdir(root, "", 0755, &vp, NULL),
	   "uafs_vnode_mkdir rejects empty name");
    is_int(EROFS, uafs_vnode_mkdir(root, "d", 0755, &vp, NULL),
	   "uafs_vnode_mkdir in dynroot returns EROFS");

    is_int(EINVAL, uafs_vnode_symlink(root, "a/b", "t", &vp, NULL),
	   "uafs_vnode_symlink rejects slash in name");
    is_int(0, uafs_vnode_symlink(root, "testalias", "test.example", &vp, &st),
	   "uafs_vnode_symlink creates dynroot alias");
    ok(vp != NULL && S_ISLNK(st.st_mode),
       "created dynroot alias is a symlink");
    memset(linkbuf, 0, sizeof(linkbuf));
    is_int(0, uafs_vnode_readlink(vp, linkbuf, sizeof(linkbuf) - 1, &n),
	   "uafs_vnode_readlink reads dynroot alias target");
    is_string("test.example", linkbuf, "dynroot alias target matches");
    uafs_vnode_rele(vp);
    vp = NULL;

    is_int(EINVAL, uafs_vnode_link(root, root, "a/b"),
	   "uafs_vnode_link rejects slash in name");
    is_int(EINVAL, uafs_vnode_unlink(root, "a/b"),
	   "uafs_vnode_unlink rejects slash in name");
    is_int(0, uafs_vnode_unlink(root, "testalias"),
	   "uafs_vnode_unlink removes dynroot alias");
    is_int(ENOENT, uafs_vnode_unlink(root, "testalias"),
	   "uafs_vnode_unlink on removed alias returns ENOENT");
    is_int(EINVAL, uafs_vnode_rmdir(root, "a/b"),
	   "uafs_vnode_rmdir rejects slash in name");
    is_int(EROFS, uafs_vnode_rmdir(root, "d"),
	   "uafs_vnode_rmdir in dynroot returns EROFS");
    is_int(EINVAL, uafs_vnode_rename(root, "a/b", root, "c"),
	   "uafs_vnode_rename rejects slash in old_name");
    is_int(ENOENT, uafs_vnode_rename(root, "no-such-entry", root, "b"),
	   "uafs_vnode_rename on missing entry returns ENOENT");
}

static void
test_enforce_suser(void)
{
    is_int(0, uafs_SetThreadCred(1000, 1000, NULL, 0),
	   "switch to non-root cred before uafs_EnforceSuser");
    is_int(0, uafs_RPCStatsEnableProc(),
	   "uafs_RPCStatsEnableProc succeeds as non-root by default");

    uafs_EnforceSuser();
    errno = 0;
    is_int(-1, uafs_RPCStatsDisableProc(),
	   "uafs_RPCStatsDisableProc fails as non-root after uafs_EnforceSuser");
    is_int(EACCES, errno, "non-root RPCStatsDisableProc sets errno=EACCES");

    is_int(0, uafs_SetThreadCred(0, 0, NULL, 0),
	   "switch to root cred after uafs_EnforceSuser");
    is_int(0, uafs_RPCStatsDisableProc(),
	   "uafs_RPCStatsDisableProc succeeds as uid 0 after uafs_EnforceSuser");
}

static void
test_vnode_pioctl(struct usr_vnode *root)
{
    char out[256];
    afs_int32 cache_size = 1024;

    is_int(EINVAL, uafs_vnode_pioctl(NULL, VIOC_GET_WS_CELL, NULL, -1, out, 16),
	   "uafs_vnode_pioctl rejects negative in_len");
    is_int(EINVAL, uafs_vnode_pioctl(NULL, VIOC_GET_WS_CELL, NULL, 0, out, -1),
	   "uafs_vnode_pioctl rejects negative out_len");
    is_int(EINVAL, uafs_vnode_pioctl(NULL, VIOC_GET_WS_CELL, NULL, 1, out, 16),
	   "uafs_vnode_pioctl rejects NULL in_buf with in_len > 0");
    is_int(EINVAL, uafs_vnode_pioctl(NULL, VIOC_GET_WS_CELL, NULL, 0, NULL, 16),
	   "uafs_vnode_pioctl rejects NULL out_buf with out_len > 0");

    memset(out, 'X', sizeof(out));
    is_int(0, uafs_vnode_pioctl(NULL, VIOC_GET_WS_CELL, NULL, 0,
				out, sizeof(out)),
	   "pathless VIOC_GET_WS_CELL succeeds");
    is_string("test.example", out, "VIOC_GET_WS_CELL returns configured cell");

    is_int(0, uafs_SetThreadCred(1000, 1000, NULL, 0),
	   "switch to non-root cred for suser pioctl check");
    is_int(EACCES, uafs_vnode_pioctl(NULL, VIOCSETCACHESIZE, &cache_size,
				     sizeof(cache_size), NULL, 0),
	   "non-root VIOCSETCACHESIZE returns EACCES via afs_osi_suser");
    is_int(0, uafs_SetThreadCred(0, 0, NULL, 0),
	   "restore root cred after suser pioctl check");
    (void)root;
}

static void
test_invalidate_callback(struct usr_vnode *root)
{
    struct inval_state st;
    struct uafs_fid root_fid;
    struct stat sb;

    memset(&st, 0, sizeof(st));
    is_int(0, uafs_vnode_fid(root, &root_fid),
	   "get root FID for invalidation test");
    is_int(0, uafs_vnode_getattr(root, &sb),
	   "ensure root vcache is CStatd before flush");

    uafs_SetInvalidateCallback(inval_callback, &st);
    is_int(0, uafs_vnode_pioctl(root, VIOCFLUSH, NULL, 0, NULL, 0),
	   "VIOCFLUSH on root succeeds");
    ok(st.count >= 1, "invalidation callback fired on VIOCFLUSH");
    ok(st.last_fid.cell == root_fid.cell
       && st.last_fid.volume == root_fid.volume
       && st.last_fid.vnode_id == root_fid.vnode_id
       && st.last_fid.unique == root_fid.unique,
       "invalidation callback received root FID");

    uafs_SetInvalidateCallback(NULL, NULL);
    st.count = 0;
    is_int(0, uafs_vnode_getattr(root, &sb),
	   "re-stat root after clearing callback");
    is_int(0, uafs_vnode_pioctl(root, VIOCFLUSH, NULL, 0, NULL, 0),
	   "second VIOCFLUSH succeeds with cleared callback");
    is_int(0, st.count, "cleared invalidation callback is not invoked");
}

int
main(int argc, char **argv)
{
    const char *tmpbase;
    char tmpdir[512];
    char confdir[600];
    char cachedir[600];
    char path[640];
    char cacheinfo[640];
    char *uafs_argv[24];
    int uafs_argc = 0;
    struct usr_vnode *root = NULL;
    int code;
    int n;

    (void)argc;
    (void)argv;

    plan(113);

    tmpbase = getenv("TMPDIR");
    if (tmpbase == NULL || tmpbase[0] == '\0') {
	tmpbase = "/tmp";
    }
    n = snprintf(tmpdir, sizeof(tmpdir), "%s/uafs-vnode-test-XXXXXX", tmpbase);
    if (n < 0 || (size_t)n >= sizeof(tmpdir)) {
	bail("TMPDIR path too long");
    }
    if (mkdtemp(tmpdir) == NULL) {
	sysbail("mkdtemp failed");
    }
    snprintf(confdir, sizeof(confdir), "%s/etc", tmpdir);
    snprintf(cachedir, sizeof(cachedir), "%s/cache", tmpdir);
    if (mkdir(confdir, 0700) != 0 || mkdir(cachedir, 0700) != 0) {
	sysbail("mkdir failed");
    }

    snprintf(path, sizeof(path), "%s/etc/ThisCell", tmpdir);
    write_file_or_bail(path, "test.example\n");
    snprintf(path, sizeof(path), "%s/etc/CellServDB", tmpdir);
    write_file_or_bail(path, ">test.example\t#Test cell\n");
    snprintf(path, sizeof(path), "%s/etc/cacheinfo", tmpdir);
    snprintf(cacheinfo, sizeof(cacheinfo), "/afs:%s/cache:1024\n", tmpdir);
    write_file_or_bail(path, cacheinfo);

    uafs_argv[uafs_argc++] = "vnode-t";
    uafs_argv[uafs_argc++] = "-dynroot";
    uafs_argv[uafs_argc++] = "-memcache";
    uafs_argv[uafs_argc++] = "-blocks";
    uafs_argv[uafs_argc++] = "1024";
    uafs_argv[uafs_argc++] = "-stat";
    uafs_argv[uafs_argc++] = "64";
    uafs_argv[uafs_argc++] = "-daemons";
    uafs_argv[uafs_argc++] = "1";
    uafs_argv[uafs_argc++] = "-volumes";
    uafs_argv[uafs_argc++] = "16";
    uafs_argv[uafs_argc++] = "-confdir";
    uafs_argv[uafs_argc++] = confdir;
    uafs_argv[uafs_argc++] = "-cachedir";
    uafs_argv[uafs_argc++] = cachedir;
    uafs_argv[uafs_argc++] = "-mountdir";
    uafs_argv[uafs_argc++] = "/afs";
    uafs_argv[uafs_argc++] = "-nosettime";
    uafs_argv[uafs_argc] = NULL;

    code = uafs_Setup("/afs");
    if (code != 0) {
	bail("uafs_Setup failed: %d", code);
    }
    code = uafs_ParseArgs(uafs_argc, uafs_argv);
    if (code != 0) {
	bail("uafs_ParseArgs failed: %d", code);
    }
    code = uafs_Run();
    if (code != 0) {
	bail("uafs_Run failed: %d", code);
    }

    test_thread_cred_and_pag();
    test_vnode_readonly(&root);
    test_vnode_mutating(root);
    test_enforce_suser();
    test_vnode_pioctl(root);
    test_invalidate_callback(root);

    uafs_vnode_rele(root);
    uafs_Shutdown();

    snprintf(path, sizeof(path), "%s/etc/ThisCell", tmpdir);
    unlink(path);
    snprintf(path, sizeof(path), "%s/etc/CellServDB", tmpdir);
    unlink(path);
    snprintf(path, sizeof(path), "%s/etc/cacheinfo", tmpdir);
    unlink(path);
    rmdir(confdir);
    rmdir(cachedir);
    rmdir(tmpdir);

    return 0;
}

#else /* BUILD_LIBUAFS */

int
main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    skip_all("libuafs is not built on this platform");
    return 0;
}

#endif /* BUILD_LIBUAFS */
