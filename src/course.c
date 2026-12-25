#include "market.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const char *name, *skill, *about; int generation, rollouts, width; double noise; int early; } Level;
typedef struct { int level; const char *title, *body, *board, *orders; int stock; const char *answer, *reply; } Lesson;

static const Level PEOPLE[] = {
    { "Sleepy", "Merge two", "Half asleep. Closes long before the stock runs out.", 0, 0, 1, 0.50, 6 },
    { "Clumsy", "Open the boxes", "Forgets what the customers want, and goes home early.", 0, 0, 1, 0.35, 5 },
    { "Hasty", "Choose the crate", "Taps first and thinks later. Also leaves a little early.", 1, 0, 1, 0.30, 5 },
    { "Messy", "Keep some room", "Knows the goods, but the table is always full.", 2, 0, 1, 0.28, 4 },
    { "Tidy", "Mixed crates", "Keeps the table clean and serves the easy orders.", 6, 0, 1, 0.20, 2 },
    { "Punctual", "Watch the clock", "Never lets a good customer wait too long.", 10, 0, 1, 0.14, 0 },
    { "Thrifty", "Big merges", "Makes the most of every tap.", 12, 0, 1, 0.12, 0 },
    { "Clever", "Use the spice", "Saves the spice for the right moment.", 26, 0, 1, 0.01, 0 },
    { "Cunning", "Cut and plan", "Plans several orders at the same time.", 30, 0, 1, 0, 0 },
    { "Legend", "The whole market", "The last generation. It tries many possible days in its head before each tap.", 30, 8, 4, 0, 0 },
};

static const char *ITEMS[KINDS] = {
    "tea leaf", "tea bag", "cup of tea", "teapot", "milk tea", "bubble tea", "tea stand",
    "seed", "sprout", "flower", "mango", "juice", "shaved ice", "fruit stand",
    "rice", "bowl of rice", "rice ball", "sushi", "fried rice", "lunch box", "rice stand",
    "shell", "shrimp", "crab", "fish", "squid", "oyster omelet", "seafood stand",
    "wheat", "flour", "dough", "noodles", "dumplings", "steamed bun", "noodle stand",
};

