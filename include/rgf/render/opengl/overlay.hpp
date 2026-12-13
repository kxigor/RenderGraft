#pragma once

#include <windows.h>

#include <expected>
#include <memory>
#include <rgf/render/overlay.hpp>
#include <system_error>

namespace rgf::render::opengl {

class Overlay {
 public:
  explicit Overlay(HWND window) noexcept;
  Overlay(const Overlay&) = delete;
  Overlay& operator=(const Overlay&) = delete;
  Overlay(Overlay&&) noexcept;
  Overlay& operator=(Overlay&&) = delete;
  ~Overlay();

  [[nodiscard]] std::expected<void, std::error_code> Draw(
      HDC device, FrameCallback onInput, FrameCallback onFrame);
  [[nodiscard]] std::expected<void, std::error_code> Reset() noexcept;

 private:
  class Binding;

  HWND__* const kWindow_;
  std::unique_ptr<Binding> binding_;
};

}  // namespace rgf::render::opengl
