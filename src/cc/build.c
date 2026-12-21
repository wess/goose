#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include "config.h"
#include "../headers/config.h"
#include "../headers/build.h"
#include "../headers/framework.h"
#include "../headers/fs.h"
#include "../headers/color.h"

extern char **environ;

static int load_package_config(const char *path, Config *cfg,
                               GooseFramework *fw, CConfig *package) {
    CConfig *project = (CConfig *)fw->custom_data;
    CConfig saved = *project;
    int result = config_load(path, cfg, fw);
    *package = *project;
    *project = saved;
    return result;
}

/* collect ldflags from package config files */
static void collect_pkg_ldflags(const Config *cfg, const char *pkg_dir,
                                const char *config_file, char *buf, int bufsz,
                                GooseFramework *fw) {
    int off = (int)strlen(buf);
    for (int i = 0; i < cfg->dep_count; i++) {
        char base[512];
        build_dep_base(&cfg->deps[i], pkg_dir, base, sizeof(base));

        char pkg_cfg_path[512];
        snprintf(pkg_cfg_path, sizeof(pkg_cfg_path), "%s/%s", base, config_file);
        if (!fs_exists(pkg_cfg_path)) continue;

        Config pkg_cfg;
        CConfig package;
        if (load_package_config(pkg_cfg_path, &pkg_cfg, fw, &package) != 0)
            continue;
        if (!package.ldflags[0]) continue;

        if (strstr(buf, package.ldflags) == NULL) {
            if (off > 0 && off < bufsz - 1) buf[off++] = ' ';
            off += snprintf(buf + off, bufsz - off, "%s", package.ldflags);
        }
    }
}

/* true if a path/git dependency declares itself a library (type: "lib") */
static int dep_is_lib(const Dependency *dep, const char *pkg_dir,
                      const char *config_file) {
    char base[512];
    build_dep_base(dep, pkg_dir, base, sizeof(base));

    char pkg_cfg_path[512];
    snprintf(pkg_cfg_path, sizeof(pkg_cfg_path), "%s/%s", base, config_file);
    if (!fs_exists(pkg_cfg_path)) return 0;

    Config pkg_cfg;
    if (config_load(pkg_cfg_path, &pkg_cfg, NULL) != 0) return 0;
    return strcmp(pkg_cfg.type, "lib") == 0;
}

static int archive_job_count(void) {
    const char *setting = getenv("GOOSE_JOBS");
    if (setting) {
        char *end;
        long jobs = strtol(setting, &end, 10);
        if (setting == end || *end || jobs < 1 || jobs > MAX_SRC_FILES) {
            err("GOOSE_JOBS must be an integer from 1 to %d", MAX_SRC_FILES);
            return -1;
        }
        return (int)jobs;
    }

    long cpus = sysconf(_SC_NPROCESSORS_ONLN);
    if (cpus < 1) return 1;
    return cpus < 8 ? (int)cpus : 8;
}

static int compile_archive_objects(const char *compiler, const char *obj_dir,
                                   char srcs[][512], int src_count, int jobs) {
    pid_t children[MAX_SRC_FILES];
    fflush(stdout);

    for (int first = 0; first < src_count; first += jobs) {
        int started = 0;
        int failed = 0;
        for (; started < jobs && first + started < src_count; started++) {
            int i = first + started;
            /* Source files in different directories can share a basename. */
            char cmd[16384];
            snprintf(cmd, sizeof(cmd), "%s -c '%s' -o '%s/%d.o'",
                     compiler, srcs[i], obj_dir, i);
            char *const args[] = {"sh", "-c", cmd, NULL};
            int error = posix_spawn(&children[started], "/bin/sh", NULL, NULL,
                                    args, environ);
            if (error != 0) {
                err("cannot start compiler for %s: %s", srcs[i], strerror(error));
                failed = 1;
                break;
            }
        }

        /* Wait for our children before the caller publishes or removes objects. */
        for (int i = 0; i < started; i++) {
            int status;
            pid_t child;
            do {
                child = waitpid(children[i], &status, 0);
            } while (child < 0 && errno == EINTR);
            if (child < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
                err("compilation failed: %s", srcs[first + i]);
                failed = 1;
            }
        }
        if (failed) return -1;
    }
    return 0;
}

