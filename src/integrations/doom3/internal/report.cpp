#include "report.hpp"

#include <integrations/doom3/settings.hpp>
#include <integrations/doom3/world.hpp>
#include <rgf/app/log.hpp>

namespace integrations::doom3::internal {

void LogReport(const SessionStats& session, const FrameStats& frame,
               const Settings& settings) {
  rgf::app::Logf(
      "[rgf/doom3] frames=%llu corrections=%llu player=%08lx mouse4=%u "
      "candidates=%lu visible=%lu target=%lu\n",
      static_cast<unsigned long long>(session.frames.load()),
      static_cast<unsigned long long>(session.corrections.load()),
      static_cast<unsigned long>(frame.player),
      static_cast<unsigned>(frame.held),
      static_cast<unsigned long>(frame.candidates),
      static_cast<unsigned long>(frame.visible),
      static_cast<unsigned long>(frame.target));
  rgf::app::Logf(
      "[rgf/doom3] overlay=%llu entities=%lu boxes=%lu menu=%u esp=%u "
      "aim=%u cone=%.0f\n",
      static_cast<unsigned long long>(session.rendered.load()),
      static_cast<unsigned long>(session.entities.load()),
      static_cast<unsigned long>(session.boxes.load()),
      static_cast<unsigned>(settings.menu.load()),
      static_cast<unsigned>(settings.esp.load()),
      static_cast<unsigned>(settings.aim.load()),
      static_cast<double>(settings.aimCone.load()));
}

}  // namespace integrations::doom3::internal
