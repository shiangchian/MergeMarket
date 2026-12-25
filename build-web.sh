#!/bin/sh
set -e
SQLITE=${SQLITE:?Set SQLITE to a folder that holds sqlite3.c and sqlite3.h}
ZIG=${ZIG:-zig}
mkdir -p build
$ZIG cc -target wasm32-wasi -O2 -w -DSQLITE_OS_OTHER=1 -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION \
  -DSQLITE_OMIT_WAL -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_OMIT_DEPRECATED -DSQLITE_OMIT_PROGRESS_CALLBACK \
  -DSQLITE_OMIT_SHARED_CACHE -DSQLITE_TEMP_STORE=3 -DSQLITE_DQS=0 -c "$SQLITE/sqlite3.c" -o build/sqlite3.o
$ZIG cc -target wasm32-wasi -mexec-model=reactor -std=gnu11 -O3 -msimd128 -mbulk-memory -ffast-math \
  -Wl,-z,stack-size=1048576 -I"$SQLITE" src/engine.c src/train.c src/course.c src/db.c src/api.c src/wasm.c build/sqlite3.o \
  -s -o docs/market.wasm
