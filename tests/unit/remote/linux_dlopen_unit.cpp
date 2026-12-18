#include <gtest/gtest.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <rgf/remote/error.hpp>
#include <rgf/remote/process.hpp>
#include <rgf/remote/remote.hpp>
#include <string>
#include <string_view>
#include <system_error>

#include "linux_test_support.hpp"

namespace {

using rgf::remote::TracedThread;
using rgf::remote::TraceOperation;
using rgf::remote::test::ChildPipe;
using rgf::remote::test::gSpinFinished;
using rgf::remote::test::kChildAlarmSeconds;
using rgf::remote::test::RegsEqual;
using rgf::remote::test::RunSpinChild;
using rgf::remote::test::SpawnSleepChild;
using rgf::remote::test::SpawnSpinChild;
using rgf::remote::test::SpinStopHandler;
using rgf::remote::test::WaitUntilInSyscall;

constexpr std::string_view kProbePath{RGF_REMOTE_PROBE_PATH};

volatile sig_atomic_t gSegvCount{0};

void CustomSegvHandler(int /*sig*/) { gSegvCount = gSegvCount + 1; }

bool MapsContain(pid_t pid, std::string_view needle) {
  std::ifstream maps{"/proc/" + std::to_string(pid) + "/maps"};
  std::string line;
  while (std::getline(maps, line)) {
    if (line.find(needle) != std::string::npos) {
      return true;
    }
  }
  return false;
}

}  // namespace

TEST(LinuxDlopenUnit, DlopenLoadsSharedLibraryAndRunsConstructor) {
  std::array<int, 2> readyPipe{};
  std::array<int, 2> probePipe{};
  ASSERT_EQ(pipe(readyPipe.data()), 0);
  if (pipe(probePipe.data()) != 0) {
    close(readyPipe[0]);
    close(readyPipe[1]);
    FAIL() << "pipe(probePipe) failed";
  }

  const pid_t kPid{fork()};
  if (kPid < 0) {
    close(readyPipe[0]);
    close(readyPipe[1]);
    close(probePipe[0]);
    close(probePipe[1]);
  }
  ASSERT_GE(kPid, 0);
  if (kPid == 0) {
    close(readyPipe[0]);
    close(probePipe[0]);
    const std::string kFdStr{std::to_string(probePipe[1])};
    if (setenv("RGF_PROBE_FD", kFdStr.c_str(), 1) != 0) {
      _exit(30);
    }
    RunSpinChild(readyPipe[1], /*blockWinch=*/false);
  }
  close(readyPipe[1]);
  close(probePipe[1]);
  ChildPipe child{kPid, probePipe[0]};

  char ready{};
  const ssize_t kReadyBytes{read(readyPipe[0], &ready, sizeof(ready))};
  close(readyPipe[0]);
  ASSERT_EQ(kReadyBytes, static_cast<ssize_t>(sizeof(ready)));

  ASSERT_FALSE(MapsContain(child.Pid(), "remote_linux_probe"));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kRegsBefore{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsBefore.has_value());

  const auto kHandle{thread->Dlopen(kProbePath)};
  ASSERT_TRUE(kHandle.has_value()) << kHandle.error().code.message();
  EXPECT_NE(*kHandle, nullptr);

  const auto kRegsAfter{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsAfter.has_value());
  EXPECT_TRUE(RegsEqual(*kRegsBefore, *kRegsAfter));
  EXPECT_TRUE(MapsContain(child.Pid(), "remote_linux_probe"));

  std::array<char, 2> marker{};
  ASSERT_EQ(read(child.ReadFd(), marker.data(), marker.size()),
            static_cast<ssize_t>(marker.size()));
  EXPECT_EQ(marker[0], 'o');
  EXPECT_EQ(marker[1], 'k');

  ASSERT_TRUE(thread->Detach().has_value());
  child.StopAndExpectCleanExit();
}

TEST(LinuxDlopenUnit, DlopenAcrossDifferentAslrLibcBase) {
  ChildPipe child{SpawnSleepChild()};
  ASSERT_TRUE(static_cast<bool>(child));
  ASSERT_FALSE(MapsContain(child.Pid(), "remote_linux_probe"));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kRegsBefore{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsBefore.has_value());

  const auto kHandle{thread->Dlopen(kProbePath)};
  ASSERT_TRUE(kHandle.has_value()) << kHandle.error().code.message();
  EXPECT_NE(*kHandle, nullptr);
  EXPECT_TRUE(MapsContain(child.Pid(), "remote_linux_probe"));

  const auto kRegsAfter{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsAfter.has_value());
  EXPECT_TRUE(RegsEqual(*kRegsBefore, *kRegsAfter));

  ASSERT_TRUE(thread->Detach().has_value());
  child.TerminateAndWait();
}