static const Lesson LESSONS[] = {
    { 1, "Two make one", "Drag one tea leaf onto the other. Two of the same thing become the next thing.",
      "T1@14 T1@15", "", 0, "D14>15 D15>14", "A tea bag. Every pair makes something worth more." },
    { 1, "Tap the crate", "New goods come out of the crate. Each tap uses one from your stock. Tap it now.",
      "=0@32 T1@25", "", 3, "C0", "The goods land on the nearest empty space." },
    { 1, "Serve the customer", "This customer wants a cup of tea, and you have one. Tap the customer to serve it.",
      "T3@14 T1@21 =0@32", "T3:22", 5, "V0", "Coins! At the end of the day, the stall with more coins wins." },

    { 2, "A merge opens boxes", "When you merge, the boxes right next to that place open. Up, down, left and right count. Merge the two leaves.",
      "#T2@13 T1@14 T1@15 #T2@16", "", 0, "D14>15 D15>14", "The box next to the new tea bag is open, and there is one inside." },
    { 2, "The place matters", "The new item stays where you drop it. Only one of these two places is next to the box. Drag the other sprout there.",
      "F2@14 F2@15 #F3@16", "", 0, "D14>15", "The same merge on the other side opens nothing." },
    { 2, "Move first, then merge", "In the market you can move things to an empty space for free. Move one seed next to the box, so that the merge will open it.",
      "F1@26 F1@33 #T3@8", "", 0, "D26>14 D33>14 D26>7 D33>7 D26>9 D33>9 D26>2 D33>2", "Now the next merge lands beside the box." },

    { 3, "Count before you tap", "A step up always takes two. So the fourth item in a line needs eight of the first one. Look at what you already have, and count only what is missing.",
      "F3@13 F2@14 F1@15 =0@31 =1@34", "F4:44", 8, "", "" },
    { 3, "Tap with a reason", "The customer wants a mango. You have a flower, a sprout and a seed. Tap the crate that finishes it.",
      "F3@13 F2@14 F1@15 =0@31 =1@34", "F4:44", 8, "C1", "One more seed is enough. Three merges in a row make the mango." },

    { 4, "Room is worth coins", "Every item takes up a space. When the table is full, the crates cannot give you anything, and your day stops.",
      "T1@6 F2@7 R3@8 T2@12 F1@13 R1@14 T3@18 R2@19 F3@20 =0@30 =1@32 =2@35", "T4:44 F4:46 R4:42", 12, "", "" },
    { 4, "Merge to make room", "Two items become one, so every merge gives back a space. Find the pair on this table.",
      "T1@6 F2@7 R3@8 T2@12 F1@13 R1@14 T3@18 R3@19 F3@20 =0@30 =1@32 =2@35", "T4:44 F4:46 R4:42", 12, "D8>19 D19>8", "One space back, and sushi for a customer." },
    { 4, "Sell what nobody wants", "No one is asking for flour, and it is in the way. Tap it, then press Sell.",
      "W2@14 T3@13 F3@15 R3@20 =0@30 =1@32 =2@35", "T4:44 F4:46 R4:42", 6, "L14", "A few coins now, and a free space for something useful." },

    { 5, "Two goods in one crate", "The small mark on a crate shows what else it can give. Plan for both. A line you do not need today may be the next order.",
      "=0@30 =1@32 =2@35 T1@25 S1@26", "T3:21 S3:20", 10, "", "" },
    { 5, "Serve before you merge", "You have two cups of tea, and the customer wants one. If you merge them now, the order is gone. Serve first.",
      "T3@14 T3@15 =0@30 =1@32 =2@35", "T3:22 F4:46", 10, "V0", "Look at the orders before every big merge." },

    { 6, "Customers leave", "The number on an order is how many more taps this customer will wait. When it reaches zero, the customer walks away.",
      "=0@30 =1@32 =2@35 F2@14", "T3:22/9 F4:48/3", 12, "", "" },
    { 6, "First things first", "Both customers want a flower, and you have only one. You can still make another. Serve the one who is about to leave.",
      "F3@14 F2@20 F1@21 =0@30 =1@32 =2@35", "F3:20/12 F3:21/1", 12, "V1", "The other customer can wait until the next flower is ready." },

    { 7, "Big merges give taps back", "Make the fifth item in a line, or a later one, and two taps return to your stock. Merge the teapots.",
      "T4@14 T4@15 =0@30 =1@32 =2@35", "", 4, "D14>15 D15>14", "Milk tea, and two more taps." },
    { 7, "Orders for more than one", "Some customers want several things at once. They pay more than the same things one by one, but every part must be ready together.",
      "S3@14 W3@15 =0@30 =1@32 =2@35", "S3 W3:50/12", 12, "V0", "Two items, one order, and a better price." },

    { 8, "Spice fits everything", "Spice turns any item into the next one. Drag it onto the shrimp.",
      "+@14 S2@15", "", 0, "D14>15", "A crab, without a second shrimp." },
    { 8, "Save it for something big", "On a small item, spice saves you one tap. On a big one, it saves many. Use it where it is worth the most.",
      "+@14 T1@15 R2@20 S5@13", "", 0, "D14>13", "That squid would have needed sixteen more shells." },

    { 9, "One becomes two", "The knife cuts an item into two of the one before it. The customer wants a crab, and you only have a fish. Cut it.",
      "/@14 S4@15 =0@30 =1@32 =2@33 =3@35", "S3:21/8", 6, "D14>15", "Two crabs. One for the customer and one to keep." },
    { 9, "Plan two orders at once", "Look for orders that share a line. Goods left over from one can be the start of the next. The best tap helps more than one customer.",
      "T4@14 T2@15 F3@20 =0@30 =1@32 =2@33 =3@35", "T4 F4:100/20 T5:98/24 F3:21/15", 20, "", "" },

    { 10, "Everything together", "Before each tap, ask three things. Who leaves next? What is almost ready? Is there room?",
      "", "", 0, "", "" },
    { 10, "Learn from every loss", "Legend will beat you many times. After each day, open the review. It shows the moments that cost you the most, and what to do instead.",
      "", "", 0, "", "" },
};

