#define _XOPEN_SOURCE 700
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "headers/build.h"
#include "headers/color.h"
#include "headers/fs.h"
#include "transpile.h"

static const char *plugin_ext(const Plugin *plugin)
{
    return plugin->ext[0] ? plugin->ext : ".c";
}

static const char *relative_path(const char *path)
{
    while (strncmp(path, "./", 2) == 0)
        path += 2;
    return path;
}

static int has_ext(const char *path, const char *ext)
{
    size_t length = strlen(path);
    size_t ext_length = strlen(ext);
    return length > ext_length && strcmp(path + length - ext_length, ext) == 0;
}

static int is_explicit_alias(const BuildSources *sources, int explicit_count, const char *path,
                             const char *ext)
{
    if (!explicit_count)
        return 0;
    char *resolved = realpath(path, NULL);
    if (!resolved)
        return 0;

    int match = 0;
    for (int i = 0; i < explicit_count && !match; i++) {
        if (!has_ext(sources->files[i], ext))
            continue;
        char *selected = realpath(sources->files[i], NULL);
        match = selected && strcmp(resolved, selected) == 0;
        free(selected);
    }
    free(resolved);
    return match;
}

static int add_sources(BuildSources *sources, const char *dir, const char *ext, int explicit_count)
{
    char found[MAX_SRC_FILES + 1][MAX_PATH_LEN];
    int count;
    fs_collect_ext(dir, ext, found, MAX_SRC_FILES + 1, &count);
    for (int i = 0; i < count; i++) {
        int j = 0;
        while (j < sources->count &&
               strcmp(relative_path(found[i]), relative_path(sources->files[j])) != 0)
            j++;
        if (j < sources->count || is_explicit_alias(sources, explicit_count, found[i], ext))
            continue;
        if (sources->count == MAX_SRC_FILES) {
            err("too many source files in %s (maximum %d)", dir, MAX_SRC_FILES);
            return -1;
        }
        strcpy(sources->files[sources->count++], found[i]);
    }
    return 0;
}

static int collect_sources(const Config *cfg, const char *dir, int explicit_sources,
                           BuildSources *sources)
{
    memset(sources, 0, sizeof(*sources));
    int explicit_count = explicit_sources ? cfg->source_count : 0;
    if (explicit_count) {
        sources->count = explicit_count;
        memcpy(sources->files, cfg->sources, sizeof(sources->files));
    } else if (add_sources(sources, dir, ".c", 0) != 0) {
        return -1;
    }
    /* Custom extensions are independently discovered, as with existing plugins. */
    for (int p = 0; p < cfg->plugin_count; p++) {
        const char *ext = plugin_ext(&cfg->plugins[p]);
        if (strcmp(ext, ".c") != 0 && add_sources(sources, dir, ext, explicit_count) != 0)
            return -1;
    }
    return 0;
}

static int lock_build(const char *build_dir)
{
    char path[MAX_PATH_LEN];
    int length = snprintf(path, sizeof(path), "%s/.genlock", build_dir);
    if (length < 0 || length >= (int)sizeof(path) || fs_mkdir(build_dir) != 0)
        return -1;
    int fd = open(path, O_CREAT | O_CLOEXEC | O_RDWR, 0666);
    if (fd < 0)
        return -1;

    struct flock lock = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
    int result;
    do {
        result = fcntl(fd, F_SETLKW, &lock);
    } while (result < 0 && errno == EINTR);
    if (result == 0)
        return fd;
    close(fd);
    return -1;
}

static int make_parent_dirs(char *path)
{
    for (char *separator = strchr(path + (path[0] == '/'), '/'); separator;
         separator = strchr(separator + 1, '/')) {
        *separator = '\0';
        int result = fs_mkdir(path);
        *separator = '/';
        if (result != 0)
            return -1;
    }
    return 0;
}

