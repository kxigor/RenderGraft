#pragma once

#include <cstddef>
#include <cstdint>

namespace rgf::integrations::fc3 {

enum class Rejection : std::uint8_t {
  NoVtable,
  NotRigid,
  BadBox,
  NonFinite,
  BeyondTheWorld,
  TemplateSpawn,
  Count,
};

constexpr std::size_t kRejectionCount{
    static_cast<std::size_t>(Rejection::Count)};

}  // namespace rgf::integrations::fc3
