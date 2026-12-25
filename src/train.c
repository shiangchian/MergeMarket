#include "market.h"
#include "threads.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { KEEP = 1200000, BATCH = 128, MAX_THREADS = 16, LONGEST = 2600 };
typedef struct { uint8_t cell[CELLS]; uint64_t box; int16_t stock; int8_t level, pending; Order slot[SLOTS]; float target; } Sample;

struct Trainer {
    Net net, m, v;
    Sample *samples;
    long count, next, step;
    int threads, room;
    uint64_t seed;
    pthread_mutex_t lock;
    int games_left, low, high;
    float noise;
    long played;
};

Trainer *trainer_new(const Net *start, int threads, uint64_t seed) {
    Trainer *t = calloc(1, sizeof *t);
    t->net = *start;
    t->room = threads > 1 ? KEEP : KEEP / 30;
    t->samples = malloc(sizeof(Sample) * (size_t)t->room);
    t->threads = threads;
    t->seed = seed;
    pthread_mutex_init(&t->lock, 0);
    return t;
}
void trainer_free(Trainer *t) { free(t->samples); free(t); }
const Net *trainer_net(const Trainer *t) { return &t->net; }

static void keep(Sample *s, const Day *d, int pending) {
    memcpy(s->cell, d->cell, sizeof s->cell);
    memcpy(s->slot, d->slot, sizeof s->slot);
    s->box = d->box;
    s->stock = d->stock;
    s->level = (int8_t)d->level;
    s->pending = (int8_t)pending;
}
static void unpack(const Sample *s, Features *f) {
    Day d;
    memset(&d, 0, sizeof d);
    memcpy(d.cell, s->cell, sizeof d.cell);
    memcpy(d.slot, s->slot, sizeof d.slot);
    d.box = s->box;
    d.stock = s->stock;
    d.level = s->level;
    features(&d, s->pending, f);
}

typedef struct { Sample *s; float *coins, *guess; int n; } Path;
static void path_add(Path *p, const Net *net, const Day *d, int pending) {
    if (p->n >= LONGEST) return;
    Features f;
    keep(&p->s[p->n], d, pending);
    features(d, pending, &f);
    p->guess[p->n] = net_value(net, &f);
    p->coins[p->n++] = d->coins * 0.01f;
}
static void path_tap(Path *p, const Net *net, const Day *d, int crate) {
    Day e = *d;
    e.stock--;
    for (int i = 0; i < SLOTS; i++) if (e.slot[i].n && e.slot[i].patience > 0 && !--e.slot[i].patience) memset(&e.slot[i], 0, sizeof(Order));
    path_add(p, net, &e, crate);
}
static void path_store(Trainer *t, Path *p, float last) {
    float back = 0, later = last;
    for (int i = p->n - 1; i >= 0; i--) {
        float ahead = i == p->n - 1 ? 0 : 0.15f * p->guess[i + 1] + 0.85f * back;
        back = later - p->coins[i] + ahead;
        later = p->coins[i];
        p->s[i].target = back;
    }
    pthread_mutex_lock(&t->lock);
    for (int i = 0; i < p->n; i++) {
        t->samples[t->next] = p->s[i];
        t->next = (t->next + 1) % t->room;
        if (t->count < t->room) t->count++;
    }
    pthread_mutex_unlock(&t->lock);
}

static void *play_worker(void *arg) {
    Trainer *t = arg;
    Path p = { malloc(sizeof(Sample) * LONGEST), malloc(sizeof(float) * LONGEST), malloc(sizeof(float) * LONGEST), 0 };
    for (;;) {
        pthread_mutex_lock(&t->lock);
        int left = t->games_left--;
        uint64_t seed = rng_next(&t->seed);
        pthread_mutex_unlock(&t->lock);
        if (left <= 0) break;
        Day d;
        Plan list[MAX_PLANS];
        uint64_t r = seed;
        int level = t->low + (int)(rng_next(&r) % (uint64_t)(t->high - t->low + 1));
        day_start(&d, level, rng_next(&r));
        p.n = 0;
        for (int steps = 0; !d.over && steps < 1200; steps++) {
            int n = rank(&d, &t->net, list), pick = 0;
            if (rng_unit(&r) < t->noise) pick = (int)(rng_next(&r) % (uint64_t)n);
            path_add(&p, &t->net, &d, -1);
            if (list[pick].act[0].kind == TAP) path_tap(&p, &t->net, &d, list[pick].act[0].a);
            plan_do(&d, &list[pick]);
        }
        path_store(t, &p, d.coins * 0.01f);
    }
    free(p.s);
    free(p.coins);
    free(p.guess);
    return 0;
}
static void run_all(Trainer *t, void *(*f)(void *)) {
    pthread_t th[MAX_THREADS];
    for (int i = 1; i < t->threads; i++) pthread_create(&th[i], 0, f, t);
    f(t);
    for (int i = 1; i < t->threads; i++) pthread_join(th[i], 0);
}
void trainer_play(Trainer *t, int games, float noise, int low, int high) {
    t->games_left = games;
    t->noise = noise;
    t->low = low;
    t->high = high;
    run_all(t, play_worker);
    t->played += games;
}
void trainer_add(Trainer *t, int level, uint64_t seed, const Action *acts, int n) {
    Path p = { malloc(sizeof(Sample) * LONGEST), malloc(sizeof(float) * LONGEST), malloc(sizeof(float) * LONGEST), 0 };
    Day d;
    day_start(&d, level, seed);
    for (int i = 0; i < n && !d.over; i++) {
        path_add(&p, &t->net, &d, -1);
        if (acts[i].kind == TAP) path_tap(&p, &t->net, &d, acts[i].a);
        day_act(&d, acts[i]);
    }
    path_store(t, &p, d.coins * 0.01f);
    free(p.s);
    free(p.coins);
    free(p.guess);
}

