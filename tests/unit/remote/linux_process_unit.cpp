#include <dlfcn.h>
#include <gtest/gtest.h>
#include <signal.h>
#include <sys/prctl.h>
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
  EXPECT_EQ(FindLibcBaseAddr(-1), nullptr);
}

TEST(LinuxProcessUnit, FindPidByTidResolvesMainAndWorkerThreads) {
  const pid_t kSelfPid{getpid()};
  EXPECT_EQ(FindPidByTid(gettid()), kSelfPid);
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

TEST(LinuxProcessUnit, TracedThreadMoveRegistersAndRaiiDetach) {
  const ChildPipe kChild{SpawnSpinChild()};
  ASSERT_GT(kChild.pid, 0);

  {
    auto attached{TracedThread::Attach(kChild.pid, kChild.pid)};
    ASSERT_TRUE(attached.has_value()) << attached.error().code.message();
    EXPECT_TRUE(static_cast<bool>(*attached));
    EXPECT_EQ(attached->Pid(), kChild.pid);
    EXPECT_EQ(attached->Tid(), kChild.pid);

    TracedThread moved{std::move(*attached)};
    EXPECT_FALSE(static_cast<bool>(*attached));
    EXPECT_EQ(attached->Tid(), 0);
    EXPECT_TRUE(static_cast<bool>(moved));

    const auto kDetachedStep{attached->Step()};
    ASSERT_FALSE(kDetachedStep.has_value());
    EXPECT_EQ(kDetachedStep.error().code,
              std::make_error_code(std::errc::no_such_process));

    const auto kRegs{moved.ReadRegisters()};
    ASSERT_TRUE(kRegs.has_value()) << kRegs.error().code.message();
    EXPECT_NE(kRegs->rip, 0U);
    EXPECT_NE(kRegs->rsp, 0U);
    ASSERT_TRUE(moved.WriteRegisters(*kRegs).has_value());
    ASSERT_TRUE(moved.Step().has_value());
    // Intentionally omit Detach(): ~TracedThread() must release the tracee.
  }

  ASSERT_EQ(kill(kChild.pid, SIGUSR2), 0);
  int status{};
  ASSERT_EQ(waitpid(kChild.pid, &status, 0), kChild.pid);
  EXPECT_TRUE(WIFEXITED(status));
  EXPECT_EQ(WEXITSTATUS(status), 0);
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

  auto thread{TracedThread::Attach(kChild, kChild)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kZeroAlloc{thread->Allocate(0)};
  ASSERT_FALSE(kZeroAlloc.has_value());
  EXPECT_EQ(kZeroAlloc.error().code,
            std::make_error_code(std::errc::invalid_argument));

  const auto kAllocated{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kAllocated.has_value()) << kAllocated.error().code.message();
  ASSERT_NE(*kAllocated, nullptr);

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
  EXPECT_EQ(kNullDealloc.error().code,
            std::make_error_code(std::errc::invalid_argument));

  const auto kZeroDealloc{thread->Deallocate(*kAllocated, 0)};
  ASSERT_FALSE(kZeroDealloc.has_value());
  EXPECT_EQ(kZeroDealloc.error().code,
            std::make_error_code(std::errc::invalid_argument));

  ASSERT_TRUE(thread->Deallocate(*kAllocated, kPageSize).has_value());
  EXPECT_FALSE(HasMapping(kChild, *kAllocated, kPageSize));

  ASSERT_TRUE(thread->Detach().has_value());
  EXPECT_FALSE(static_cast<bool>(*thread));
  // Explicit Detach() is idempotent.
  EXPECT_TRUE(thread->Detach().has_value());

  kill(kChild, SIGTERM);
  int status{};
  ASSERT_EQ(waitpid(kChild, &status, 0), kChild);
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
  usleep(40000);

  auto thread{TracedThread::Attach(kChild, kChild)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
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
