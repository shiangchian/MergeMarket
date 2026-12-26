#include "market.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { APPRENTICE = 11, NEED_PUZZLES = 3, FIRST_LESSON = 1, STUDY_DAYS = 40, LONG = 1500 };

static DB *db;
static int threads;
static char *out;
static size_t used, space;
static const char *args;
static int dirty;
static Net *nets[128];
static uint64_t entropy;

static void put(const char *f, ...) {
    va_list a;
    for (;;) {
        va_start(a, f);
        int n = vsnprintf(out + used, space - used, f, a);
        va_end(a);
        if (used + (size_t)n + 1 <= space) { used += (size_t)n; return; }
        space = (space + (size_t)n) * 2 + 4096;
        out = realloc(out, space);
    }
}
static void put_text(const char *s) {
    put("\"");
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') put("\\%c", *s);
        else if (*s == '\n') put("\\n");
        else if ((unsigned char)*s < 32) put(" ");
        else put("%c", *s);
    }
    put("\"");
}
static void fail(const char *why) {
    used = 0;
    put("{\"error\":");
    put_text(why);
    put("}");
}

static const char *arg(const char *name) {
    size_t n = strlen(name);
    for (const char *p = args; p && *p; ) {
        if (!strncmp(p, name, n) && p[n] == '=') return p + n + 1;
        p = strchr(p, '&');
        if (p) p++;
    }
    return 0;
}
static long num(const char *name, long otherwise) {
    const char *p = arg(name);
    return p ? strtol(p, 0, 10) : otherwise;
}

static void run(const char *sql, int n, ...) {
    Stmt *s = db_prepare(db, sql);
    va_list a;
    va_start(a, n);
    for (int i = 0; i < n; i++) bind_int(s, i + 1, va_arg(a, long));
    va_end(a);
    db_step(s);
    db_finish(s);
    dirty = 1;
}
static long ask(const char *sql, int n, ...) {
    Stmt *s = db_prepare(db, sql);
    va_list a;
    va_start(a, n);
    for (int i = 0; i < n; i++) bind_int(s, i + 1, va_arg(a, long));
    va_end(a);
    long v = db_step(s) ? (long)col_int(s, 0) : 0;
    db_finish(s);
    return v;
}

static const Net *net_of(int generation) {
    if (generation < 0 || generation >= 128) return 0;
    if (!nets[generation]) {
        Net *n = malloc(sizeof *n);
        if (!net_load(db, generation, n)) { free(n); return 0; }
        nets[generation] = n;
    }
    return nets[generation];
}
static const Net *best_net(void) { return net_of((int)ask("SELECT max(generation) FROM levels", 0)); }

static Net *own_net;
static int own_generation = -1;
static const Net *apprentice_net(void) {
    int g = (int)ask("SELECT coalesce(max(generation), 0) FROM apprentice", 0);
    if (g == own_generation) return own_net;
    if (!own_net) own_net = malloc(sizeof *own_net);
    *own_net = *net_of(FIRST_LESSON);
    if (g) {
        Stmt *s = db_prepare(db, "SELECT weights FROM apprentice WHERE generation = ?");
        bind_int(s, 1, g);
        if (db_step(s)) col_net(s, 0, own_net);
        db_finish(s);
    }
    own_generation = g;
    return own_net;
}

typedef struct {
    long id;
    int level, hints, undos, won, ended, free, plies, count;
    uint64_t seed;
    Day day;
    Action acts[LONG];
} Shift;
static Shift mine, theirs;

static int load_shift(long id, int who, Shift *s) {
    if (s->id == id && id && !s->ended) return 1;
    memset(s, 0, sizeof *s);
    Stmt *q = db_prepare(db, "SELECT level, seed, hints, undos, coalesce(won, -1), ended_at IS NOT NULL, free FROM days WHERE id = ?");
    bind_int(q, 1, id);
    int ok = db_step(q);
    if (ok) {
        s->level = (int)col_int(q, 0);
        s->seed = strtoull(col_text(q, 1), 0, 10);
        s->hints = (int)col_int(q, 2);
        s->undos = (int)col_int(q, 3);
        s->won = (int)col_int(q, 4);
        s->ended = (int)col_int(q, 5);
        s->free = (int)col_int(q, 6);
    }
    db_finish(q);
    if (!ok) return 0;
    s->id = id;
    day_start(&s->day, s->level, s->seed);
    q = db_prepare(db, "SELECT kind, a, b FROM actions WHERE day = ? AND who = ? ORDER BY ply");
    bind_int(q, 1, id);
    bind_int(q, 2, who);
    while (db_step(q) && s->plies < LONG) {
        Action a = { (uint8_t)col_int(q, 0), (uint8_t)col_int(q, 1), (uint8_t)col_int(q, 2) };
        day_act(&s->day, a);
        s->acts[s->plies++] = a;
    }
    db_finish(q);
    return 1;
}
static void note_action(Shift *s, int who, Action a) {
    run("INSERT OR REPLACE INTO actions(day, who, ply, kind, a, b, coins) VALUES(?,?,?,?,?,?,?)", 7, s->id, (long)who, (long)s->plies, (long)a.kind, (long)a.a, (long)a.b, (long)s->day.coins);
    s->acts[s->plies++] = a;
}

