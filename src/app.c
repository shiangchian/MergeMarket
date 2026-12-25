#include "market.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { LAST = 30 };

static int cores(void) {
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n < 1 ? 1 : n > 16 ? 16 : (int)n;
}

static void train(const char *path) {
    static Net net;
    int threads = cores();
    DB *db = db_open(path);
    db_exec(db, "DROP TABLE IF EXISTS generations");
    brain_schema(db);
    TrainStats s = { 0 };
    Skill plain = { 0, 1, 0, 0 };
    double begin = now_seconds();
    net_random(&net, 2026);
    Trainer *t = trainer_new(&net, threads, 5);
    for (int g = 0; g <= LAST; g++) {
        if (g) {
            trainer_play(t, g < 4 ? 1500 : g < 12 ? 6000 : 14000, g < 4 ? 0.08f : g < 20 ? 0.03f : 0.015f, 1, 10);
            trainer_learn(t, g < 4 ? 200000 : g < 12 ? 800000 : 2000000, g < 8 ? 0.001f : g < 16 ? 0.0005f : g < 24 ? 0.0002f : 0.00007f, &s);
        }
        s.seconds = now_seconds() - begin;
        double rating = takings(trainer_net(t), &plain, 10, 1500, 4242, threads);
        net_save(db, g, trainer_net(t), &s, rating);
        printf("generation %d: %ld days, takes %.0f coins a day (%.0f s)\n", g, s.games, rating, s.seconds);
        fflush(stdout);
    }
    trainer_free(t);
    db_close(db);
}

static void rate(DB *db) {
    static Net net;
    for (int l = 1; l <= LEVELS; l++) {
        Stmt *s = db_prepare(db, "SELECT generation, rollouts, width, noise, early FROM levels WHERE id = ?");
        bind_int(s, 1, l);
        db_step(s);
        int g = (int)col_int(s, 0);
        Skill k = { (int)col_int(s, 1), (int)col_int(s, 2), (float)col_real(s, 3), (int)col_int(s, 4) };
        db_finish(s);
        net_load(db, g, &net);
        double own = takings(&net, &k, l, k.rollouts ? 100 : 1500, 99, cores());
        net_load(db, LAST, &net);
        double top = takings(&net, &(Skill){ 0, 1, 0, 0 }, l, 1500, 99, cores());
        s = db_prepare(db, "UPDATE levels SET takings = ? WHERE id = ?");
        bind_real(s, 1, own);
        bind_int(s, 2, l);
        db_step(s);
        db_finish(s);
        printf("level %d: %.0f coins a day, %.0f%% of the last generation\n", l, own, own * 100 / top);
        fflush(stdout);
    }
}

int main(int argc, char **argv) {
    engine_init();
    const char *what = argc > 1 ? argv[1] : "serve", *path = argc > 2 ? argv[2] : "docs/brain.db";
    if (!strcmp(what, "train")) { train(path); return 0; }
    if (!strcmp(what, "course") || !strcmp(what, "rate") || !strcmp(what, "words") || !strcmp(what, "check") || !strcmp(what, "pack")) {
        DB *db = db_open(path);
        int bad = 0;
        if (*what == 'c' && what[1] == 'o') { course_build(db); bad = course_check(db); }
        else if (*what == 'r') rate(db);
        else if (*what == 'w') { int n = words_load(db, argc > 3 ? argv[3] : "src/words.txt"); printf("%d words\n", n); bad = !n; }
        else if (*what == 'c') bad = course_check(db);
        else {
            db_exec(db, "UPDATE generations SET weights = NULL WHERE id > 2 AND id % 5 AND id NOT IN (SELECT generation FROM levels)");
            db_exec(db, "VACUUM");
        }
        db_close(db);
        return bad != 0;
    }
    int quiet = argc > 2 && !strcmp(argv[2], "--no-browser");
    DB *db = db_open(getenv("MARKET_DB") ? getenv("MARKET_DB") : "market.db");
    if (!db_attach(db, "brain", "docs/brain.db")) return 1;
    int n = cores() - 2;
    api_init(db, n < 1 ? 1 : n > 6 ? 6 : n);
    return serve("docs", 8650, !quiet);
}
