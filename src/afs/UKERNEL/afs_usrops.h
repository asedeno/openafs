/*
 * Copyright 2000, International Business Machines Corporation and others.
 * All Rights Reserved.
 *
 * This software has been released under the terms of the IBM Public
 * License.  For details, see the LICENSE file in the top-level source
 * directory or online at http://www.openafs.org/dl/license10.html
 */

#ifndef __AFS_USROPS_H__
#define __AFS_USROPS_H__ 1

#ifdef KERNEL
# include "afs/sysincludes.h"
# include "afsincludes.h"
#endif /* KERNEL */

/*
 * Macros to manipulate doubly linked lists
 */
#define DLL_INIT_LIST(_HEAD, _TAIL) \
    { _HEAD = NULL ; _TAIL = NULL; }

#define DLL_INSERT_TAIL(_ELEM, _HEAD, _TAIL, _NEXT, _PREV) \
{ \
    if (_HEAD == NULL) { \
	_ELEM->_NEXT = NULL; \
	_ELEM->_PREV = NULL; \
	_HEAD = _ELEM; \
	_TAIL = _ELEM; \
    } else { \
	_ELEM->_NEXT = NULL; \
	_ELEM->_PREV = _TAIL; \
	_TAIL->_NEXT = _ELEM; \
	_TAIL = _ELEM; \
    } \
}

#define DLL_DELETE(_ELEM, _HEAD, _TAIL, _NEXT, _PREV) \
{ \
    if (_ELEM->_NEXT == NULL) { \
	_TAIL = _ELEM->_PREV; \
    } else { \
	_ELEM->_NEXT->_PREV = _ELEM->_PREV; \
    } \
    if (_ELEM->_PREV == NULL) { \
	_HEAD = _ELEM->_NEXT; \
    } else { \
	_ELEM->_PREV->_NEXT = _ELEM->_NEXT; \
    } \
    _ELEM->_NEXT = NULL; \
    _ELEM->_PREV = NULL; \
}

extern struct afsconf_dir *afs_cdir;
extern char afs_LclCellName[64];

extern int afs_osicred_Initialized;

#define UAFS_NOPAG		0xffffffffU

extern void uafs_InitThread(void);
extern int uafs_SetThreadCred(uid_t uid, gid_t gid, const gid_t *groups,
			      int ngroups);
extern int uafs_NewThreadPag(unsigned int *out_pag);
extern int uafs_SetThreadPag(unsigned int pag);
extern int uafs_ClearThreadPag(void);
extern unsigned int uafs_GetThreadPag(void);
extern void uafs_EnforceSuser(void);
extern int uafs_Setup(const char *mount);
extern int uafs_ParseArgs(int argc, char **argv);
extern int uafs_Run(void);
extern const char* uafs_MountDir(void);
extern void uafs_RxServerProc(void);
extern int uafs_LookupLink(struct usr_vnode *vp, struct usr_vnode *parentP,
			   struct usr_vnode **vpp);
extern int uafs_LookupName(char *path, struct usr_vnode *parentP,
			   struct usr_vnode **vpp, int follow,
			   int no_eval_mtpt);
extern int uafs_LookupParent(char *path, struct usr_vnode **vpp);
extern int uafs_GetAttr(struct usr_vnode *vp, struct stat *stats);

