#include <elf.h>
#include <gtest/gtest.h>
#include <sys/mman.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <rgf/process/error.hpp>
#include <rgf/process/memory.hpp>

TEST(LinuxProcessMemoryUnit, ResolvesModuleBaseAndValidatesReadWrite) {
  rgf::process::ForgetReadableRegions();
  rgf::process::ForgetRegionStats();

  const auto kMain{rgf::process::ModuleBase(nullptr)};
  ASSERT_TRUE(kMain.has_value()) << kMain.error().message();
  const auto kHeader{rgf::process::ReadAt<Elf64_Ehdr>(*kMain)};
  ASSERT_TRUE(kHeader.has_value()) << kHeader.error().message();
  EXPECT_EQ(std::memcmp(kHeader->e_ident, ELFMAG, SELFMAG), 0);

  const auto kLibc{rgf::process::ModuleBase("libc.so.6")};
  ASSERT_TRUE(kLibc.has_value()) << kLibc.error().message();
  EXPECT_NE(*kLibc, *kMain);

  const auto kMissing{rgf::process::ModuleBase("rgf-no-such-lib.so")};
  ASSERT_FALSE(kMissing.has_value());
  EXPECT_EQ(kMissing.error(),
            rgf::process::make_error_code(rgf::process::Error::ModuleNotFound));

  std::uint32_t value{42};
  const auto kAddr{std::bit_cast<std::uintptr_t>(&value)};
  ASSERT_TRUE(rgf::process::WriteAt<std::uint32_t>(kAddr, 99).has_value());
  const auto kRead{rgf::process::ReadAt<std::uint32_t>(kAddr)};
  ASSERT_TRUE(kRead.has_value());
  EXPECT_EQ(*kRead, 99U);

  const auto kUnreadable{rgf::process::ReadAt<std::uint32_t>(0)};
  ASSERT_FALSE(kUnreadable.has_value());
  EXPECT_EQ(kUnreadable.error(),
            rgf::process::make_error_code(rgf::process::Error::NotReadable));

  constexpr std::size_t kPageSize{4096};
  void* const kReadOnly{
      mmap(nullptr, kPageSize, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)};
  ASSERT_NE(kReadOnly, MAP_FAILED);
  EXPECT_TRUE(rgf::process::IsReadable(kReadOnly, sizeof(std::uint32_t)));
  EXPECT_FALSE(rgf::process::IsWritable(kReadOnly, sizeof(std::uint32_t)));
  EXPECT_EQ(munmap(kReadOnly, kPageSize), 0);
}
