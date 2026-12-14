#include <windows.h>

#include <integrations/telegram/adapter.hpp>
#include <rgf/module/entry.hpp>

BOOL APIENTRY DllMain(HINSTANCE instance, DWORD reason,
                      [[maybe_unused]] LPVOID reserved) {
  return rgf::module::DllEntry(instance, reason, &integrations::telegram::Run);
}