typedef struct { const Trainer *t; Net grad; const long *pick; int from, to; double loss; } Work;
static void *grad_worker(void *arg) {
    Work *w = arg;
    const Net *n = &w->t->net;
    Net *g = &w->grad;
    memset(g, 0, sizeof *g);
    w->loss = 0;
    for (int s = w->from; s < w->to; s++) {
        const Sample *x = &w->t->samples[w->pick[s]];
        Features f;
        unpack(x, &f);
        float a[H1], b[H2], da[H1], db[H2], v = n->out_bias;
        memcpy(a, n->in_bias, sizeof a);
        for (int i = 0; i < f.n; i++) for (int j = 0; j < H1; j++) a[j] += n->in[f.at[i]][j] * f.v[i];
        memcpy(b, n->mid_bias, sizeof b);
        for (int j = 0; j < H1; j++) if (a[j] > 0) for (int k = 0; k < H2; k++) b[k] += n->mid[j][k] * a[j];
        for (int k = 0; k < H2; k++) if (b[k] > 0) v += b[k] * n->out[k];
        float e = v - x->target, d = e > 2 ? 2 : e < -2 ? -2 : e;
        w->loss += (double)e * e;
        g->out_bias += d;
        for (int k = 0; k < H2; k++) { db[k] = b[k] > 0 ? d * n->out[k] : 0; if (b[k] > 0) g->out[k] += d * b[k]; g->mid_bias[k] += db[k]; }
        for (int j = 0; j < H1; j++) {
            da[j] = 0;
            if (a[j] <= 0) continue;
            for (int k = 0; k < H2; k++) { da[j] += n->mid[j][k] * db[k]; g->mid[j][k] += db[k] * a[j]; }
            g->in_bias[j] += da[j];
        }
        for (int i = 0; i < f.n; i++) for (int j = 0; j < H1; j++) g->in[f.at[i]][j] += da[j] * f.v[i];
    }
    return 0;
}
void trainer_learn(Trainer *t, long samples, float rate, TrainStats *s) {
    Work *w = malloc(sizeof(Work) * (size_t)t->threads);
    long pick[BATCH];
    double loss = 0;
    long steps = samples / BATCH;
    for (long step = 0; step < steps; step++) {
        for (int i = 0; i < BATCH; i++) pick[i] = (long)(rng_next(&t->seed) % (uint64_t)t->count);
        for (int i = 0; i < t->threads; i++) w[i] = (Work){ .t = t, .pick = pick, .from = BATCH * i / t->threads, .to = BATCH * (i + 1) / t->threads };
        pthread_t th[MAX_THREADS];
        for (int i = 1; i < t->threads; i++) pthread_create(&th[i], 0, grad_worker, &w[i]);
        grad_worker(&w[0]);
        for (int i = 1; i < t->threads; i++) pthread_join(th[i], 0);
        t->step++;
        float *x = (float *)&t->net, *m = (float *)&t->m, *v = (float *)&t->v;
        long total = (long)(sizeof(Net) / sizeof(float));
        float fix1 = 1 - powf(0.9f, (float)t->step), fix2 = 1 - powf(0.999f, (float)t->step), lr = rate * sqrtf(fix2) / fix1;
        for (int i = 0; i < t->threads; i++) loss += w[i].loss;
        for (long k = 0; k < total; k++) {
            float g = 0;
            for (int i = 0; i < t->threads; i++) g += ((float *)&w[i].grad)[k];
            g /= BATCH;
            m[k] = 0.9f * m[k] + 0.1f * g;
            v[k] = 0.999f * v[k] + 0.001f * g * g;
            x[k] -= lr * m[k] / (sqrtf(v[k]) + 1e-7f);
        }
    }
    free(w);
    if (s) { s->loss = loss / (double)(steps * BATCH); s->positions += steps * BATCH; s->games = t->played; }
}

typedef struct { const Net *net; const Skill *skill; int level, next, days; uint64_t seed; double total; pthread_mutex_t lock; } Fair;
static void *fair_worker(void *arg) {
    Fair *f = arg;
    for (;;) {
        pthread_mutex_lock(&f->lock);
        int i = f->next++;
        pthread_mutex_unlock(&f->lock);
        if (i >= f->days) return 0;
        Day d;
        Plan p;
        uint64_t r = f->seed + (uint64_t)i * 1000003, s = r ^ 0x5bd1e995;
        day_start(&d, f->level, rng_next(&r));
        for (int steps = 0; !d.over && steps < 1200; steps++) { choose(&d, f->net, f->skill, &s, &p); plan_do(&d, &p); }
        pthread_mutex_lock(&f->lock);
        f->total += d.coins;
        pthread_mutex_unlock(&f->lock);
    }
}
double takings(const Net *net, const Skill *s, int level, int days, uint64_t seed, int threads) {
    Fair f = { .net = net, .skill = s, .level = level, .days = days, .seed = seed };
    pthread_mutex_init(&f.lock, 0);
    pthread_t th[MAX_THREADS];
    for (int i = 1; i < threads; i++) pthread_create(&th[i], 0, fair_worker, &f);
    fair_worker(&f);
    for (int i = 1; i < threads; i++) pthread_join(th[i], 0);
    return f.total / days;
}
