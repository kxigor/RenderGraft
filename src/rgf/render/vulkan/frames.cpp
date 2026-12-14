#include <array>
#include <cstdint>
#include <exception>
#include <limits>
#include <rgf/render/vulkan/device.hpp>
#include <rgf/render/vulkan/error.hpp>
#include <rgf/render/vulkan/frames.hpp>
#include <utility>
#include <vector>

namespace rgf::render::vulkan {
namespace {

constexpr std::uint64_t kFenceTimeout{1'000'000'000};

struct Frame {
  VkImageView view{VK_NULL_HANDLE};
  VkFramebuffer framebuffer{VK_NULL_HANDLE};
  VkCommandBuffer command{VK_NULL_HANDLE};
  VkSemaphore complete{VK_NULL_HANDLE};
  VkFence fence{VK_NULL_HANDLE};
};

[[nodiscard]] std::expected<std::vector<VkImage>, std::error_code> Images(
    const Device& device, VkSwapchainKHR swapchain) {
  const auto kQuery{device.Functions().images.getSwapchainImages};
  std::uint32_t count{};
  const auto kCount{
      Check(kQuery(device.Get().device, swapchain, &count, nullptr))};
  if (!kCount) {
    return std::unexpected{kCount.error()};
  }
  std::vector<VkImage> images;
  images.resize(count);
  const auto kImages{
      Check(kQuery(device.Get().device, swapchain, &count, images.data()))};
  if (!kImages) {
    return std::unexpected{kImages.error()};
  }
  images.resize(count);
  return images;
}

[[nodiscard]] std::expected<VkRenderPass, std::error_code> CreatePass(
    const Device& device, VkFormat format) {
  const VkAttachmentDescription kColor{
      .format = format,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
      .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
      .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
      .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
      .initialLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
      .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR};
  const VkAttachmentReference kReference{
      .attachment = 0, .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
  const VkSubpassDescription kSubpass{
      .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
      .colorAttachmentCount = 1,
      .pColorAttachments = &kReference};
  const std::array kDependencies{
      VkSubpassDependency{
          .srcSubpass = VK_SUBPASS_EXTERNAL,
          .dstSubpass = 0,
          .srcStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
          .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
          .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT,
          .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
                           VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT},
      VkSubpassDependency{
          .srcSubpass = 0,
          .dstSubpass = VK_SUBPASS_EXTERNAL,
          .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
          .dstStageMask = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
          .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT}};
  const VkRenderPassCreateInfo kInfo{
      .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
      .attachmentCount = 1,
      .pAttachments = &kColor,
      .subpassCount = 1,
      .pSubpasses = &kSubpass,
      .dependencyCount = static_cast<std::uint32_t>(kDependencies.size()),
      .pDependencies = kDependencies.data()};
  VkRenderPass pass{VK_NULL_HANDLE};
  return Check(device.Functions().images.createRenderPass(
                   device.Get().device, &kInfo, nullptr, &pass))
      .transform([pass] { return pass; });
}

[[nodiscard]] std::expected<void, std::error_code> CreateView(
    const Device& device, const SurfaceInfo& surface, VkImage image,
    Frame& frame) {
  const VkImageViewCreateInfo kInfo{
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = surface.format,
      .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                           .levelCount = 1,
                           .layerCount = 1}};
  return Check(device.Functions().images.createImageView(
      device.Get().device, &kInfo, nullptr, &frame.view));
}

[[nodiscard]] std::expected<void, std::error_code> CreateTarget(
    const Device& device, const SurfaceInfo& surface, VkRenderPass pass,
    Frame& frame) {
  const VkFramebufferCreateInfo kInfo{
      .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
      .renderPass = pass,
      .attachmentCount = 1,
      .pAttachments = &frame.view,
      .width = surface.extent.width,
      .height = surface.extent.height,
      .layers = 1};
  return Check(device.Functions().images.createFramebuffer(
      device.Get().device, &kInfo, nullptr, &frame.framebuffer));
}

[[nodiscard]] std::expected<void, std::error_code> CreateCommands(
    const Device& device, VkCommandPool pool, Frame& frame) {
  const VkCommandBufferAllocateInfo kInfo{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = pool,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1};
  return Check(device.Functions().commands.allocate(device.Get().device, &kInfo,
                                                    &frame.command));
}

[[nodiscard]] std::expected<void, std::error_code> CreateSync(
    const Device& device, Frame& frame) {
  const VkSemaphoreCreateInfo kSemaphore{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
  const auto kSemaphoreCreated{Check(device.Functions().sync.createSemaphore(
      device.Get().device, &kSemaphore, nullptr, &frame.complete))};
  if (!kSemaphoreCreated) {
    return kSemaphoreCreated;
  }
  const VkFenceCreateInfo kFence{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                                 .flags = VK_FENCE_CREATE_SIGNALED_BIT};
  return Check(device.Functions().sync.createFence(device.Get().device, &kFence,
                                                   nullptr, &frame.fence));
}

void Destroy(const Device& device, const Frame& frame) noexcept {
  const auto& functions{device.Functions()};
  if (frame.framebuffer != VK_NULL_HANDLE) {
    functions.images.destroyFramebuffer(device.Get().device, frame.framebuffer,
                                        nullptr);
  }
  if (frame.view != VK_NULL_HANDLE) {
    functions.images.destroyImageView(device.Get().device, frame.view, nullptr);
  }
  if (frame.complete != VK_NULL_HANDLE) {
    functions.sync.destroySemaphore(device.Get().device, frame.complete,
                                    nullptr);
  }
  if (frame.fence != VK_NULL_HANDLE) {
    functions.sync.destroyFence(device.Get().device, frame.fence, nullptr);
  }
}

}  // namespace

class Frames::Binding {
 public:
  Binding(const Device& device, SurfaceInfo surface) noexcept
      : kDevice_{device}, kSurface_{surface} {}
  Binding(const Binding&) = delete;
  Binding& operator=(const Binding&) = delete;
  Binding(Binding&&) = delete;
  Binding& operator=(Binding&&) = delete;
  ~Binding() {
    if (!Reset()) {
      std::terminate();
    }
  }

  [[nodiscard]] std::expected<void, std::error_code> Initialize() {
    const auto kImages{Images(kDevice_, kSurface_.swapchain)};
    if (!kImages) {
      return std::unexpected{kImages.error()};
    }
    const auto kPass{CreatePass(kDevice_, kSurface_.format)};
    if (!kPass) {
      return std::unexpected{kPass.error()};
    }
    pass_ = *kPass;
    const VkCommandPoolCreateInfo kInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = kDevice_.Get().queueFamily};
    const auto kPool{Check(kDevice_.Functions().commands.createPool(
        kDevice_.Get().device, &kInfo, nullptr, &pool_))};
    if (!kPool) {
      return kPool;
    }
    frames_.resize(kImages->size());
    for (std::size_t index{}; index < frames_.size(); ++index) {
      const auto kFrame{InitializeFrame(index, kImages->at(index))};
      if (!kFrame) {
        return kFrame;
      }
    }
    return {};
  }

  [[nodiscard]] std::expected<void, std::error_code> InitializeFrame(
      std::size_t index, VkImage image) {
    Frame& frame{frames_.at(index)};
    const auto kView{CreateView(kDevice_, kSurface_, image, frame)};
    if (!kView) {
      return kView;
    }
    const auto kTarget{CreateTarget(kDevice_, kSurface_, pass_, frame)};
    if (!kTarget) {
      return kTarget;
    }
    const auto kCommands{CreateCommands(kDevice_, pool_, frame)};
    return kCommands ? CreateSync(kDevice_, frame) : kCommands;
  }

  [[nodiscard]] VkRenderPass Get() const noexcept { return pass_; }
  [[nodiscard]] std::uint32_t Count() const noexcept {
    return static_cast<std::uint32_t>(frames_.size());
  }

  [[nodiscard]] std::expected<VkCommandBuffer, std::error_code> Begin(
      std::uint32_t image) {
    if (image >= frames_.size()) {
      return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
    }
    const Frame& frame{frames_.at(nextFlight_)};
    const auto& functions{kDevice_.Functions()};
    const auto kWait{Check(functions.sync.waitFences(
        kDevice_.Get().device, 1, &frame.fence, VK_TRUE, kFenceTimeout))};
    if (!kWait) {
      return std::unexpected{kWait.error()};
    }
    const auto kReset{Check(functions.commands.reset(frame.command, 0))};
    if (!kReset) {
      return std::unexpected{kReset.error()};
    }
    const VkCommandBufferBeginInfo kBegin{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    const auto kStarted{
        Check(functions.commands.begin(frame.command, &kBegin))};
    if (!kStarted) {
      return std::unexpected{kStarted.error()};
    }
    const VkRenderPassBeginInfo kPass{
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = pass_,
        .framebuffer = frames_.at(image).framebuffer,
        .renderArea = {.extent = kSurface_.extent}};
    functions.commands.beginPass(frame.command, &kPass,
                                 VK_SUBPASS_CONTENTS_INLINE);
    return frame.command;
  }

  [[nodiscard]] std::expected<VkSemaphore, std::error_code> Submit(
      std::uint32_t image, std::span<const VkSemaphore> waits) {
    if (image >= frames_.size()) {
      return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
    }
    const Frame& frame{frames_.at(nextFlight_)};
    const auto& functions{kDevice_.Functions()};
    functions.commands.endPass(frame.command);
    const auto kEnded{Check(functions.commands.end(frame.command))};
    if (!kEnded) {
      return std::unexpected{kEnded.error()};
    }
    const auto kReset{Check(
        functions.sync.resetFences(kDevice_.Get().device, 1, &frame.fence))};
    if (!kReset) {
      return std::unexpected{kReset.error()};
    }
    std::vector<VkPipelineStageFlags> stages;
    stages.assign(waits.size(), VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
    const VkSubmitInfo kSubmit{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .waitSemaphoreCount = static_cast<std::uint32_t>(waits.size()),
        .pWaitSemaphores = waits.data(),
        .pWaitDstStageMask = stages.data(),
        .commandBufferCount = 1,
        .pCommandBuffers = &frame.command,
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &frames_.at(image).complete};
    const auto kSubmitted{Check(
        functions.sync.submit(kDevice_.Get().queue, 1, &kSubmit, frame.fence))};
    if (!kSubmitted) {
      return std::unexpected{kSubmitted.error()};
    }
    submitted_ = true;
    nextFlight_ = (nextFlight_ + 1) % frames_.size();
    return frames_.at(image).complete;
  }

  [[nodiscard]] std::expected<void, std::error_code> Reset() noexcept {
    const auto& functions{kDevice_.Functions()};
    if (submitted_) {
      const auto kWait{Check(functions.sync.waitIdle(kDevice_.Get().queue))};
      if (!kWait) {
        return kWait;
      }
      submitted_ = false;
    }
    if (pool_ != VK_NULL_HANDLE) {
      functions.commands.destroyPool(kDevice_.Get().device, pool_, nullptr);
      pool_ = VK_NULL_HANDLE;
    }
    for (const auto& frame : frames_) {
      Destroy(kDevice_, frame);
    }
    frames_.clear();
    if (pass_ != VK_NULL_HANDLE) {
      functions.images.destroyRenderPass(kDevice_.Get().device, pass_, nullptr);
      pass_ = VK_NULL_HANDLE;
    }
    return {};
  }

 private:
  const Device& kDevice_;
  const SurfaceInfo kSurface_;
  VkRenderPass pass_{VK_NULL_HANDLE};
  VkCommandPool pool_{VK_NULL_HANDLE};
  std::vector<Frame> frames_;
  std::size_t nextFlight_{};
  bool submitted_{};
};

Frames::Frames(std::unique_ptr<Binding> binding) noexcept
    : binding_{std::move(binding)} {}
Frames::Frames(Frames&&) noexcept = default;
Frames::~Frames() = default;

std::expected<Frames, std::error_code> Frames::Create(const Device& device,
                                                      SurfaceInfo surface) {
  if (surface.swapchain == VK_NULL_HANDLE ||
      surface.format == VK_FORMAT_UNDEFINED || surface.extent.width == 0 ||
      surface.extent.height == 0) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  auto binding{std::make_unique<Binding>(device, surface)};
  const auto kInitialized{binding->Initialize()};
  if (!kInitialized) {
    return std::unexpected{kInitialized.error()};
  }
  return Frames{std::move(binding)};
}

VkRenderPass Frames::Get() const noexcept { return binding_->Get(); }
std::uint32_t Frames::Count() const noexcept { return binding_->Count(); }
std::expected<VkCommandBuffer, std::error_code> Frames::Begin(
    std::uint32_t image) {
  return binding_->Begin(image);
}
std::expected<VkSemaphore, std::error_code> Frames::Submit(
    std::uint32_t image, std::span<const VkSemaphore> waits) {
  return binding_->Submit(image, waits);
}
std::expected<void, std::error_code> Frames::Reset() noexcept {
  return binding_->Reset();
}

}  // namespace rgf::render::vulkan
