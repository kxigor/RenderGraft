#include <integrations/talos/talos.hpp>
#include <rgf/app/log.hpp>
#include <rgf/module/entry.hpp>

namespace {

void OnAttach() {
  const auto kRun{integrations::talos::Run()};
  if (!kRun) {
    rgf::app::LogFailure("Talos session", kRun.error());
    rgf::app::Logf("[rgf/talos] error=%d category=%s\n", kRun.error().value(),
                   kRun.error().category().name());
  }
}

[[gnu::constructor]] void OnLoad() noexcept {
  static_cast<void>(rgf::module::StartModule(&OnAttach));
}

}  // namespace