static void put_day(const Day *d) {
    const Rules *r = &RULES[d->level];
    put("\"level\":%d,\"stock\":%d,\"taps\":%d,\"coins\":%d,\"served\":%d,\"left\":%d,\"over\":%d,\"stuck\":%d,\"cells\":[", d->level, d->stock, d->taps, d->coins, d->served, d->left, d->over, day_stuck(d));
    for (int c = 0; c < CELLS; c++) put(c ? ",%d" : "%d", d->cell[c]);
    put("],\"boxes\":[");
    for (int c = 0, first = 1; c < CELLS; c++) if (boxed(d, c)) { put(first ? "%d" : ",%d", c); first = 0; }
    put("],\"crates\":[");
    for (int k = 0; k < r->crates; k++) put("%s{\"first\":%d,\"second\":%d}", k ? "," : "", kind_at(r->first[k], 1), r->mix[k] ? kind_at(r->second[k], 1) : 0);
    put("],\"orders\":[");
    for (int i = 0; i < SLOTS; i++) {
        const Order *o = &d->slot[i];
        put("%s{\"need\":[", i ? "," : "");
        for (int j = 0; j < o->n; j++) put(j ? ",%d" : "%d", o->need[j]);
        put("],\"price\":%d,\"wait\":%d,\"ready\":%d,\"face\":%d}", o->price, o->patience, day_can_serve(d, i), (int)((d->seed >> 7) % 97 + (uint64_t)(o->price * 7 + o->need[0] * 5)) % 12);
    }
    put("]");
}
static void put_shift(const Shift *s) {
    put("{\"id\":%ld,\"hints\":%d,\"undos\":%d,\"won\":%d,\"ended\":%d,\"free\":%d,\"plies\":%d,", s->id, s->hints, s->undos, s->won, s->ended, s->free, s->plies);
    put_day(&s->day);
    put(",\"neighbor\":{\"coins\":%d,\"taps\":%d,\"served\":%d,\"over\":%d}}", theirs.day.coins, theirs.day.taps, theirs.day.served, theirs.day.over);
}

static int assisted(const Shift *s) { return s->hints || s->undos; }
static int unlocked(int level) {
    return level == 1 || level == APPRENTICE || (level > 1 && level <= LEVELS && ask("SELECT passed_at IS NOT NULL FROM progress WHERE level = ?", 1, (long)(level - 1)));
}
static void settle(void) {
    if (mine.ended || !mine.day.over || !theirs.day.over) return;
    int won = mine.day.coins > theirs.day.coins ? 1 : mine.day.coins == theirs.day.coins ? 2 : 0;
    mine.won = theirs.won = won;
    run("UPDATE days SET coins = ?, neighbor = ?, won = ?, ended_at = CURRENT_TIMESTAMP WHERE id = ?", 4, (long)mine.day.coins, (long)theirs.day.coins, (long)won, mine.id);
    mine.ended = 1;
    if (mine.free) return;
    if (won == 1) run("UPDATE progress SET wins = wins + 1 WHERE level = ?", 1, (long)mine.level);
    if (won == 0) run("UPDATE progress SET losses = losses + 1 WHERE level = ?", 1, (long)mine.level);
    if (won == 1 && !assisted(&mine)) run("UPDATE progress SET passed_at = coalesce(passed_at, CURRENT_TIMESTAMP) WHERE level = ?", 1, (long)mine.level);
}

