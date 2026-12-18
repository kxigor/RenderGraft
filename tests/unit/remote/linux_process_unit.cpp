#include <dlfcn.h>
#include <gtest/gtest.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <rgf/remote/process.hpp>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

namespace {

using rgf::remote::FindDlopenInLibc;
using rgf::remote::FindLibcBaseAddr;
using rgf::remote::FindPidByTid;
using rgf::remote::FindSyscall;
using rgf::remote::FindSyscallInLibc;
using rgf::remote::TracedThread;
using rgf::remote::TraceOperation;

constexpr std::size_t kPageSize{4096};
constexpr unsigned kChildAlarmSeconds{5};

volatile sig_atomic_t gFinished{0};

void StopHandler(int /*sig*/) { gFinished = 1; }

bool HasMapping(pid_t pid, void* addr, std::size_t size,
                std::string* permissionsOut = nullptr) {
  std::ifstream maps{"/proc/" + std::to_string(pid) + "/maps"};
  std::string line;
  const auto kTarget{reinterpret_cast<std::uintptr_t>(addr)};
  while (std::getline(maps, line)) {
    std::istringstream fields{line};
    std::uintptr_t start{};
    std::uintptr_t end{};
    std::string perms;
    char dash{};
    if ((fields >> std::hex >> start >> dash >> end >> perms) && dash == '-') {
      if (start <= kTarget && kTarget + size <= end) {
        if (permissionsOut != nullptr) {
          *permissionsOut = perms;
        }
        return true;
      }
    }
  }
  return false;
}

bool RegsEqual(const user_regs_struct& lhs, const user_regs_struct& rhs) {
  return std::memcmp(&lhs, &rhs, sizeof(user_regs_struct)) == 0;
}

bool WaitUntilInSyscall(pid_t pid, long syscallA, long syscallB) {
  for (int i{0}; i < 500; ++i) {
    std::ifstream file{"/proc/" + std::to_string(pid) + "/syscall"};
    long number{-1};
    if ((file >> number) && (number == syscallA || number == syscallB)) {
      return true;
    }
    usleep(1000);
  }
  return false;
}

[[noreturn]] void RunSpinChild(int readyFd, bool blockWinch) {
  if (prctl(PR_SET_PDEATHSIG, SIGKILL) != 0) {
    _exit(10);
  }
  alarm(kChildAlarmSeconds);

  struct sigaction action{};
  action.sa_handler = StopHandler;
  sigemptyset(&action.sa_mask);
  if (sigaction(SIGUSR2, &action, nullptr) != 0) {
    _exit(11);
  }

  sigset_t mask{};
  sigemptyset(&mask);
  if (blockWinch) {
    sigaddset(&mask, SIGWINCH);
  }
  if (sigprocmask(SIG_SETMASK, &mask, nullptr) != 0) {
    _exit(12);
  }

  const char kReady{1};
  if (write(readyFd, &kReady, sizeof(kReady)) != sizeof(kReady)) {
    _exit(13);
  }

  while (gFinished == 0) {
  }

  if (blockWinch) {
    sigset_t current{};
    if (sigprocmask(SIG_SETMASK, nullptr, &current) != 0 ||
        sigismember(&current, SIGWINCH) != 1 ||
        sigismember(&current, SIGUSR1) != 0) {
      _exit(14);
    }
  }
  _exit(0);
}

struct ChildPipe {
  pid_t pid{};
  int readFd{-1};

  ~ChildPipe() {
    if (readFd >= 0) {
      close(readFd);
    }
  }
};

ChildPipe SpawnSpinChild(bool blockWinch = false) {
  std::array<int, 2> fds{};
  if (pipe(fds.data()) != 0) {
    return {};
  }

  const pid_t kChild{fork()};
  if (kChild < 0) {
    close(fds[0]);
    close(fds[1]);
    return {};
  }
  if (kChild == 0) {
    close(fds[0]);
    RunSpinChild(fds[1], blockWinch);
  }
  close(fds[1]);

  char ready{};
  if (read(fds[0], &ready, sizeof(ready)) != sizeof(ready)) {
    close(fds[0]);
    kill(kChild, SIGKILL);
    waitpid(kChild, nullptr, 0);
    return {};
  }
  return ChildPipe{.pid = kChild, .readFd = fds[0]};
}

}  // namespace

