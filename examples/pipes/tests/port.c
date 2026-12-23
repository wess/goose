#include "config/port.h"
#include <string.h>

static int count_calls;

static const char *setting(void) {
    count_calls++;
    return "8080";
}

int main(void) {
    const char *literal = "ignored |> pipe()";
    // This |> example stays in a comment.
    int port = setting() |> parse_port() |> validate_port(1024, 65535);
    int invalid = validate_port(("invalid" |> parse_port()), 1024, 65535);
    return port != 8080 || invalid != -1 || count_calls != 1 ||
           strcmp(literal, "ignored |> pipe()") != 0;
}
