#pragma once

#include <cstddef>
#include <expected>
#include <integrations/telegram/internal/userpic.hpp>
#include <rgf/hook/vtable.hpp>
#include <rgf/render/qt/internal/paint_api.hpp>
#include <rgf/render/qt/widget_updater.hpp>
#include <system_error>

namespace integrations::telegram {

class RenderTarget {
 public:
  [[nodiscard]] static std::expected<RenderTarget, std::error_code> Locate();

  RenderTarget(const RenderTarget&) = default;
  RenderTarget& operator=(const RenderTarget&) = delete;

  RenderTarget(RenderTarget&&) = default;
  RenderTarget& operator=(RenderTarget&&) = delete;

  ~RenderTarget() = default;

  [[nodiscard]] rgf::hook::Vtable MessageTable() const noexcept;
  [[nodiscard]] rgf::hook::Vtable HistoryTable() const noexcept;
  [[nodiscard]] rgf::hook::Vtable TopicHistoryTable() const noexcept;
  [[nodiscard]] void** RasterTable() const noexcept;
  [[nodiscard]] rgf::render::qt::internal::GetPaintEngineFn PaintEngine()
      const noexcept;
  [[nodiscard]] internal::PaintPeerUserpicFn UserpicPaint() const noexcept;
  [[nodiscard]] rgf::render::qt::WidgetUpdater WidgetUpdates() const noexcept;

 private:
  explicit RenderTarget(std::byte* base) noexcept;

  std::byte* base_;
};

}  // namespace integrations::telegram
