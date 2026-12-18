#if defined(__linux__) && defined(__x86_64__)

// clang-format off
#include <llvm-c/Disassembler.h>
#include <llvm-c/Target.h>
// clang-format on

#include <dlfcn.h>
#include <link.h>
#include <unwind.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <rgf/remote/process.hpp>

#include "syscall_instruction.hpp"

namespace rgf::remote {

namespace {

using internal::kSyscallBytes;

struct FunctionRange {
  std::uint8_t* entry{nullptr};
  std::size_t size{};
};

[[nodiscard]] FunctionRange FunctionAt(void* address) {
  Dl_info info{};
  void* symbol{nullptr};
  if (address == nullptr ||
      dladdr1(address, &info, &symbol, RTLD_DL_SYMENT) == 0 ||
      symbol == nullptr || info.dli_saddr == nullptr) {
    return {};
  }

  const auto* kFunction{static_cast<const ElfW(Sym)*>(symbol)};
  if (ELF64_ST_TYPE(kFunction->st_info) != STT_FUNC) {
    return {};
  }
  return FunctionRange{.entry = static_cast<std::uint8_t*>(info.dli_saddr),
                       .size = kFunction->st_size};
}

[[nodiscard]] const void* DecodeSyscall(LLVMDisasmContextRef context,
                                        std::uint8_t* code,
                                        std::size_t remaining) {
  while (remaining >= kSyscallBytes.size()) {
    char ignored{};
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto kPc{reinterpret_cast<std::uintptr_t>(code)};
    const std::size_t kSize{LLVMDisasmInstruction(context, code, remaining, kPc,
                                                  &ignored, sizeof(ignored))};
    if (kSize == 0 || kSize > remaining) {
      break;
    }
    if (kSize == kSyscallBytes.size() &&
        std::memcmp(code, kSyscallBytes.data(), kSize) == 0) {
      return code;
    }

    code += kSize;
    remaining -= kSize;
  }
  return nullptr;
}

[[nodiscard]] const void* ScanSegment(LLVMDisasmContextRef context,
                                      std::uint8_t* begin, std::size_t size) {
  auto* const kEnd{begin + size};
  auto* cursor{begin};
  while (void* found{memmem(cursor, static_cast<std::size_t>(kEnd - cursor),
                            kSyscallBytes.data(), kSyscallBytes.size())}) {
    auto* match{static_cast<std::uint8_t*>(found)};
    cursor = match + kSyscallBytes.size();

    auto* entry{
        static_cast<std::uint8_t*>(_Unwind_FindEnclosingFunction(match + 1))};
    if (entry == nullptr) {
      const FunctionRange kSymbol{FunctionAt(match)};
      if (kSymbol.entry == nullptr || kSymbol.entry + kSymbol.size < cursor) {
        continue;
      }
      entry = kSymbol.entry;
    }
    if (entry >= begin && entry <= match &&
        DecodeSyscall(context, entry,
                      static_cast<std::size_t>(cursor - entry)) == match) {
      return match;
    }
  }
  return nullptr;
}

[[nodiscard]] const void* ScanLib(void* lib, LLVMDisasmContextRef context) {
  link_map* map{nullptr};
  if (dlinfo(lib, RTLD_DI_LINKMAP, static_cast<void*>(&map)) != 0 ||
      map == nullptr) {
    return nullptr;
  }

  dl_phdr_info image{};
  image.dlpi_addr = map->l_addr;
  const auto kSelectImage{[](dl_phdr_info* info, std::size_t, void* data) {
    auto& target{*static_cast<dl_phdr_info*>(data)};
    if (info->dlpi_addr != target.dlpi_addr) {
      return 0;
    }
    target.dlpi_phdr = info->dlpi_phdr;
    target.dlpi_phnum = info->dlpi_phnum;
    return 1;
  }};
  if (dl_iterate_phdr(kSelectImage, &image) == 0) {
    return nullptr;
  }

  for (std::size_t i{0}; i < image.dlpi_phnum; ++i) {
    const auto& kSegment{image.dlpi_phdr[i]};
    if (kSegment.p_type != PT_LOAD ||
        (kSegment.p_flags & (PF_R | PF_X)) != (PF_R | PF_X)) {
      continue;
    }
    // NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
    auto* begin{
        reinterpret_cast<std::uint8_t*>(image.dlpi_addr + kSegment.p_vaddr)};
    // NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
    if (const void* const kAddress{
            ScanSegment(context, begin, kSegment.p_filesz)}) {
      return kAddress;
    }
  }
  return nullptr;
}

}  // namespace

const void* FindSyscall(void* lib) {
  if (lib == nullptr) {
    return nullptr;
  }
  static std::once_flag initFlag;
  std::call_once(initFlag, [] {
    LLVMInitializeX86TargetInfo();
    LLVMInitializeX86TargetMC();
    LLVMInitializeX86Disassembler();
  });
  const std::unique_ptr<void, decltype(&LLVMDisasmDispose)> kContext{
      LLVMCreateDisasm("x86_64-pc-linux-gnu", nullptr, 0, nullptr, nullptr),
      LLVMDisasmDispose};
  if (!kContext) {
    return nullptr;
  }

  return ScanLib(lib, kContext.get());
}

const void* FindSyscallInLibc() {
  static const void* const kCached{[]() -> const void* {
    const std::unique_ptr<void, int (*)(void*)> kLibc{
        dlopen("libc.so.6", RTLD_LAZY | RTLD_NOLOAD), dlclose};
    if (!kLibc) {
      return nullptr;
    }
    return FindSyscall(kLibc.get());
  }()};
  return kCached;
}

const void* FindDlopenInLibc() {
  const std::unique_ptr<void, int (*)(void*)> kLibc{
      dlopen("libc.so.6", RTLD_LAZY | RTLD_NOLOAD), dlclose};
  if (!kLibc) {
    return nullptr;
  }

  return static_cast<const void*>(dlsym(kLibc.get(), "dlopen"));
}

const void* FindDlopenInLibdl() {
  const std::unique_ptr<void, int (*)(void*)> kLibdl{
      dlopen("libdl.so.2", RTLD_LAZY | RTLD_NOLOAD), dlclose};
  if (!kLibdl) {
    return nullptr;
  }

  return static_cast<const void*>(dlsym(kLibdl.get(), "dlopen"));
}

}  // namespace rgf::remote

#endif
