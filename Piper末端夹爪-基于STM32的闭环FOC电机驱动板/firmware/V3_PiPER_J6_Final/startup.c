#include <stdint.h>
#include <stddef.h>

/* The freestanding build uses this ABI helper for zeroed stack objects. */
void __aeabi_memclr4(void *destination, size_t bytes)
{
    volatile unsigned char *out = destination;
    while (bytes--) *out++ = 0;
}

int main(void);
void Reset_Handler(void);

static void Fault_Handler(void)
{
    for (;;) {
    }
}

/* The test uses no interrupts and no initialized or zero-initialized RAM. */
__attribute__((section(".vectors"), used))
const uintptr_t vectors[16] = {
    [0] = 0x20004000u,
    [1] = (uintptr_t)Reset_Handler,
    [2] = (uintptr_t)Fault_Handler,
    [3] = (uintptr_t)Fault_Handler,
    [4] = (uintptr_t)Fault_Handler,
    [5] = (uintptr_t)Fault_Handler,
    [6] = (uintptr_t)Fault_Handler,
    [11] = (uintptr_t)Fault_Handler,
    [12] = (uintptr_t)Fault_Handler,
    [14] = (uintptr_t)Fault_Handler,
    [15] = (uintptr_t)Fault_Handler,
};

void Reset_Handler(void)
{
    (void)main();
    Fault_Handler();
}
