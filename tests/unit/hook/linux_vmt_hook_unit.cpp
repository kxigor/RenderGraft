#include <gtest/gtest.h>
#include <sys/mman.h>

#include <cstddef>
#include <cstdint>
#include <rgf/core/cast.hpp>
#include <rgf/hook/error.hpp>
#include <rgf/hook/vmt_hook.hpp>
#include <rgf/hook/vtable.hpp>
#include <rgf/process/memory.hpp>
#include <system_error>
#include <utility>

namespace {

constexpr std::size_t kPageSize{4096};
using ProbeFn = int (*)();

int OriginalFn() { return 1; }
int DetourFn() { return 2; }

}  // namespace

TEST(LinuxVmtHookUnit, HooksWritableAndReadOnlyTablesAndRestoresProtection) {
  void* const kPage{mmap(nullptr, kPageSize, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)};
  ASSERT_NE(kPage, MAP_FAILED);

  auto** const kTable{static_cast<void**>(kPage)};
  kTable[0] = rgf::core::PointerCast<void*>(&OriginalFn);
  ASSERT_EQ(mprotect(kPage, kPageSize, PROT_READ), 0);
  ASSERT_FALSE(rgf::process::IsWritable(kPage, sizeof(void*)));

  {
    auto hook{rgf::hook::VmtHook::Create(rgf::hook::Vtable{kTable}, 0)};
    ASSERT_TRUE(hook.has_value()) << hook.error().message();
    EXPECT_EQ(hook->Original<ProbeFn>()(), 1);
    ASSERT_TRUE(hook->SetDetour(&DetourFn).has_value());
    ASSERT_TRUE(hook->Enable().has_value());

    EXPECT_EQ(rgf::core::PointerCast<ProbeFn>(kTable[0])(), 2);
    EXPECT_FALSE(rgf::process::IsWritable(kPage, sizeof(void*)));
  }

  EXPECT_EQ(rgf::core::PointerCast<ProbeFn>(kTable[0])(), 1);
  EXPECT_FALSE(rgf::process::IsWritable(kPage, sizeof(void*)));
  EXPECT_EQ(munmap(kPage, kPageSize), 0);
}

TEST(LinuxVmtHookUnit, HooksWritableSlotDirectlyAndRejectsNull) {
  void* slot{rgf::core::PointerCast<void*>(&OriginalFn)};
  auto hook{rgf::hook::VmtHook::Create(rgf::hook::Vtable{&slot}, 0)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  ASSERT_TRUE(hook->SetDetour(&DetourFn).has_value());
  ASSERT_TRUE(hook->Enable().has_value());
  EXPECT_EQ(rgf::core::PointerCast<ProbeFn>(slot)(), 2);
  ASSERT_TRUE(hook->Disable().has_value());
  EXPECT_EQ(rgf::core::PointerCast<ProbeFn>(slot)(), 1);

  const auto kNull{rgf::hook::VmtHook::Create(rgf::hook::Vtable{nullptr}, 0)};
  ASSERT_FALSE(kNull.has_value());
  EXPECT_EQ(kNull.error(), std::errc::invalid_argument);
}