static void state(void) {
    put("{\"need\":%d,\"levels\":[", NEED_PUZZLES);
    Stmt *s = db_prepare(db,
        "SELECT l.id, l.name, l.skill, l.about, l.takings, l.generation, p.lesson, p.wins, p.losses, p.passed_at IS NOT NULL,"
        " (SELECT count(DISTINCT puzzle) FROM attempts WHERE level = l.id AND ok = 1), (SELECT count(*) FROM puzzles WHERE level = l.id),"
        " (SELECT count(*) FROM lessons WHERE level = l.id)"
        " FROM levels l JOIN progress p ON p.level = l.id ORDER BY l.id");
    int open = 1, current = LEVELS;
    for (int i = 0; db_step(s); i++) {
        put("%s{\"id\":%lld,\"name\":", i ? "," : "", col_int(s, 0));
        put_text(col_text(s, 1));
        put(",\"skill\":");
        put_text(col_text(s, 2));
        put(",\"about\":");
        put_text(col_text(s, 3));
        int passed = (int)col_int(s, 9);
        put(",\"takings\":%.0f,\"generation\":%lld,\"lesson\":%lld,\"wins\":%lld,\"losses\":%lld,\"passed\":%d,\"solved\":%lld,\"puzzles\":%lld,\"steps\":%lld,\"open\":%d,\"stock\":%d}",
            col_real(s, 4), col_int(s, 5), col_int(s, 6), col_int(s, 7), col_int(s, 8), passed, col_int(s, 10), col_int(s, 11), col_int(s, 12), open, RULES[i + 1].stock);
        if (open && !passed && current == LEVELS) current = i + 1;
        open = passed;
    }
    db_finish(s);
    put("],\"current\":%d,\"next\":%ld,\"unfinished\":%ld", current,
        ask("SELECT coalesce((SELECT min(level + (won = 1), 10) FROM days WHERE free = 1 AND ended_at IS NOT NULL ORDER BY id DESC LIMIT 1), ?)", 1, (long)current),
        ask("SELECT id FROM days WHERE ended_at IS NULL ORDER BY id DESC LIMIT 1", 0));
    put(",\"apprentice\":{\"generation\":%ld,\"wins\":%ld,\"losses\":%ld,\"waiting\":%ld}}",
        ask("SELECT coalesce(max(generation), 0) FROM apprentice", 0), ask("SELECT count(*) FROM days WHERE level = 11 AND won = 1", 0),
        ask("SELECT count(*) FROM days WHERE level = 11 AND won = 0", 0), ask("SELECT count(*) FROM days WHERE level = 11 AND learned = 0 AND ended_at IS NOT NULL", 0));
}

static void items(void) {
    Stmt *s = db_prepare(db, "SELECT i.id, i.name, i.tier, i.worth, i.sale, coalesce(a.made, 0), a.item IS NOT NULL FROM items i LEFT JOIN album a ON a.item = i.id ORDER BY i.id");
    put("[");
    for (int first = 1; db_step(s); first = 0) {
        put("%s{\"id\":%lld,\"name\":", first ? "" : ",", col_int(s, 0));
        put_text(col_text(s, 1));
        put(",\"tier\":%lld,\"worth\":%lld,\"sale\":%lld,\"made\":%lld,\"seen\":%lld}", col_int(s, 2), col_int(s, 3), col_int(s, 4), col_int(s, 5), col_int(s, 6));
    }
    db_finish(s);
    put("]");
}

static void lesson(void) {
    long level = num("level", 1);
    if (level < 1 || level > LEVELS || !unlocked((int)level)) { fail("This level is still locked."); return; }
    Stmt *s = db_prepare(db, "SELECT title, body, board, orders, stock, answer, reply FROM lessons WHERE level = ? ORDER BY step");
    bind_int(s, 1, level);
    put("{\"level\":%ld,\"steps\":[", level);
    static const char *KEYS[] = { "title", "body", "board", "orders", "stock", "answer", "reply" };
    for (int first = 1; db_step(s); first = 0) {
        put(first ? "{" : ",{");
        for (int i = 0; i < 7; i++) { put("%s\"%s\":", i ? "," : "", KEYS[i]); put_text(col_text(s, i)); }
        put("}");
    }
    db_finish(s);
    put("]}");
}
static void lesson_done(void) {
    long level = num("level", 0);
    if (!unlocked((int)level)) { fail("This level is still locked."); return; }
    run("UPDATE progress SET lesson = 1 WHERE level = ?", 1, level);
    put("{\"ok\":1}");
}

