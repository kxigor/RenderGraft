#include <windows.h>

#include <rgf/integrations/fc3/adapter.hpp>
#include <rgf/module/entry.hpp>

BOOL APIENTRY DllMain(HINSTANCE instance, DWORD reason,
                      [[maybe_unused]] LPVOID reserved) {
  return rgf::module::DllEntry(instance, reason, &rgf::integrations::fc3::Run);
}
