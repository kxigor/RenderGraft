#include <windows.h>

#include <rgf/app/log.hpp>
#include <rgf/integrations/talos/talos.hpp>
#include <rgf/module/entry.hpp>

namespace {

void OnAttach() {
  const auto kRun{rgf::integrations::talos::Run()};
  if (!kRun) {
    rgf::app::LogFailure("Talos session", kRun.error());
    rgf::app::Logf("[rgf/talos] error=%d category=%s\n", kRun.error().value(),
                   kRun.error().category().name());
  }
}

}  // namespace

BOOL APIENTRY DllMain(HINSTANCE instance, DWORD reason,
                      [[maybe_unused]] LPVOID reserved) {
  return rgf::module::DllEntry(instance, reason, &OnAttach);
}
