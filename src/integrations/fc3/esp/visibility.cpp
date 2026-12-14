#include "visibility.hpp"

#include <integrations/fc3/settings.hpp>

namespace integrations::fc3::esp {

bool Shown(Kind kind) noexcept {
  const rgf::config::Settings& kSettings{rgf::config::Current()};
  switch (kind) {
    case Kind::Enemy:
      return kSettings.espEnemies.load();
    case Kind::Ally:
      return kSettings.fc3.espAllies.load();
    case Kind::Civilian:
      return kSettings.fc3.espCivilians.load();
    case Kind::Predator:
    case Kind::Animal:
      return kSettings.fc3.espAnimals.load();
    case Kind::Bird:
      return kSettings.fc3.espBirds.load();
    case Kind::Vehicle:
      return kSettings.fc3.espVehicles.load();
    case Kind::Prop:
      return kSettings.espProps.load();
    case Kind::Self:
    default:
      return false;
  }
}

}  // namespace integrations::fc3::esp
