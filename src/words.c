#include "market.h"
#include <stdio.h>
#include <string.h>

enum { FIELDS = 8 };

int words_load(DB *db, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return 0; }
    db_exec(db, "DROP TABLE IF EXISTS dictionary");
    brain_schema(db);
    db_exec(db, "BEGIN");
    char line[2000];
    int n = 0;
    while (fgets(line, sizeof line, f)) {
        char *field[FIELDS], *p = line;
        int k = 0;
        line[strcspn(line, "\r\n")] = 0;
        while (k < FIELDS && p) {
            field[k++] = p;
            p = strchr(p, '|');
            if (p) *p++ = 0;
        }
        if (k < FIELDS) { if (*line) fprintf(stderr, "skipped: %s\n", line); continue; }
        Stmt *s = db_prepare(db, "INSERT INTO dictionary(word, sound, part, meaning, note, example, translation, forms) VALUES(?,?,?,?,?,?,?,?)");
        for (int i = 0; i < FIELDS; i++) bind_text(s, i + 1, field[i]);
        db_step(s);
        db_finish(s);
        n++;
    }
    db_exec(db, "COMMIT");
    db_exec(db, "VACUUM");
    fclose(f);
    return n;
}
