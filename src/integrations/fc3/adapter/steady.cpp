#include "steady.hpp"

#include <integrations/fc3/settings.hpp>
#include <integrations/fc3/weapon.hpp>
#include <rgf/hook/held_patch.hpp>

namespace integrations::fc3::adapter {

void SteadyAim() noexcept {
  static rgf::hook::HeldPatch recoil{&integrations::fc3::SuppressRecoil};
  static rgf::hook::HeldPatch spread{&integrations::fc3::SuppressSpread};
  static rgf::hook::HeldPatch sway{&integrations::fc3::SuppressSway};
  static rgf::hook::HeldPatch spentRounds{
      &integrations::fc3::IgnoreSpentRounds};
  static rgf::hook::HeldPatch emptyMagazine{
      &integrations::fc3::IgnoreEmptyMagazine};

  const rgf::config::Settings& kSettings{rgf::config::Current()};
  recoil.Follow(kSettings.noRecoil.load());
  spread.Follow(kSettings.noSpread.load());
  sway.Follow(kSettings.noSway.load());
  spentRounds.Follow(kSettings.infiniteAmmo.load());
  emptyMagazine.Follow(kSettings.infiniteAmmo.load());
}

}  // namespace integrations::fc3::adapter
