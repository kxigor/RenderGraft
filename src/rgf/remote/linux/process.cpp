#include <rgf/remote/process.hpp>

#if defined(__linux__) && defined(__x86_64__)

// clang-format off
#include <llvm-c/Disassembler.h>
#include <llvm-c/Target.h>

#include <dlfcn.h>
#include <link.h>
#include <sys/mman.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unwind.h>
// clang-format on

#include <array>
#include <cerrno>
#include <charconv>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <fstream>
#include <ios>
#include <memory>
#include <mutex>
#include <optional>
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace rgf::remote {

namespace {

constexpr std::array<std::uint8_t, 2> kSyscallBytes{0x0F, 0x05};
constexpr unsigned kWaitEventShift{16};
constexpr int kMaxSyscallInterrupts{16};
constexpr std::intptr_t kMinKernelErrno{-4095};
constexpr std::uint64_t kInvalidOrigRax{~std::uint64_t{0}};
constexpr std::uint64_t kNoFd{~std::uint64_t{0}};
constexpr std::uint64_t kBlockedMaskExceptTrap{
    ~std::uint64_t{0} & ~(std::uint64_t{1} << (SIGTRAP - 1))};

struct FunctionRange {
  std::uint8_t* entry{nullptr};
  std::size_t size{};
};

struct LibcMapping {
  std::uintptr_t base{};
  std::string device;
  std::uint64_t inode{};
};

struct SyscallArgs {
  std::uint64_t number{};
  std::uint64_t rdi{};
  std::uint64_t rsi{};
  std::uint64_t rdx{};
  std::uint64_t r10{};
  std::uint64_t r8{};
  std::uint64_t r9{};
};

struct DeferredSignal {
  int sig{};
  siginfo_t info{};
};

struct SavedSyscallState {
  user_regs_struct regs{};
  std::uint64_t mask{};
  int sig{};
  std::optional<siginfo_t> siginfo;
};

struct StepOutcome {
  std::optional<user_regs_struct> afterRegs;
  std::optional<TraceError> error;
  std::vector<DeferredSignal> deferred;
  bool leftOriginalStop{false};
  bool atSignalDeliveryStop{false};
};

enum class LoopAction : std::uint8_t {
  Continue,
  Break,
};

[[nodiscard]] std::unexpected<TraceError> SystemError(
    TraceOperation operation) {
  return std::unexpected{TraceError{.operation = operation,
                                    .code = {errno, std::generic_category()}}};
}

[[nodiscard]] std::unexpected<TraceError> MakeError(TraceOperation operation,
                                                    std::errc code) {
  return std::unexpected{
      TraceError{.operation = operation, .code = std::make_error_code(code)}};
}

[[nodiscard]] unsigned WaitEvent(int waitStatus) {
  return static_cast<unsigned>(waitStatus) >> kWaitEventShift;
}

[[nodiscard]] void* SignalAsPtr(int sig) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  return reinterpret_cast<void*>(static_cast<std::intptr_t>(sig));
}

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

[[nodiscard]] std::expected<int, TraceError> WaitForStop(pid_t tid) {
  int waitStatus{};
  while (waitpid(tid, &waitStatus, __WALL) == -1) {
    if (errno != EINTR) {
      return SystemError(TraceOperation::Wait);
    }
  }

  if (!WIFSTOPPED(waitStatus)) {
    return MakeError(TraceOperation::Wait, std::errc::no_such_process);
  }

  return waitStatus;
}

[[nodiscard]] std::expected<user_regs_struct, TraceError> ReadRegs(pid_t tid) {
  user_regs_struct regs{};
  if (ptrace(PTRACE_GETREGS, tid, nullptr, &regs) == -1) {
    return SystemError(TraceOperation::ReadRegisters);
  }
  return regs;
}

[[nodiscard]] std::expected<void, TraceError> WriteRegs(
    pid_t tid, const user_regs_struct& regs) {
  if (ptrace(PTRACE_SETREGS, tid, nullptr, &regs) == -1) {
    return SystemError(TraceOperation::WriteRegisters);
  }
  return {};
}

[[nodiscard]] std::expected<std::uint64_t, TraceError> ReadSignalMask(
    pid_t tid) {
  std::uint64_t mask{};
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  const void* const kSizeArg{reinterpret_cast<const void*>(sizeof(mask))};
  if (ptrace(PTRACE_GETSIGMASK, tid, kSizeArg, &mask) == -1) {
    return SystemError(TraceOperation::GetSignalMask);
  }
  return mask;
}

[[nodiscard]] std::expected<void, TraceError> WriteSignalMask(
    pid_t tid, std::uint64_t mask) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  const void* const kSizeArg{reinterpret_cast<const void*>(sizeof(mask))};
  if (ptrace(PTRACE_SETSIGMASK, tid, kSizeArg, &mask) == -1) {
    return SystemError(TraceOperation::SetSignalMask);
  }
  return {};
}

