#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <spawn.h>
#include <stdarg.h>
#include <sys/wait.h>
#include <unistd.h>
#include "config.h"
#include "../headers/config.h"
#include "../headers/build.h"
#include "../headers/framework.h"
#include "../headers/fs.h"
#include "../headers/color.h"
#include "../transpile.h"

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

static int object_command(char *command, size_t capacity, const char *cc,
                          const char *flags, const char *source,
                          const char *original, const char *output) {
    char quoted_source[4 * MAX_PATH_LEN + 3], quoted_output[4 * 1050 + 3];
    fs_shell_quote(source, quoted_source);
    fs_shell_quote(output, quoted_output);
    char quote_flag[4 * MAX_PATH_LEN + sizeof("-iquote ''")];
    quote_flag[0] = '\0';
    if (original && *original) {
        char dir[MAX_PATH_LEN];
        strcpy(dir, original);
        char *separator = strrchr(dir, '/');
        if (!separator)
            strcpy(dir, ".");
        else if (separator == dir)
            separator[1] = '\0';
        else
            *separator = '\0';
        strcpy(quote_flag, "-iquote ");
        fs_shell_quote(dir, quote_flag + strlen(quote_flag));
    }
    int length = snprintf(command, capacity, "%s %s %s -c %s -o %s",
                          cc, quote_flag, flags, quoted_source, quoted_output);
    if (length < 0 || (size_t)length >= capacity) {
        err("compiler command too long for %s", source);
        return -1;
    }
    return 0;
}

