#ifndef MARKET_H
#define MARKET_H

#include <stddef.h>
#include <stdint.h>

enum { WIDE = 6, HIGH = 6, CELLS = 36, CHAINS = 5, TIERS = 7, KINDS = 35, SPICE = 36, KNIFE = 37, CRATE = 40, MAX_CRATES = 4, SLOTS = 3, NEEDS = 3, LEVELS = 10 };
enum { TAP, DRAG, SERVE, SELL, FINISH };

typedef struct { uint8_t kind, a, b; } Action;
typedef struct { Action act[2]; int n; float value; } Plan;

typedef struct {
    int crates;
    uint8_t first[MAX_CRATES], second[MAX_CRATES], mix[MAX_CRATES];
    int stock, low, high, items, boxes, start;
    int patience, bonus, tools;
} Rules;
extern const Rules RULES[LEVELS + 2];

typedef struct {
    uint8_t n, need[NEEDS];
    int16_t price, patience;
} Order;

typedef struct {
    uint8_t cell[CELLS];
    uint64_t box, seed;
    int16_t stock, taps, served, left, arrived;
    uint16_t drawn[MAX_CRATES];
    int level, coins;
    uint8_t over, unseen;
    Order slot[SLOTS];
} Day;

static inline int chain_of(int kind) { return (kind - 1) / TIERS; }
static inline int tier_of(int kind) { return (kind - 1) % TIERS + 1; }
static inline int is_item(int kind) { return kind >= 1 && kind <= KINDS; }
static inline int kind_at(int chain, int tier) { return chain * TIERS + tier; }
static inline int boxed(const Day *d, int c) { return (int)(d->box >> c & 1); }

uint64_t rng_next(uint64_t *state);
double rng_unit(uint64_t *state);
double now_seconds(void);

void engine_init(void);
void day_start(Day *d, int level, uint64_t seed);
int day_act(Day *d, Action a);
int day_can_serve(const Day *d, int slot);
int day_stuck(const Day *d);
int merge_kinds(int moving, int resting);
int worth(int kind);
int sale(int kind);
int crate_cell(const Day *d, int crate);
int neighbors(int c, int *out);

enum { INPUTS = 330, H1 = 64, H2 = 32, MAX_ON = 110, MAX_PLANS = 96 };
typedef struct { float in[INPUTS][H1], in_bias[H1], mid[H1][H2], mid_bias[H2], out[H2], out_bias; } Net;
typedef struct { int n; int16_t at[MAX_ON]; float v[MAX_ON]; } Features;

void features(const Day *d, int pending, Features *f);
float net_value(const Net *n, const Features *f);
void net_random(Net *n, uint64_t seed);

int plans(const Day *d, Plan *list);
void plan_do(Day *d, const Plan *p);
typedef struct { int rollouts, width; float noise; int early; } Skill;
int choose(const Day *d, const Net *net, const Skill *s, uint64_t *rng, Plan *best);
int rank(const Day *d, const Net *net, Plan *list);
double plan_worth(const Day *d, const Net *net, const Plan *p, int rollouts, uint64_t seed);
int play_out(Day *d, const Net *net, float noise, uint64_t *rng);

typedef struct Trainer Trainer;
typedef struct { int generation; long games, positions; double loss, seconds; } TrainStats;
Trainer *trainer_new(const Net *start, int threads, uint64_t seed);
void trainer_free(Trainer *t);
void trainer_play(Trainer *t, int games, float noise, int low, int high);
void trainer_add(Trainer *t, int level, uint64_t seed, const Action *acts, int n);
void trainer_learn(Trainer *t, long samples, float rate, TrainStats *s);
const Net *trainer_net(const Trainer *t);
double takings(const Net *net, const Skill *s, int level, int days, uint64_t seed, int threads);

typedef struct { uint8_t cell[CELLS]; uint64_t box; } Table;
int table_drag(Table *t, int a, int b);
int table_goal(const Table *t, int goal);
int table_solve(const Table *t, int goal, Action *line);
void table_plain(Table *t);

typedef struct DB DB;
typedef struct Stmt Stmt;
DB *db_open(const char *path);
void db_close(DB *db);
int db_exec(DB *db, const char *sql);
Stmt *db_prepare(DB *db, const char *sql);
void bind_int(Stmt *s, int i, long long v);
void bind_real(Stmt *s, int i, double v);
void bind_text(Stmt *s, int i, const char *v);
void bind_blob(Stmt *s, int i, const void *v, int n);
int db_step(Stmt *s);
void db_finish(Stmt *s);
long long col_int(Stmt *s, int i);
double col_real(Stmt *s, int i);
const char *col_text(Stmt *s, int i);
const void *col_blob(Stmt *s, int i, int *n);
int col_count(Stmt *s);
const char *col_name(Stmt *s, int i);
int col_type(Stmt *s, int i);
long db_last_id(DB *db);
long db_int(DB *db, const char *sql);

int brain_schema(DB *db);
int player_schema(DB *db);
int db_attach(DB *db, const char *name, const char *path);
int db_import(DB *db, const char *name, const void *bytes, long n, int readonly);
void *db_export(DB *db, long *n);
void db_release(void *p);
void bind_net(Stmt *s, int i, const Net *n);
int col_net(Stmt *s, int i, Net *n);
int net_save(DB *db, int id, const Net *n, const TrainStats *s, double rating);
int net_load(DB *db, int id, Net *n);

void course_build(DB *db);
int course_check(DB *db);
int words_load(DB *db, const char *path);

void api_init(DB *db, int threads);
const char *api(const char *path, const char *query, int *changed);
int serve(const char *web, int port, int open_browser);

#endif