[[nodiscard]] std::expected<siginfo_t, TraceError> ReadSignalInfo(pid_t tid) {
  siginfo_t info{};
  if (ptrace(PTRACE_GETSIGINFO, tid, nullptr, &info) == -1) {
    return SystemError(TraceOperation::GetSignalInfo);
  }
  return info;
}

[[nodiscard]] std::expected<void, TraceError> WriteSignalInfo(
    pid_t tid, const siginfo_t& info) {
  if (ptrace(PTRACE_SETSIGINFO, tid, nullptr, &info) == -1) {
    return SystemError(TraceOperation::SetSignalInfo);
  }
  return {};
}

void RequeueSignal(pid_t pid, pid_t tid, int sig, const siginfo_t& info) {
  if (info.si_code < 0 && info.si_code != SI_TKILL) {
    siginfo_t copy{info};
    if (syscall(SYS_rt_tgsigqueueinfo, pid, tid, sig, &copy) == 0) {
      return;
    }
  }
  std::ignore = syscall(SYS_tgkill, pid, tid, sig);
}

[[nodiscard]] bool IsLibcPath(std::string_view path) {
  constexpr std::string_view kDeletedSuffix{" (deleted)"};
  if (path.ends_with(kDeletedSuffix)) {
    path.remove_suffix(kDeletedSuffix.size());
  }
  const auto kSlash{path.rfind('/')};
  if (kSlash == std::string_view::npos) {
    return false;
  }
  const std::string_view kName{path.substr(kSlash + 1)};
  return kName == "libc.so.6" ||
         (kName.starts_with("libc-") && kName.ends_with(".so"));
}

[[nodiscard]] std::optional<LibcMapping> FindLibcMapping(pid_t pid) {
  if (pid <= 0) {
    return std::nullopt;
  }

  std::ifstream maps{"/proc/" + std::to_string(pid) + "/maps"};
  if (!maps.is_open()) {
    return std::nullopt;
  }

  std::string line;
  while (std::getline(maps, line)) {
    if (const auto kLastNonSpace{line.find_last_not_of(" \t\r\n")};
        kLastNonSpace != std::string::npos) {
      line.erase(kLastNonSpace + 1);
    }

    std::istringstream fields{line};
    std::uintptr_t start{};
    std::uintptr_t end{};
    std::uintptr_t offset{};
    std::uint64_t inode{};
    std::string permissions;
    std::string device;
    char dash{};

    if (!(fields >> std::hex >> start >> dash >> end >> permissions >> offset >>
          device >> std::dec >> inode) ||
        dash != '-' || offset != 0) {
      continue;
    }

    std::string path;
    if (!std::getline(fields >> std::ws, path) || !IsLibcPath(path)) {
      continue;
    }

    return LibcMapping{
        .base = start, .device = std::move(device), .inode = inode};
  }

  return std::nullopt;
}

