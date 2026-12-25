#include "market.h"
#include "sqlite3.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int vfs_open(sqlite3_vfs *v, const char *n, sqlite3_file *f, int a, int *b) { (void)v; (void)n; (void)f; (void)a; (void)b; return SQLITE_CANTOPEN; }
static int vfs_delete(sqlite3_vfs *v, const char *n, int s) { (void)v; (void)n; (void)s; return SQLITE_OK; }
static int vfs_access(sqlite3_vfs *v, const char *n, int f, int *r) { (void)v; (void)n; (void)f; *r = 0; return SQLITE_OK; }
static int vfs_path(sqlite3_vfs *v, const char *n, int k, char *o) { (void)v; strncpy(o, n, k); o[k - 1] = 0; return SQLITE_OK; }
static int vfs_random(sqlite3_vfs *v, int n, char *o) {
    (void)v;
    static uint64_t s;
    if (!s) s = (uint64_t)(now_seconds() * 1e9) + (uint64_t)time(0);
    for (int i = 0; i < n; i++) o[i] = (char)rng_next(&s);
    return n;
}
static int vfs_sleep(sqlite3_vfs *v, int us) { (void)v; return us; }
static int vfs_time(sqlite3_vfs *v, sqlite3_int64 *t) { (void)v; *t = 210866760000000LL + (sqlite3_int64)time(0) * 1000; return SQLITE_OK; }
static int vfs_day(sqlite3_vfs *v, double *t) { sqlite3_int64 m; vfs_time(v, &m); *t = m / 86400000.0; return SQLITE_OK; }
static int vfs_error(sqlite3_vfs *v, int n, char *o) { (void)v; (void)n; (void)o; return 0; }

int sqlite3_os_init(void) {
    static sqlite3_vfs v;
    v.iVersion = 2;
    v.szOsFile = sizeof(sqlite3_file);
    v.mxPathname = 128;
    v.zName = "none";
    v.xOpen = vfs_open;
    v.xDelete = vfs_delete;
    v.xAccess = vfs_access;
    v.xFullPathname = vfs_path;
    v.xRandomness = vfs_random;
    v.xSleep = vfs_sleep;
    v.xCurrentTime = vfs_day;
    v.xGetLastError = vfs_error;
    v.xCurrentTimeInt64 = vfs_time;
    return sqlite3_vfs_register(&v, 1);
}
int sqlite3_os_end(void) { return SQLITE_OK; }

#define EXPORT(name) __attribute__((export_name(#name)))

static DB *db;
static long exported;
static void *copy;
static int changed;

EXPORT(room) void *room(long n) { return malloc(n); }
EXPORT(release) void release(void *p) { free(p); }

EXPORT(start) int start(const void *brain, long nb, const void *save, long ns) {
    engine_init();
    db = db_open(":memory:");
    if (ns && !db_import(db, "main", save, ns, 0)) return 1;
    db_attach(db, "brain", ":memory:");
    if (!db_import(db, "brain", brain, nb, 1)) return 2;
    api_init(db, 1);
    return 0;
}
EXPORT(request) const char *request(const char *path, const char *query) { return api(path, query, &changed); }
EXPORT(was_changed) int was_changed(void) { return changed; }
EXPORT(save) void *save(void) {
    if (copy) db_release(copy);
    copy = db_export(db, &exported);
    return copy;
}
EXPORT(saved_size) long saved_size(void) { return exported; }