static int code_of(const char *s) {
    if (*s == '+') return SPICE;
    if (*s == '/') return KNIFE;
    if (*s == '=') return CRATE + s[1] - '0';
    const char *p = strchr("TFRSW", *s);
    return p ? kind_at((int)(p - "TFRSW"), s[1] - '0') : 0;
}
static int line_of(const char *s) {
    static const char LINES[] = "TFRSW";
    for (int i = 0; i < CHAINS; i++) if (LINES[i] == *s) return kind_at(i, s[1] - '0');
    return 0;
}
static void board_text(const char *s, char *out) {
    char *p = out;
    *p = 0;
    while (*s) {
        int shut = *s == '#', kind;
        if (shut) s++;
        kind = *s == '@' ? 0 : line_of(s) ? line_of(s) : code_of(s);
        s = strchr(s, '@') + 1;
        p += sprintf(p, "%s%d:%d:%d", p == out ? "" : ",", atoi(s), kind, shut);
        while (*s && *s != ' ') s++;
        while (*s == ' ') s++;
    }
}
static void orders_text(const char *s, char *out) {
    char *p = out;
    *p = 0;
    int first = 1;
    while (*s) {
        if (*s == ' ') { s++; continue; }
        if (line_of(s) && s[1] >= '1' && s[1] <= '9') { p += sprintf(p, "%s%d", first ? "" : "+", line_of(s)); first = 0; s += 2; continue; }
        if (*s == ':') {
            char *end;
            long price = strtol(s + 1, &end, 10), wait = -1;
            if (*end == '/') wait = strtol(end + 1, &end, 10);
            p += sprintf(p, ":%ld:%ld,", price, wait);
            s = end;
            first = 1;
            continue;
        }
        s++;
    }
    if (p > out) p[-1] = 0;
}

static uint64_t table_hash(const Table *t) {
    uint64_t h = t->box * 0x9e3779b97f4a7c15ull;
    for (int c = 0; c < CELLS; c++) if (t->cell[c]) { h ^= (uint64_t)(c * 64 + t->cell[c] + 1) * 0xd6e8feb86659fd93ull; h = (h << 23 | h >> 41) * 0xa0761d6478bd642full; }
    return h ^ h >> 29;
}
enum { SEEN = 1 << 20, WORK = 400000 };
typedef struct { uint64_t *key; long work; int goal; Action line[40]; int length; } Solver;

static int drags(const Table *t, Action *list) {
    int n = 0;
    for (int a = 0; a < CELLS; a++) {
        int k = t->cell[a];
        if (!k || k >= CRATE || t->box >> a & 1) continue;
        for (int b = 0; b < CELLS; b++) {
            int o = t->cell[b];
            if (a == b || !o || t->box >> b & 1) continue;
            if (merge_kinds(k, o) || (k == KNIFE && is_item(o) && tier_of(o) > 1)) list[n++] = (Action){ DRAG, (uint8_t)a, (uint8_t)b };
        }
    }
    return n;
}
static int dig(Solver *s, const Table *t, int depth) {
    if (table_goal(t, s->goal)) { s->length = depth; return 1; }
    if (depth >= 40 || ++s->work > WORK) return 0;
    uint64_t h = table_hash(t) | 1;
    size_t i = h & (SEEN - 1);
    while (s->key[i]) { if (s->key[i] == h) return 0; i = (i + 1) & (SEEN - 1); }
    s->key[i] = h;
    Action list[600];
    int n = drags(t, list);
    for (int k = 0; k < n; k++) {
        Table u = *t;
        table_drag(&u, list[k].a, list[k].b);
        s->line[depth] = list[k];
        if (dig(s, &u, depth + 1)) return 1;
    }
    return 0;
}
int table_solve(const Table *t, int goal, Action *line) {
    static uint64_t *key;
    if (!key) key = malloc(sizeof(uint64_t) * SEEN);
    memset(key, 0, sizeof(uint64_t) * SEEN);
    Solver s = { .key = key, .goal = goal };
    int found = dig(&s, t, 0);
    if (line && found) memcpy(line, s.line, sizeof(Action) * (size_t)s.length);
    return found ? s.length : s.work > WORK ? -2 : -1;
}
static double luck(const Table *t, int goal, int tries, uint64_t *rng) {
    int won = 0;
    for (int i = 0; i < tries; i++) {
        Table u = *t;
        Action list[600];
        for (int step = 0; step < 60; step++) {
            if (table_goal(&u, goal)) { won++; break; }
            int n = drags(&u, list);
            if (!n) break;
            Action a = list[rng_next(rng) % (uint64_t)n];
            table_drag(&u, a.a, a.b);
        }
    }
    return (double)won / tries;
}

typedef struct { int tier, boxes, extra, tools; double low, high; } Shape;
static const Shape SHAPES[LEVELS + 1] = {
    { 0 }, { 3, 0, 2, 0, 0.9, 1.1 }, { 3, 4, 2, 0, 0.3, 0.75 }, { 4, 6, 2, 0, 0.12, 0.45 }, { 4, 8, 3, 0, 0.05, 0.22 }, { 4, 9, 4, 0, 0.02, 0.10 },
    { 5, 11, 3, 0, 0.008, 0.05 }, { 5, 12, 4, 0, 0.002, 0.02 }, { 5, 12, 4, 1, 0.001, 0.02 }, { 5, 13, 4, 2, 0.0005, 0.01 }, { 6, 17, 4, 2, 0, 0.002 },
};