TEST(LinuxProcessUnit, FindSyscallInLibcReturnsVerifiedSyscallInstruction) {
  EXPECT_EQ(FindSyscall(nullptr), nullptr);

  const void* const kSyscall{FindSyscallInLibc()};
  ASSERT_NE(kSyscall, nullptr);
  EXPECT_EQ(FindSyscallInLibc(), kSyscall);

  const auto* const kBytes{static_cast<const std::uint8_t*>(kSyscall)};
  EXPECT_EQ(kBytes[0], 0x0F);
  EXPECT_EQ(kBytes[1], 0x05);

  Dl_info info{};
  ASSERT_NE(dladdr(kSyscall, &info), 0);
  EXPECT_EQ(info.dli_fbase, FindLibcBaseAddr(getpid()));
}

TEST(LinuxProcessUnit, FindDlopenInLibcResolvesSymbol) {
  const void* const kDlopen{FindDlopenInLibc()};
  ASSERT_NE(kDlopen, nullptr);

  Dl_info info{};
  ASSERT_NE(dladdr(kDlopen, &info), 0);
  ASSERT_NE(info.dli_sname, nullptr);
  EXPECT_STREQ(info.dli_sname, "dlopen");
}

TEST(LinuxProcessUnit, FindLibcBaseAddrHandlesSelfAndInvalidPid) {
  const void* const kBase{FindLibcBaseAddr(getpid())};
  ASSERT_NE(kBase, nullptr);
  EXPECT_EQ(reinterpret_cast<std::uintptr_t>(kBase) % kPageSize, 0U);
  EXPECT_EQ(FindLibcBaseAddr(0), nullptr);
  EXPECT_EQ(FindLibcBaseAddr(-1), nullptr);
}

TEST(LinuxProcessUnit, FindPidByTidResolvesMainAndWorkerThreads) {
  const pid_t kSelfPid{getpid()};
  EXPECT_EQ(FindPidByTid(gettid()), kSelfPid);
  EXPECT_EQ(FindPidByTid(0), std::nullopt);
  EXPECT_EQ(FindPidByTid(-1), std::nullopt);

  std::atomic<pid_t> workerTid{0};
  std::atomic<bool> stop{false};
  std::thread worker{[&] {
    workerTid.store(gettid(), std::memory_order_release);
    while (!stop.load(std::memory_order_acquire)) {
      usleep(1000);
    }
  }};

  while (workerTid.load(std::memory_order_acquire) == 0) {
    usleep(1000);
  }
  const pid_t kWorkerTid{workerTid.load(std::memory_order_acquire)};
  EXPECT_NE(kWorkerTid, kSelfPid);
  EXPECT_EQ(FindPidByTid(kWorkerTid), kSelfPid);

  stop.store(true, std::memory_order_release);
  worker.join();
}

TEST(LinuxProcessUnit, AttachRejectsInvalidThread) {
  const auto kResult{TracedThread::Attach(-1, -1)};
  ASSERT_FALSE(kResult.has_value());
  EXPECT_EQ(kResult.error().operation, TraceOperation::Seize);
  EXPECT_EQ(kResult.error().code,
            std::make_error_code(std::errc::no_such_process));
}