static int archive_objects(const char *cc, const char *cflags,
                           const char *defines, const char *mode_flags,
                           const char *includes,
                           char srcs[][512], int src_count,
                           const char *out_a) {
    int jobs = archive_job_count();
    if (jobs < 0) return -1;

    char obj_dir[1024];
    snprintf(obj_dir, sizeof(obj_dir), "%s.XXXXXX", out_a);
    if (!mkdtemp(obj_dir)) {
        err("cannot create temporary directory for %s", out_a);
        return -1;
    }

    char archive[1050];
    snprintf(archive, sizeof(archive), "%s/lib.a", obj_dir);
    char arcmd[16384];
    int off = snprintf(arcmd, sizeof(arcmd), "cd '%s' && ar rcs lib.a", obj_dir);
    char compiler[8192];
    snprintf(compiler, sizeof(compiler), "%s %s %s %s %s",
             cc, cflags, defines, mode_flags, includes);

    int result = -1;
    if (compile_archive_objects(compiler, obj_dir, srcs, src_count, jobs) != 0)
        goto cleanup;
    for (int i = 0; i < src_count; i++)
        off += snprintf(arcmd + off, sizeof(arcmd) - off, " %d.o", i);

    fflush(stdout);
    if (system(arcmd) != 0 || rename(archive, out_a) != 0) {
        err("archive failed: %s", out_a);
        goto cleanup;
    }
    result = 0;

cleanup:
    fs_rmrf(obj_dir);
    return result;
}

/* collect -D defines from package cflags */
static void collect_pkg_defines(const Config *cfg, const char *pkg_dir,
                                const char *config_file, char *buf, int bufsz,
                                GooseFramework *fw) {
    int off = (int)strlen(buf);
    for (int i = 0; i < cfg->dep_count; i++) {
        char base[512];
        build_dep_base(&cfg->deps[i], pkg_dir, base, sizeof(base));

        char pkg_cfg_path[512];
        snprintf(pkg_cfg_path, sizeof(pkg_cfg_path), "%s/%s", base, config_file);
        if (!fs_exists(pkg_cfg_path)) continue;

        Config pkg_cfg;
        CConfig package;
        if (load_package_config(pkg_cfg_path, &pkg_cfg, fw, &package) != 0)
            continue;

        /* extract -D flags from package cflags */
        const char *p = package.cflags;
        while (*p) {
            while (*p && isspace((unsigned char)*p)) p++;
            if (p[0] == '-' && p[1] == 'D') {
                const char *start = p;
                while (*p && !isspace((unsigned char)*p)) p++;
                int flen = (int)(p - start);
                char flag[256] = {0};
                if (flen < (int)sizeof(flag)) {
                    memcpy(flag, start, flen);
                    flag[flen] = '\0';
                    if (strstr(buf, flag) == NULL) {
                        if (off > 0 && off < bufsz - 1) buf[off++] = ' ';
                        off += snprintf(buf + off, bufsz - off, "%s", flag);
                    }
                }
            } else {
                while (*p && !isspace((unsigned char)*p)) p++;
            }
        }
    }
}

static int collect_project_sources(const Config *cfg, const char *gen_dir,
                                   char files[][512]) {
    int count = cfg->source_count;
    if (count > 0) {
        for (int i = 0; i < count; i++)
            memcpy(files[i], cfg->sources[i], sizeof(files[i]));
    } else {
        fs_collect_sources(cfg->src_dir, files, MAX_SRC_FILES, &count);
    }

    if (fs_exists(gen_dir)) {
        int generated = 0;
        fs_collect_sources(gen_dir, files + count, MAX_SRC_FILES - count,
                           &generated);
        count += generated;
    }
    return count;
}

