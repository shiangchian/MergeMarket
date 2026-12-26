#include "market.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef __wasm__
#include <dlfcn.h>
#endif

struct DB { void *h; };
struct Stmt { int unused; };

static struct {
    int (*open)(const char *, void **);
    int (*close)(void *);
    int (*exec)(void *, const char *, void *, void *, char **);
    int (*prepare)(void *, const char *, int, void **, const char **);
    int (*step)(void *);
    int (*finalize)(void *);
    int (*bind_int64)(void *, int, long long);
    int (*bind_double)(void *, int, double);
    int (*bind_text)(void *, int, const char *, int, void (*)(void *));
    int (*bind_blob)(void *, int, const void *, int, void (*)(void *));
    long long (*column_int64)(void *, int);
    double (*column_double)(void *, int);
    const unsigned char *(*column_text)(void *, int);
    const void *(*column_blob)(void *, int);
    int (*column_bytes)(void *, int);
    int (*column_count)(void *);
    const char *(*column_name)(void *, int);
    int (*column_type)(void *, int);
    long long (*last_insert_rowid)(void *);
    const char *(*errmsg)(void *);
    int (*busy_timeout)(void *, int);
    unsigned char *(*serialize)(void *, const char *, long long *, unsigned int);
    int (*deserialize)(void *, const char *, unsigned char *, long long, long long, unsigned int);
    void *(*malloc64)(unsigned long long);
    void (*release)(void *);
} sq;

#ifdef __wasm__
#define SYMBOL(field, name) extern void name(void); *(void (**)(void))&sq.field = name

static void load_sqlite(void) {
    if (sq.open) return;
    SYMBOL(open, sqlite3_open);
    SYMBOL(close, sqlite3_close);
    SYMBOL(exec, sqlite3_exec);
    SYMBOL(prepare, sqlite3_prepare_v2);
    SYMBOL(step, sqlite3_step);
    SYMBOL(finalize, sqlite3_finalize);
    SYMBOL(bind_int64, sqlite3_bind_int64);
    SYMBOL(bind_double, sqlite3_bind_double);
    SYMBOL(bind_text, sqlite3_bind_text);
    SYMBOL(bind_blob, sqlite3_bind_blob);
    SYMBOL(column_int64, sqlite3_column_int64);
    SYMBOL(column_double, sqlite3_column_double);
    SYMBOL(column_text, sqlite3_column_text);
    SYMBOL(column_blob, sqlite3_column_blob);
    SYMBOL(column_bytes, sqlite3_column_bytes);
    SYMBOL(column_count, sqlite3_column_count);
    SYMBOL(column_name, sqlite3_column_name);
    SYMBOL(column_type, sqlite3_column_type);
    SYMBOL(last_insert_rowid, sqlite3_last_insert_rowid);
    SYMBOL(errmsg, sqlite3_errmsg);
    SYMBOL(busy_timeout, sqlite3_busy_timeout);
    SYMBOL(serialize, sqlite3_serialize);
    SYMBOL(deserialize, sqlite3_deserialize);
    SYMBOL(malloc64, sqlite3_malloc64);
    SYMBOL(release, sqlite3_free);
}
#else
static void *need(void *lib, const char *name) {
    void *p = dlsym(lib, name);
    if (!p) { fprintf(stderr, "SQLite is missing %s\n", name); exit(1); }
    return p;
}

static void load_sqlite(void) {
    if (sq.open) return;
    const char *names[] = { "/usr/lib/libsqlite3.dylib", "libsqlite3.dylib", "libsqlite3.so.0", "libsqlite3.so" };
    void *lib = 0;
    for (int i = 0; i < 4 && !lib; i++) lib = dlopen(names[i], RTLD_NOW);
    if (!lib) { fprintf(stderr, "SQLite was not found on this computer\n"); exit(1); }
    sq.open = need(lib, "sqlite3_open");
    sq.close = need(lib, "sqlite3_close");
    sq.exec = need(lib, "sqlite3_exec");
    sq.prepare = need(lib, "sqlite3_prepare_v2");
    sq.step = need(lib, "sqlite3_step");
    sq.finalize = need(lib, "sqlite3_finalize");
    sq.bind_int64 = need(lib, "sqlite3_bind_int64");
    sq.bind_double = need(lib, "sqlite3_bind_double");
    sq.bind_text = need(lib, "sqlite3_bind_text");
    sq.bind_blob = need(lib, "sqlite3_bind_blob");
    sq.column_int64 = need(lib, "sqlite3_column_int64");
    sq.column_double = need(lib, "sqlite3_column_double");
    sq.column_text = need(lib, "sqlite3_column_text");
    sq.column_blob = need(lib, "sqlite3_column_blob");
    sq.column_bytes = need(lib, "sqlite3_column_bytes");
    sq.column_count = need(lib, "sqlite3_column_count");
    sq.column_name = need(lib, "sqlite3_column_name");
    sq.column_type = need(lib, "sqlite3_column_type");
    sq.last_insert_rowid = need(lib, "sqlite3_last_insert_rowid");
    sq.errmsg = need(lib, "sqlite3_errmsg");
    sq.busy_timeout = need(lib, "sqlite3_busy_timeout");
}
#endif

