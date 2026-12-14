#include <integrations/telegram/adapter.hpp>
#include <integrations/telegram/message_sender_filter.hpp>
#include <integrations/telegram/render_probe.hpp>
#include <string>

#include "internal/diagnostics.hpp"

namespace integrations::telegram {

void Run() {
  const auto kFilter{MessageSenderFilter::ForUser(RGF_TELEGRAM_MASKED_USER_ID)};
  if (!kFilter) {
    RunDiagnostics(
        std::string{"render_probe=unavailable\nstep=validating the selected "
                    "Telegram user\nreason="} +
        kFilter.error().message() + "\n");
    return;
  }
  RunRenderProbe(*kFilter, &RunDiagnostics);
}

}  // namespace integrations::telegram
