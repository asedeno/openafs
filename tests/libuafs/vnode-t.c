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
# include <limits.h>
# include <pthread.h>
# include <stdio.h>
# include <stdlib.h>
# include <string.h>
# include <sys/stat.h>
# include <sys/statvfs.h>
# include <unistd.h>

# include <afs/sysincludes.h>
# include <afs_usrops.h>

struct thread_pag_arg {
    unsigned int initial_pag;
    unsigned int new_pag;
    unsigned int after_clear;
    int set_cred_rc;
    int new_pag_rc;
    int clear_pag_rc;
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
    int code;
    int n;

    (void)argc;
    (void)argv;

    plan(23);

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
