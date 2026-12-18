#pragma once

#ifdef _WIN32
#include <windows.h>
#endif

namespace rgf::injector {

#ifdef _WIN32
struct Target {
  PCWSTR processImage;
  PCWSTR dllName;
};
#else
struct Target {
  const char* processImage;
  const char* libraryName;
};
#endif

int Run(const Target& target);

}  // namespace rgf::injector
