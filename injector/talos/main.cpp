#include "injector.hpp"

int main() {
  return rgf::injector::Run(
      {.processImage = L"Talos.exe", .dllName = L"rgf_talos.dll"});
}