TEST(LinuxDlopenUnit, DlopenRejectsInvalidArgumentsAndDetachedThread) {
  ChildPipe child{SpawnSpinChild()};
  ASSERT_TRUE(static_cast<bool>(child));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kEmpty{thread->Dlopen("")};
  ASSERT_FALSE(kEmpty.has_value());
  EXPECT_EQ(kEmpty.error().operation, TraceOperation::Dlopen);
  EXPECT_EQ(kEmpty.error().code,
            std::make_error_code(std::errc::invalid_argument));

  const std::string_view kEmbeddedNul{"/tmp/bad\0.so", 12};
  const auto kNulResult{thread->Dlopen(kEmbeddedNul)};
  ASSERT_FALSE(kNulResult.has_value());
  EXPECT_EQ(kNulResult.error().operation, TraceOperation::Dlopen);
  EXPECT_EQ(kNulResult.error().code,
            std::make_error_code(std::errc::invalid_argument));

  ASSERT_TRUE(thread->Detach().has_value());

  const auto kDetached{thread->Dlopen(kProbePath)};
  ASSERT_FALSE(kDetached.has_value());
  EXPECT_EQ(kDetached.error().operation, TraceOperation::Dlopen);
  EXPECT_EQ(kDetached.error().code,
            std::make_error_code(std::errc::no_such_process));

  child.StopAndExpectCleanExit();
}

TEST(LinuxDlopenUnit, DlopenReportsFailureForMissingLibrary) {
  ChildPipe child{SpawnSpinChild()};
  ASSERT_TRUE(static_cast<bool>(child));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kRegsBefore{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsBefore.has_value());

  const auto kMissing{thread->Dlopen("/rgf-no-such-library-9f3c1d.so")};
  ASSERT_FALSE(kMissing.has_value());
  EXPECT_EQ(kMissing.error().operation, TraceOperation::Dlopen);
  EXPECT_EQ(kMissing.error().code, rgf::remote::make_error_code(
                                       rgf::remote::Error::LoadLibraryFailed));

  const auto kRegsAfter{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsAfter.has_value());
  EXPECT_TRUE(RegsEqual(*kRegsBefore, *kRegsAfter));

  ASSERT_TRUE(thread->Detach().has_value());
  child.StopAndExpectCleanExit();
}

TEST(LinuxDlopenUnit, DlopenPreservesSimdRegistersAndCustomSigsegvHandler) {
  std::array<int, 2> readyPipe{};
  ASSERT_EQ(pipe(readyPipe.data()), 0);

  const pid_t kPid{fork()};
  if (kPid < 0) {
    close(readyPipe[0]);
    close(readyPipe[1]);
  }
  ASSERT_GE(kPid, 0);
  if (kPid == 0) {
    close(readyPipe[0]);
    if (prctl(PR_SET_PDEATHSIG, SIGKILL) != 0) {
      _exit(40);
    }
    alarm(kChildAlarmSeconds);

    struct sigaction stopAction{};
    stopAction.sa_handler = SpinStopHandler;
    sigemptyset(&stopAction.sa_mask);
    if (sigaction(SIGUSR2, &stopAction, nullptr) != 0) {
      _exit(41);
    }

    struct sigaction segvAction{};
    segvAction.sa_handler = CustomSegvHandler;
    sigemptyset(&segvAction.sa_mask);
    if (sigaction(SIGSEGV, &segvAction, nullptr) != 0) {
      _exit(42);
    }

    const std::array<std::uint64_t, 2> kExpected{0x1122334455667788ULL,
                                                 0x99AABBCCDDEEFF00ULL};
    std::array<std::uint64_t, 2> observed{};

    const char kReady{1};
    if (write(readyPipe[1], &kReady, sizeof(kReady)) != sizeof(kReady)) {
      _exit(43);
    }
    close(readyPipe[1]);

    // Hold a known bit pattern in xmm0 across the spin loop; the probe
    // library constructor explicitly clobbers xmm0/xmm1.
    asm volatile(
        "movdqu %[expected], %%xmm0\n\t"
        "1:\n\t"
        "cmpl $0, %[finished]\n\t"
        "je 1b\n\t"
        "movdqu %%xmm0, %[observed]\n\t"
        : [observed] "=m"(observed)
        : [expected] "m"(kExpected), [finished] "m"(gSpinFinished)
        : "xmm0", "cc");

    if (observed != kExpected) {
      _exit(44);
    }
    struct sigaction currentSegv{};
    if (sigaction(SIGSEGV, nullptr, &currentSegv) != 0 ||
        currentSegv.sa_handler != CustomSegvHandler || gSegvCount != 0) {
      _exit(45);
    }
    _exit(0);
  }
  close(readyPipe[1]);
  ChildPipe child{kPid, readyPipe[0]};

  char ready{};
  ASSERT_EQ(read(child.ReadFd(), &ready, sizeof(ready)),
            static_cast<ssize_t>(sizeof(ready)));

  // Give the child a moment to enter the inline-asm spin loop after write().
  usleep(10000);

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kHandle{thread->Dlopen(kProbePath)};
  ASSERT_TRUE(kHandle.has_value()) << kHandle.error().code.message();
  EXPECT_NE(*kHandle, nullptr);
  EXPECT_TRUE(MapsContain(child.Pid(), "remote_linux_probe"));

  ASSERT_TRUE(thread->Detach().has_value());
  child.StopAndExpectCleanExit();
}