static void puzzles(void) {
    Stmt *s = db_prepare(db, "SELECT id, goal, length, EXISTS(SELECT 1 FROM attempts a WHERE a.puzzle = p.id AND a.ok = 1) FROM puzzles p WHERE level = ? ORDER BY length, id");
    bind_int(s, 1, num("level", 1));
    put("[");
    for (int first = 1; db_step(s); first = 0) put("%s{\"id\":%lld,\"goal\":%lld,\"length\":%lld,\"done\":%lld}", first ? "" : ",", col_int(s, 0), col_int(s, 1), col_int(s, 2), col_int(s, 3));
    db_finish(s);
    put("]");
}
typedef struct { long id; int level, goal, length; Table t; char answer[400]; } Puzzle;
static int load_puzzle(long id, Puzzle *p) {
    memset(p, 0, sizeof *p);
    Stmt *s = db_prepare(db, "SELECT level, goal, length, board, solution FROM puzzles WHERE id = ?");
    bind_int(s, 1, id);
    int ok = db_step(s);
    if (ok) {
        p->id = id;
        p->level = (int)col_int(s, 0);
        p->goal = (int)col_int(s, 1);
        p->length = (int)col_int(s, 2);
        for (const char *q = col_text(s, 3); *q; ) {
            int c, k, b, n = 0;
            if (sscanf(q, "%d:%d:%d%n", &c, &k, &b, &n) != 3) break;
            p->t.cell[c] = (uint8_t)k;
            if (b) p->t.box |= 1ull << c;
            q += n;
            if (*q == ',') q++;
        }
        snprintf(p->answer, sizeof p->answer, "%s", col_text(s, 4));
    }
    db_finish(s);
    return ok;
}
static int replay(Table *t, const char *line) {
    int n = 0;
    while (line && *line && *line != '&') {
        int a, b, k = 0;
        if (sscanf(line, "%d.%d%n", &a, &b, &k) != 2 || !table_drag(t, a, b)) return -1;
        line += k;
        n++;
        if (*line == ',') line++;
    }
    return n;
}
static void put_table(const Table *t) {
    put("\"cells\":[");
    for (int c = 0; c < CELLS; c++) put(c ? ",%d" : "%d", t->cell[c]);
    put("],\"boxes\":[");
    for (int c = 0, first = 1; c < CELLS; c++) if (t->box >> c & 1) { put(first ? "%d" : ",%d", c); first = 0; }
    put("]");
}
static void puzzle(void) {
    Puzzle p;
    if (!load_puzzle(num("id", 0), &p)) { fail("That puzzle does not exist."); return; }
    put("{\"id\":%ld,\"level\":%d,\"goal\":%d,\"length\":%d,", p.id, p.level, p.goal, p.length);
    put_table(&p.t);
    put("}");
}
static void puzzle_move(void) {
    Puzzle p;
    if (!load_puzzle(num("id", 0), &p)) { fail("That puzzle does not exist."); return; }
    int n = replay(&p.t, arg("line"));
    if (n < 1) { fail("That does not merge."); return; }
    Action next[40];
    int won = table_goal(&p.t, p.goal), left = won ? 0 : table_solve(&p.t, p.goal, next);
    if (won || left < 0) {
        run("INSERT INTO attempts(puzzle, level, ok) VALUES(?,?,?)", 3, p.id, (long)p.level, (long)won);
    }
    put("{\"done\":%d,\"good\":%d,\"left\":%d,\"solved\":%ld,", won, won || left > 0, left, ask("SELECT count(DISTINCT puzzle) FROM attempts WHERE level = ? AND ok = 1", 1, (long)p.level));
    put_table(&p.t);
    put("}");
}
static void puzzle_hint(void) {
    Puzzle p;
    Action next[40];
    if (!load_puzzle(num("id", 0), &p)) { fail("That puzzle does not exist."); return; }
    if (replay(&p.t, arg("line")) < 0 || table_solve(&p.t, p.goal, next) < 1) { fail("There is no way from here. Take back a step."); return; }
    put("{\"from\":%d,\"to\":%d}", next[0].a, next[0].b);
}

static void new_day(void) {
    int level = (int)num("level", 1), direct = num("free", 0) == 1 && level <= LEVELS;
    if (level < 1 || level > APPRENTICE) { fail("Pick a level first."); return; }
    if (!direct && !unlocked(level)) { fail("Beat the level below to unlock this one."); return; }
    if (!direct && level <= LEVELS && !ask("SELECT lesson FROM progress WHERE level = ?", 1, (long)level)) { fail("Finish the lesson first."); return; }
    if (!direct && level <= LEVELS && ask("SELECT count(DISTINCT puzzle) FROM attempts WHERE level = ? AND ok = 1", 1, (long)level) < NEED_PUZZLES) { fail("Solve three puzzles first."); return; }
    run("DELETE FROM days WHERE ended_at IS NULL", 0);
    run("DELETE FROM actions WHERE day NOT IN (SELECT id FROM days ORDER BY id DESC LIMIT 60)", 0);
    char seed[32];
    snprintf(seed, sizeof seed, "%llu", (unsigned long long)rng_next(&entropy));
    Stmt *s = db_prepare(db, "INSERT INTO days(level, seed, free) VALUES(?,?,?)");
    bind_int(s, 1, level);
    bind_text(s, 2, seed);
    bind_int(s, 3, direct);
    db_step(s);
    db_finish(s);
    dirty = 1;
    long id = db_last_id(db);
    mine.id = theirs.id = 0;
    load_shift(id, 0, &mine);
    load_shift(id, 1, &theirs);
    put_shift(&mine);
}
static int open_day(void) {
    long id = num("id", 0);
    if (!load_shift(id, 0, &mine) || !load_shift(id, 1, &theirs)) { fail("That day does not exist."); return 0; }
    return 1;
}
static void day(void) { if (open_day()) put_shift(&mine); }