int c_build(const Config *cfg, int release, const char *build_dir,
            const char *pkg_dir, const char *config_file, void *userdata) {
    (void)userdata;

    /* get framework from userdata to access custom_data */
    GooseFramework *fw = (GooseFramework *)userdata;
    CConfig *cc = (CConfig *)fw->custom_data;

    char out_dir[512];
    snprintf(out_dir, sizeof(out_dir), "%s/%s",
             build_dir, release ? "release" : "debug");
    fs_mkdir(build_dir);
    fs_mkdir(out_dir);

    char gen_dir[512];
    snprintf(gen_dir, sizeof(gen_dir), "%s/gen", build_dir);
    char src_files[MAX_SRC_FILES][512];
    int src_count = collect_project_sources(cfg, gen_dir, src_files);

    if (src_count == 0) {
        err("no source files found in %s/", cfg->src_dir);
        return -1;
    }

    char includes[4096];
    build_include_flags(cfg, pkg_dir, config_file, includes,
                        sizeof(includes), NULL);

    /* add generated source include path */
    if (fs_exists(gen_dir)) {
        int ioff = (int)strlen(includes);
        snprintf(includes + ioff, sizeof(includes) - ioff, "-I%s ", gen_dir);
    }

    /* collect package -D defines */
    char pkg_defines[2048] = {0};
    collect_pkg_defines(cfg, pkg_dir, config_file, pkg_defines,
                        sizeof(pkg_defines), fw);

    /* mode flags */
    const char *mode_flags = release ? "-O2 -DNDEBUG" : "-g -DDEBUG";

    /* library mode: compile own sources to objects, archive to lib<name>.a */
    if (strcmp(cfg->type, "lib") == 0) {
        char out_a[512];
        snprintf(out_a, sizeof(out_a), "%s/lib%s.a", out_dir, cfg->name);

        info("Compiling", "%s (%s lib)", cfg->name,
             release ? "release" : "debug");
        if (archive_objects(cc->cc, cc->cflags, pkg_defines, mode_flags,
                            includes, src_files, src_count, out_a) != 0)
            return -1;

        info("Finished", "%s", out_a);
        return 0;
    }

    /* binary mode: gather package sources, but build any lib dependency as a
     * static archive and link it instead of compiling its sources directly */
    char pkg_files[MAX_SRC_FILES][512];
    int pkg_count = 0;
    char lib_archives[MAX_DEPS][512];
    int lib_archive_count = 0;

    for (int i = 0; i < cfg->dep_count; i++) {
        if (dep_is_lib(&cfg->deps[i], pkg_dir, config_file)) {
            char base[512];
            build_dep_base(&cfg->deps[i], pkg_dir, base, sizeof(base));

            /* load the lib's own config to find its sources */
            char dep_cfg_path[512];
            snprintf(dep_cfg_path, sizeof(dep_cfg_path), "%s/%s",
                     base, config_file);
            Config dep_cfg;
            if (config_load(dep_cfg_path, &dep_cfg, NULL) != 0) {
                err("cannot load lib config: %s", dep_cfg_path);
                return -1;
            }

            /* collect the lib's sources (explicit list or src/ scan) */
            char lib_srcs[MAX_SRC_FILES][512];
            int lib_src_count = 0;
            if (dep_cfg.source_count > 0) {
                for (int j = 0; j < dep_cfg.source_count; j++)
                    snprintf(lib_srcs[lib_src_count++], 512, "%s/%s",
                             base, dep_cfg.sources[j]);
            } else {
                char lib_src_dir[512];
                snprintf(lib_src_dir, sizeof(lib_src_dir), "%s/src", base);
                if (!fs_exists(lib_src_dir))
                    snprintf(lib_src_dir, sizeof(lib_src_dir), "%s", base);
                fs_collect_sources(lib_src_dir, lib_srcs, MAX_SRC_FILES,
                                   &lib_src_count);
            }

            /* the lib's include flags (its public headers) */
            char lib_inc[2048];
            int lib_include_count = dep_cfg.include_count;
            dep_cfg.include_count = 0;
            build_include_flags(&dep_cfg, pkg_dir, config_file, lib_inc,
                                sizeof(lib_inc), NULL);
            int lioff = (int)strlen(lib_inc);
            for (int j = 0; j < lib_include_count; j++)
                lioff += snprintf(lib_inc + lioff, sizeof(lib_inc) - lioff,
                                  "-I%s/%s ", base, dep_cfg.includes[j]);

            char dep_a[512];
            snprintf(dep_a, sizeof(dep_a), "%s/lib%s.a",
                     out_dir, cfg->deps[i].name);

            info("Compiling", "%s (%s lib)", cfg->deps[i].name,
                 release ? "release" : "debug");
            if (archive_objects(cc->cc, cc->cflags, pkg_defines, mode_flags,
                                lib_inc, lib_srcs, lib_src_count, dep_a) != 0)
                return -1;

            strncpy(lib_archives[lib_archive_count++], dep_a, 511);
        } else {
            /* non-lib dep: compile its sources straight in */
            char one_dep_files[MAX_SRC_FILES][512];
            int one_count = 0;
            Config single;
            memset(&single, 0, sizeof(single));
            single.deps[0] = cfg->deps[i];
            single.dep_count = 1;
            strncpy(single.src_dir, cfg->src_dir, MAX_PATH_LEN - 1);
            build_collect_pkg_sources(&single, pkg_dir, config_file,
                                      one_dep_files, MAX_SRC_FILES,
                                      &one_count, NULL);
            for (int j = 0; j < one_count && pkg_count < MAX_SRC_FILES; j++)
                strncpy(pkg_files[pkg_count++], one_dep_files[j], 511);
        }
    }

    char cmd[16384];
    int off = snprintf(cmd, sizeof(cmd), "%s %s %s %s %s ",
                       cc->cc, cc->cflags, pkg_defines, mode_flags, includes);

    for (int i = 0; i < src_count; i++)
        off += snprintf(cmd + off, sizeof(cmd) - off, "'%s' ", src_files[i]);

    for (int i = 0; i < pkg_count; i++)
        off += snprintf(cmd + off, sizeof(cmd) - off, "'%s' ", pkg_files[i]);

    /* link any built lib archives */
    for (int i = 0; i < lib_archive_count; i++)
        off += snprintf(cmd + off, sizeof(cmd) - off, "'%s' ", lib_archives[i]);

    char output[512];
    snprintf(output, sizeof(output), "%s/%s", out_dir, cfg->name);
    off += snprintf(cmd + off, sizeof(cmd) - off, "-o '%s'", output);

    /* project ldflags */
    char all_ldflags[1024] = {0};
    if (strlen(cc->ldflags) > 0)
        strncpy(all_ldflags, cc->ldflags, sizeof(all_ldflags) - 1);

    /* package ldflags */
    collect_pkg_ldflags(cfg, pkg_dir, config_file, all_ldflags,
                        sizeof(all_ldflags), fw);

    if (strlen(all_ldflags) > 0)
        off += snprintf(cmd + off, sizeof(cmd) - off, " %s", all_ldflags);

    info("Compiling", "%s (%s)", cfg->name, release ? "release" : "debug");
    fflush(stdout);
    int ret = system(cmd);
    if (ret != 0) {
        err("compilation failed");
        return -1;
    }

    info("Finished", "%s", output);
    return 0;
}