[[nodiscard]] std::optional<std::uintptr_t> RemoteLibcAddr(
    pid_t pid, const void* localAddr) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const auto kLocal{reinterpret_cast<std::uintptr_t>(localAddr)};
  if (kLocal == 0) {
    return std::nullopt;
  }

  const auto kRemoteMapping{FindLibcMapping(pid)};
  const auto kLocalMapping{FindLibcMapping(getpid())};
  if (!kRemoteMapping || !kLocalMapping || kLocal < kLocalMapping->base) {
    return std::nullopt;
  }

  // Ensure both processes map the exact same libc binary on disk (guards
  // against 32-bit/64-bit mismatches or foreign container libc images).
  if (kLocalMapping->inode != 0 &&
      (kRemoteMapping->device != kLocalMapping->device ||
       kRemoteMapping->inode != kLocalMapping->inode)) {
    return std::nullopt;
  }

  return kRemoteMapping->base + (kLocal - kLocalMapping->base);
}

[[nodiscard]] std::expected<SavedSyscallState, TraceError> CaptureSyscallState(
    pid_t tid, int sig) {
  const auto kOldRegs{ReadRegs(tid)};
  if (!kOldRegs) {
    return std::unexpected{kOldRegs.error()};
  }

  const auto kOldMask{ReadSignalMask(tid)};
  if (!kOldMask) {
    return std::unexpected{kOldMask.error()};
  }

  SavedSyscallState state{.regs = *kOldRegs,
                          .mask = *kOldMask,
                          .sig = sig,
                          .siginfo = std::nullopt};
  if (sig != 0) {
    const auto kInfo{ReadSignalInfo(tid)};
    if (!kInfo) {
      return std::unexpected{kInfo.error()};
    }
    state.siginfo = *kInfo;
  }

  return state;
}

[[nodiscard]] user_regs_struct BuildSyscallRegs(const user_regs_struct& oldRegs,
                                                std::uintptr_t syscallAddr,
                                                const SyscallArgs& args) {
  user_regs_struct regs{oldRegs};
  regs.rip = syscallAddr;
  regs.orig_rax = kInvalidOrigRax;
  regs.rax = args.number;
  regs.rdi = args.rdi;
  regs.rsi = args.rsi;
  regs.rdx = args.rdx;
  regs.r10 = args.r10;
  regs.r8 = args.r8;
  regs.r9 = args.r9;
  return regs;
}

void RecordDeferred(std::vector<DeferredSignal>& deferred, int sig,
                    const siginfo_t& info) {
  for (const auto& kExisting : deferred) {
    if (kExisting.sig == sig) {
      return;
    }
  }
  deferred.push_back(DeferredSignal{.sig = sig, .info = info});
}

[[nodiscard]] LoopAction HandleEventStop(pid_t tid, int waitStatus,
                                         std::uintptr_t syscallAddr,
                                         bool canRetry, StepOutcome& outcome) {
  outcome.atSignalDeliveryStop = false;
  const unsigned kEvent{WaitEvent(waitStatus)};
  const int kStopSignal{WSTOPSIG(waitStatus)};
  const auto kRegs{ReadRegs(tid)};
  if (!kRegs) {
    outcome.error = kRegs.error();
    return LoopAction::Break;
  }

  if (kEvent == PTRACE_EVENT_STOP && kStopSignal == SIGTRAP &&
      kRegs->rip == syscallAddr && canRetry) {
    // Leftover PTRACE_INTERRUPT stop (e.g. queued when a signal raced with
    // PTRACE_INTERRUPT during Attach()); resume so the syscall executes.
    return LoopAction::Continue;
  }

  if (kRegs->rip == syscallAddr + kSyscallBytes.size()) {
    outcome.afterRegs = *kRegs;
  } else {
    outcome.error =
        TraceError{.operation = TraceOperation::Step,
                   .code = std::make_error_code(std::errc::interrupted)};
  }
  return LoopAction::Break;
}