static void act(void) {
    if (!open_day()) return;
    if (mine.day.over || mine.ended) { fail("This day is over."); return; }
    Action a = { (uint8_t)num("kind", 9), (uint8_t)num("a", 0), (uint8_t)num("b", 0) };
    Day before = mine.day;
    if (mine.plies >= LONG - 1 || !day_act(&mine.day, a)) {
        fail(a.kind == TAP ? (before.stock < 1 ? "Your stock is empty." : "The table is full.") : a.kind == SERVE ? "You do not have everything for this order yet." : "Those two do not merge.");
        return;
    }
    note_action(&mine, 0, a);
    if (a.kind == DRAG && before.cell[a.b] && is_item(mine.day.cell[a.b])) run("INSERT INTO album(item) VALUES(?) ON CONFLICT(item) DO UPDATE SET made = made + 1", 1, (long)mine.day.cell[a.b]);
    if (a.kind == TAP) for (int c = 0; c < CELLS; c++) if (!before.cell[c] && mine.day.cell[c] && mine.day.cell[c] < CRATE) run("INSERT INTO album(item, made) VALUES(?, 0) ON CONFLICT(item) DO NOTHING", 1, (long)mine.day.cell[c]);
    settle();
    put_shift(&mine);
}
static void undo(void) {
    if (!open_day()) return;
    if (mine.ended || mine.day.over || !mine.plies) { fail("There is nothing to take back."); return; }
    run("DELETE FROM actions WHERE day = ? AND who = 0 AND ply = ?", 2, mine.id, (long)(mine.plies - 1));
    run("UPDATE days SET undos = undos + 1 WHERE id = ?", 1, mine.id);
    long id = mine.id;
    mine.id = 0;
    load_shift(id, 0, &mine);
    put_shift(&mine);
}

static void neighbor(void) {
    if (!open_day()) return;
    if (mine.ended) { put_shift(&mine); return; }
    int level = mine.level;
    Skill k = { 0, 1, 0.04f, 0 };
    const Net *net = 0;
    if (level == APPRENTICE) net = apprentice_net();
    else {
        Stmt *s = db_prepare(db, "SELECT generation, rollouts, width, noise, early FROM levels WHERE id = ?");
        bind_int(s, 1, level);
        if (db_step(s)) { net = net_of((int)col_int(s, 0)); k = (Skill){ (int)col_int(s, 1), (int)col_int(s, 2), (float)col_real(s, 3), (int)col_int(s, 4) }; }
        db_finish(s);
    }
    if (!net) net = best_net();
    double begin = now_seconds();
    while (!theirs.day.over && (mine.day.over || theirs.day.taps < mine.day.taps + (int)num("ahead", 0)) && now_seconds() - begin < 0.12) {
        Plan p;
        uint64_t rng = mine.seed ^ 0x9e3779b9ull * (uint64_t)(theirs.plies + 1);
        rng_next(&rng);
        choose(&theirs.day, net, &k, &rng, &p);
        for (int i = 0; i < p.n && theirs.plies < LONG - 1; i++) if (day_act(&theirs.day, p.act[i])) note_action(&theirs, 1, p.act[i]);
        if (theirs.plies >= LONG - 3) { Action end = { FINISH, 0, 0 }; day_act(&theirs.day, end); note_action(&theirs, 1, end); }
    }
    settle();
    put_shift(&mine);
}

static void hint(void) {
    if (!open_day()) return;
    if (mine.day.over) { fail("This day is over."); return; }
    Plan p;
    Skill k = { 10, 4, 0, 0 };
    uint64_t rng = mine.seed ^ (uint64_t)(mine.plies * 31 + 7);
    choose(&mine.day, best_net(), &k, &rng, &p);
    run("UPDATE days SET hints = hints + 1 WHERE id = ?", 1, mine.id);
    mine.hints++;
    put("{\"hints\":%d,\"acts\":[", mine.hints);
    for (int i = 0; i < p.n; i++) put("%s{\"kind\":%d,\"a\":%d,\"b\":%d}", i ? "," : "", p.act[i].kind, p.act[i].a, p.act[i].b);
    put("]}");
}

static void days(void) {
    Stmt *s = db_prepare(db, "SELECT id, level, coins, neighbor, won, hints, undos, started_at FROM days WHERE ended_at IS NOT NULL ORDER BY id DESC LIMIT 200");
    put("[");
    for (int first = 1; db_step(s); first = 0) {
        put("%s{\"id\":%lld,\"level\":%lld,\"coins\":%lld,\"neighbor\":%lld,\"won\":%lld,\"help\":%d,\"at\":", first ? "" : ",", col_int(s, 0), col_int(s, 1), col_int(s, 2), col_int(s, 3), col_int(s, 4), col_int(s, 5) + col_int(s, 6) > 0);
        put_text(col_text(s, 7));
        put("}");
    }
    db_finish(s);
    put("]");
}