int c_test(const Config *cfg, int release, const char *build_dir,
           const char *pkg_dir, const char *config_file, const char *test_dir,
           void *userdata) {
    GooseFramework *fw = (GooseFramework *)userdata;
    CConfig *cc = (CConfig *)fw->custom_data;

    if (!fs_exists(test_dir)) {
        err("no %s/ directory found", test_dir);
        return 1;
    }

    /* collect test files */
    char test_files[MAX_SRC_FILES][512];
    int test_count = 0;
    fs_collect_sources(test_dir, test_files, MAX_SRC_FILES, &test_count);

    if (test_count == 0) {
        warn("Test", "no test files found in %s/", test_dir);
        return 0;
    }

    if (build_transpile(cfg, build_dir) != 0)
        return 1;

    char gen_dir[512];
    snprintf(gen_dir, sizeof(gen_dir), "%s/gen", build_dir);
    int has_gen = fs_exists(gen_dir);
    char src_files[MAX_SRC_FILES][512];
    int src_count = collect_project_sources(cfg, gen_dir, src_files);

    /* collect package sources */
    char pkg_files[MAX_SRC_FILES][512];
    int pkg_count = 0;
    build_collect_pkg_sources(cfg, pkg_dir, config_file, pkg_files,
                              MAX_SRC_FILES, &pkg_count, NULL);

    info("Testing", "%s v%s", cfg->name, cfg->version);

    int passed = 0, failed = 0;

    for (int t = 0; t < test_count; t++) {
        /* derive test name from file */
        const char *fname = strrchr(test_files[t], '/');
        fname = fname ? fname + 1 : test_files[t];
        char tname[128];
        strncpy(tname, fname, 127);
        char *dot = strrchr(tname, '.');
        if (dot) *dot = '\0';

        char tout_dir[512];
        snprintf(tout_dir, sizeof(tout_dir), "%s/test", build_dir);
        fs_mkdir(build_dir);
        fs_mkdir(tout_dir);

        char bin[512];
        snprintf(bin, sizeof(bin), "%s/%s", tout_dir, tname);

        /* compile: test file + project sources (skip main.c) + pkg sources */
        char cmd[8192];
        const char *mode_flags = release ? "-O2 -DNDEBUG" : "-g -DDEBUG";
        int off = snprintf(cmd, sizeof(cmd), "%s %s %s ",
                           cc->cc, cc->cflags, mode_flags);

        /* project includes */
        for (int i = 0; i < cfg->include_count; i++)
            off += snprintf(cmd + off, sizeof(cmd) - off, "-I%s ",
                            cfg->includes[i]);

        /* package include paths */
        for (int i = 0; i < cfg->dep_count; i++) {
            char base[512];
            build_dep_base(&cfg->deps[i], pkg_dir, base, sizeof(base));
            char pcfg[512];
            snprintf(pcfg, sizeof(pcfg), "%s/%s", base, config_file);
            if (fs_exists(pcfg)) {
                Config pkg_cfg;
                if (config_load(pcfg, &pkg_cfg, NULL) == 0) {
                    for (int j = 0; j < pkg_cfg.include_count; j++) {
                        char inc[512];
                        snprintf(inc, sizeof(inc), "%s/%s",
                                 base, pkg_cfg.includes[j]);
                        off += snprintf(cmd + off, sizeof(cmd) - off,
                                        "-I%s ", inc);
                    }
                    continue;
                }
            }
            /* fallback */
            char inc[512];
            snprintf(inc, sizeof(inc), "%s/src", base);
            if (fs_exists(inc))
                off += snprintf(cmd + off, sizeof(cmd) - off, "-I%s ", inc);
            off += snprintf(cmd + off, sizeof(cmd) - off, "-I%s ", base);
        }

        /* generated source include path */
        if (has_gen)
            off += snprintf(cmd + off, sizeof(cmd) - off, "-I%s ", gen_dir);

        /* test file itself */
        off += snprintf(cmd + off, sizeof(cmd) - off, "'%s' ", test_files[t]);

        /* project .c files except main.c */
        for (int i = 0; i < src_count; i++) {
            const char *base = strrchr(src_files[i], '/');
            base = base ? base + 1 : src_files[i];
            if (strcmp(base, "main.c") == 0) continue;
            off += snprintf(cmd + off, sizeof(cmd) - off, "'%s' ", src_files[i]);
        }

        /* package .c files */
        for (int i = 0; i < pkg_count; i++)
            off += snprintf(cmd + off, sizeof(cmd) - off, "'%s' ", pkg_files[i]);

        off += snprintf(cmd + off, sizeof(cmd) - off, "-o '%s'", bin);

        /* ldflags */
        if (strlen(cc->ldflags) > 0)
            off += snprintf(cmd + off, sizeof(cmd) - off, " %s", cc->ldflags);
        for (int pi = 0; pi < cfg->dep_count; pi++) {
            char base[512];
            build_dep_base(&cfg->deps[pi], pkg_dir, base, sizeof(base));
            char plp[512];
            snprintf(plp, sizeof(plp), "%s/%s", base, config_file);
            if (!fs_exists(plp)) continue;
            Config pc;
            CConfig package;
            if (load_package_config(plp, &pc, fw, &package) == 0 &&
                package.ldflags[0])
                off += snprintf(cmd + off, sizeof(cmd) - off,
                                " %s", package.ldflags);
        }

        /* compile */
        fflush(stdout);
        if (system(cmd) != 0) {
            cprintf(CLR_RED, "      FAIL ");
            printf("%s (compile error)\n", tname);
            failed++;
            continue;
        }

        /* run */
        char runcmd[1024];
        snprintf(runcmd, sizeof(runcmd), "'%s' 2>&1", bin);
        int ret = system(runcmd);
        if (ret == 0) {
            cprintf(CLR_GREEN, "      PASS ");
            printf("%s\n", tname);
            passed++;
        } else {
            cprintf(CLR_RED, "      FAIL ");
            printf("%s (exit %d)\n", tname, ret);
            failed++;
        }
    }

    printf("\n");
    info("Results", "%d passed, %d failed, %d total",
         passed, failed, passed + failed);

    return failed > 0 ? 1 : 0;
}

