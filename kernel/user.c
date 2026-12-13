// This entire demo lives in a dedicated read-only user page.
__attribute__((section(".user"))) void user_start(void) {
    __asm__ volatile ("int $0x80" :: "a"(0), "b"('U') : "memory");
    for (;;)
        __asm__ volatile ("int $0x80" :: "a"(1) : "memory");
}
