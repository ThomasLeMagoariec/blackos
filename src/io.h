#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void __attribute__((cdecl)) i686_outb(uint16_t port, uint8_t value);
void __attribute__((cdecl)) i686_outw(uint16_t port, uint16_t value);
uint8_t __attribute__((cdecl)) i686_inb(uint16_t port);
uint16_t __attribute__((cdecl)) i686_inw(uint16_t port);
uint8_t __attribute__((cdecl)) i686_enableInterrupts();
uint8_t __attribute__((cdecl)) i686_disableInterrupts();

void i686_iowait();
void __attribute__((cdecl)) i686_Panic();

#ifdef __cplusplus
}
#endif
