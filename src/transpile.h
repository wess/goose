#ifndef GOOSE_TRANSPILE_H
#define GOOSE_TRANSPILE_H

#include "headers/config.h"

typedef struct {
    char files[MAX_SRC_FILES][MAX_PATH_LEN];
    /* Populated only when the compiler input was generated. */
    char originals[MAX_SRC_FILES][MAX_PATH_LEN];
    int count;
} BuildSources;

/* Returns a lock descriptor. Close it after consuming the generated files. */
int build_prepare_sources(const Config *cfg, const char *build_dir, const char *test_dir,
                          BuildSources *project, BuildSources *tests);

#endif