DB *db_open(const char *path) {
    load_sqlite();
    DB *db = calloc(1, sizeof *db);
    if (sq.open(path, &db->h)) { fprintf(stderr, "cannot open database %s: %s\n", path, sq.errmsg(db->h)); exit(1); }
    sq.busy_timeout(db->h, 5000);
    db_exec(db, "PRAGMA foreign_keys = ON");
    return db;
}
void db_close(DB *db) { sq.close(db->h); free(db); }

int db_exec(DB *db, const char *sql) {
    char *e = 0;
    int r = sq.exec(db->h, sql, 0, 0, &e);
    if (r) fprintf(stderr, "database error: %s\n  in: %.200s\n", e ? e : sq.errmsg(db->h), sql);
    return r == 0;
}
Stmt *db_prepare(DB *db, const char *sql) {
    void *s = 0;
    if (sq.prepare(db->h, sql, -1, &s, 0)) { fprintf(stderr, "database error: %s\n  in: %s\n", sq.errmsg(db->h), sql); exit(1); }
    return s;
}
void bind_int(Stmt *s, int i, long long v) { sq.bind_int64(s, i, v); }
void bind_real(Stmt *s, int i, double v) { sq.bind_double(s, i, v); }
void bind_text(Stmt *s, int i, const char *v) { sq.bind_text(s, i, v, -1, (void (*)(void *))-1); }
void bind_blob(Stmt *s, int i, const void *v, int n) { sq.bind_blob(s, i, v, n, (void (*)(void *))-1); }
int db_step(Stmt *s) { return sq.step(s) == 100; }
void db_finish(Stmt *s) { sq.finalize(s); }
long long col_int(Stmt *s, int i) { return sq.column_int64(s, i); }
double col_real(Stmt *s, int i) { return sq.column_double(s, i); }
const char *col_text(Stmt *s, int i) { const char *t = (const char *)sq.column_text(s, i); return t ? t : ""; }
const void *col_blob(Stmt *s, int i, int *n) { const void *p = sq.column_blob(s, i); *n = sq.column_bytes(s, i); return p; }
int col_count(Stmt *s) { return sq.column_count(s); }
const char *col_name(Stmt *s, int i) { return sq.column_name(s, i); }
int col_type(Stmt *s, int i) { return sq.column_type(s, i); }
long db_last_id(DB *db) { return (long)sq.last_insert_rowid(db->h); }
long db_int(DB *db, const char *sql) {
    Stmt *s = db_prepare(db, sql);
    long v = db_step(s) ? (long)col_int(s, 0) : 0;
    db_finish(s);
    return v;
}

int brain_schema(DB *db) {
    return db_exec(db,
        "CREATE TABLE IF NOT EXISTS generations("
        " id INTEGER PRIMARY KEY, days INTEGER, positions INTEGER, loss REAL, seconds REAL, rating REAL, weights BLOB);"
        "CREATE TABLE IF NOT EXISTS levels("
        " id INTEGER PRIMARY KEY, name TEXT, skill TEXT, about TEXT, generation INTEGER,"
        " rollouts INTEGER, width INTEGER, noise REAL, early INTEGER, takings REAL);"
        "CREATE TABLE IF NOT EXISTS items("
        " id INTEGER PRIMARY KEY, name TEXT, tier INTEGER, worth INTEGER, sale INTEGER);"
        "CREATE TABLE IF NOT EXISTS lessons("
        " level INTEGER, step INTEGER, title TEXT, body TEXT, board TEXT, orders TEXT, stock INTEGER, answer TEXT, reply TEXT,"
        " PRIMARY KEY(level, step));"
        "CREATE TABLE IF NOT EXISTS puzzles("
        " id INTEGER PRIMARY KEY, level INTEGER, goal INTEGER, length INTEGER, chance REAL, board TEXT, solution TEXT);"
        "CREATE INDEX IF NOT EXISTS puzzles_by_level ON puzzles(level);"
        "CREATE TABLE IF NOT EXISTS dictionary("
        " word TEXT PRIMARY KEY, sound TEXT, part TEXT, meaning TEXT, note TEXT, example TEXT, translation TEXT, forms TEXT);");
}

