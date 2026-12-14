#include "report.hpp"

#include <bit>
#include <integrations/talos/settings.hpp>
#include <rgf/app/log.hpp>

namespace integrations::talos::internal {

void LogReport(const SessionStats& session, const Settings& settings) {
  rgf::app::Logf(
      "[rgf/talos] present=%llu overlay=%llu capture=%llu sampled=%llu "
      "world=%p renderer=%p "
      "objects=%lu markers=%lu menu=%u esp=%u\n",
      static_cast<unsigned long long>(session.presented.load()),
      static_cast<unsigned long long>(session.rendered.load()),
      static_cast<unsigned long long>(session.captured.load()),
      static_cast<unsigned long long>(session.sampled.load()),
      std::bit_cast<const void*>(session.world.load()),
      std::bit_cast<const void*>(session.renderer.load()),
      static_cast<unsigned long>(session.objects.load()),
      static_cast<unsigned long>(session.markers.load()),
      static_cast<unsigned>(settings.menu.load()),
      static_cast<unsigned>(settings.esp.load()));
}

}  // namespace integrations::talos::internal