static void scatter(Table *t, int kind, uint64_t *rng, int size) {
    for (;;) {
        int x = (int)(rng_next(rng) % (uint64_t)size), y = (int)(rng_next(rng) % (uint64_t)size), c = y * WIDE + x;
        if (t->cell[c]) continue;
        t->cell[c] = (uint8_t)kind;
        return;
    }
}
static int make_table(Table *t, int level, uint64_t *rng, int *goal) {
    const Shape *s = &SHAPES[level];
    int chain = (int)(rng_next(rng) % CHAINS), size = level <= 2 ? 4 : level <= 5 ? 5 : 6;
    int parts[64], n = 0;
    table_plain(t);
    *goal = kind_at(chain, s->tier);
    parts[n++] = s->tier;
    int cuts = level == 1 ? 1 + (int)(rng_next(rng) % 3) : s->tier + (int)(rng_next(rng) % 3) + (level >= 6);
    for (int i = 0; i < cuts; i++) {
        int k = (int)(rng_next(rng) % (uint64_t)n);
        for (int j = 0; j < n && parts[k] == 1; j++) k = (k + 1) % n;
        if (i == 0) k = 0;
        if (parts[k] == 1) break;
        parts[k]--;
        parts[n] = parts[k];
        n++;
    }
    if (s->tools >= 1 && rng_next(rng) % (s->tools == 1 ? 1 : 2) == 0) {
        int k = (int)(rng_next(rng) % (uint64_t)n);
        parts[k] = parts[--n];
        if (n < 1) return 0;
        scatter(t, SPICE, rng, size);
    }
    if (s->tools == 2) scatter(t, KNIFE, rng, size);
    for (int i = 0; i < n; i++) scatter(t, kind_at(chain, parts[i]), rng, size);
    for (int i = 0; i < s->extra; i++) {
        int other = (chain + 1 + (int)(rng_next(rng) % (CHAINS - 1))) % CHAINS, tier = 1 + (int)(rng_next(rng) % 3), pair = level == 1 ? 1 : 2;
        for (int j = 0; j < pair; j++) scatter(t, kind_at(other, tier), rng, size);
    }
    for (int i = 0; i < s->boxes; i++) {
        for (int tries = 0; tries < 40; tries++) {
            int c = (int)(rng_next(rng) % (uint64_t)size) * WIDE + (int)(rng_next(rng) % (uint64_t)size);
            if (t->box >> c & 1 || t->cell[c] == KNIFE) continue;
            if (!t->cell[c] && rng_next(rng) % 3) continue;
            t->box |= 1ull << c;
            break;
        }
    }
    return 1;
}
static void table_text(const Table *t, char *out) {
    char *p = out;
    *p = 0;
    for (int c = 0; c < CELLS; c++) if (t->cell[c] || t->box >> c & 1) p += sprintf(p, "%s%d:%d:%d", p == out ? "" : ",", c, t->cell[c], (int)(t->box >> c & 1));
}

static void build_puzzles(DB *db) {
    uint64_t rng = 20261226;
    for (int level = 1; level <= LEVELS; level++) {
        const Shape *s = &SHAPES[level];
        int made = 0, last[CHAINS] = { 0 };
        long tries = 0;
        while (made < 24 && tries < 4000000) {
            Table t;
            Action line[40];
            int goal;
            tries++;
            if (!make_table(&t, level, &rng, &goal) || table_goal(&t, goal)) continue;
            if (last[chain_of(goal)] >= 6) continue;
            double chance = luck(&t, goal, 60, &rng);
            if (chance > s->high * 1.6 + 0.02) continue;
            int length = table_solve(&t, goal, line);
            if (length < 1 || length > 30) continue;
            chance = luck(&t, goal, 6000, &rng);
            if (chance < s->low || chance > s->high) continue;
            char board[900], answer[400], *p = answer;
            table_text(&t, board);
            for (int i = 0; i < length; i++) p += sprintf(p, "%s%d>%d", i ? "," : "", line[i].a, line[i].b);
            Stmt *q = db_prepare(db, "INSERT INTO puzzles(level, goal, length, chance, board, solution) VALUES(?,?,?,?,?,?)");
            bind_int(q, 1, level);
            bind_int(q, 2, goal);
            bind_int(q, 3, length);
            bind_real(q, 4, chance);
            bind_text(q, 5, board);
            bind_text(q, 6, answer);
            db_step(q);
            db_finish(q);
            made++;
            last[chain_of(goal)]++;
        }
        printf("level %d: %d puzzles from %ld tables\n", level, made, tries);
        fflush(stdout);
    }
}

