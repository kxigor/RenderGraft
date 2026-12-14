#include "farcry3.hpp"

#include <bit>
#include <cstdint>
#include <integrations/fc3/census.hpp>
#include <integrations/fc3/esp/esp.hpp>
#include <integrations/fc3/settings.hpp>
#include <integrations/fc3/snapshot.hpp>
#include <integrations/fc3/update.hpp>
#include <rgf/app/detour_guard.hpp>
#include <rgf/app/scoped_hooks.hpp>
#include <rgf/core/calling_convention.hpp>
#include <rgf/hook/vmt_hook.hpp>
#include <rgf/hook/vtable.hpp>
#include <rgf/process/memory.hpp>

#include "assist.hpp"
#include "probe.hpp"
#include "steady.hpp"
#include "target.hpp"

namespace integrations::fc3::adapter {

namespace {

constexpr std::uint64_t kStatusInterval{1800};

void RGF_ENGINE_CALL RunAllGroupDetour(void* scheduler) {
  const rgf::app::DetourGuard kInside{};

  if (settings::Current().espEnabled.load()) {
    integrations::fc3::TakeCensus(std::bit_cast<std::uintptr_t>(scheduler));
  }
  ProbeTrace();
  UpdateReach();

  integrations::fc3::RunAllGroupFn original{
      integrations::fc3::OriginalRunAllGroup()};
  if (original != nullptr) {
    original(scheduler);
  }
}

}  // namespace

const char* FarCry3::Name() const noexcept { return "Far Cry 3"; }

void FarCry3::InstallHooks(rgf::app::ScopedHooks& hooks) {
  hooks.Add<integrations::fc3::UpdateBinding>(
      rgf::hook::VmtHook::Create(
          rgf::hook::Vtable{integrations::fc3::RunAllGroupSlot()}, 0),
      &RunAllGroupDetour, "entity update");
}

void FarCry3::OnFrame(
    rgf::render::SurfaceSizeCallback& backBufferSize) noexcept {
  static std::uint64_t frames{0};
  ++frames;

  rgf::process::ForgetReadableRegions();
  integrations::fc3::PublishCensus();
  SteadyAim();
  RunAssist();

  if (frames % kStatusInterval == 0) {
    LogStatus(frames);
  }

  esp::DrawFrame(backBufferSize);
}

}  // namespace integrations::fc3::adapter