[[nodiscard]] LoopAction HandleSignalStop(pid_t tid, int waitStatus,
                                          std::uintptr_t syscallAddr,
                                          bool canRetry, StepOutcome& outcome) {
  outcome.atSignalDeliveryStop = true;
  const int kStopSignal{WSTOPSIG(waitStatus)};
  const auto kInfo{ReadSignalInfo(tid)};
  if (!kInfo) {
    outcome.error = kInfo.error();
    return LoopAction::Break;
  }

  const auto kRegs{ReadRegs(tid)};
  if (!kRegs) {
    outcome.error = kRegs.error();
    return LoopAction::Break;
  }

  if (kStopSignal == SIGTRAP &&
      (kInfo->si_code == TRAP_TRACE || kInfo->si_code == TRAP_BRKPT) &&
      kRegs->rip == syscallAddr + kSyscallBytes.size()) {
    outcome.afterRegs = *kRegs;
    return LoopAction::Break;
  }

  if (kStopSignal == SIGTRAP || kStopSignal == SIGSTOP) {
    RecordDeferred(outcome.deferred, kStopSignal, *kInfo);
    if (kRegs->rip == syscallAddr + kSyscallBytes.size()) {
      outcome.afterRegs = *kRegs;
      return LoopAction::Break;
    }
    if (kRegs->rip == syscallAddr && canRetry) {
      return LoopAction::Continue;
    }
  }

  outcome.error =
      TraceError{.operation = TraceOperation::Step,
                 .code = std::make_error_code(std::errc::interrupted)};
  return LoopAction::Break;
}

[[nodiscard]] std::expected<StepOutcome, TraceError> RunSyscallStepLoop(
    pid_t tid, std::uintptr_t syscallAddr, int savedSig) {
  StepOutcome outcome;
  outcome.atSignalDeliveryStop = (savedSig != 0);

  for (int attempt{0}; attempt <= kMaxSyscallInterrupts; ++attempt) {
    if (ptrace(PTRACE_SINGLESTEP, tid, nullptr, nullptr) == -1) {
      const int kErr{errno};
      const TraceError kError{.operation = TraceOperation::Step,
                              .code = {kErr, std::generic_category()}};
      if (kErr == ESRCH) {
        return std::unexpected{kError};
      }
      outcome.error = kError;
      break;
    }
    outcome.leftOriginalStop = true;

    const auto kWaitStatus{WaitForStop(tid)};
    if (!kWaitStatus) {
      auto error{kWaitStatus.error()};
      if (error.code == std::errc::no_such_process) {
        error.operation = TraceOperation::Step;
      }
      return std::unexpected{error};
    }

    const bool kCanRetry{attempt < kMaxSyscallInterrupts};
    const LoopAction kAction{
        WaitEvent(*kWaitStatus) != 0
            ? HandleEventStop(tid, *kWaitStatus, syscallAddr, kCanRetry,
                              outcome)
            : HandleSignalStop(tid, *kWaitStatus, syscallAddr, kCanRetry,
                               outcome)};
    if (kAction == LoopAction::Break) {
      break;
    }
  }

  return outcome;
}

[[nodiscard]] std::optional<TraceError> RestoreSignals(
    pid_t pid, pid_t tid, const SavedSyscallState& saved,
    const StepOutcome& outcome, int& sigOut) {
  if (!outcome.atSignalDeliveryStop) {
    sigOut = 0;
    if (saved.sig != 0 && saved.siginfo.has_value()) {
      RequeueSignal(pid, tid, saved.sig, *saved.siginfo);
    }
    for (const auto& kDeferred : outcome.deferred) {
      RequeueSignal(pid, tid, kDeferred.sig, kDeferred.info);
    }
    return std::nullopt;
  }

  std::optional<TraceError> error;
  if (saved.sig != 0 && saved.siginfo.has_value()) {
    sigOut = saved.sig;
    if (outcome.leftOriginalStop) {
      if (const auto kStatus{WriteSignalInfo(tid, *saved.siginfo)}; !kStatus) {
        error = kStatus.error();
      }
    }
    for (const auto& kDeferred : outcome.deferred) {
      RequeueSignal(pid, tid, kDeferred.sig, kDeferred.info);
    }
    return error;
  }

  if (!outcome.deferred.empty()) {
    sigOut = outcome.deferred.front().sig;
    if (const auto kStatus{WriteSignalInfo(tid, outcome.deferred.front().info)};
        !kStatus) {
      error = kStatus.error();
    }
    for (const auto& kDeferred : outcome.deferred | std::views::drop(1)) {
      RequeueSignal(pid, tid, kDeferred.sig, kDeferred.info);
    }
    return error;
  }

  sigOut = 0;
  return std::nullopt;
}

