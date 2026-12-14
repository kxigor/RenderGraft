#pragma once

#include <vulkan/vulkan.h>

#include <expected>
#include <rgf/win/library.hpp>
#include <system_error>

namespace rgf::render::vulkan {

using GetInstanceProcAddrFn = PFN_vkGetInstanceProcAddr;

class Loader {
 public:
  [[nodiscard]] static std::expected<Loader, std::error_code> Open() noexcept;

  Loader(const Loader&) = delete;
  Loader& operator=(const Loader&) = delete;
  Loader(Loader&&) noexcept = default;
  Loader& operator=(Loader&&) = delete;
  ~Loader() = default;

  [[nodiscard]] PFN_vkGetInstanceProcAddr Get() const noexcept;

 private:
  Loader(win::Library library, PFN_vkGetInstanceProcAddr resolve) noexcept;

  win::Library library_;
  const GetInstanceProcAddrFn kResolve_;
};

}  // namespace rgf::render::vulkan
