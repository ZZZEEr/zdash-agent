#include "../src/json_builder.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    char buffer[256];
    json_builder_t builder;
    json_builder_init(&builder, buffer, sizeof(buffer));
    assert(builder.length == 0);
    printf("json_builder test scaffolded\n");
    return 0;
}
