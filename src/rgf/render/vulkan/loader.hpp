#pragma once

#include <vulkan/vulkan.h>

#include <expected>
#include <system_error>

#ifdef _WIN32
#include <rgf/win/library.hpp>
#else
#include <memory>
#endif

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
#ifdef _WIN32
  using Library = win::Library;
#else
  using Library = std::unique_ptr<void, int (*)(void*)>;
#endif

  Loader(Library library, PFN_vkGetInstanceProcAddr resolve) noexcept;

  Library library_;
  const GetInstanceProcAddrFn kResolve_;
};

}  // namespace rgf::render::vulkan
