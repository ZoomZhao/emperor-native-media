/* Native Unicorn code hook: count each guest instruction visit before execution. */
#include <stdint.h>

void emperor_count_instruction(void *engine, uint64_t address, uint32_t size,
                               void *opaque) {
    (void)engine;
    (void)address;
    (void)size;
    ++*(uint64_t *)opaque;
}