void course_build(DB *db) {
    db_exec(db, "DROP TABLE IF EXISTS levels; DROP TABLE IF EXISTS lessons; DROP TABLE IF EXISTS puzzles; DROP TABLE IF EXISTS items");
    brain_schema(db);
    db_exec(db, "BEGIN");
    for (int i = 0; i < LEVELS; i++) {
        const Level *l = &PEOPLE[i];
        Stmt *s = db_prepare(db, "INSERT INTO levels(id, name, skill, about, generation, rollouts, width, noise, early) VALUES(?,?,?,?,?,?,?,?,?)");
        bind_int(s, 1, i + 1);
        bind_text(s, 2, l->name);
        bind_text(s, 3, l->skill);
        bind_text(s, 4, l->about);
        bind_int(s, 5, l->generation);
        bind_int(s, 6, l->rollouts);
        bind_int(s, 7, l->width);
        bind_real(s, 8, l->noise);
        bind_int(s, 9, l->early);
        db_step(s);
        db_finish(s);
    }
    for (int k = 1; k <= KNIFE; k++) {
        Stmt *s = db_prepare(db, "INSERT INTO items(id, name, tier, worth, sale) VALUES(?,?,?,?,?)");
        bind_int(s, 1, k);
        bind_text(s, 2, k == SPICE ? "spice" : k == KNIFE ? "knife" : ITEMS[k - 1]);
        bind_int(s, 3, is_item(k) ? tier_of(k) : 0);
        bind_int(s, 4, worth(k));
        bind_int(s, 5, sale(k));
        db_step(s);
        db_finish(s);
    }
    int step = 0, last = 0;
    for (size_t i = 0; i < sizeof LESSONS / sizeof *LESSONS; i++) {
        const Lesson *l = &LESSONS[i];
        char board[900], orders[300];
        step = l->level == last ? step + 1 : 1;
        last = l->level;
        board_text(l->board, board);
        orders_text(l->orders, orders);
        Stmt *s = db_prepare(db, "INSERT INTO lessons(level, step, title, body, board, orders, stock, answer, reply) VALUES(?,?,?,?,?,?,?,?,?)");
        bind_int(s, 1, l->level);
        bind_int(s, 2, step);
        bind_text(s, 3, l->title);
        bind_text(s, 4, l->body);
        bind_text(s, 5, board);
        bind_text(s, 6, orders);
        bind_int(s, 7, l->stock);
        bind_text(s, 8, l->answer);
        bind_text(s, 9, l->reply);
        db_step(s);
        db_finish(s);
    }
    build_puzzles(db);
    db_exec(db, "COMMIT");
}

int course_check(DB *db) {
    int bad = 0, puzzles = 0;
    Stmt *s = db_prepare(db, "SELECT id, goal, board, solution, length FROM puzzles");
    while (db_step(s)) {
        Table t;
        table_plain(&t);
        for (const char *p = col_text(s, 2); *p; ) {
            int c, k, b, n = 0;
            if (sscanf(p, "%d:%d:%d%n", &c, &k, &b, &n) != 3) { bad++; break; }
            t.cell[c] = (uint8_t)k;
            if (b) t.box |= 1ull << c;
            p += n;
            if (*p == ',') p++;
        }
        int goal = (int)col_int(s, 1), steps = 0, fine = !table_goal(&t, goal);
        for (const char *p = col_text(s, 3); *p; steps++) {
            int a, b, n = 0;
            if (sscanf(p, "%d>%d%n", &a, &b, &n) != 2 || table_goal(&t, goal) || !table_drag(&t, a, b)) { fine = 0; break; }
            p += n;
            if (*p == ',') p++;
        }
        if (!fine || !table_goal(&t, goal) || steps != col_int(s, 4)) { printf("puzzle %lld is wrong\n", col_int(s, 0)); bad++; }
        puzzles++;
    }
    db_finish(s);
    printf("%d puzzles checked, %d problems\n", puzzles, bad);
    return bad + (puzzles != 24 * LEVELS);
}
