#include "market.h"
#include <math.h>
#include <string.h>
#include <time.h>

const Rules RULES[LEVELS + 2] = {
    { 0 },
    { 1, { 0 }, { 0 }, { 0 }, 14, 2, 3, 1, 0, 2, 0, 0, 0 },
    { 2, { 0, 1 }, { 0, 1 }, { 0, 0 }, 18, 2, 4, 1, 0, 3, 0, 0, 0 },
    { 2, { 0, 1 }, { 0, 1 }, { 0, 0 }, 22, 2, 4, 1, 10, 3, 0, 0, 0 },
    { 3, { 0, 1, 2 }, { 0, 1, 2 }, { 0, 0, 0 }, 26, 3, 4, 1, 16, 4, 0, 0, 0 },
    { 3, { 0, 1, 2 }, { 3, 4, 3 }, { 20, 20, 20 }, 30, 3, 5, 1, 14, 4, 0, 0, 0 },
    { 3, { 0, 1, 2 }, { 1, 2, 3 }, { 15, 15, 15 }, 34, 3, 5, 1, 12, 4, 1, 0, 0 },
    { 3, { 1, 3, 4 }, { 0, 2, 0 }, { 15, 15, 15 }, 34, 3, 5, 2, 12, 4, 1, 1, 0 },
    { 3, { 0, 2, 3 }, { 1, 4, 1 }, { 15, 15, 15 }, 36, 3, 6, 2, 14, 4, 1, 1, 1 },
    { 4, { 0, 1, 2, 3 }, { 4, 4, 4, 4 }, { 15, 15, 15, 15 }, 40, 3, 6, 3, 14, 5, 1, 1, 1 },
    { 4, { 0, 1, 2, 3 }, { 4, 3, 4, 4 }, { 25, 20, 25, 25 }, 46, 3, 6, 3, 16, 5, 1, 1, 1 },
    { 3, { 0, 1, 2 }, { 1, 2, 3 }, { 15, 15, 15 }, 30, 3, 5, 2, 12, 4, 1, 1, 0 },
};

static const int WORTH[TIERS + 1] = { 0, 4, 9, 20, 44, 96, 210, 460 };
static uint8_t near_cells[CELLS][CELLS];

uint64_t rng_next(uint64_t *s) {
    uint64_t z = (*s += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}
double rng_unit(uint64_t *s) { return (double)(rng_next(s) >> 11) * (1.0 / 9007199254740992.0); }
double now_seconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}
static uint64_t mixed(uint64_t seed, uint64_t a, uint64_t b) {
    uint64_t s = seed ^ (a * 0xd6e8feb86659fd93ull) ^ (b * 0xa0761d6478bd642full);
    rng_next(&s);
    return rng_next(&s);
}

int worth(int kind) { return is_item(kind) ? WORTH[tier_of(kind)] : 12; }
int sale(int kind) { return is_item(kind) ? (WORTH[tier_of(kind)] + 2) / 3 : 4; }
int neighbors(int c, int *out) {
    int n = 0, x = c % WIDE, y = c / WIDE;
    if (x) out[n++] = c - 1;
    if (x < WIDE - 1) out[n++] = c + 1;
    if (y) out[n++] = c - WIDE;
    if (y < HIGH - 1) out[n++] = c + WIDE;
    return n;
}

void engine_init(void) {
    for (int c = 0; c < CELLS; c++) {
        int n = 0;
        for (int far = 0; far < WIDE + HIGH; far++)
            for (int o = 0; o < CELLS; o++) {
                int dx = o % WIDE - c % WIDE, dy = o / WIDE - c / WIDE;
                if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) == far) near_cells[c][n++] = (uint8_t)o;
            }
    }
}

int crate_cell(const Day *d, int crate) {
    static const uint8_t SPOTS[MAX_CRATES + 1][MAX_CRATES] = { { 0 }, { 32 }, { 31, 34 }, { 30, 32, 35 }, { 30, 32, 33, 35 } };
    return SPOTS[RULES[d->level].crates][crate];
}

