#include <imgui.h>
#include <windows.h>

#include <atomic>
#include <integrations/fc3/menu/view.hpp>
#include <integrations/fc3/settings.hpp>

namespace integrations::fc3::menu {

namespace {

constexpr float kWidth{300.0F};
constexpr float kHeight{700.0F};

void Toggle(const char* label, std::atomic<bool>& flag) {
  bool value{flag.load()};
  if (ImGui::Checkbox(label, &value)) {
    flag.store(value);
  }
}

void Slider(const char* label, std::atomic<float>& setting, float lowest,
            float highest, const char* format) {
  float value{setting.load()};
  if (ImGui::SliderFloat(label, &value, lowest, highest, format)) {
    setting.store(value);
  }
}

void ShowTargetChoice(rgf::config::Settings& settings);

void ShowAimSettings(rgf::config::Settings& settings) {
  ImGui::SeparatorText("aim");
  Toggle("no recoil", settings.noRecoil);
  Toggle("no sway", settings.noSway);
  Toggle("no spread", settings.noSpread);
  Toggle("infinite magazine", settings.infiniteAmmo);

  bool enabled{settings.aimEnabled.load()};
  if (ImGui::Checkbox("aim assist (hold mouse 4)", &enabled)) {
    settings.aimEnabled.store(enabled);
  }
  if (!enabled) {
    return;
  }

  Toggle("target enemies", settings.aimEnemies);
  Toggle("target animals", settings.fc3.aimAnimals);
  Toggle("target birds", settings.fc3.aimBirds);
  Toggle("target vehicles", settings.fc3.aimVehicles);

  Toggle("trace probe (writes to the log)", settings.traceProbe);
  Toggle("auto fire", settings.autoFire);
  if (settings.autoFire.load()) {
    Slider("fire cone", settings.autoFireCone, rgf::config::kMinAutoFireCone,
           rgf::config::kMaxAutoFireCone, "%.1f deg");
  }

  Slider("smoothing", settings.aimSmoothing, rgf::config::kMinAimSmoothing,
         rgf::config::kMaxAimSmoothing, "%.2f");
  Slider("fov", settings.aimConeDegrees, rgf::config::kMinAimCone,
         rgf::config::kMaxAimCone, "%.0f deg");
  Slider("range", settings.aimRange, rgf::config::kMinAimRange,
         rgf::config::kMaxAimRange, "%.0f m");

  ShowTargetChoice(settings);
}

void ShowTargetChoice(rgf::config::Settings& settings) {
  ImGui::SeparatorText("target choice");
  Slider("weight: aim", settings.aimWeightAim, 0.0F, rgf::config::kMaxWeight,
         "%.2f");
  Slider("weight: distance", settings.aimWeightDistance, 0.0F,
         rgf::config::kMaxWeight, "%.2f");
  Slider("weight: priority", settings.aimWeightPriority, 0.0F,
         rgf::config::kMaxWeight, "%.2f");
  Slider("weight: reachable (targeted kinds)", settings.aimWeightReach, 0.0F,
         rgf::config::kMaxWeight, "%.2f");
  if (settings.aimWeightPriority.load() > 0.0F) {
    Slider("priority: enemies", settings.aimPriorityEnemies, 0.0F,
           rgf::config::kMaxPriority, "%.2f");
    Slider("priority: animals", settings.fc3.aimPriorityAnimals, 0.0F,
           rgf::config::kMaxPriority, "%.2f");
    Slider("priority: birds", settings.fc3.aimPriorityBirds, 0.0F,
           rgf::config::kMaxPriority, "%.2f");
    Slider("priority: vehicles", settings.fc3.aimPriorityVehicles, 0.0F,
           rgf::config::kMaxPriority, "%.2f");
  }
}

}  // namespace

void Draw() noexcept {
  rgf::config::Settings& settings{rgf::config::Current()};

  ImGui::GetIO().MouseDrawCursor = settings.menuVisible;
  if (!settings.menuVisible) {
    return;
  }

  ClipCursor(
      /*lpRect = */ nullptr);

  ImGui::SetNextWindowSize(ImVec2{kWidth, kHeight}, ImGuiCond_FirstUseEver);
  ImGui::Begin("RenderGraft", &settings.menuVisible);

  ImGui::Text("%.1f FPS", static_cast<double>(ImGui::GetIO().Framerate));
  ImGui::SeparatorText("features");
  bool espEnabled{settings.espEnabled.load()};
  if (ImGui::Checkbox("ESP", &espEnabled)) {
    settings.espEnabled.store(espEnabled);
  }

  if (espEnabled) {
    ImGui::SeparatorText("show");
    Toggle("enemies", settings.espEnemies);
    Toggle("allies", settings.fc3.espAllies);
    Toggle("civilians", settings.fc3.espCivilians);
    Toggle("animals", settings.fc3.espAnimals);
    Toggle("birds", settings.fc3.espBirds);
    Toggle("vehicles", settings.fc3.espVehicles);
    Toggle("props", settings.espProps);
    Toggle("debug panel", settings.espPanel);
    Toggle("aim boxes (head / spine)", settings.espAimBoxes);
  }

  ShowAimSettings(settings);

  ImGui::SeparatorText("session");
  ImGui::TextUnformatted("INSERT shows and hides this window");
  if (ImGui::Button("Unload")) {
    settings.unloadRequested = true;
  }

  ImGui::End();
}

}  // namespace integrations::fc3::menu