[[nodiscard]] std::expected<std::uintptr_t, TraceError> FinalizeSyscall(
    pid_t pid, pid_t tid, const SavedSyscallState& saved,
    const StepOutcome& outcome, int& sigOut) {
  std::optional<TraceError> restoreError;
  if (const auto kStatus{WriteRegs(tid, saved.regs)}; !kStatus) {
    restoreError = kStatus.error();
  }
  if (const auto kStatus{WriteSignalMask(tid, saved.mask)};
      !kStatus && !restoreError) {
    restoreError = kStatus.error();
  }
  if (const auto kSigError{RestoreSignals(pid, tid, saved, outcome, sigOut)};
      kSigError && !restoreError) {
    restoreError = *kSigError;
  }

  if (outcome.error) {
    return std::unexpected{*outcome.error};
  }
  if (restoreError) {
    return std::unexpected{*restoreError};
  }
  if (!outcome.afterRegs.has_value()) {
    return MakeError(TraceOperation::Step, std::errc::interrupted);
  }
  return static_cast<std::uintptr_t>(outcome.afterRegs->rax);
}

[[nodiscard]] std::expected<std::uintptr_t, TraceError> InvokeSyscall(
    pid_t& pid, pid_t& tid, int& sig, const SyscallArgs& args) {
  if (tid == 0) {
    return MakeError(TraceOperation::Syscall, std::errc::no_such_process);
  }

  const auto kSyscallAddr{RemoteLibcAddr(pid, FindSyscallInLibc())};
  if (!kSyscallAddr) {
    return MakeError(TraceOperation::FindSyscall, std::errc::not_supported);
  }

  const auto kSaved{CaptureSyscallState(tid, sig)};
  if (!kSaved) {
    return std::unexpected{kSaved.error()};
  }

  // Block all blockable signals except SIGTRAP so asynchronous signals stay
  // queued in the kernel during the injected syscall. SIGTRAP must remain
  // unblocked, otherwise Linux's force_sig_fault() resets a custom SIGTRAP
  // handler to SIG_DFL when reporting the single-step trap.
  if (const auto kStatus{WriteSignalMask(tid, kBlockedMaskExceptTrap)};
      !kStatus) {
    return std::unexpected{kStatus.error()};
  }

  const user_regs_struct kNewRegs{
      BuildSyscallRegs(kSaved->regs, *kSyscallAddr, args)};
  if (const auto kStatus{WriteRegs(tid, kNewRegs)}; !kStatus) {
    std::ignore = WriteSignalMask(tid, kSaved->mask);
    return std::unexpected{kStatus.error()};
  }

  const auto kOutcome{RunSyscallStepLoop(tid, *kSyscallAddr, kSaved->sig)};
  if (!kOutcome) {
    if (kOutcome.error().code == std::errc::no_such_process) {
      pid = 0;
      tid = 0;
      sig = 0;
    }
    return std::unexpected{kOutcome.error()};
  }

  return FinalizeSyscall(pid, tid, *kSaved, *kOutcome, sig);
}