static int source_output(char output[MAX_PATH_LEN], const char *gen_dir, const char *scope,
                         const char *input, int index)
{
    const char *relative = relative_path(input);
    int length;
    if (relative[0] == '/' || strncmp(relative, "../", 3) == 0 || strstr(relative, "/../")) {
        const char *base = strrchr(relative, '/');
        length = snprintf(output, MAX_PATH_LEN, "%s/%s/external/%d/%s.c", gen_dir, scope, index,
                          base ? base + 1 : relative);
    } else if (has_ext(relative, ".c")) {
        length = snprintf(output, MAX_PATH_LEN, "%s/%s/c/%s", gen_dir, scope, relative);
    } else {
        length =
            snprintf(output, MAX_PATH_LEN, "%s/%s/custom/%s/source.c", gen_dir, scope, relative);
    }
    if (length < 0 || length >= MAX_PATH_LEN) {
        err("generated source path too long: %s", input);
        return -1;
    }
    return 0;
}

static int run_plugin(const Plugin *plugin, const char *input, const char *output)
{
    char temp[MAX_PATH_LEN + sizeof(".tmp")];
    snprintf(temp, sizeof(temp), "%s.tmp", output);
    char quoted_input[4 * MAX_PATH_LEN + 3], quoted_temp[4 * sizeof(temp) + 3];
    fs_shell_quote(input, quoted_input);
    fs_shell_quote(temp, quoted_temp);
    char command[MAX_CMD_LEN + sizeof(quoted_input) + sizeof(quoted_temp) + 4];
    snprintf(command, sizeof(command), "%s %s > %s", plugin->command, quoted_input, quoted_temp);

    info("Transpiling", "%s (%s)", input, plugin->name);
    fflush(stdout);
    if (system(command) != 0 || rename(temp, output) != 0) {
        err("transpile failed: %s (%s)", input, plugin->name);
        return -1;
    }
    return 0;
}

static int transform_sources(const Config *cfg, const char *gen_dir, const char *scope,
                             BuildSources *sources)
{
    for (int i = 0; i < sources->count; i++) {
        char *source = sources->files[i];
        char *original = sources->originals[i];
        const char *input = source;
        char output[MAX_PATH_LEN];
        for (int p = 0; p < cfg->plugin_count; p++) {
            const Plugin *plugin = &cfg->plugins[p];
            if (!has_ext(source, plugin_ext(plugin)))
                continue;
            if (input == source) {
                if (source_output(output, gen_dir, scope, source, i) != 0)
                    return -1;
                if (make_parent_dirs(output) != 0) {
                    err("cannot create directory for %s", output);
                    return -1;
                }
            }
            if (run_plugin(plugin, input, output) != 0)
                return -1;
            input = output;
        }
        if (input == output) {
            strcpy(original, source);
            strcpy(source, output);
        }
    }
    return 0;
}

int build_prepare_sources(const Config *cfg, const char *build_dir, const char *test_dir,
                          BuildSources *project, BuildSources *tests)
{
    int lock = lock_build(build_dir);
    if (lock < 0) {
        err("cannot lock generated sources in %s", build_dir);
        return -1;
    }
    char gen_dir[MAX_PATH_LEN];
    snprintf(gen_dir, sizeof(gen_dir), "%s/gen", build_dir);
    if (fs_rmrf(gen_dir) != 0) {
        err("cannot clear generated sources in %s", gen_dir);
        close(lock);
        return -1;
    }

    for (int p = 0; p < cfg->plugin_count; p++) {
        const Plugin *plugin = &cfg->plugins[p];
        const char *ext = plugin_ext(plugin);
        if (!plugin->command[0] || ext[0] != '.' || !ext[1] || strchr(ext, '/')) {
            err("plugin %s needs a command and a file extension such as .c", plugin->name);
            close(lock);
            return -1;
        }
    }

    if (collect_sources(cfg, cfg->src_dir, 1, project) == 0 &&
        (!tests || collect_sources(cfg, test_dir, 0, tests) == 0) &&
        transform_sources(cfg, gen_dir, "project", project) == 0 &&
        (!tests || transform_sources(cfg, gen_dir, "tests", tests) == 0))
        return lock;

    fs_rmrf(gen_dir);
    close(lock);
    return -1;
}

int build_transpile(const Config *cfg, const char *build_dir)
{
    if (cfg->plugin_count == 0)
        return 0;
    BuildSources sources;
    int lock = build_prepare_sources(cfg, build_dir, NULL, &sources, NULL);
    if (lock < 0)
        return -1;
    close(lock);
    return 0;
}