TEST(LinuxProcessUnit, TracedThreadMoveAssignmentAndRaiiDetach) {
  const ChildPipe kChildA{SpawnSpinChild()};
  const ChildPipe kChildB{SpawnSpinChild()};
  ASSERT_GT(kChildA.pid, 0);
  ASSERT_GT(kChildB.pid, 0);

  {
    auto threadA{TracedThread::Attach(kChildA.pid, kChildA.pid)};
    ASSERT_TRUE(threadA.has_value()) << threadA.error().code.message();
    EXPECT_TRUE(static_cast<bool>(*threadA));
    EXPECT_EQ(threadA->Pid(), kChildA.pid);
    EXPECT_EQ(threadA->Tid(), kChildA.pid);

    auto threadB{TracedThread::Attach(kChildB.pid, kChildB.pid)};
    ASSERT_TRUE(threadB.has_value()) << threadB.error().code.message();

    // Move-assigning over an active TracedThread must detach kChildA first.
    *threadA = std::move(*threadB);
    EXPECT_FALSE(static_cast<bool>(*threadB));
    EXPECT_EQ(threadB->Tid(), 0);
    EXPECT_EQ(threadA->Tid(), kChildB.pid);

    const auto kDetachedStep{threadB->Step()};
    ASSERT_FALSE(kDetachedStep.has_value());
    EXPECT_EQ(kDetachedStep.error().code,
              std::make_error_code(std::errc::no_such_process));

    // kChildA is already detached and can exit cleanly right now.
    ASSERT_EQ(kill(kChildA.pid, SIGUSR2), 0);
    int statusA{};
    ASSERT_EQ(waitpid(kChildA.pid, &statusA, 0), kChildA.pid);
    EXPECT_TRUE(WIFEXITED(statusA));
    EXPECT_EQ(WEXITSTATUS(statusA), 0);

    const auto kRegs{threadA->ReadRegisters()};
    ASSERT_TRUE(kRegs.has_value()) << kRegs.error().code.message();
    EXPECT_NE(kRegs->rip, 0U);
    EXPECT_NE(kRegs->rsp, 0U);
    ASSERT_TRUE(threadA->WriteRegisters(*kRegs).has_value());
    ASSERT_TRUE(threadA->Step().has_value());
    // Intentionally omit Detach(): ~TracedThread() must release kChildB.
  }

  ASSERT_EQ(kill(kChildB.pid, SIGUSR2), 0);
  int statusB{};
  ASSERT_EQ(waitpid(kChildB.pid, &statusB, 0), kChildB.pid);
  EXPECT_TRUE(WIFEXITED(statusB));
  EXPECT_EQ(WEXITSTATUS(statusB), 0);
}