static float value_of(const Day *d, const Net *net, Action a) {
    Plan list[MAX_PLANS], p = { { a, a }, 1, 0 };
    int n = plans(d, list);
    (void)n;
    Day e = *d;
    Features f;
    e.unseen = 1;
    if (a.kind == TAP) {
        e.stock--;
        for (int i = 0; i < SLOTS; i++) if (e.slot[i].n && e.slot[i].patience > 0 && !--e.slot[i].patience) memset(&e.slot[i], 0, sizeof(Order));
        features(&e, a.a, &f);
        return net_value(net, &f);
    }
    plan_do(&e, &p);
    float gain = (float)(e.coins - d->coins) * 0.01f;
    if (e.over) return gain;
    features(&e, -1, &f);
    return gain + net_value(net, &f);
}
static void review(void) {
    if (!open_day()) return;
    if (!mine.ended) { fail("Finish the day before reviewing it."); return; }
    const Net *net = best_net();
    int ply = (int)num("ply", 0);
    double begin = now_seconds();
    Day d;
    day_start(&d, mine.level, mine.seed);
    for (int i = 0; i < ply && i < mine.plies; i++) day_act(&d, mine.acts[i]);
    for (; ply < mine.plies && now_seconds() - begin < 0.1; ply++) {
        Action a = mine.acts[ply];
        int quiet = a.kind == DRAG && !d.cell[a.b];
        double lost = 0;
        Plan list[MAX_PLANS];
        if (!quiet) {
            int n = rank(&d, net, list);
            lost = n ? 100.0 * (list[0].value - value_of(&d, net, a)) : 0;
            if (lost > 12) {
                Plan p = { { a, a }, 1, 0 };
                double top = plan_worth(&d, net, &list[0], 12, mine.seed + (uint64_t)ply), own = plan_worth(&d, net, &p, 12, mine.seed + (uint64_t)ply);
                lost = top - own;
            } else lost = 0;
        }
        if (lost > 0) {
            char better[60], *q = better;
            for (int i = 0; i < list[0].n; i++) q += sprintf(q, "%s%d.%d.%d", i ? "," : "", list[0].act[i].kind, list[0].act[i].a, list[0].act[i].b);
            Stmt *s = db_prepare(db, "UPDATE actions SET lost = ?, better = ? WHERE day = ? AND who = 0 AND ply = ?");
            bind_real(s, 1, lost);
            bind_text(s, 2, better);
            bind_int(s, 3, mine.id);
            bind_int(s, 4, ply);
            db_step(s);
            db_finish(s);
        }
        day_act(&d, a);
    }
    if (ply >= mine.plies) run("UPDATE days SET reviewed = 1 WHERE id = ?", 1, mine.id);
    dirty = 1;
    put("{\"ply\":%d,\"of\":%d}", ply, mine.plies);
}
static void put_line(int who) {
    Stmt *s = db_prepare(db, "SELECT kind, coins FROM actions WHERE day = ? AND who = ? ORDER BY ply");
    bind_int(s, 1, mine.id);
    bind_int(s, 2, who);
    long coins = 0;
    int tapped = 0;
    put("[");
    while (db_step(s)) { if (col_int(s, 0) == TAP) { put(tapped++ ? ",%ld" : "%ld", coins); } coins = (long)col_int(s, 1); }
    put(tapped ? ",%ld]" : "%ld]", coins);
    db_finish(s);
}
static void replay_day(void) {
    if (!open_day()) return;
    put("{\"reviewed\":%ld,\"mine\":", ask("SELECT reviewed FROM days WHERE id = ?", 1, mine.id));
    put_line(0);
    put(",\"theirs\":");
    put_line(1);
    put(",\"moments\":[");
    Stmt *s = db_prepare(db, "SELECT ply, kind, a, b, lost, better FROM actions WHERE day = ? AND who = 0 AND lost >= 10 ORDER BY lost DESC LIMIT 5");
    bind_int(s, 1, mine.id);
    for (int first = 1; db_step(s); first = 0) {
        put("%s{\"ply\":%lld,\"kind\":%lld,\"a\":%lld,\"b\":%lld,\"lost\":%.0f,\"better\":", first ? "" : ",", col_int(s, 0), col_int(s, 1), col_int(s, 2), col_int(s, 3), col_real(s, 4));
        put_text(col_text(s, 5));
        put("}");
    }
    db_finish(s);
    int ply = (int)num("ply", mine.plies);
    Day d;
    day_start(&d, mine.level, mine.seed);
    for (int i = 0; i < ply && i < mine.plies; i++) day_act(&d, mine.acts[i]);
    put("],\"day\":{");
    put_day(&d);
    put("},\"shift\":");
    put_shift(&mine);
    put("}");
}

static void engine(void) {
    Stmt *s = db_prepare(db, "SELECT id, days, seconds, rating, weights IS NOT NULL FROM generations ORDER BY id");
    put("{\"generations\":[");
    for (int first = 1; db_step(s); first = 0) put("%s{\"id\":%lld,\"days\":%lld,\"seconds\":%.0f,\"rating\":%.0f,\"kept\":%lld}", first ? "" : ",", col_int(s, 0), col_int(s, 1), col_real(s, 2), col_real(s, 3), col_int(s, 4));
    db_finish(s);
    put("],\"apprentice\":[");
    s = db_prepare(db, "SELECT generation, days, score FROM apprentice ORDER BY generation");
    for (int first = 1; db_step(s); first = 0) put("%s{\"id\":%lld,\"days\":%lld,\"score\":%.0f}", first ? "" : ",", col_int(s, 0), col_int(s, 1), col_real(s, 2));
    db_finish(s);
    put("]}");
}

