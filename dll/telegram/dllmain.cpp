#include <windows.h>

#include <integrations/telegram/render_probe.hpp>
#include <rgf/module/entry.hpp>
#include <string>

#include "diagnostics.hpp"

namespace {

void OnAttach() {
  const auto kFilter{integrations::telegram::MessageSenderFilter::ForUser(
      RGF_TELEGRAM_MASKED_USER_ID)};
  if (!kFilter) {
    integrations::telegram::RunDiagnostics(
        std::string{"render_probe=unavailable\nstep=validating the selected "
                    "Telegram user\nreason="} +
        kFilter.error().message() + "\n");
    return;
  }
  integrations::telegram::RunRenderProbe(
      *kFilter, &integrations::telegram::RunDiagnostics);
}

}  // namespace

BOOL APIENTRY DllMain(HINSTANCE instance, DWORD reason,
                      [[maybe_unused]] LPVOID reserved) {
  return rgf::module::DllEntry(instance, reason, &OnAttach);
}
