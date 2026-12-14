#pragma once

#include <windows.h>

namespace rgf::injector {

struct Target {
  PCWSTR processImage;
  PCWSTR dllName;
};

int Run(const Target& target);

}  // namespace rgf::injector
