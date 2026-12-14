#pragma once

#ifdef __i386__
#define RGF_ARCH_GNU_I386
#endif

#if defined(RGF_ARCH_GNU_I386) || defined(_M_IX86)
#define RGF_ARCH_X86
#endif

#if defined(__x86_64__) || defined(_M_X64)
#define RGF_ARCH_X64
#endif
