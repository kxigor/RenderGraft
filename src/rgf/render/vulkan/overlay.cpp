#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <memory>
#include <rgf/render/vulkan/device.hpp>
#include <rgf/render/vulkan/error.hpp>
#include <rgf/render/vulkan/frames.hpp>
#include <rgf/render/vulkan/overlay.hpp>
#include <utility>

namespace rgf::render::vulkan {
namespace {

[[nodiscard]] VkResult& BackendResult() noexcept {
  static thread_local VkResult result{VK_SUCCESS};
  return result;
}

void RecordResult(VkResult result) noexcept {
  if (result != VK_SUCCESS && BackendResult() == VK_SUCCESS) {
    BackendResult() = result;
  }
}

PFN_vkVoidFunction LoadFunction(const char* name, void* userData) {
  return static_cast<Device*>(userData)->Function(name);
}

class GuiBinding {
 public:
  GuiBinding() noexcept : kPrevious_{ImGui::GetCurrentContext()} {}
  GuiBinding(const GuiBinding&) = delete;
  GuiBinding& operator=(const GuiBinding&) = delete;
  GuiBinding(GuiBinding&&) = delete;
  GuiBinding& operator=(GuiBinding&&) = delete;
  ~GuiBinding() { ImGui::SetCurrentContext(kPrevious_); }

 private:
  ImGuiContext* const kPrevious_;
};

struct GuiDeleter {
  void operator()(ImGuiContext* context) const noexcept {
    ImGui::DestroyContext(context);
  }
};

[[nodiscard]] bool SameSurface(const SurfaceInfo& first,
                               const SurfaceInfo& second) noexcept {
  return first.swapchain == second.swapchain && first.format == second.format &&
         first.extent.width == second.extent.width &&
         first.extent.height == second.extent.height;
}

}  // namespace

class Overlay::Binding {
 public:
  explicit Binding(Device device) noexcept : device_{std::move(device)} {}
  Binding(const Binding&) = delete;
  Binding& operator=(const Binding&) = delete;
  Binding(Binding&&) = delete;
  Binding& operator=(Binding&&) = delete;
  ~Binding() {
    if (!Reset()) {
      std::terminate();
    }
  }

  [[nodiscard]] std::expected<void, std::error_code> Initialize(
      const SurfaceInfo& surface) {
    auto frames{Frames::Create(device_, surface)};
    if (!frames) {
      return std::unexpected{frames.error()};
    }
    if (frames->Count() < 2 || surface.minimumImages > frames->Count()) {
      return std::unexpected{std::make_error_code(std::errc::not_supported)};
    }
    frames_ = std::make_unique<Frames>(std::move(*frames));
    const GuiBinding kGui{};
    IMGUI_CHECKVERSION();
    gui_.reset(ImGui::CreateContext());
    if (!gui_) {
      return std::unexpected{
          std::make_error_code(std::errc::not_enough_memory)};
    }
    ImGui::SetCurrentContext(gui_.get());
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().LogFilename = nullptr;
    ImGui::StyleColorsDark();
    const auto kRenderer{InitializeRenderer(surface)};
    if (!kRenderer) {
      return kRenderer;
    }
    surface_ = surface;
    return {};
  }

  [[nodiscard]] std::expected<void, std::error_code> InitializeRenderer(
      const SurfaceInfo& surface) {
    constexpr std::uint32_t kApiVersion{VK_API_VERSION_1_0};
    constexpr std::uint32_t kDescriptors{64};
    if (!ImGui_ImplVulkan_LoadFunctions(kApiVersion, &LoadFunction, &device_)) {
      return std::unexpected{
          std::make_error_code(std::errc::function_not_supported)};
    }
    const auto& info{device_.Get()};
    ImGui_ImplVulkan_InitInfo initialize{
        .ApiVersion = kApiVersion,
        .Instance = info.instance,
        .PhysicalDevice = info.physicalDevice,
        .Device = info.device,
        .QueueFamily = info.queueFamily,
        .Queue = info.queue,
        .DescriptorPoolSize = kDescriptors,
        .MinImageCount = std::max(surface.minimumImages, 2U),
        .ImageCount = frames_->Count(),
        .PipelineInfoMain = {.RenderPass = frames_->Get(),
                             .MSAASamples = VK_SAMPLE_COUNT_1_BIT},
        .CheckVkResultFn = &RecordResult};
    BackendResult() = VK_SUCCESS;
    if (!ImGui_ImplVulkan_Init(&initialize)) {
      return std::unexpected{std::make_error_code(std::errc::not_supported)};
    }
    ready_ = true;
    return Check(BackendResult());
  }