static Day shown;
static int shown_generation;
static uint64_t shown_rng;
static void watch(void) {
    int g = (int)num("generation", 0);
    if (!net_of(g)) { fail("No memory was kept from this generation."); return; }
    shown_generation = g;
    shown_rng = rng_next(&entropy);
    day_start(&shown, 7, rng_next(&entropy));
    put("{");
    put_day(&shown);
    put("}");
}
static void watch_step(void) {
    const Net *net = net_of(shown_generation);
    if (!net || shown.level == 0) { fail("Start the day again."); return; }
    Plan p = { 0 };
    Skill k = { 0, 1, 0, 0 };
    if (!shown.over) { choose(&shown, net, &k, &shown_rng, &p); plan_do(&shown, &p); }
    put("{\"acts\":[");
    for (int i = 0; i < p.n; i++) put("%s{\"kind\":%d,\"a\":%d,\"b\":%d}", i ? "," : "", p.act[i].kind, p.act[i].a, p.act[i].b);
    put("],");
    put_day(&shown);
    put("}");
}

static Trainer *lab;
static Net *before;
static void study(void) {
    enum { ROUNDS = 8 };
    int step = (int)num("step", 0);
    if (!step) {
        long days = ask("SELECT count(*) FROM days WHERE level = 11 AND learned = 0 AND ended_at IS NOT NULL", 0);
        if (!days) { fail("Play a day against the apprentice first."); return; }
        if (lab) trainer_free(lab);
        if (!before) before = malloc(sizeof *before);
        *before = *apprentice_net();
        lab = trainer_new(before, 1, rng_next(&entropy));
        long ids[40];
        int n = 0;
        Stmt *s = db_prepare(db, "SELECT id FROM days WHERE level = 11 AND ended_at IS NOT NULL ORDER BY id DESC LIMIT 40");
        while (db_step(s) && n < 40) ids[n++] = (long)col_int(s, 0);
        db_finish(s);
        for (int i = 0; i < n; i++) {
            mine.id = 0;
            if (load_shift(ids[i], 0, &mine)) trainer_add(lab, mine.level, mine.seed, mine.acts, mine.plies);
        }
        mine.id = 0;
        put("{\"step\":1,\"of\":%d}", ROUNDS + 2);
        return;
    }
    if (!lab) { fail("Start the training again."); return; }
    if (step <= ROUNDS) {
        trainer_play(lab, 45, 0.05f, APPRENTICE, APPRENTICE);
        trainer_learn(lab, 6000, 0.0007f, 0);
        put("{\"step\":%d,\"of\":%d}", step + 1, ROUNDS + 2);
        return;
    }
    Skill k = { 0, 1, 0.04f, 0 };
    double now = takings(trainer_net(lab), &k, APPRENTICE, STUDY_DAYS * 2, 17, threads), then = takings(before, &k, APPRENTICE, STUDY_DAYS * 2, 17, threads);
    long g = ask("SELECT coalesce(max(generation), 0) FROM apprentice", 0) + 1, days = ask("SELECT count(*) FROM days WHERE level = 11 AND ended_at IS NOT NULL", 0);
    int better = now >= then;
    Stmt *s = db_prepare(db, "INSERT INTO apprentice(generation, days, score, weights) VALUES(?,?,?,?)");
    bind_int(s, 1, g);
    bind_int(s, 2, days);
    bind_real(s, 3, better ? now : then);
    bind_net(s, 4, better ? trainer_net(lab) : before);
    db_step(s);
    db_finish(s);
    run("UPDATE apprentice SET weights = NULL WHERE generation < ?", 1, g);
    run("UPDATE days SET learned = 1 WHERE level = 11 AND ended_at IS NOT NULL", 0);
    trainer_free(lab);
    lab = 0;
    put("{\"step\":%d,\"of\":%d,\"done\":1,\"generation\":%ld,\"now\":%.0f,\"then\":%.0f}", ROUNDS + 2, ROUNDS + 2, g, better ? now : then, then);
}

static const char *TABLES[] = { "progress", "attempts", "days", "actions", "album", "apprentice", "vocabulary", "levels", "items", "lessons", "puzzles", "generations", "dictionary" };
enum { TABLE_COUNT = sizeof TABLES / sizeof *TABLES, YOURS = 7 };