[[nodiscard]] std::expected<void, TraceError> ClassifyStepStop(
    pid_t tid, int waitStatus, bool steppedWithSignal, int& sigOut) {
  const auto kInterrupted{
      MakeError(TraceOperation::Step, std::errc::interrupted)};
  if (WaitEvent(waitStatus) != 0) {
    return kInterrupted;
  }

  const int kStopSignal{WSTOPSIG(waitStatus)};
  if (kStopSignal != SIGTRAP) {
    sigOut = kStopSignal;
    return kInterrupted;
  }

  const auto kInfo{ReadSignalInfo(tid)};
  if (!kInfo) {
    return std::unexpected{kInfo.error()};
  }

  // On x86 Linux a single-stepped system call can report TRAP_BRKPT.
  if (kInfo->si_code == TRAP_TRACE || kInfo->si_code == TRAP_BRKPT) {
    return {};
  }

  // Linux uses ptrace_notify(SIGTRAP, 0) at signal handler entry.
  if (steppedWithSignal && kInfo->si_code == SIGTRAP) {
    return kInterrupted;
  }

  sigOut = SIGTRAP;
  return kInterrupted;
}

[[nodiscard]] std::expected<std::uintptr_t, TraceError> CheckSyscallResult(
    std::uintptr_t rawResult) {
  const auto kRaxVal{static_cast<std::intptr_t>(rawResult)};
  if (kRaxVal < 0 && kRaxVal >= kMinKernelErrno) {
    return std::unexpected{TraceError{
        .operation = TraceOperation::Syscall,
        .code = {static_cast<int>(-kRaxVal), std::generic_category()}}};
  }
  return rawResult;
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

const void* FindLibcBaseAddr(pid_t pid) {
  const auto kMapping{FindLibcMapping(pid)};
  if (!kMapping) {
    return nullptr;
  }
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  return reinterpret_cast<const void*>(kMapping->base);
}

std::optional<pid_t> FindPidByTid(pid_t tid) {
  if (tid <= 0) {
    return std::nullopt;
  }
  constexpr std::string_view kPrefix{"Tgid:"};
  std::ifstream status{"/proc/" + std::to_string(tid) + "/status"};

  std::string line;
  while (std::getline(status, line)) {
    if (!line.starts_with(kPrefix)) {
      continue;
    }

    const auto kPos{line.find_first_not_of(" \t", kPrefix.size())};
    if (kPos == std::string::npos) {
      return std::nullopt;
    }

    pid_t tgid{};
    const auto* const kEnd{line.data() + line.size()};
    const auto [ptr, ec]{std::from_chars(line.data() + kPos, kEnd, tgid)};
    if (ec != std::errc{} || ptr != kEnd || tgid <= 0) {
      return std::nullopt;
    }
    return tgid;
  }

  return std::nullopt;
}

TracedThread::TracedThread(TracedThread&& other) noexcept
    : pid_{std::exchange(other.pid_, 0)},
      tid_{std::exchange(other.tid_, 0)},
      sig_{std::exchange(other.sig_, 0)} {}

TracedThread& TracedThread::operator=(TracedThread&& other) noexcept {
  if (this != &other) {
    std::ignore = Detach();
    pid_ = std::exchange(other.pid_, 0);
    tid_ = std::exchange(other.tid_, 0);
    sig_ = std::exchange(other.sig_, 0);
  }
  return *this;
}

TracedThread::~TracedThread() { std::ignore = Detach(); }

std::expected<TracedThread, TraceError> TracedThread::Attach(pid_t pid,
                                                             pid_t tid) {
  if (ptrace(PTRACE_SEIZE, tid, nullptr, nullptr) == -1) {
    return SystemError(TraceOperation::Seize);
  }

  TracedThread thread{pid, tid};
  if (ptrace(PTRACE_INTERRUPT, tid, nullptr, nullptr) == -1) {
    const int kErr{errno};
    if (kErr == ESRCH) {
      thread.pid_ = 0;
      thread.tid_ = 0;
    }
    return std::unexpected{TraceError{.operation = TraceOperation::Interrupt,
                                      .code = {kErr, std::generic_category()}}};
  }

  const auto kWaitStatus{WaitForStop(tid)};
  if (!kWaitStatus) {
    if (kWaitStatus.error().code == std::errc::no_such_process) {
      thread.pid_ = 0;
      thread.tid_ = 0;
    }
    return std::unexpected{kWaitStatus.error()};
  }
  if (WaitEvent(*kWaitStatus) == 0) {
    thread.sig_ = WSTOPSIG(*kWaitStatus);
  }
  return thread;
}

std::expected<void*, TraceError> TracedThread::Allocate(std::size_t size) {
  if (size == 0) {
    return MakeError(TraceOperation::Syscall, std::errc::invalid_argument);
  }

  const SyscallArgs kArgs{
      .number = SYS_mmap,
      .rdi = 0,
      .rsi = size,
      .rdx = static_cast<std::uint64_t>(PROT_READ | PROT_WRITE),
      .r10 = static_cast<std::uint64_t>(MAP_PRIVATE | MAP_ANONYMOUS),
      .r8 = kNoFd,
      .r9 = 0,
  };
  const auto kRaw{InvokeSyscall(pid_, tid_, sig_, kArgs)};
  if (!kRaw) {
    return std::unexpected{kRaw.error()};
  }

  const auto kChecked{CheckSyscallResult(*kRaw)};
  if (!kChecked) {
    return std::unexpected{kChecked.error()};
  }

  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  return reinterpret_cast<void*>(*kChecked);
}

std::expected<void, TraceError> TracedThread::Deallocate(void* ptr,
                                                         std::size_t size) {
  if (ptr == nullptr || size == 0) {
    return MakeError(TraceOperation::Syscall, std::errc::invalid_argument);
  }

  const SyscallArgs kArgs{
      .number = SYS_munmap,
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      .rdi = reinterpret_cast<std::uintptr_t>(ptr),
      .rsi = size,
      .rdx = 0,
      .r10 = 0,
      .r8 = 0,
      .r9 = 0,
  };
  const auto kRaw{InvokeSyscall(pid_, tid_, sig_, kArgs)};
  if (!kRaw) {
    return std::unexpected{kRaw.error()};
  }

  if (const auto kChecked{CheckSyscallResult(*kRaw)}; !kChecked) {
    return std::unexpected{kChecked.error()};
  }
  return {};
}

std::expected<void, TraceError> TracedThread::Step() {
  if (tid_ == 0) {
    return MakeError(TraceOperation::Step, std::errc::no_such_process);
  }
  if (ptrace(PTRACE_SINGLESTEP, tid_, nullptr, SignalAsPtr(sig_)) == -1) {
    const int kErr{errno};
    if (kErr == ESRCH) {
      pid_ = 0;
      tid_ = 0;
      sig_ = 0;
    }
    return std::unexpected{TraceError{.operation = TraceOperation::Step,
                                      .code = {kErr, std::generic_category()}}};
  }

  const bool kSteppedWithSignal{sig_ != 0};
  sig_ = 0;

  const auto kWaitStatus{WaitForStop(tid_)};
  if (!kWaitStatus) {
    auto error{kWaitStatus.error()};
    if (error.code == std::errc::no_such_process) {
      error.operation = TraceOperation::Step;
      pid_ = 0;
      tid_ = 0;
    }
    return std::unexpected{error};
  }

  return ClassifyStepStop(tid_, *kWaitStatus, kSteppedWithSignal, sig_);
}

std::expected<user_regs_struct, TraceError> TracedThread::ReadRegisters()
    const {
  if (tid_ == 0) {
    return MakeError(TraceOperation::ReadRegisters, std::errc::no_such_process);
  }
  return ReadRegs(tid_);
}

std::expected<void, TraceError> TracedThread::WriteRegisters(
    const user_regs_struct& regs) const {
  if (tid_ == 0) {
    return MakeError(TraceOperation::WriteRegisters,
                     std::errc::no_such_process);
  }
  return WriteRegs(tid_, regs);
}

std::expected<void, TraceError> TracedThread::Detach() {
  if (tid_ == 0) {
    return {};
  }
  if (ptrace(PTRACE_DETACH, tid_, nullptr, SignalAsPtr(sig_)) == -1) {
    return SystemError(TraceOperation::Detach);
  }
  pid_ = 0;
  tid_ = 0;
  sig_ = 0;
  return {};
}

}  // namespace rgf::remote

#else

namespace rgf::remote {}

#endif
