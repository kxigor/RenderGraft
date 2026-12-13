#pragma once

#include <windows.h>

#include <expected>
#include <system_error>

namespace rgf::render::opengl {

class Context {
 public:
  [[nodiscard]] static std::expected<Context, std::error_code> Create(
      HDC device) noexcept;

  Context(const Context&) = delete;
  Context& operator=(const Context&) = delete;
  Context(Context&& other) noexcept;
  Context& operator=(Context&&) = delete;
  ~Context();

  [[nodiscard]] HGLRC Get() const noexcept;
  [[nodiscard]] HGLRC Release() noexcept;
  [[nodiscard]] std::expected<void, std::error_code> Reset() noexcept;

 private:
  explicit Context(HGLRC context) noexcept;

  HGLRC context_{};
};

}  // namespace rgf::render::opengl