static int crate_gives(const Day *d, int crate, int draw) {
    const Rules *r = &RULES[d->level];
    uint64_t h = mixed(d->seed, 11 + crate, draw);
    int roll = (int)(h % 100), tier = roll < 70 ? 1 : roll < 92 ? 2 : 3;
    if (r->tools && (h >> 40) % 100 < 5) return (h >> 50) % 3 ? SPICE : KNIFE;
    int chain = (int)((h >> 20) % 100) < r->mix[crate] ? r->second[crate] : r->first[crate];
    return kind_at(chain, tier);
}

static void next_customer(Day *d, Order *o) {
    const Rules *r = &RULES[d->level];
    memset(o, 0, sizeof *o);
    uint64_t s = mixed(d->seed, 7, d->arrived++);
    int early = d->arrived <= 2, units = 0;
    o->n = (uint8_t)(1 + (r->items > 1 && !early ? rng_next(&s) % r->items : 0));
    double price = 0;
    for (int i = 0; i < o->n; i++) {
        int k = (int)(rng_next(&s) % r->crates);
        int chain = r->mix[k] && rng_next(&s) % 4 == 0 ? r->second[k] : r->first[k];
        int span = (early ? r->high - 1 : r->high) - r->low + 1, tier = r->low + (span > 1 ? (int)(rng_next(&s) % span) : 0);
        if (tier == 6 && rng_next(&s) % 2) tier = 5;
        if (o->n == 3 && tier > 5) tier = 5;
        o->need[i] = (uint8_t)kind_at(chain, tier);
        price += WORTH[tier];
        units += 1 << (tier - 1);
    }
    for (int i = 0; i < o->n; i++) for (int j = i + 1; j < o->n; j++) if (o->need[j] < o->need[i]) { uint8_t t = o->need[i]; o->need[i] = o->need[j]; o->need[j] = t; }
    o->price = (int16_t)(price * (1 + 0.15 * (o->n - 1)) * (0.9 + 0.3 * rng_unit(&s)) + 0.5);
    o->patience = r->patience ? (int16_t)(7 + units * 0.75 + rng_next(&s) % 8) : -1;
}

void day_start(Day *d, int level, uint64_t seed) {
    const Rules *r = &RULES[level];
    memset(d, 0, sizeof *d);
    d->level = level;
    d->seed = seed;
    d->stock = (int16_t)r->stock;
    for (int k = 0; k < r->crates; k++) d->cell[crate_cell(d, k)] = (uint8_t)(CRATE + k);
    uint64_t s = mixed(seed, 3, 0);
    int rows = (r->boxes + WIDE - 1) / WIDE;
    for (int left = r->boxes; left > 0; ) {
        int c = (int)(rng_next(&s) % (uint64_t)(rows * WIDE));
        if (boxed(d, c)) continue;
        d->box |= 1ull << c;
        int k = (int)(rng_next(&s) % r->crates), roll = (int)(rng_next(&s) % 100);
        if (roll < 78) d->cell[c] = (uint8_t)kind_at(rng_next(&s) % 4 ? r->first[k] : r->second[k], roll < 34 ? 1 : roll < 60 ? 2 : 3);
        else if (r->tools && roll < 82) d->cell[c] = SPICE;
        left--;
    }
    for (int i = 0; i < r->start; i++) {
        int k = (int)(rng_next(&s) % r->crates), n = 0;
        while (d->cell[near_cells[crate_cell(d, k)][n]] || boxed(d, near_cells[crate_cell(d, k)][n])) n++;
        d->cell[near_cells[crate_cell(d, k)][n]] = (uint8_t)kind_at(r->first[k], 1);
    }
    for (int i = 0; i < SLOTS; i++) next_customer(d, &d->slot[i]);
}

int merge_kinds(int moving, int resting) {
    if (moving == SPICE && is_item(resting) && tier_of(resting) < TIERS) return resting + 1;
    if (is_item(moving) && moving == resting && tier_of(moving) < TIERS) return moving + 1;
    return 0;
}
static uint64_t opened_by(uint64_t box, int c) {
    int o[4], n = neighbors(c, o);
    uint64_t m = 0;
    for (int i = 0; i < n; i++) m |= 1ull << o[i];
    return m & box;
}
static int find_items(const Day *d, const Order *o, int *at) {
    uint64_t used = 0;
    for (int i = 0; i < o->n; i++) {
        int c = 0;
        while (c < CELLS && (d->cell[c] != o->need[i] || boxed(d, c) || used >> c & 1)) c++;
        if (c == CELLS) return 0;
        used |= 1ull << c;
        at[i] = c;
    }
    return o->n > 0;
}
int day_can_serve(const Day *d, int slot) { int at[NEEDS]; return find_items(d, &d->slot[slot], at); }

