#include <exception>
#include <rgf/render/opengl/context.hpp>
#include <rgf/win/error.hpp>
#include <utility>

namespace rgf::render::opengl {

std::expected<Context, std::error_code> Context::Create(HDC device) noexcept {
  HGLRC context{wglCreateContext(device)};
  if (context == nullptr) {
    return std::unexpected{win::LastError()};
  }
  return Context{context};
}

Context::Context(HGLRC context) noexcept : context_{context} {}

Context::Context(Context&& other) noexcept : context_{other.Release()} {}

Context::~Context() {
  if (!Reset()) {
    std::terminate();
  }
}

HGLRC Context::Get() const noexcept { return context_; }

HGLRC Context::Release() noexcept { return std::exchange(context_, nullptr); }

std::expected<void, std::error_code> Context::Reset() noexcept {
  if (context_ != nullptr) {
    if (wglDeleteContext(context_) == FALSE) {
      return std::unexpected{win::LastError()};
    }
    context_ = nullptr;
  }
  return {};
}

}  // namespace rgf::render::opengl