  [[nodiscard]] std::expected<std::optional<VkSemaphore>, std::error_code> Draw(
      const PresentFrame& frame, FrameCallback onInput, FrameCallback onFrame) {
    if (!SameSurface(surface_, frame.surface) || !ready_) {
      const auto kReset{Reset()};
      if (!kReset) {
        return std::unexpected{kReset.error()};
      }
      const auto kInitialized{Initialize(frame.surface)};
      if (!kInitialized) {
        return std::unexpected{kInitialized.error()};
      }
    }
    const GuiBinding kGui{};
    ImGui::SetCurrentContext(gui_.get());
    BackendResult() = VK_SUCCESS;
    Prepare();
    ImGui_ImplVulkan_NewFrame();
    onInput();
    ImGui::NewFrame();
    onFrame();
    ImGui::Render();
    ImDrawData& draw{*ImGui::GetDrawData()};
    if (draw.TotalVtxCount == 0) {
      return std::nullopt;
    }
    auto command{frames_->Begin(frame.image)};
    if (!command) {
      return std::unexpected{command.error()};
    }
    ImGui_ImplVulkan_RenderDrawData(&draw, *command);
    const auto kBackend{Check(BackendResult())};
    if (!kBackend) {
      return std::unexpected{kBackend.error()};
    }
    return frames_->Submit(frame.image, frame.waits)
        .transform(
            [](VkSemaphore complete) { return std::optional{complete}; });
  }

  [[nodiscard]] std::expected<void, std::error_code> Reset() noexcept {
    if (gui_) {
      const auto kWait{
          Check(device_.Functions().sync.waitIdle(device_.Get().queue))};
      if (!kWait) {
        return kWait;
      }
      const GuiBinding kGui{};
      ImGui::SetCurrentContext(gui_.get());
      if (ready_) {
        BackendResult() = VK_SUCCESS;
        ImGui_ImplVulkan_Shutdown();
        ready_ = false;
        const auto kBackend{Check(BackendResult())};
        if (!kBackend) {
          return kBackend;
        }
      }
      gui_.reset();
    }
    if (frames_) {
      const auto kReset{frames_->Reset()};
      if (!kReset) {
        return kReset;
      }
      frames_.reset();
    }
    surface_ = SurfaceInfo{};
    return {};
  }

 private:
  void Prepare() noexcept {
    constexpr float kMinimumDelta{0.001F};
    constexpr float kMaximumDelta{0.25F};
    const auto kNow{std::chrono::steady_clock::now()};
    const float kElapsed{
        std::chrono::duration<float>{kNow - previous_}.count()};
    previous_ = kNow;
    ImGuiIO& inputOutput{ImGui::GetIO()};
    inputOutput.DisplaySize =
        ImVec2{static_cast<float>(surface_.extent.width),
               static_cast<float>(surface_.extent.height)};
    inputOutput.DeltaTime = std::clamp(kElapsed, kMinimumDelta, kMaximumDelta);
  }

  Device device_;
  std::unique_ptr<Frames> frames_;
  std::unique_ptr<ImGuiContext, GuiDeleter> gui_;
  SurfaceInfo surface_{};
  std::chrono::steady_clock::time_point previous_{
      std::chrono::steady_clock::now()};
  bool ready_{};
};

Overlay::Overlay(std::unique_ptr<Binding> binding) noexcept
    : binding_{std::move(binding)} {}
Overlay::Overlay(Overlay&&) noexcept = default;
Overlay::~Overlay() = default;

std::expected<Overlay, std::error_code> Overlay::Bind(
    const DeviceInfo& device) {
  auto binding{Device::Bind(device)};
  if (!binding) {
    return std::unexpected{binding.error()};
  }
  return Overlay{std::make_unique<Binding>(std::move(*binding))};
}

std::expected<std::optional<VkSemaphore>, std::error_code> Overlay::Draw(
    const PresentFrame& frame, FrameCallback onInput, FrameCallback onFrame) {
  if (onInput == nullptr || onFrame == nullptr) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  return binding_->Draw(frame, onInput, onFrame);
}

std::expected<void, std::error_code> Overlay::Reset() noexcept {
  return binding_->Reset();
}

}  // namespace rgf::render::vulkan