static int has_column(DB *db, const char *sql) {
    Stmt *s = db_prepare(db, sql);
    int found = db_step(s) && col_int(s, 0) > 0;
    db_finish(s);
    return found;
}
int player_schema(DB *db) {
    int ok = db_exec(db,
        "CREATE TABLE IF NOT EXISTS progress("
        " level INTEGER PRIMARY KEY, lesson INTEGER DEFAULT 0, wins INTEGER DEFAULT 0, losses INTEGER DEFAULT 0, passed_at TEXT);"
        "CREATE TABLE IF NOT EXISTS attempts("
        " id INTEGER PRIMARY KEY, puzzle INTEGER, level INTEGER, ok INTEGER, at TEXT DEFAULT CURRENT_TIMESTAMP);"
        "CREATE INDEX IF NOT EXISTS attempts_by_puzzle ON attempts(puzzle);"
        "CREATE TABLE IF NOT EXISTS days("
        " id INTEGER PRIMARY KEY, level INTEGER, seed TEXT, coins INTEGER DEFAULT 0, neighbor INTEGER DEFAULT 0, won INTEGER,"
        " hints INTEGER DEFAULT 0, undos INTEGER DEFAULT 0, reviewed INTEGER DEFAULT 0, learned INTEGER DEFAULT 0,"
        " started_at TEXT DEFAULT CURRENT_TIMESTAMP, ended_at TEXT, free INTEGER DEFAULT 0);"
        "CREATE TABLE IF NOT EXISTS actions("
        " day INTEGER REFERENCES days(id) ON DELETE CASCADE, who INTEGER, ply INTEGER, kind INTEGER, a INTEGER, b INTEGER,"
        " coins INTEGER, lost REAL, better TEXT, PRIMARY KEY(day, who, ply));"
        "CREATE TABLE IF NOT EXISTS album("
        " item INTEGER PRIMARY KEY, made INTEGER DEFAULT 1, first_at TEXT DEFAULT CURRENT_TIMESTAMP);"
        "CREATE TABLE IF NOT EXISTS apprentice("
        " generation INTEGER PRIMARY KEY, days INTEGER, score REAL, weights BLOB, at TEXT DEFAULT CURRENT_TIMESTAMP);"
        "CREATE TABLE IF NOT EXISTS vocabulary("
        " word TEXT PRIMARY KEY, times INTEGER DEFAULT 1, at TEXT DEFAULT CURRENT_TIMESTAMP);");
    if (!has_column(db, "SELECT count(*) FROM pragma_table_info('days') WHERE name = 'free'")) ok &= db_exec(db, "ALTER TABLE days ADD COLUMN free INTEGER DEFAULT 0");
    return ok;
}

int db_attach(DB *db, const char *name, const char *path) {
    char sql[1200];
    snprintf(sql, sizeof sql, "ATTACH '%s' AS %s", path, name);
    return db_exec(db, sql);
}
int db_import(DB *db, const char *name, const void *bytes, long n, int readonly) {
    unsigned char *copy = sq.malloc64(n);
    memcpy(copy, bytes, n);
    return sq.deserialize(db->h, name, copy, n, n, readonly ? 1 | 4 : 1 | 2) == 0;
}
void *db_export(DB *db, long *n) {
    long long size = 0;
    void *p = sq.serialize(db->h, "main", &size, 0);
    *n = (long)size;
    return p;
}
void db_release(void *p) { sq.release(p); }

static int16_t *pack(const Net *n, int *count) {
    *count = (int)(sizeof(Net) / sizeof(float));
    const float *w = (const float *)n;
    int16_t *q = malloc(*count * sizeof *q);
    for (int i = 0; i < *count; i++) {
        float x = w[i] * 4096;
        q[i] = (int16_t)(x > 32767 ? 32767 : x < -32767 ? -32767 : x < 0 ? x - 0.5f : x + 0.5f);
    }
    return q;
}
void bind_net(Stmt *s, int i, const Net *n) {
    int count;
    int16_t *q = pack(n, &count);
    bind_blob(s, i, q, count * (int)sizeof *q);
    free(q);
}
int col_net(Stmt *s, int i, Net *n) {
    int len, count = (int)(sizeof(Net) / sizeof(float));
    const int16_t *q = col_blob(s, i, &len);
    if (len != count * (int)sizeof *q) return 0;
    float *w = (float *)n;
    for (int k = 0; k < count; k++) w[k] = q[k] / 4096.0f;
    return 1;
}

int net_save(DB *db, int id, const Net *n, const TrainStats *t, double rating) {
    Stmt *s = db_prepare(db, "INSERT OR REPLACE INTO generations(id, days, positions, loss, seconds, rating, weights) VALUES(?,?,?,?,?,?,?)");
    bind_int(s, 1, id);
    bind_int(s, 2, t->games);
    bind_int(s, 3, t->positions);
    bind_real(s, 4, t->loss);
    bind_real(s, 5, t->seconds);
    bind_real(s, 6, rating);
    bind_net(s, 7, n);
    db_step(s);
    db_finish(s);
    return 1;
}
int net_load(DB *db, int id, Net *n) {
    Stmt *s = db_prepare(db, "SELECT weights FROM generations WHERE id = ?");
    bind_int(s, 1, id);
    int ok = db_step(s) && col_net(s, 0, n);
    db_finish(s);
    return ok;
}
