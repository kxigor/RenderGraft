#pragma once

#include <windows.h>

#include <expected>
#include <rgf/render/qt/paint_api.hpp>
#include <system_error>

namespace rgf::render::qt {

class WidgetUpdater {
 public:
  WidgetUpdater(WidgetMapper* const* mapper,
                UpdateWidgetFn updateWidget) noexcept;

  WidgetUpdater(const WidgetUpdater&) = delete;
  WidgetUpdater& operator=(const WidgetUpdater&) = delete;

  WidgetUpdater(WidgetUpdater&&) = delete;
  WidgetUpdater& operator=(WidgetUpdater&&) = delete;

  ~WidgetUpdater() = default;

  [[nodiscard]] std::expected<void, std::error_code> Update(
      HWND window) const noexcept;

 private:
  WidgetMapper* const* const kMapper_;
  const UpdateWidgetFn kUpdateWidget_;
};

}  // namespace rgf::render::qt