static int free_cell(const Day *d, int from) {
    for (int i = 0; i < CELLS; i++) { int c = near_cells[from][i]; if (!d->cell[c] && !boxed(d, c)) return c; }
    return -1;
}
static void arrive(Day *d, int slot) {
    if (d->unseen) memset(&d->slot[slot], 0, sizeof(Order)); else next_customer(d, &d->slot[slot]);
}
static void close_day(Day *d) {
    for (int c = 0; c < CELLS; c++) if (d->cell[c] && d->cell[c] < CRATE && !boxed(d, c)) { d->coins += sale(d->cell[c]); d->cell[c] = 0; }
    d->over = 1;
}
int day_stuck(const Day *d) {
    if (d->over) return 1;
    if (d->stock) return 0;
    for (int i = 0; i < SLOTS; i++) if (day_can_serve(d, i)) return 0;
    int seen[CRATE] = { 0 };
    for (int c = 0; c < CELLS; c++) {
        int k = d->cell[c];
        if (!k || k >= CRATE || boxed(d, c)) continue;
        if (k == SPICE || k == KNIFE) return 0;
        if (seen[k]++ && tier_of(k) < TIERS) return 0;
    }
    return 1;
}

int day_act(Day *d, Action a) {
    if (d->over) return 0;
    if (a.kind == FINISH) { close_day(d); return 1; }
    if (a.kind == TAP) {
        if (a.a >= RULES[d->level].crates || d->stock < 1) return 0;
        int from = crate_cell(d, a.a), c = free_cell(d, from);
        if (c < 0) return 0;
        d->cell[c] = (uint8_t)crate_gives(d, a.a, d->drawn[a.a]++);
        d->stock--;
        d->taps++;
        for (int i = 0; i < SLOTS; i++) if (d->slot[i].n && d->slot[i].patience > 0 && !--d->slot[i].patience) { d->left++; arrive(d, i); }
        return 1;
    }
    if (a.kind == SERVE) {
        int at[NEEDS];
        if (a.a >= SLOTS || !find_items(d, &d->slot[a.a], at)) return 0;
        for (int i = 0; i < d->slot[a.a].n; i++) d->cell[at[i]] = 0;
        d->coins += d->slot[a.a].price;
        d->served++;
        arrive(d, a.a);
        return 1;
    }
    if (a.a >= CELLS || a.b >= CELLS) return 0;
    int k = d->cell[a.a];
    if (!k || k >= CRATE || boxed(d, a.a)) return 0;
    if (a.kind == SELL) { d->coins += sale(k); d->cell[a.a] = 0; return 1; }
    if (a.kind != DRAG || a.a == a.b || boxed(d, a.b)) return 0;
    int other = d->cell[a.b];
    if (!other) { d->cell[a.b] = (uint8_t)k; d->cell[a.a] = 0; return 1; }
    if (k == KNIFE && is_item(other) && tier_of(other) > 1) { d->cell[a.a] = d->cell[a.b] = (uint8_t)(other - 1); return 1; }
    int made = merge_kinds(k, other);
    if (!made) return 0;
    d->cell[a.b] = (uint8_t)made;
    d->cell[a.a] = 0;
    d->box &= ~opened_by(d->box, a.b);
    if (RULES[d->level].bonus && tier_of(made) >= 5) d->stock += 2;
    return 1;
}

static int bucket(int v, const int *edge, int n) { int i = 0; while (i < n - 1 && v >= edge[i + 1]) i++; return i; }

