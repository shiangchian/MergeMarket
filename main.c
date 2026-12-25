#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    char *slash = strrchr(argv[0], '/');
    if (slash && access("src/engine.c", R_OK)) {
        *slash = 0;
        if (chdir(argv[0])) return 1;
    }
    printf("Building Merge Market...\n");
    fflush(stdout);
#ifdef __APPLE__
    const char *libs = "";
#else
    const char *libs = " -ldl";
#endif
    char cmd[500];
    snprintf(cmd, sizeof cmd,
        "mkdir -p build && cc -std=gnu11 -O3 -march=native -ffast-math -w -o build/market"
        " src/app.c src/api.c src/course.c src/db.c src/engine.c src/server.c src/train.c src/words.c -lm -lpthread%s", libs);
    if (system(cmd)) { fprintf(stderr, "The build failed.\n"); return 1; }
    argv[0] = "build/market";
    (void)argc;
    execv("build/market", argv);
    perror("build/market");
    return 1;
}
