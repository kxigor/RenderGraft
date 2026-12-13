#include "injector.hpp"

int main() {
  return rgf::injector::Run(
      {.processImage = L"Doom3.exe", .dllName = L"rgf_doom3.dll"});
}