void features(const Day *d, int pending, Features *f) {
    static const int STOCK[] = { 0, 1, 2, 3, 5, 8, 12, 17, 24, 33 }, ROOM[] = { 0, 1, 2, 3, 5, 8, 12 };
    const Rules *r = &RULES[d->level];
    int own[CRATE] = { 0 }, shut[CRATE] = { 0 }, need[CRATE] = { 0 }, soon[CRATE] = { 0 }, room = 0, boxes = 0;
    f->n = 0;
#define ON(i, x) (f->at[f->n] = (int16_t)(i), f->v[f->n++] = (float)(x))
    for (int c = 0; c < CELLS; c++) {
        int k = d->cell[c];
        if (boxed(d, c)) { boxes++; if (k) shut[k]++; }
        else if (!k) room++;
        else if (k < CRATE) own[k]++;
    }
    int at = 0;
    for (int i = 0; i < SLOTS; i++) {
        const Order *o = &d->slot[i];
        for (int j = 0; j < o->n; j++) { need[o->need[j]]++; if (o->patience > 0 && o->patience <= 6) soon[o->need[j]] = 1; }
    }
    for (int k = 1; k <= KINDS; k++) {
        for (int j = 0; j < 3; j++) if (own[k] > j) ON(at + (k - 1) * 3 + j, 1);
        if (shut[k]) ON(105 + k - 1, shut[k]);
        for (int j = 0; j < 2; j++) if (need[k] > j) ON(140 + (k - 1) * 2 + j, 1);
        if (soon[k]) ON(210 + k - 1, 1);
    }
    int order[SLOTS] = { 0, 1, 2 };
    for (int i = 0; i < SLOTS; i++) for (int j = i + 1; j < SLOTS; j++) if (d->slot[order[j]].price > d->slot[order[i]].price) { int t = order[i]; order[i] = order[j]; order[j] = t; }
    for (int i = 0; i < SLOTS; i++) {
        const Order *o = &d->slot[order[i]];
        if (!o->n) { ON(245 + i * 5, 1); continue; }
        int missing = 0, got[CRATE] = { 0 };
        for (int j = 0; j < o->n; j++) if (got[o->need[j]]++ >= own[o->need[j]]) missing += 1 << (tier_of(o->need[j]) - 1);
        ON(246 + i * 5, o->price * 0.01);
        ON(247 + i * 5, missing * 0.1);
        if (!missing) ON(248 + i * 5, o->price * 0.01);
        if (o->patience > 0) ON(249 + i * 5, (missing * 0.7 > o->patience ? 1 : 0) + o->patience * 0.02);
    }
    ON(260 + bucket(d->stock, STOCK, 10), 1);
    ON(270, d->stock * 0.04);
    ON(271 + bucket(room, ROOM, 7), 1);
    if (boxes) ON(278, boxes * 0.1);
    if (own[SPICE]) ON(279, own[SPICE]);
    if (own[KNIFE]) ON(280, own[KNIFE]);
    if (r->patience) ON(281, 1);
    if (r->bonus) ON(282, 1);
    if (r->tools) ON(283, 1);
    ON(283 + r->items, 1);
    ON(284 + r->high, 1);
    float supply[CHAINS] = { 0 };
    for (int k = 0; k < r->crates; k++) { supply[r->first[k]] += 1 - r->mix[k] * 0.01f; supply[r->second[k]] += r->mix[k] * 0.01f; }
    for (int c = 0; c < CHAINS; c++) if (supply[c] > 0) ON(292 + c, supply[c]);
    if (pending >= 0) { ON(297, 1); ON(298 + r->first[pending], 1); if (r->mix[pending]) ON(303 + r->second[pending], 1); }
#undef ON
}

void net_random(Net *n, uint64_t seed) {
    float *w = (float *)n;
    size_t total = sizeof *n / sizeof *w;
    for (size_t i = 0; i < total; i++) {
        double a = rng_unit(&seed), b = rng_unit(&seed);
        w[i] = (float)(sqrt(-2 * log(a + 1e-12)) * cos(6.283185307 * b)) * 0.08f;
    }
    memset(n->in_bias, 0, sizeof n->in_bias);
    memset(n->mid_bias, 0, sizeof n->mid_bias);
    n->out_bias = 0;
}
float net_value(const Net *n, const Features *f) {
    float a[H1], b[H2], v = n->out_bias;
    memcpy(a, n->in_bias, sizeof a);
    for (int i = 0; i < f->n; i++) {
        const float *w = n->in[f->at[i]];
        float x = f->v[i];
        for (int j = 0; j < H1; j++) a[j] += w[j] * x;
    }
    memcpy(b, n->mid_bias, sizeof b);
    for (int j = 0; j < H1; j++) if (a[j] > 0) for (int k = 0; k < H2; k++) b[k] += n->mid[j][k] * a[j];
    for (int k = 0; k < H2; k++) if (b[k] > 0) v += b[k] * n->out[k];
    return v;
}

