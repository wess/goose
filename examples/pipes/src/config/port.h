#ifndef PIPES_PORT_H
#define PIPES_PORT_H

#include <stddef.h>

const char *read_setting(const char *path, char *buffer, size_t capacity);
int parse_port(const char *setting);
int validate_port(int port, int lower, int upper);

#endif