TEST(LinuxDlopenUnit, DlopenPreservesNanosleepRestartAndCustomSignalMask) {
  std::array<int, 2> fds{};
  ASSERT_EQ(pipe(fds.data()), 0);

  const pid_t kPid{fork()};
  if (kPid < 0) {
    close(fds[0]);
    close(fds[1]);
  }
  ASSERT_GE(kPid, 0);
  if (kPid == 0) {
    close(fds[0]);
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    alarm(kChildAlarmSeconds);

    sigset_t mask{};
    sigemptyset(&mask);
    sigaddset(&mask, SIGWINCH);
    if (sigprocmask(SIG_SETMASK, &mask, nullptr) != 0) {
      _exit(50);
    }

    const char kReady{1};
    if (write(fds[1], &kReady, sizeof(kReady)) != sizeof(kReady)) {
      _exit(51);
    }
    constexpr timespec kDuration{.tv_sec = 0, .tv_nsec = 150'000'000};
    const int kRc{nanosleep(&kDuration, nullptr)};
    const std::array<int, 2> kResult{kRc, errno};
    if (write(fds[1], kResult.data(), sizeof(kResult)) != sizeof(kResult)) {
      _exit(52);
    }

    sigset_t current{};
    if (sigprocmask(SIG_SETMASK, nullptr, &current) != 0 ||
        sigismember(&current, SIGWINCH) != 1 ||
        sigismember(&current, SIGUSR1) != 0) {
      _exit(53);
    }
    _exit(0);
  }
  close(fds[1]);
  ChildPipe child{kPid, fds[0]};

  char ready{};
  ASSERT_EQ(read(child.ReadFd(), &ready, sizeof(ready)),
            static_cast<ssize_t>(sizeof(ready)));
  ASSERT_TRUE(
      WaitUntilInSyscall(child.Pid(), SYS_clock_nanosleep, SYS_nanosleep));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kHandle{thread->Dlopen(kProbePath)};
  ASSERT_TRUE(kHandle.has_value()) << kHandle.error().code.message();
  EXPECT_NE(*kHandle, nullptr);
  EXPECT_TRUE(MapsContain(child.Pid(), "remote_linux_probe"));

  ASSERT_TRUE(thread->Detach().has_value());

  std::array<int, 2> result{};
  ASSERT_EQ(read(child.ReadFd(), result.data(), sizeof(result)),
            static_cast<ssize_t>(sizeof(result)));
  EXPECT_EQ(result[0], 0);

  child.WaitForCleanExit();
}

TEST(LinuxDlopenUnit, HighLevelInjectLibraryAndProcessLookup) {
  const auto kEmpty{rgf::remote::FindProcessByImageName("")};
  ASSERT_FALSE(kEmpty.has_value());
  EXPECT_EQ(kEmpty.error(), std::make_error_code(std::errc::invalid_argument));

  const auto kMissing{
      rgf::remote::FindProcessByImageName("rgf-no-such-proc-9f3c1d")};
  ASSERT_FALSE(kMissing.has_value());
  EXPECT_EQ(kMissing.error(), std::make_error_code(std::errc::no_such_process));

  ChildPipe child{SpawnSleepChild()};
  ASSERT_TRUE(static_cast<bool>(child));
  ASSERT_FALSE(MapsContain(child.Pid(), "remote_linux_probe"));

  const auto kFound{rgf::remote::FindProcessByImageName("sleep")};
  ASSERT_TRUE(kFound.has_value()) << kFound.error().message();
  EXPECT_GT(*kFound, 0);

  const auto kHandle{rgf::remote::InjectLibrary(child.Pid(), kProbePath)};
  ASSERT_TRUE(kHandle.has_value()) << kHandle.error().code.message();
  EXPECT_NE(*kHandle, nullptr);
  EXPECT_TRUE(MapsContain(child.Pid(), "remote_linux_probe"));

  child.TerminateAndWait();
}
