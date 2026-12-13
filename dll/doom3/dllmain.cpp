#include <windows.h>

#include <rgf/app/log.hpp>
#include <rgf/integrations/doom3/doom3.hpp>
#include <rgf/module/entry.hpp>

namespace {

void OnAttach() {
  const auto kRun{rgf::integrations::doom3::Run()};
  if (!kRun) {
    rgf::app::LogFailure("Doom 3 session", kRun.error());
    rgf::app::Logf("[rgf/doom3] error=%d category=%s\n", kRun.error().value(),
                   kRun.error().category().name());
  }
}

}  // namespace

BOOL APIENTRY DllMain(HINSTANCE instance, DWORD reason,
                      [[maybe_unused]] LPVOID reserved) {
  return rgf::module::DllEntry(instance, reason, &OnAttach);
}
