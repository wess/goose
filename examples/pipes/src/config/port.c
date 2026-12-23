#include "port.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

const char *read_setting(const char *path, char *buffer, size_t capacity) {
    FILE *file = fopen(path, "r");
    if (!file)
        return NULL;
    char *setting = fgets(buffer, (int)capacity, file);
    if (setting && fgetc(file) != EOF)
        setting = NULL;
    fclose(file);
    return setting;
}

int parse_port(const char *setting) {
    if (!setting)
        return -1;
    char *end;
    errno = 0;
    long port = strtol(setting, &end, 10);
    if (setting == end || errno || port < 0 || port > 65535)
        return -1;
    while (isspace((unsigned char)*end))
        end++;
    return *end == '\0' ? (int)port : -1;
}

int validate_port(int port, int lower, int upper) {
    return port >= lower && port <= upper ? port : -1;
}