extern int uafs_SetTokens(char *buf, int len);
extern int uafs_mkdir(char *path, int mode);
extern int uafs_mkdir_r(char *path, int mode);
extern int uafs_chdir(char *path);
extern int uafs_chdir_r(char *path);
extern int uafs_open(char *path, int flags, int mode);
extern int uafs_open_r(char *path, int flags, int mode);
extern int uafs_creat(char *path, int mode);
extern int uafs_creat_r(char *path, int mode);
extern int uafs_write(int fd, char *buf, int len);
extern int uafs_pwrite(int fd, char *buf, int len, off_t offset);
extern int uafs_pwrite_r(int fd, char *buf, int len, off_t offset);
extern int uafs_read(int fd, char *buf, int len);
extern int uafs_pread(int fd, char *buf, int leni, off_t offset);
extern int uafs_pread_r(int fd, char *buf, int len, off_t offset);
extern int uafs_pread_nocache(int fd, char *buf, int leni, off_t offset);
extern int uafs_pread_nocache_r(int fd, char *buf, int len, off_t offset);
extern int uafs_fsync(int fd);
extern int uafs_fsync_r(int fd);
extern int uafs_close(int fd);
extern int uafs_close_r(int fd);
extern int uafs_stat(char *path, struct stat *stats);
extern int uafs_stat_r(char *path, struct stat *stats);
extern int uafs_lstat(char *path, struct stat *stats);
extern int uafs_lstat_r(char *path, struct stat *stats);
extern int uafs_fstat(int fd, struct stat *stats);
extern int uafs_fstat_r(int fd, struct stat *stats);
extern int uafs_truncate(char *path, int len);
extern int uafs_truncate_r(char *path, int len);
extern int uafs_ftruncate(int fd, int len);
extern int uafs_ftruncate_r(int fd, int len);
extern int uafs_lseek(int fd, int offset, int whence);
extern int uafs_lseek_r(int fd, int offset, int whence);
extern int uafs_chmod(char *path, int mode);
extern int uafs_chmod_r(char *path, int mode);
extern int uafs_fchmod(int fd, int mode);
extern int uafs_fchmod_r(int fd, int mode);
extern int uafs_symlink(char *target, char *source);
extern int uafs_symlink_r(char *target, char *source);
extern int uafs_unlink(char *path);
extern int uafs_unlink_r(char *path);
extern int uafs_rmdir(char *path);
extern int uafs_rmdir_r(char *path);
extern int uafs_readlink(char *path, char *buf, int len);
extern int uafs_readlink_r(char *path, char *buf, int len);
extern int uafs_link(char *existing, char *newfile);
extern int uafs_link_r(char *existing, char *newfile);
extern int uafs_rename(char *old, char *newfile);
extern int uafs_rename_r(char *old, char *newfile);
extern int uafs_FlushFile(char *path);
extern int uafs_FlushFile_r(char *path);
extern usr_DIR *uafs_opendir(char *path);
extern usr_DIR *uafs_opendir_r(char *path);
extern struct usr_dirent *uafs_readdir(usr_DIR * dirp);
extern struct usr_dirent *uafs_readdir_r(usr_DIR * dirp);
extern int uafs_getdents(int fd, struct min_direct *buf, int len);
extern int uafs_getdents_r(int fd, struct min_direct *buf, int len);
extern int uafs_closedir(usr_DIR * dirp);
extern int uafs_closedir_r(usr_DIR * dirp);
extern int uafs_unlog(void);
extern int uafs_unlog_r(void);
extern void uafs_SetRxPort(int);
extern char *uafs_afsPathName(char *);
extern int uafs_RPCStatsEnableProc(void);
extern int uafs_RPCStatsDisableProc(void);
extern int uafs_RPCStatsEnablePeer(void);
extern int uafs_RPCStatsDisablePeer(void);
extern int uafs_IsRoot(char *path);
extern int uafs_statmountpoint_r(char *path);
extern int uafs_statvfs(struct statvfs *buf);
extern void uafs_Shutdown(void);
extern void uafs_mount(void);
extern void uafs_setMountDir(const char *dir);
extern int uafs_access(char *path, int amode);
extern int call_syscall(long syscall, long afscall, long param1, long param2,
			long param3, long param4);

/*
 * Opaque vnode handle API.
 * All uafs_vnode_* functions acquire AFS_GLOCK internally, own vnode
 * refcounts, and return 0 on success or a positive POSIX errno on failure.
 */
#define UAFS_NAME_MAX		255
#define UAFS_GETDENTS_MIN_ENTRIES 256
#define UAFS_PREAD_NOCACHE	0x1

#define UAFS_SETATTR_MODE	(1U << 0)
#define UAFS_SETATTR_UID	(1U << 1)
#define UAFS_SETATTR_GID	(1U << 2)
#define UAFS_SETATTR_MTIME	(1U << 3)
#define UAFS_SETATTR_SIZE	(1U << 4)
#define UAFS_SETATTR_ALL \
    (UAFS_SETATTR_MODE | UAFS_SETATTR_UID | UAFS_SETATTR_GID \
     | UAFS_SETATTR_MTIME | UAFS_SETATTR_SIZE)

