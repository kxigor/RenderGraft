#pragma once

#include <cstdint>

#include "fc3_world.hpp"
#include "internal/layout.hpp"

namespace rgf::testing {

// The component walk is what reaches a moving entity's real world matrix. The
// engine picks the component by a class hash it gets through a virtual call;
// this picks it by the data, so the test is about that choice being sound.
class Fc3ComponentFixture : public Fc3World {
 protected:
  static constexpr std::uint32_t kEntity{0x600};
  static constexpr std::uint32_t kComponentArray{0x700};
  static constexpr std::uint32_t kComponentOne{0xA00};
  static constexpr std::uint32_t kComponentTwo{0xB80};
  static constexpr std::uint32_t kCells{16};
  static constexpr std::uint32_t kCellBytes{4};

  void SetUp() override {
    Fc3World::SetUp();
    if (page_ == nullptr) {
      return;
    }

    Poke(kEntity + rgf::integrations::fc3::kEntityComponentArray,
         At(kComponentArray));
    Poke(kEntity + rgf::integrations::fc3::kEntityComponentCount, 2);

    Poke(kComponentArray, At(kComponentOne));
    Poke(kComponentArray + sizeof(std::uint32_t), At(kComponentTwo));

    PokeRigidMatrix(
        kComponentTwo + rgf::integrations::fc3::kComponentWorldMatrix, 7.0F,
        8.0F, 9.0F);
  }

  void PokeRigidMatrix(std::uintptr_t offset, float x, float y, float z) {
    for (std::uint32_t cell{0}; cell < kCells; ++cell) {
      PokeFloat(offset + (cell * kCellBytes), 0.0F);
    }
    PokeFloat(offset + 0, 1.0F);
    PokeFloat(offset + 20, 1.0F);
    PokeFloat(offset + 40, 1.0F);
    PokeFloat(offset + 60, 1.0F);

    PokeFloat(offset + 48, x);
    PokeFloat(offset + 52, y);
    PokeFloat(offset + 56, z);
  }
};

}  // namespace rgf::testing