int c_run(const Config *cfg, int release, const char *build_dir,
          const char *pkg_dir, const char *config_file,
          int argc, char **argv, void *userdata) {
    GooseFramework *fw = (GooseFramework *)userdata;

    if (c_build(cfg, release, build_dir, pkg_dir, config_file, userdata) != 0)
        return 1;

    char bin[512];
    snprintf(bin, sizeof(bin), "./%s/%s/%s",
             build_dir, release ? "release" : "debug", cfg->name);

    info("Running", "%s", bin);
    printf("\n");
    fflush(stdout);

    /* pass remaining args (skip --release) */
    char cmd[4096];
    int off = snprintf(cmd, sizeof(cmd), "'%s'", bin);
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--release") == 0 || strcmp(argv[i], "-r") == 0)
            continue;
        off += snprintf(cmd + off, sizeof(cmd) - off, " '%s'", argv[i]);
    }

    (void)fw;
    return system(cmd);
}

int c_install(const Config *cfg, const char *prefix, const char *build_dir,
              const char *pkg_dir, const char *config_file, void *userdata) {
    if (c_build(cfg, 1, build_dir, pkg_dir, config_file, userdata) != 0)
        return 1;

    char src[512], dest[512];
    snprintf(src, sizeof(src), "%s/release/%s", build_dir, cfg->name);
    snprintf(dest, sizeof(dest), "%s/bin/%s", prefix, cfg->name);

    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "install -d '%s/bin' && install -m 755 '%s' '%s'",
             prefix, src, dest);

    info("Installing", "%s -> %s", cfg->name, dest);
    fflush(stdout);
    if (system(cmd) != 0) {
        err("installation failed (try with sudo?)");
        return 1;
    }

    info("Installed", "%s", dest);
    return 0;
}

int c_clean(const char *build_dir, void *userdata) {
    (void)userdata;
    if (fs_exists(build_dir)) {
        info("Cleaning", "%s/", build_dir);
        return fs_rmrf(build_dir);
    }
    info("Clean", "nothing to clean");
    return 0;
}

int c_transpile(const Config *cfg, const char *build_dir, void *userdata) {
    (void)userdata;
    return build_transpile(cfg, build_dir);
}
