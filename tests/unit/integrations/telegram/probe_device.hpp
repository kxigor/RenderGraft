#pragma once

#include <array>
#include <rgf/core/cast.hpp>
#include <rgf/qt/internal/raster_layout.hpp>

namespace rgf::test::telegram {

using DeviceTable =
    std::array<void*, qt::internal::kPaintDeviceRedirectedSlot + 1>;

struct ProbeDevice {
  qt::internal::PaintDevice device;
  qt::internal::PaintDevice* redirected{};
  qt::internal::PaintEngine* engine{};
  mutable unsigned int redirectCalls{};
  mutable unsigned int engineCalls{};
};

inline void UnusedVirtual() {}

[[nodiscard]] inline qt::internal::PaintEngine* DevicePaintEngine(
    const qt::internal::PaintDevice* device) {
  const auto* kProbe{rgf::core::PointerCast<const ProbeDevice*>(device)};
  ++kProbe->engineCalls;
  return kProbe->engine;
}

[[nodiscard]] inline DeviceTable MakeDeviceTable(
    qt::internal::RedirectedDeviceFn redirected) {
  DeviceTable table{};
  table.fill(rgf::core::PointerCast<void*>(&UnusedVirtual));
  table.at(qt::internal::kPaintDeviceRedirectedSlot) =
      rgf::core::PointerCast<void*>(redirected);
  table.at(qt::internal::kPaintDevicePaintEngineSlot) =
      rgf::core::PointerCast<void*>(&DevicePaintEngine);
  return table;
}

}  // namespace rgf::test::telegram