static int compile_archive_objects(const char *cc, const char *flags,
                                   const char *obj_dir, char srcs[][512],
                                   char originals[][512], int src_count, int jobs) {
    pid_t children[MAX_SRC_FILES];
    fflush(stdout);

    for (int first = 0; first < src_count; first += jobs) {
        int started = 0;
        int failed = 0;
        for (; started < jobs && first + started < src_count; started++) {
            int i = first + started;
            /* Source files in different directories can share a basename. */
            char output[1050], cmd[16384];
            snprintf(output, sizeof(output), "%s/%d.o", obj_dir, i);
            if (object_command(cmd, sizeof(cmd), cc, flags, srcs[i],
                               originals ? originals[i] : NULL, output) != 0) {
                failed = 1;
                break;
            }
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
                           char srcs[][512], char originals[][512], int src_count,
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
    char flags[8192];
    snprintf(flags, sizeof(flags), "%s %s %s %s", cflags, defines, mode_flags, includes);

    int result = -1;
    if (compile_archive_objects(cc, flags, obj_dir, srcs, originals, src_count, jobs) != 0)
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

static int compile_generated_source(const char *cc, const char *flags,
                                    char file[MAX_PATH_LEN], const char *original) {
    if (!*original)
        return 0;
    char object[MAX_PATH_LEN];
    int length = snprintf(object, sizeof(object), "%s.o", file);
    if (length < 0 || length >= (int)sizeof(object)) {
        err("object path too long for %s", original);
        return -1;
    }
    char cmd[16384];
    if (object_command(cmd, sizeof(cmd), cc, flags, file, original, object) != 0)
        return -1;
    fflush(stdout);
    if (system(cmd) != 0) {
        err("compilation failed: %s", original);
        return -1;
    }
    strcpy(file, object);
    return 0;
}

static int append_command(char *cmd, size_t capacity, int *offset,
                          const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int length = vsnprintf(cmd + *offset, capacity - *offset, format, arguments);
    va_end(arguments);
    if (length < 0 || (size_t)length >= capacity - *offset) {
        err("compiler command too long");
        return -1;
    }
    *offset += length;
    return 0;
}

static int append_file(char *cmd, size_t capacity, int *offset, const char *path) {
    char quoted[4 * MAX_PATH_LEN + 3];
    fs_shell_quote(path, quoted);
    return append_command(cmd, capacity, offset, "%s ", quoted);
}

static int build_prepared(const Config *cfg, int release, const char *build_dir,
                          const char *pkg_dir, const char *config_file,
                          GooseFramework *fw, BuildSources *sources) {
    CConfig *cc = (CConfig *)fw->custom_data;

    char out_dir[512];
    snprintf(out_dir, sizeof(out_dir), "%s/%s",
             build_dir, release ? "release" : "debug");
    fs_mkdir(build_dir);
    fs_mkdir(out_dir);

    char gen_dir[512];
    snprintf(gen_dir, sizeof(gen_dir), "%s/gen", build_dir);

    if (sources->count == 0) {
        err("no source files found in %s/", cfg->src_dir);
        return -1;
    }

    char includes[4096];
    build_include_flags(cfg, pkg_dir, config_file, includes,
                        sizeof(includes), NULL);

    if (fs_exists(gen_dir)) {
        int ioff = (int)strlen(includes);
        snprintf(includes + ioff, sizeof(includes) - ioff, "-I%s ", gen_dir);
    }

    char pkg_defines[2048] = {0};
    collect_pkg_defines(cfg, pkg_dir, config_file, pkg_defines,
                        sizeof(pkg_defines), fw);

    const char *mode_flags = release ? "-O2 -DNDEBUG" : "-g -DDEBUG";

    if (strcmp(cfg->type, "lib") == 0) {
        char out_a[512];
        snprintf(out_a, sizeof(out_a), "%s/lib%s.a", out_dir, cfg->name);

        info("Compiling", "%s (%s lib)", cfg->name,
             release ? "release" : "debug");
        if (archive_objects(cc->cc, cc->cflags, pkg_defines, mode_flags,
                            includes, sources->files, sources->originals,
                            sources->count, out_a) != 0)
            return -1;

        info("Finished", "%s", out_a);
        return 0;
    }

    char pkg_files[MAX_SRC_FILES][512];
    int pkg_count = 0;
    char lib_archives[MAX_DEPS][512];
    int lib_archive_count = 0;

    for (int i = 0; i < cfg->dep_count; i++) {
        const Dependency *dep = &cfg->deps[i];
        char base[512];
        build_dep_base(dep, pkg_dir, base, sizeof(base));

        char dep_cfg_path[512];
        snprintf(dep_cfg_path, sizeof(dep_cfg_path), "%s/%s", base, config_file);
        Config dep_cfg;
        int has_config = fs_exists(dep_cfg_path) && config_load(dep_cfg_path, &dep_cfg, NULL) == 0;
        int is_lib = has_config && strcmp(dep_cfg.type, "lib") == 0;

        char lib_srcs[MAX_SRC_FILES][512];
        char (*files)[512] = is_lib ? lib_srcs : pkg_files + pkg_count;
        int capacity = is_lib ? MAX_SRC_FILES : MAX_SRC_FILES - pkg_count;
        int count = has_config ? dep_cfg.source_count : 0;
        if (count > 0) {
            if (count > capacity)
                count = capacity;
            for (int j = 0; j < count; j++)
                snprintf(files[j], sizeof(files[j]), "%s/%s", base, dep_cfg.sources[j]);
        } else {
            char src_dir[512];
            snprintf(src_dir, sizeof(src_dir), "%s/src", base);
            fs_collect_sources(fs_exists(src_dir) ? src_dir : base, files, capacity, &count);
        }
        if (!is_lib) {
            pkg_count += count;
            continue;
        }

        char lib_inc[2048];
        int lib_include_count = dep_cfg.include_count;
        dep_cfg.include_count = 0;
        build_include_flags(&dep_cfg, pkg_dir, config_file, lib_inc, sizeof(lib_inc), NULL);
        int lioff = (int)strlen(lib_inc);
        for (int j = 0; j < lib_include_count; j++)
            lioff += snprintf(lib_inc + lioff, sizeof(lib_inc) - lioff, "-I%s/%s ", base,
                              dep_cfg.includes[j]);

        char *dep_a = lib_archives[lib_archive_count];
        snprintf(dep_a, sizeof(lib_archives[0]), "%s/lib%s.a", out_dir, dep->name);

        info("Compiling", "%s (%s lib)", dep->name, release ? "release" : "debug");
        if (archive_objects(cc->cc, cc->cflags, pkg_defines, mode_flags, lib_inc,
                            lib_srcs, NULL, count, dep_a) != 0)
            return -1;
        lib_archive_count++;
    }

    char flags[8192];
    snprintf(flags, sizeof(flags), "%s %s %s %s",
             cc->cflags, pkg_defines, mode_flags, includes);
    info("Compiling", "%s (%s)", cfg->name, release ? "release" : "debug");
    for (int i = 0; i < sources->count; i++)
        if (compile_generated_source(cc->cc, flags, sources->files[i],
                                     sources->originals[i]) != 0)
            return -1;

    char cmd[16384];
    int off = snprintf(cmd, sizeof(cmd), "%s %s ", cc->cc, flags);
    for (int i = 0; i < sources->count; i++)
        if (!sources->originals[i][0] &&
            append_file(cmd, sizeof(cmd), &off, sources->files[i]) != 0)
            return -1;

    for (int i = 0; i < pkg_count; i++)
        if (append_file(cmd, sizeof(cmd), &off, pkg_files[i]) != 0)
            return -1;

    /* A language override in cflags applies to sources, not generated objects. */
    if (cfg->plugin_count && append_command(cmd, sizeof(cmd), &off, "-x none ") != 0)
        return -1;
    for (int i = 0; i < sources->count; i++)
        if (sources->originals[i][0] &&
            append_file(cmd, sizeof(cmd), &off, sources->files[i]) != 0)
            return -1;

    /* link any built lib archives */
    for (int i = 0; i < lib_archive_count; i++)
        if (append_file(cmd, sizeof(cmd), &off, lib_archives[i]) != 0)
            return -1;

    char output[512];
    snprintf(output, sizeof(output), "%s/%s", out_dir, cfg->name);

    /* project ldflags */
    char all_ldflags[1024] = {0};
    if (strlen(cc->ldflags) > 0)
        strncpy(all_ldflags, cc->ldflags, sizeof(all_ldflags) - 1);

    /* package ldflags */
    collect_pkg_ldflags(cfg, pkg_dir, config_file, all_ldflags,
                        sizeof(all_ldflags), fw);

    if (append_command(cmd, sizeof(cmd), &off, "-o ") != 0 ||
        append_file(cmd, sizeof(cmd), &off, output) != 0 ||
        append_command(cmd, sizeof(cmd), &off, "%s", all_ldflags) != 0)
        return -1;
    fflush(stdout);
    int ret = system(cmd);
    if (ret != 0) {
        err("compilation failed");
        return -1;
    }

    info("Finished", "%s", output);
    return 0;
}

int c_build(const Config *cfg, int release, const char *build_dir,
            const char *pkg_dir, const char *config_file, void *userdata) {
    BuildSources sources;
    int lock = build_prepare_sources(cfg, build_dir, NULL, &sources, NULL);
    if (lock < 0)
        return -1;
    int result = build_prepared(cfg, release, build_dir, pkg_dir, config_file,
                                userdata, &sources);
    close(lock);
    return result;
}

static const char *source_name(const BuildSources *sources, int index) {
    const char *file = sources->originals[index][0] ?
                       sources->originals[index] : sources->files[index];
    const char *name = strrchr(file, '/');
    return name ? name + 1 : file;
}

static int is_entrypoint(const Config *cfg, const BuildSources *sources, int index) {
    const char *name = source_name(sources, index);
    if (strcmp(name, "main.c") == 0)
        return 1;
    if (!sources->originals[index][0] || strncmp(name, "main", 4) != 0)
        return 0;
    for (int p = 0; p < cfg->plugin_count; p++)
        if (cfg->plugins[p].ext[0] && strcmp(name + 4, cfg->plugins[p].ext) == 0)
            return 1;
    return 0;
}

static int test_prepared(const Config *cfg, int release, const char *build_dir,
                         const char *pkg_dir, const char *config_file,
                         const char *test_dir, GooseFramework *fw,
                         BuildSources *sources, BuildSources *tests) {
    if (tests->count == 0) {
        warn("Test", "no test files found in %s/", test_dir);
        return 0;
    }

    CConfig *cc = (CConfig *)fw->custom_data;
    char includes[4096];
    build_include_flags(cfg, pkg_dir, config_file, includes, sizeof(includes), NULL);

    char gen_dir[512];
    snprintf(gen_dir, sizeof(gen_dir), "%s/gen", build_dir);
    if (fs_exists(gen_dir)) {
        size_t off = strlen(includes);
        snprintf(includes + off, sizeof(includes) - off, "-I%s ", gen_dir);
    }

    const char *mode_flags = release ? "-O2 -DNDEBUG" : "-g -DDEBUG";
    char flags[8192];
    snprintf(flags, sizeof(flags), "%s %s %s", cc->cflags, mode_flags, includes);
    for (int i = 0; i < sources->count; i++) {
        if (!is_entrypoint(cfg, sources, i) &&
            compile_generated_source(cc->cc, flags, sources->files[i],
                                     sources->originals[i]) != 0)
            return 1;
    }

    /* collect package sources */
    char pkg_files[MAX_SRC_FILES][512];
    int pkg_count = 0;
    build_collect_pkg_sources(cfg, pkg_dir, config_file, pkg_files,
                              MAX_SRC_FILES, &pkg_count, NULL);

    info("Testing", "%s v%s", cfg->name, cfg->version);

    int passed = 0, failed = 0;

    for (int t = 0; t < tests->count; t++) {
        char tname[128];
        snprintf(tname, sizeof(tname), "%s", source_name(tests, t));
        char *dot = strrchr(tname, '.');
        if (dot) *dot = '\0';

        char tout_dir[512];
        snprintf(tout_dir, sizeof(tout_dir), "%s/test", build_dir);
        fs_mkdir(tout_dir);

        char bin[512];
        snprintf(bin, sizeof(bin), "%s/%s", tout_dir, tname);

        if (compile_generated_source(cc->cc, flags, tests->files[t],
                                     tests->originals[t]) != 0) {
            failed++;
            continue;
        }

        char cmd[16384];
        int off = snprintf(cmd, sizeof(cmd), "%s %s ", cc->cc, flags);
        if (!tests->originals[t][0] &&
            append_file(cmd, sizeof(cmd), &off, tests->files[t]) != 0)
            return 1;
        for (int i = 0; i < sources->count; i++) {
            if (!sources->originals[i][0] && !is_entrypoint(cfg, sources, i) &&
                append_file(cmd, sizeof(cmd), &off, sources->files[i]) != 0)
                return 1;
        }
        for (int i = 0; i < pkg_count; i++)
            if (append_file(cmd, sizeof(cmd), &off, pkg_files[i]) != 0)
                return 1;

        if (cfg->plugin_count && append_command(cmd, sizeof(cmd), &off, "-x none ") != 0)
            return 1;
        if (tests->originals[t][0] &&
            append_file(cmd, sizeof(cmd), &off, tests->files[t]) != 0)
            return 1;
        for (int i = 0; i < sources->count; i++) {
            if (sources->originals[i][0] && !is_entrypoint(cfg, sources, i) &&
                append_file(cmd, sizeof(cmd), &off, sources->files[i]) != 0)
                return 1;
        }

        if (append_command(cmd, sizeof(cmd), &off, "-o ") != 0 ||
            append_file(cmd, sizeof(cmd), &off, bin) != 0)
            return 1;

        /* ldflags */
        if (cc->ldflags[0] && append_command(cmd, sizeof(cmd), &off, "%s ", cc->ldflags) != 0)
            return 1;
        for (int pi = 0; pi < cfg->dep_count; pi++) {
            char base[512];
            build_dep_base(&cfg->deps[pi], pkg_dir, base, sizeof(base));
            char plp[512];
            snprintf(plp, sizeof(plp), "%s/%s", base, config_file);
            if (!fs_exists(plp)) continue;
            Config pc;
            CConfig package;
            if (load_package_config(plp, &pc, fw, &package) == 0 &&
                package.ldflags[0] &&
                append_command(cmd, sizeof(cmd), &off, "%s ", package.ldflags) != 0)
                return 1;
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

int c_test(const Config *cfg, int release, const char *build_dir,
           const char *pkg_dir, const char *config_file, const char *test_dir,
           void *userdata) {
    if (!fs_exists(test_dir)) {
        err("no %s/ directory found", test_dir);
        return 1;
    }
    BuildSources sources, tests;
    int lock = build_prepare_sources(cfg, build_dir, test_dir, &sources, &tests);
    if (lock < 0)
        return 1;
    int result = test_prepared(cfg, release, build_dir, pkg_dir, config_file,
                               test_dir, userdata, &sources, &tests);
    close(lock);
    return result;
}

int c_run(const Config *cfg, int release, const char *build_dir,
          const char *pkg_dir, const char *config_file,
          int argc, char **argv, void *userdata) {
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