TEST(LinuxProcessUnit, AllocateAndDeallocateAcrossDifferentAslrLibcBase) {
  const pid_t kChild{fork()};
  ASSERT_GE(kChild, 0);
  if (kChild == 0) {
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    execl("/usr/bin/sleep", "sleep", "5", nullptr);
    _exit(127);
  }

  bool execReady{false};
  for (int i{0}; i < 100; ++i) {
    std::ifstream comm{"/proc/" + std::to_string(kChild) + "/comm"};
    std::string name;
    if (std::getline(comm, name) && name == "sleep") {
      execReady = true;
      break;
    }
    usleep(10000);
  }
  ASSERT_TRUE(execReady);
  ASSERT_NE(FindLibcBaseAddr(kChild), nullptr);

  auto thread{TracedThread::Attach(kChild, kChild)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kRegsBefore{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsBefore.has_value());

  const auto kZeroAlloc{thread->Allocate(0)};
  ASSERT_FALSE(kZeroAlloc.has_value());
  EXPECT_EQ(kZeroAlloc.error().operation, TraceOperation::Syscall);
  EXPECT_EQ(kZeroAlloc.error().code,
            std::make_error_code(std::errc::invalid_argument));

  const auto kAllocated{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kAllocated.has_value()) << kAllocated.error().code.message();
  ASSERT_NE(*kAllocated, nullptr);

  const auto kRegsAfterAlloc{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsAfterAlloc.has_value());
  EXPECT_TRUE(RegsEqual(*kRegsBefore, *kRegsAfterAlloc));

  std::string perms;
  ASSERT_TRUE(HasMapping(kChild, *kAllocated, kPageSize, &perms));
  EXPECT_EQ(perms, "rw-p");

  std::array<char, 20> payload{"rgf-remote-mmap-ok!"};
  std::array<char, payload.size()> readBack{};
  iovec localWrite{payload.data(), payload.size()};
  iovec remoteWrite{*kAllocated, payload.size()};
  ASSERT_EQ(process_vm_writev(kChild, &localWrite, 1, &remoteWrite, 1, 0),
            static_cast<ssize_t>(payload.size()));

  iovec localRead{readBack.data(), readBack.size()};
  iovec remoteRead{*kAllocated, readBack.size()};
  ASSERT_EQ(process_vm_readv(kChild, &localRead, 1, &remoteRead, 1, 0),
            static_cast<ssize_t>(readBack.size()));
  EXPECT_EQ(readBack, payload);

  const auto kNullDealloc{thread->Deallocate(nullptr, kPageSize)};
  ASSERT_FALSE(kNullDealloc.has_value());
  EXPECT_EQ(kNullDealloc.error().operation, TraceOperation::Syscall);
  EXPECT_EQ(kNullDealloc.error().code,
            std::make_error_code(std::errc::invalid_argument));

  const auto kZeroDealloc{thread->Deallocate(*kAllocated, 0)};
  ASSERT_FALSE(kZeroDealloc.has_value());
  EXPECT_EQ(kZeroDealloc.error().operation, TraceOperation::Syscall);
  EXPECT_EQ(kZeroDealloc.error().code,
            std::make_error_code(std::errc::invalid_argument));

  // Unaligned address forces the remote kernel munmap() to return -EINVAL.
  auto* const kUnaligned{reinterpret_cast<void*>(0x123)};
  const auto kKernelError{thread->Deallocate(kUnaligned, kPageSize)};
  ASSERT_FALSE(kKernelError.has_value());
  EXPECT_EQ(kKernelError.error().operation, TraceOperation::Syscall);
  EXPECT_EQ(kKernelError.error().code,
            std::make_error_code(std::errc::invalid_argument));

  ASSERT_TRUE(thread->Deallocate(*kAllocated, kPageSize).has_value());
  EXPECT_FALSE(HasMapping(kChild, *kAllocated, kPageSize));

  const auto kRegsAfterDealloc{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsAfterDealloc.has_value());
  EXPECT_TRUE(RegsEqual(*kRegsBefore, *kRegsAfterDealloc));

  ASSERT_TRUE(thread->Detach().has_value());
  EXPECT_FALSE(static_cast<bool>(*thread));
  // Explicit Detach() is idempotent.
  EXPECT_TRUE(thread->Detach().has_value());

  kill(kChild, SIGTERM);
  int status{};
  ASSERT_EQ(waitpid(kChild, &status, 0), kChild);
}

TEST(LinuxProcessUnit, AllocateAndDeallocateOnSecondaryWorkerThread) {
  std::array<int, 2> fds{};
  ASSERT_EQ(pipe(fds.data()), 0);

  const pid_t kChild{fork()};
  ASSERT_GE(kChild, 0);
  if (kChild == 0) {
    close(fds[0]);
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    alarm(kChildAlarmSeconds);

    struct sigaction action{};
    action.sa_handler = StopHandler;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGUSR2, &action, nullptr) != 0) {
      _exit(20);
    }

    std::thread worker{[&] {
      const pid_t kTid{gettid()};
      if (write(fds[1], &kTid, sizeof(kTid)) != sizeof(kTid)) {
        _exit(21);
      }
      while (gFinished == 0) {
      }
    }};

    while (gFinished == 0) {
      usleep(1000);
    }
    worker.join();
    _exit(0);
  }
  close(fds[1]);

  pid_t workerTid{};
  ASSERT_EQ(read(fds[0], &workerTid, sizeof(workerTid)),
            static_cast<ssize_t>(sizeof(workerTid)));
  close(fds[0]);

  ASSERT_NE(workerTid, kChild);
  EXPECT_EQ(FindPidByTid(workerTid), kChild);

  auto thread{TracedThread::Attach(kChild, workerTid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();
  EXPECT_EQ(thread->Pid(), kChild);
  EXPECT_EQ(thread->Tid(), workerTid);

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(HasMapping(kChild, *kPtr, kPageSize));

  std::array<char, 16> payload{"worker-tid-test"};
  std::array<char, payload.size()> readBack{};
  iovec localWrite{payload.data(), payload.size()};
  iovec remoteWrite{*kPtr, payload.size()};
  ASSERT_EQ(process_vm_writev(kChild, &localWrite, 1, &remoteWrite, 1, 0),
            static_cast<ssize_t>(payload.size()));
  iovec localRead{readBack.data(), readBack.size()};
  iovec remoteRead{*kPtr, readBack.size()};
  ASSERT_EQ(process_vm_readv(kChild, &localRead, 1, &remoteRead, 1, 0),
            static_cast<ssize_t>(readBack.size()));
  EXPECT_EQ(readBack, payload);

  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  EXPECT_FALSE(HasMapping(kChild, *kPtr, kPageSize));
  ASSERT_TRUE(thread->Detach().has_value());

  ASSERT_EQ(kill(kChild, SIGUSR2), 0);
  int status{};
  ASSERT_EQ(waitpid(kChild, &status, 0), kChild);
  EXPECT_TRUE(WIFEXITED(status));
  EXPECT_EQ(WEXITSTATUS(status), 0);
}

TEST(LinuxProcessUnit, AllocateAndDeallocatePreserveNanosleepRestart) {
  std::array<int, 2> fds{};
  ASSERT_EQ(pipe(fds.data()), 0);

  const pid_t kChild{fork()};
  ASSERT_GE(kChild, 0);
  if (kChild == 0) {
    close(fds[0]);
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    alarm(kChildAlarmSeconds);
    const char kReady{1};
    if (write(fds[1], &kReady, sizeof(kReady)) != sizeof(kReady)) {
      _exit(10);
    }
    constexpr timespec kDuration{.tv_sec = 0, .tv_nsec = 150'000'000};
    const int kRc{nanosleep(&kDuration, nullptr)};
    const std::array<int, 2> kResult{kRc, errno};
    if (write(fds[1], kResult.data(), sizeof(kResult)) != sizeof(kResult)) {
      _exit(11);
    }
    _exit(0);
  }
  close(fds[1]);

  char ready{};
  ASSERT_EQ(read(fds[0], &ready, sizeof(ready)),
            static_cast<ssize_t>(sizeof(ready)));
  ASSERT_TRUE(WaitUntilInSyscall(kChild, SYS_clock_nanosleep, SYS_nanosleep));

  auto thread{TracedThread::Attach(kChild, kChild)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kRegsBefore{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsBefore.has_value());
  EXPECT_TRUE(kRegsBefore->orig_rax == SYS_clock_nanosleep ||
              kRegsBefore->orig_rax == SYS_nanosleep);
  EXPECT_LT(static_cast<std::intptr_t>(kRegsBefore->rax), 0);

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());

  const auto kRegsAfter{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsAfter.has_value());
  EXPECT_TRUE(RegsEqual(*kRegsBefore, *kRegsAfter));

  ASSERT_TRUE(thread->Detach().has_value());

  std::array<int, 2> result{};
  ASSERT_EQ(read(fds[0], result.data(), sizeof(result)),
            static_cast<ssize_t>(sizeof(result)));
  close(fds[0]);
  EXPECT_EQ(result[0], 0);

  int status{};
  ASSERT_EQ(waitpid(kChild, &status, 0), kChild);
  EXPECT_TRUE(WIFEXITED(status));
  EXPECT_EQ(WEXITSTATUS(status), 0);
}

TEST(LinuxProcessUnit, AllocateAndDeallocatePreserveCustomSignalMask) {
  const ChildPipe kChild{SpawnSpinChild(/*blockWinch=*/true)};
  ASSERT_GT(kChild.pid, 0);

  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  ASSERT_TRUE(thread->Detach().has_value());

  ASSERT_EQ(kill(kChild.pid, SIGUSR2), 0);
  int status{};
  ASSERT_EQ(waitpid(kChild.pid, &status, 0), kChild.pid);
  EXPECT_TRUE(WIFEXITED(status));
  EXPECT_EQ(WEXITSTATUS(status), 0);
}