struct usr_vnode;

struct uafs_fid {
    int cell;
    unsigned int volume;
    unsigned int vnode_id;
    unsigned int unique;
};

struct uafs_dirent {
    unsigned long ino;
    char name[UAFS_NAME_MAX + 1];
};

struct uafs_setattr {
    unsigned int mask;
    mode_t mode;
    uid_t uid;
    gid_t gid;
    off_t size;
    time_t mtime_sec;
    long mtime_nsec;
};

extern int uafs_vnode_root(struct usr_vnode **out_vp);
extern void uafs_vnode_hold(struct usr_vnode *vp);
extern void uafs_vnode_rele(struct usr_vnode *vp);
extern int uafs_vnode_fid(struct usr_vnode *vp, struct uafs_fid *out_fid);
extern int uafs_vnode_by_fid(const struct uafs_fid *fid,
			     struct usr_vnode **out_vp);
extern int uafs_vnode_volume_root(const char *cell, const char *volname,
				  int rw, struct usr_vnode **out_vp);
extern int uafs_vnode_lookup(struct usr_vnode *dir, const char *name,
			     struct usr_vnode **out_vp, struct stat *out_st);
extern int uafs_vnode_getattr(struct usr_vnode *vp, struct stat *out_st);
extern int uafs_vnode_access(struct usr_vnode *vp, int mode);
extern int uafs_vnode_readlink(struct usr_vnode *vp, char *buf, size_t len,
			       size_t *out_len);
extern int uafs_vnode_open(struct usr_vnode *vp, int flags);
extern int uafs_vnode_close(struct usr_vnode *vp, int flags);
extern int uafs_vnode_pread(struct usr_vnode *vp, void *buf, size_t len,
			    off_t offset, int flags, size_t *out_len);
extern int uafs_vnode_getdents(struct usr_vnode *dir, off_t *offset,
			       struct uafs_dirent *entries, size_t max_entries,
			       size_t *out_count);
extern int uafs_vnode_pwrite(struct usr_vnode *vp, const void *buf, size_t len,
			     off_t offset, int open_flags, size_t *out_len);
extern int uafs_vnode_fsync(struct usr_vnode *vp);
extern int uafs_vnode_setattr(struct usr_vnode *vp,
			      const struct uafs_setattr *in,
			      struct stat *out_st);
extern int uafs_vnode_create(struct usr_vnode *dir, const char *name,
			     mode_t mode, int flags, struct usr_vnode **out_vp,
			     struct stat *out_st);
extern int uafs_vnode_mkdir(struct usr_vnode *dir, const char *name,
			    mode_t mode, struct usr_vnode **out_vp,
			    struct stat *out_st);
extern int uafs_vnode_symlink(struct usr_vnode *dir, const char *name,
			      const char *target, struct usr_vnode **out_vp,
			      struct stat *out_st);
extern int uafs_vnode_link(struct usr_vnode *vp, struct usr_vnode *dir,
			   const char *name);
extern int uafs_vnode_unlink(struct usr_vnode *dir, const char *name);
extern int uafs_vnode_rmdir(struct usr_vnode *dir, const char *name);
extern int uafs_vnode_rename(struct usr_vnode *old_dir, const char *old_name,
			     struct usr_vnode *new_dir, const char *new_name);
extern int uafs_vnode_pioctl(struct usr_vnode *vp, int cmd, const void *in_buf,
			     int in_len, void *out_buf, int out_len);

/*
 * Vcache invalidation callback.
 * Invoked synchronously under AFS_GLOCK() (and possibly afs_xcbhash);
 * the handler must be non-blocking and must not call back into uafs_*.
 */
typedef void (*uafs_inval_cb_t)(const struct uafs_fid *fid, void *rock);
extern void uafs_SetInvalidateCallback(uafs_inval_cb_t cb, void *rock);
#endif /* __AFS_USROPS_H__ */
