#include <stdio.h>
#include "config/port.h"

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "port.txt";
    char setting[64];

    int port = read_setting(path, setting, sizeof(setting))
        |> parse_port()
        |> validate_port(1024, 65535);
    if (port < 0) {
        fprintf(stderr, "%s: expected a port from 1024 to 65535\n", path);
        return 1;
    }
    printf("port=%d\n", port);
    return 0;
}