static void add_plan(Plan *list, int *n, int count, Action a, Action b) {
    if (*n < MAX_PLANS) list[(*n)++] = (Plan){ { a, b }, count, 0 };
}
int plans(const Day *d, Plan *list) {
    int n = 0, first[CRATE], second[CRATE], room = 0, spice = -1, knife = -1;
    if (d->over) return 0;
    memset(first, -1, sizeof first);
    memset(second, -1, sizeof second);
    Action none = { 0, 0, 0 };
    for (int c = 0; c < CELLS; c++) {
        int k = d->cell[c];
        if (boxed(d, c)) continue;
        if (!k) { room++; continue; }
        if (k >= CRATE) continue;
        if (k == SPICE) spice = c;
        if (k == KNIFE) knife = c;
        if (first[k] < 0) first[k] = c; else second[k] = c;
    }
    for (int i = 0; i < SLOTS; i++) if (day_can_serve(d, i)) add_plan(list, &n, 1, (Action){ SERVE, (uint8_t)i, 0 }, none);
    uint64_t gain[CELLS];
    if (d->box) for (int c = 0; c < CELLS; c++) gain[c] = opened_by(d->box, c);
    for (int k = 1; k <= KINDS; k++) {
        int a = first[k], b = second[k];
        if (a < 0) continue;
        if (b >= 0 && tier_of(k) < TIERS) {
            if (!d->box) add_plan(list, &n, 1, (Action){ DRAG, (uint8_t)a, (uint8_t)b }, none);
            else {
                uint64_t done[2] = { 0, 0 };
                for (int round = 0; round < 2; round++) {
                    int best = -1, most = -1;
                    for (int c = 0; c < CELLS; c++) {
                        if (boxed(d, c) || (d->cell[c] && c != a && c != b)) continue;
                        int count = __builtin_popcountll(gain[c]) * 2 + (c == a || c == b);
                        if (round && (gain[c] == done[0] || !gain[c])) continue;
                        if (count > most) { most = count; best = c; }
                    }
                    if (best < 0) break;
                    done[round] = gain[best];
                    if (best == b) add_plan(list, &n, 1, (Action){ DRAG, (uint8_t)a, (uint8_t)b }, none);
                    else if (best == a) add_plan(list, &n, 1, (Action){ DRAG, (uint8_t)b, (uint8_t)a }, none);
                    else add_plan(list, &n, 2, (Action){ DRAG, (uint8_t)b, (uint8_t)best }, (Action){ DRAG, (uint8_t)a, (uint8_t)best });
                }
            }
        }
        if (spice >= 0 && tier_of(k) < TIERS) add_plan(list, &n, 1, (Action){ DRAG, (uint8_t)spice, (uint8_t)a }, none);
        if (knife >= 0 && tier_of(k) > 1) add_plan(list, &n, 1, (Action){ DRAG, (uint8_t)knife, (uint8_t)a }, none);
        if (room < 7) add_plan(list, &n, 1, (Action){ SELL, (uint8_t)a, 0 }, none);
    }
    if (room < 3 && knife >= 0) add_plan(list, &n, 1, (Action){ SELL, (uint8_t)knife, 0 }, none);
    if (d->stock > 0 && room) for (int k = 0; k < RULES[d->level].crates; k++) add_plan(list, &n, 1, (Action){ TAP, (uint8_t)k, 0 }, none);
    if (!d->stock || !n) add_plan(list, &n, 1, (Action){ FINISH, 0, 0 }, none);
    return n;
}
void plan_do(Day *d, const Plan *p) { for (int i = 0; i < p->n; i++) day_act(d, p->act[i]); }

