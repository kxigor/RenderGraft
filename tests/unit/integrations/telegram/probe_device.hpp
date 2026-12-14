#pragma once

#include <array>
#include <rgf/core/cast.hpp>
#include <rgf/render/qt/internal/raster_layout.hpp>

namespace rgf::test::telegram {

using DeviceTable =
    std::array<void*, render::qt::internal::kPaintDeviceRedirectedSlot + 1>;

struct ProbeDevice {
  render::qt::internal::PaintDevice device;
  render::qt::internal::PaintDevice* redirected{};
  render::qt::internal::PaintEngine* engine{};
  mutable unsigned int redirectCalls{};
  mutable unsigned int engineCalls{};
};

inline void UnusedVirtual() {}

[[nodiscard]] inline render::qt::internal::PaintEngine* DevicePaintEngine(
    const render::qt::internal::PaintDevice* device) {
  const auto* kProbe{rgf::core::PointerCast<const ProbeDevice*>(device)};
  ++kProbe->engineCalls;
  return kProbe->engine;
}

[[nodiscard]] inline DeviceTable MakeDeviceTable(
    render::qt::internal::RedirectedDeviceFn redirected) {
  DeviceTable table{};
  table.fill(rgf::core::PointerCast<void*>(&UnusedVirtual));
  table.at(render::qt::internal::kPaintDeviceRedirectedSlot) =
      rgf::core::PointerCast<void*>(redirected);
  table.at(render::qt::internal::kPaintDevicePaintEngineSlot) =
      rgf::core::PointerCast<void*>(&DevicePaintEngine);
  return table;
}

}  // namespace rgf::test::telegram
