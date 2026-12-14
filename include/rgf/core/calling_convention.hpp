#pragma once

#include <rgf/core/architecture.hpp>

#ifdef RGF_ARCH_GNU_I386
#define RGF_ENGINE_CALL __attribute__((fastcall))
#define RGF_CDECL __attribute__((cdecl))
#define RGF_STDCALL __attribute__((stdcall))
#define RGF_THISCALL __attribute__((thiscall))
#define RGF_VECTORCALL __attribute__((vectorcall))
#else
#define RGF_ENGINE_CALL
#define RGF_CDECL
#define RGF_STDCALL
#define RGF_THISCALL
#define RGF_VECTORCALL
#endif
