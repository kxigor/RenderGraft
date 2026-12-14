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

void ShowTargetChoice(settings::Settings& options);

void ShowAimSettings(settings::Settings& options) {
  ImGui::SeparatorText("aim");
  Toggle("no recoil", options.noRecoil);
  Toggle("no sway", options.noSway);
  Toggle("no spread", options.noSpread);
  Toggle("infinite magazine", options.infiniteAmmo);

  bool enabled{options.aimEnabled.load()};
  if (ImGui::Checkbox("aim assist (hold mouse 4)", &enabled)) {
    options.aimEnabled.store(enabled);
  }
  if (!enabled) {
    return;
  }

  Toggle("target enemies", options.aimEnemies);
  Toggle("target animals", options.fc3.aimAnimals);
  Toggle("target birds", options.fc3.aimBirds);
  Toggle("target vehicles", options.fc3.aimVehicles);

  Toggle("trace probe (writes to the log)", options.traceProbe);
  Toggle("auto fire", options.autoFire);
  if (options.autoFire.load()) {
    Slider("fire cone", options.autoFireCone, settings::kMinAutoFireCone,
           settings::kMaxAutoFireCone, "%.1f deg");
  }

  Slider("smoothing", options.aimSmoothing, settings::kMinAimSmoothing,
         settings::kMaxAimSmoothing, "%.2f");
  Slider("fov", options.aimConeDegrees, settings::kMinAimCone,
         settings::kMaxAimCone, "%.0f deg");
  Slider("range", options.aimRange, settings::kMinAimRange,
         settings::kMaxAimRange, "%.0f m");

  ShowTargetChoice(options);
}

void ShowTargetChoice(settings::Settings& options) {
  ImGui::SeparatorText("target choice");
  Slider("weight: aim", options.aimWeightAim, 0.0F, settings::kMaxWeight,
         "%.2f");
  Slider("weight: distance", options.aimWeightDistance, 0.0F,
         settings::kMaxWeight, "%.2f");
  Slider("weight: priority", options.aimWeightPriority, 0.0F,
         settings::kMaxWeight, "%.2f");
  Slider("weight: reachable (targeted kinds)", options.aimWeightReach, 0.0F,
         settings::kMaxWeight, "%.2f");
  if (options.aimWeightPriority.load() > 0.0F) {
    Slider("priority: enemies", options.aimPriorityEnemies, 0.0F,
           settings::kMaxPriority, "%.2f");
    Slider("priority: animals", options.fc3.aimPriorityAnimals, 0.0F,
           settings::kMaxPriority, "%.2f");
    Slider("priority: birds", options.fc3.aimPriorityBirds, 0.0F,
           settings::kMaxPriority, "%.2f");
    Slider("priority: vehicles", options.fc3.aimPriorityVehicles, 0.0F,
           settings::kMaxPriority, "%.2f");
  }
}

}  // namespace

void Draw() noexcept {
  settings::Settings& options{settings::Current()};

  ImGui::GetIO().MouseDrawCursor = options.menuVisible;
  if (!options.menuVisible) {
    return;
  }

  ClipCursor(
      /*lpRect = */ nullptr);

  ImGui::SetNextWindowSize(ImVec2{kWidth, kHeight}, ImGuiCond_FirstUseEver);
  ImGui::Begin("RenderGraft", &options.menuVisible);

  ImGui::Text("%.1f FPS", static_cast<double>(ImGui::GetIO().Framerate));
  ImGui::SeparatorText("features");
  bool espEnabled{options.espEnabled.load()};
  if (ImGui::Checkbox("ESP", &espEnabled)) {
    options.espEnabled.store(espEnabled);
  }

  if (espEnabled) {
    ImGui::SeparatorText("show");
    Toggle("enemies", options.espEnemies);
    Toggle("allies", options.fc3.espAllies);
    Toggle("civilians", options.fc3.espCivilians);
    Toggle("animals", options.fc3.espAnimals);
    Toggle("birds", options.fc3.espBirds);
    Toggle("vehicles", options.fc3.espVehicles);
    Toggle("props", options.espProps);
    Toggle("debug panel", options.espPanel);
    Toggle("aim boxes (head / spine)", options.espAimBoxes);
  }

  ShowAimSettings(options);

  ImGui::SeparatorText("session");
  ImGui::TextUnformatted("INSERT shows and hides this window");
  if (ImGui::Button("Unload")) {
    options.unloadRequested = true;
  }

  ImGui::End();
}

}  // namespace integrations::fc3::menu