static void data(void) {
    put("[");
    for (int i = 0; i < TABLE_COUNT; i++) {
        char sql[80];
        snprintf(sql, sizeof sql, "SELECT count(*) FROM %s", TABLES[i]);
        put("%s{\"name\":\"%s\",\"rows\":%ld,\"yours\":%d}", i ? "," : "", TABLES[i], db_int(db, sql), i < YOURS);
    }
    put("]");
}
static void rows(void) {
    int t = (int)num("table", 0);
    long from = num("from", 0);
    if (t < 0 || t >= TABLE_COUNT || from < 0) { fail("There is no such table."); return; }
    char sql[160];
    snprintf(sql, sizeof sql, "SELECT * FROM %s ORDER BY rowid %s LIMIT 25 OFFSET ?", TABLES[t], t >= 1 && t < YOURS ? "DESC" : "");
    Stmt *s = db_prepare(db, sql);
    bind_int(s, 1, from);
    int n = col_count(s);
    put("{\"columns\":[");
    for (int i = 0; i < n; i++) put("%s\"%s\"", i ? "," : "", col_name(s, i));
    put("],\"rows\":[");
    for (int first = 1; db_step(s); first = 0) {
        put(first ? "[" : ",[");
        for (int i = 0; i < n; i++) {
            int type = col_type(s, i), len;
            if (i) put(",");
            if (type == 1) put("%lld", col_int(s, i));
            else if (type == 2) put("%.4g", col_real(s, i));
            else if (type == 3) put_text(col_text(s, i));
            else if (type == 4) { col_blob(s, i, &len); put("\"%d KB of weights\"", len / 1024); }
            else put("null");
        }
        put("]");
    }
    db_finish(s);
    put("]}");
}

static void dictionary(void) {
    Stmt *s = db_prepare(db, "SELECT word, sound, part, meaning, note, example, translation, forms FROM dictionary ORDER BY word");
    put("[");
    for (int first = 1; db_step(s); first = 0) {
        put(first ? "[" : ",[");
        for (int i = 0; i < 8; i++) { if (i) put(","); put_text(col_text(s, i)); }
        put("]");
    }
    db_finish(s);
    put("]");
}
static void vocabulary(void) {
    Stmt *s = db_prepare(db, "SELECT word, times FROM vocabulary ORDER BY at DESC, rowid DESC");
    put("[");
    for (int first = 1; db_step(s); first = 0) {
        put(first ? "{\"word\":" : ",{\"word\":");
        put_text(col_text(s, 0));
        put(",\"times\":%lld}", col_int(s, 1));
    }
    db_finish(s);
    put("]");
}
static void look_up(void) {
    char word[40];
    const char *p = arg("word");
    size_t n = 0;
    while (p && ((*p >= 'a' && *p <= 'z') || *p == '+') && n < sizeof word - 1) { word[n++] = *p == '+' ? ' ' : *p; p++; }
    word[n] = 0;
    Stmt *s = db_prepare(db, "SELECT 1 FROM dictionary WHERE word = ?");
    bind_text(s, 1, word);
    int known = db_step(s);
    db_finish(s);
    if (!known) { fail("That word is not in the dictionary."); return; }
    s = db_prepare(db, "INSERT INTO vocabulary(word) VALUES(?) ON CONFLICT(word) DO UPDATE SET times = times + 1, at = CURRENT_TIMESTAMP");
    bind_text(s, 1, word);
    db_step(s);
    db_finish(s);
    dirty = 1;
    put("{\"ok\":1}");
}

static void reset(void) {
    db_exec(db, "DELETE FROM actions; DELETE FROM days; DELETE FROM attempts; DELETE FROM album; DELETE FROM apprentice; DELETE FROM vocabulary;"
                "UPDATE progress SET lesson = 0, wins = 0, losses = 0, passed_at = NULL");
    own_generation = -1;
    mine.id = theirs.id = 0;
    dirty = 1;
    put("{\"ok\":1}");
}

void api_init(DB *database, int use_threads) {
    db = database;
    threads = use_threads;
    player_schema(db);
    db_exec(db, "INSERT OR IGNORE INTO progress(level) VALUES(1),(2),(3),(4),(5),(6),(7),(8),(9),(10)");
    entropy = (uint64_t)(now_seconds() * 1e9) ^ 0x51ed270b7f4a7c15ull;
    Stmt *s = db_prepare(db, "SELECT random()");
    if (db_step(s)) entropy ^= (uint64_t)col_int(s, 0);
    db_finish(s);
}

const char *api(const char *path, const char *query, int *changed) {
    static const struct { const char *name; void (*f)(void); } routes[] = {
        { "state", state }, { "items", items }, { "lesson", lesson }, { "lesson_done", lesson_done }, { "puzzles", puzzles }, { "puzzle", puzzle },
        { "puzzle_move", puzzle_move }, { "puzzle_hint", puzzle_hint }, { "new_day", new_day }, { "day", day }, { "act", act }, { "undo", undo },
        { "neighbor", neighbor }, { "hint", hint }, { "days", days }, { "review", review }, { "replay", replay_day }, { "engine", engine },
        { "watch", watch }, { "watch_step", watch_step }, { "study", study }, { "data", data }, { "rows", rows },
        { "dictionary", dictionary }, { "vocabulary", vocabulary }, { "look_up", look_up }, { "reset", reset },
    };
    used = 0;
    dirty = 0;
    args = query ? query : "";
    if (!out) { space = 1 << 16; out = malloc(space); }
    out[0] = 0;
    size_t i = 0, n = sizeof routes / sizeof *routes;
    while (i < n && strcmp(routes[i].name, path)) i++;
    if (i < n) routes[i].f(); else fail("Unknown request.");
    if (changed) *changed = dirty;
    return out;
}
