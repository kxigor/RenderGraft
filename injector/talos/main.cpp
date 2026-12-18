#include "injector.hpp"

int main() {
#ifdef _WIN32
  return rgf::injector::Run(
      {.processImage = L"Talos.exe", .dllName = L"rgf_talos.dll"});
#else
  return rgf::injector::Run(
      {.processImage = "Talos", .libraryName = "rgf_talos.so"});
#endif
}