static float plan_guess(const Day *d, const Net *net, const Plan *p) {
    Day e = *d;
    Features f;
    e.unseen = 1;
    if (p->act[0].kind == TAP) {
        e.stock--;
        e.taps++;
        for (int i = 0; i < SLOTS; i++) if (e.slot[i].n && e.slot[i].patience > 0 && !--e.slot[i].patience) memset(&e.slot[i], 0, sizeof(Order));
        features(&e, p->act[0].a, &f);
        return net_value(net, &f);
    }
    plan_do(&e, p);
    float gain = (float)(e.coins - d->coins) * 0.01f;
    if (e.over) return gain;
    features(&e, -1, &f);
    return gain + net_value(net, &f);
}
int rank(const Day *d, const Net *net, Plan *list) {
    int n = plans(d, list);
    for (int i = 0; i < n; i++) list[i].value = plan_guess(d, net, &list[i]);
    for (int i = 1; i < n; i++) { Plan p = list[i]; int j = i; while (j && list[j - 1].value < p.value) { list[j] = list[j - 1]; j--; } list[j] = p; }
    return n;
}
int play_out(Day *d, const Net *net, float noise, uint64_t *rng) {
    Plan list[MAX_PLANS];
    int steps = 0;
    while (!d->over && steps < 1200) {
        int n = plans(d, list), best = 0;
        float top = -1e9f;
        if (noise > 0 && rng_unit(rng) < noise) best = (int)(rng_next(rng) % (uint64_t)n);
        else for (int i = 0; i < n; i++) { float v = plan_guess(d, net, &list[i]); if (v > top) { top = v; best = i; } }
        plan_do(d, &list[best]);
        steps++;
    }
    return d->coins;
}
double plan_worth(const Day *d, const Net *net, const Plan *p, int rollouts, uint64_t seed) {
    double total = 0;
    for (int i = 0; i < rollouts; i++) {
        Day e = *d;
        uint64_t r = seed + (uint64_t)i * 7919;
        e.seed = mixed(seed, 99, i);
        plan_do(&e, p);
        total += play_out(&e, net, 0, &r) - d->coins;
    }
    return total / rollouts;
}
static int day_done(const Day *d) {
    Day e = *d;
    e.stock = 0;
    return day_stuck(&e);
}
int choose(const Day *d, const Net *net, const Skill *s, uint64_t *rng, Plan *best) {
    Plan list[MAX_PLANS];
    if (s->early && d->stock <= s->early && day_done(d)) { *best = (Plan){ { { FINISH, 0, 0 }, { 0, 0, 0 } }, 1, 0 }; return 1; }
    if (s->noise > 0 && rng_unit(rng) < s->noise) {
        int n = plans(d, list);
        *best = list[rng_next(rng) % (uint64_t)n];
        return n;
    }
    int n = rank(d, net, list), wide = n < s->width ? n : s->width;
    *best = list[0];
    if (!s->rollouts || wide < 2) return n;
    while (wide > 1 && list[wide - 1].value < list[0].value - 0.45f) wide--;
    if (wide < 2) return n;
    uint64_t seed = rng_next(rng);
    double top = -1e9;
    for (int i = 0; i < wide; i++) {
        double v = plan_worth(d, net, &list[i], s->rollouts, seed);
        list[i].value = (float)(v * 0.01);
        if (v > top) { top = v; *best = list[i]; }
    }
    return n;
}

void table_plain(Table *t) { memset(t, 0, sizeof *t); }
int table_drag(Table *t, int a, int b) {
    if (a == b || a < 0 || b < 0 || a >= CELLS || b >= CELLS || (t->box >> a & 1) || (t->box >> b & 1)) return 0;
    int k = t->cell[a], o = t->cell[b];
    if (!k || !o) return 0;
    if (k == KNIFE && is_item(o) && tier_of(o) > 1) { t->cell[a] = t->cell[b] = (uint8_t)(o - 1); return 1; }
    int made = merge_kinds(k, o);
    if (!made) return 0;
    t->cell[a] = 0;
    t->cell[b] = (uint8_t)made;
    t->box &= ~opened_by(t->box, b);
    return 1;
}
int table_goal(const Table *t, int goal) {
    for (int c = 0; c < CELLS; c++) if (t->cell[c] == goal && !(t->box >> c & 1)) return 1;
    return 0;
}
