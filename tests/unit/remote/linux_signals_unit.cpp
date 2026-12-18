#include <gtest/gtest.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <initializer_list>
#include <ios>
#include <optional>
#include <rgf/remote/process.hpp>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

using rgf::remote::TracedThread;
using rgf::remote::TraceError;
using rgf::remote::TraceOperation;

constexpr std::size_t kPageSize{4096};
constexpr unsigned kChildAlarmSeconds{5};
constexpr std::string_view kProbePath{RGF_REMOTE_PROBE_PATH};

std::optional<__ptrace_request> gFailNext;
int gPtraceCalls{0};
int gSignalOnAttach{0};
int gSignalOnAttachVal{0};
int gInjectSignalBeforeStep{0};
int gResumeSignal{0};

struct SignalEvent {
  int sig{};
  int sival{};
};

volatile sig_atomic_t gFinished{0};
volatile sig_atomic_t gOutputFd{-1};

void ResetWrapperState() {
  gFailNext.reset();
  gPtraceCalls = 0;
  gSignalOnAttach = 0;
  gSignalOnAttachVal = 0;
  gInjectSignalBeforeStep = 0;
  gResumeSignal = 0;
}

void ReceiveSignal(int signal, siginfo_t* info, void* /*ctx*/) {
  if (signal == SIGUSR2) {
    gFinished = 1;
    return;
  }
  const SignalEvent kEvent{
      .sig = signal,
      .sival = info != nullptr ? info->si_value.sival_int : 0,
  };
  if (write(gOutputFd, &kEvent, sizeof(kEvent)) !=
      static_cast<ssize_t>(sizeof(kEvent))) {
    _exit(1);
  }
}

[[noreturn]] void RunChild(int pipeFd, bool blockWinch) {
  if (prctl(PR_SET_PDEATHSIG, SIGKILL) != 0) {
    _exit(10);
  }
  alarm(kChildAlarmSeconds);
  gOutputFd = pipeFd;

  struct sigaction action{};
  action.sa_sigaction = ReceiveSignal;
  action.sa_flags = SA_SIGINFO;
  sigemptyset(&action.sa_mask);
  for (const int kSignal : {SIGUSR1, SIGTRAP, SIGUSR2, SIGALRM, SIGWINCH}) {
    if (sigaction(kSignal, &action, nullptr) != 0) {
      _exit(11);
    }
  }

  sigset_t mask{};
  sigemptyset(&mask);
  if (blockWinch) {
    sigaddset(&mask, SIGWINCH);
  }
  if (sigprocmask(SIG_SETMASK, &mask, nullptr) != 0) {
    _exit(12);
  }

  const SignalEvent kReady{.sig = 0, .sival = 0};
  if (write(pipeFd, &kReady, sizeof(kReady)) !=
      static_cast<ssize_t>(sizeof(kReady))) {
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

bool HasMapping(pid_t pid, void* addr, std::size_t size) {
  std::ifstream maps{"/proc/" + std::to_string(pid) + "/maps"};
  std::string line;
  const auto kTarget{reinterpret_cast<std::uintptr_t>(addr)};
  while (std::getline(maps, line)) {
    std::istringstream fields{line};
    std::uintptr_t start{};
    std::uintptr_t end{};
    char dash{};
    if ((fields >> std::hex >> start >> dash >> end) && dash == '-') {
      if (start <= kTarget && kTarget + size <= end) {
        return true;
      }
    }
  }
  return false;
}

std::optional<SignalEvent> ReadEvent(int fd) {
  SignalEvent event{};
  const ssize_t kBytes{read(fd, &event, sizeof(event))};
  if (kBytes != static_cast<ssize_t>(sizeof(event))) {
    return std::nullopt;
  }
  return event;
}

std::vector<SignalEvent> ReadEvents(int fd, std::size_t count) {
  std::vector<SignalEvent> events;
  events.reserve(count);
  for (std::size_t i{0}; i < count; ++i) {
    const auto kEvent{ReadEvent(fd)};
    if (!kEvent) {
      break;
    }
    events.push_back(*kEvent);
  }
  return events;
}

void FinishChildAndExpectEof(pid_t child, int readFd) {
  ASSERT_EQ(kill(child, SIGUSR2), 0);
  int status{};
  ASSERT_EQ(waitpid(child, &status, 0), child);
  ASSERT_TRUE(WIFEXITED(status));
  EXPECT_EQ(WEXITSTATUS(status), 0);
  EXPECT_FALSE(ReadEvent(readFd).has_value());
}

void ExpectError(const std::expected<void, TraceError>& result, std::errc code,
                 TraceOperation operation = TraceOperation::Step) {
  ASSERT_FALSE(result.has_value());
  EXPECT_EQ(result.error().code, std::make_error_code(code));
  EXPECT_EQ(result.error().operation, operation);
}

void InterruptStep(TracedThread& thread, pid_t child, int signal) {
  ASSERT_EQ(kill(child, signal), 0);
  ExpectError(thread.Step(), std::errc::interrupted);
  EXPECT_EQ(gResumeSignal, 0);
}

void FailClassification(TracedThread& thread) {
  gFailNext = PTRACE_GETSIGINFO;
  ExpectError(thread.Step(), std::errc::io_error,
              TraceOperation::GetSignalInfo);
}

void CheckDetachAfterFailure(TracedThread& thread) {
  FailClassification(thread);
  const int kCalls{gPtraceCalls};
  ASSERT_TRUE(thread.Detach().has_value());
  EXPECT_EQ(gPtraceCalls, kCalls + 1);
  EXPECT_EQ(gResumeSignal, 0);
}

struct ChildHarness {
  pid_t pid{};
  int readFd{-1};

  ~ChildHarness() {
    if (readFd >= 0) {
      close(readFd);
    }
  }
};

ChildHarness SpawnChild(bool blockWinch = false) {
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
    RunChild(fds[1], blockWinch);
  }
  close(fds[1]);

  const auto kReady{ReadEvent(fds[0])};
  if (!kReady || kReady->sig != 0) {
    close(fds[0]);
    kill(kChild, SIGKILL);
    waitpid(kChild, nullptr, 0);
    return {};
  }
  return ChildHarness{.pid = kChild, .readFd = fds[0]};
}

void RunStepScenario(std::initializer_list<int> expectedSignals, auto test) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  test(*thread, kChild.pid);

  EXPECT_FALSE(gFailNext.has_value());
  EXPECT_EQ(gSignalOnAttach, 0);
  EXPECT_EQ(gInjectSignalBeforeStep, 0);

  const std::vector<SignalEvent> kEvents{
      ReadEvents(kChild.readFd, expectedSignals.size())};
  ASSERT_EQ(kEvents.size(), expectedSignals.size());
  std::size_t index{0};
  for (const int kExpected : expectedSignals) {
    EXPECT_EQ(kEvents[index].sig, kExpected);
    ++index;
  }

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

class LinuxSignalsUnit : public ::testing::Test {
 protected:
  void SetUp() override { ResetWrapperState(); }
  void TearDown() override { ResetWrapperState(); }
};

}  // namespace

extern "C" long __real_ptrace(__ptrace_request request, ...);

extern "C" long __wrap_ptrace(int rawRequest, ...) {
  const auto kRequest{static_cast<__ptrace_request>(rawRequest)};
  ++gPtraceCalls;
  if (kRequest == gFailNext) {
    gFailNext.reset();
    errno = EIO;
    return -1;
  }

  va_list args;
  va_start(args, rawRequest);
  const auto kTid{va_arg(args, pid_t)};
  auto* address{va_arg(args, void*)};
  auto* data{va_arg(args, void*)};
  va_end(args);

  if (kRequest == PTRACE_INTERRUPT && gSignalOnAttach != 0) {
    if (gSignalOnAttachVal != 0) {
      sigval value{};
      value.sival_int = gSignalOnAttachVal;
      if (sigqueue(kTid, gSignalOnAttach, value) != 0) {
        _exit(90);
      }
    } else if (kill(kTid, gSignalOnAttach) != 0) {
      _exit(91);
    }
    siginfo_t info{};
    // Leave the delivery stop for Attach() to collect with waitpid().
    if (waitid(P_PID, static_cast<id_t>(kTid), &info, WSTOPPED | WNOWAIT) !=
            0 ||
        info.si_code != CLD_TRAPPED || info.si_status != gSignalOnAttach) {
      _exit(92);
    }
    gSignalOnAttach = 0;
    gSignalOnAttachVal = 0;
  }

  if (kRequest == PTRACE_SINGLESTEP && gInjectSignalBeforeStep != 0) {
    const int kSignal{gInjectSignalBeforeStep};
    gInjectSignalBeforeStep = 0;
    if (kill(kTid, kSignal) != 0) {
      _exit(93);
    }
  }

  if (kRequest == PTRACE_SINGLESTEP || kRequest == PTRACE_DETACH) {
    gResumeSignal = static_cast<int>(reinterpret_cast<std::intptr_t>(data));
  }
  return __real_ptrace(kRequest, kTid, address, data);
}

TEST_F(LinuxSignalsUnit, OrdinaryStepsDeliverNoSignal) {
  RunStepScenario({}, [](TracedThread& thread, pid_t /*child*/) {
    ASSERT_TRUE(thread.Step().has_value());
    ASSERT_TRUE(thread.Step().has_value());
    ASSERT_TRUE(thread.Detach().has_value());
    EXPECT_EQ(gResumeSignal, 0);
  });
}

TEST_F(LinuxSignalsUnit, SignalDuringAttachIsDeliveredOnDetach) {
  for (const int kSignal : {SIGUSR1, SIGTRAP}) {
    ResetWrapperState();
    gSignalOnAttach = kSignal;
    RunStepScenario({kSignal}, [kSignal](TracedThread& thread, pid_t) {
      ASSERT_TRUE(thread.Detach().has_value());
      EXPECT_EQ(gResumeSignal, kSignal);
    });
  }
}

TEST_F(LinuxSignalsUnit, DetachAtSignalDeliveryDeliversSignal) {
  for (const int kSignal : {SIGUSR1, SIGTRAP}) {
    ResetWrapperState();
    RunStepScenario({kSignal}, [kSignal](TracedThread& thread, pid_t child) {
      InterruptStep(thread, child, kSignal);
      ASSERT_TRUE(thread.Detach().has_value());
      EXPECT_EQ(gResumeSignal, kSignal);
    });
  }
}

TEST_F(LinuxSignalsUnit, StepIntoSignalHandler) {
  for (const int kSignal : {SIGUSR1, SIGTRAP}) {
    ResetWrapperState();
    RunStepScenario({kSignal}, [kSignal](TracedThread& thread, pid_t child) {
      InterruptStep(thread, child, kSignal);
      ExpectError(thread.Step(), std::errc::interrupted);
      EXPECT_EQ(gResumeSignal, kSignal);
      ASSERT_TRUE(thread.Step().has_value());
      EXPECT_EQ(gResumeSignal, 0);
      ASSERT_TRUE(thread.Detach().has_value());
    });
  }
}

TEST_F(LinuxSignalsUnit, DetachAtHandlerEntryDeliversNoExtraSignal) {
  RunStepScenario({SIGUSR1}, [](TracedThread& thread, pid_t child) {
    InterruptStep(thread, child, SIGUSR1);
    ExpectError(thread.Step(), std::errc::interrupted);
    ASSERT_TRUE(thread.Detach().has_value());
    EXPECT_EQ(gResumeSignal, 0);
  });
}

TEST_F(LinuxSignalsUnit, SignalAtHandlerEntryIsPreserved) {
  RunStepScenario({SIGTRAP, SIGUSR1}, [](TracedThread& thread, pid_t child) {
    InterruptStep(thread, child, SIGUSR1);
    ExpectError(thread.Step(), std::errc::interrupted);
    InterruptStep(thread, child, SIGTRAP);
    ASSERT_TRUE(thread.Detach().has_value());
    EXPECT_EQ(gResumeSignal, SIGTRAP);
  });
}

TEST_F(LinuxSignalsUnit, FailedStepPreservesPendingSignal) {
  RunStepScenario({SIGUSR1}, [](TracedThread& thread, pid_t child) {
    InterruptStep(thread, child, SIGUSR1);
    gFailNext = PTRACE_SINGLESTEP;
    ExpectError(thread.Step(), std::errc::io_error);
    ASSERT_TRUE(thread.Detach().has_value());
    EXPECT_EQ(gResumeSignal, SIGUSR1);
  });
}

TEST_F(LinuxSignalsUnit, ClassificationFailureAfterOrdinaryStep) {
  RunStepScenario(
      {}, [](TracedThread& thread, pid_t) { CheckDetachAfterFailure(thread); });
}

TEST_F(LinuxSignalsUnit, ClassificationFailureAtHandlerEntry) {
  RunStepScenario({SIGUSR1}, [](TracedThread& thread, pid_t child) {
    InterruptStep(thread, child, SIGUSR1);
    CheckDetachAfterFailure(thread);
  });
}

TEST_F(LinuxSignalsUnit, DetachSuppressesUnclassifiedExternalSigtrap) {
  RunStepScenario({}, [](TracedThread& thread, pid_t child) {
    ASSERT_EQ(kill(child, SIGTRAP), 0);
    CheckDetachAfterFailure(thread);
  });
}

TEST_F(LinuxSignalsUnit, StepAfterClassificationFailure) {
  RunStepScenario({}, [](TracedThread& thread, pid_t child) {
    ASSERT_EQ(kill(child, SIGTRAP), 0);
    FailClassification(thread);
    ASSERT_TRUE(thread.Step().has_value());
    EXPECT_EQ(gResumeSignal, 0);
    ASSERT_TRUE(thread.Detach().has_value());
  });
}

TEST_F(LinuxSignalsUnit, AttachFailureAtInterruptReportsInterruptError) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  gFailNext = PTRACE_INTERRUPT;
  const auto kThread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_FALSE(kThread.has_value());
  EXPECT_EQ(kThread.error().operation, TraceOperation::Interrupt);
  EXPECT_EQ(kThread.error().code, std::make_error_code(std::errc::io_error));

  kill(kChild.pid, SIGKILL);
  int status{};
  ASSERT_EQ(waitpid(kChild.pid, &status, 0), kChild.pid);
}

TEST_F(LinuxSignalsUnit,
       AllocateAndDeallocatePreservePendingSiginfoAndSignalMask) {
  const ChildHarness kChild{SpawnChild(/*blockWinch=*/true)};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 777;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(HasMapping(kChild.pid, *kPtr, kPageSize));
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  EXPECT_FALSE(HasMapping(kChild.pid, *kPtr, kPageSize));
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kFirst{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kFirst.has_value());
  EXPECT_EQ(kFirst->sig, SIGUSR1);
  EXPECT_EQ(kFirst->sival, 777);

  // Send a second SIGUSR1 to verify SIGUSR1 did not remain blocked in the mask.
  sigval secondValue{};
  secondValue.sival_int = 888;
  ASSERT_EQ(sigqueue(kChild.pid, SIGUSR1, secondValue), 0);

  const auto kSecond{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kSecond.has_value());
  EXPECT_EQ(kSecond->sig, SIGUSR1);
  EXPECT_EQ(kSecond->sival, 888);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, AllocateBlocksConcurrentAsyncSignalWithoutLoss) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 111;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gInjectSignalBeforeStep = SIGALRM;
  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(HasMapping(kChild.pid, *kPtr, kPageSize));
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  ASSERT_TRUE(thread->Detach().has_value());

  const std::vector<SignalEvent> kEvents{ReadEvents(kChild.readFd, 2)};
  ASSERT_EQ(kEvents.size(), 2U);
  EXPECT_TRUE(std::ranges::any_of(kEvents, [](const SignalEvent& event) {
    return event.sig == SIGUSR1 && event.sival == 111;
  }));
  EXPECT_TRUE(std::ranges::any_of(
      kEvents, [](const SignalEvent& event) { return event.sig == SIGALRM; }));

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, AllocateHandlesExternalSigtrapAlongsidePendingSignal) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 222;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gInjectSignalBeforeStep = SIGTRAP;
  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(HasMapping(kChild.pid, *kPtr, kPageSize));
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  ASSERT_TRUE(thread->Detach().has_value());

  const std::vector<SignalEvent> kEvents{ReadEvents(kChild.readFd, 2)};
  ASSERT_EQ(kEvents.size(), 2U);
  EXPECT_TRUE(std::ranges::any_of(kEvents, [](const SignalEvent& event) {
    return event.sig == SIGUSR1 && event.sival == 222;
  }));
  EXPECT_TRUE(std::ranges::any_of(
      kEvents, [](const SignalEvent& event) { return event.sig == SIGTRAP; }));

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, AllocatePreservesExternalSigtrapWithoutPriorSignal) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gInjectSignalBeforeStep = SIGTRAP;
  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kEvent{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kEvent.has_value());
  EXPECT_EQ(kEvent->sig, SIGTRAP);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, AllocatePreservesPendingSigtrapFromAttach) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGTRAP;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kEvent{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kEvent.has_value());
  EXPECT_EQ(kEvent->sig, SIGTRAP);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, AllocateWithPendingSignalThenStepIntoHandler) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 333;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());

  ExpectError(thread->Step(), std::errc::interrupted);
  ASSERT_TRUE(thread->Step().has_value());
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kEvent{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kEvent.has_value());
  EXPECT_EQ(kEvent->sig, SIGUSR1);
  EXPECT_EQ(kEvent->sival, 333);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, AllocateHandlesConcurrentSigstopAlongsidePendingSig) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 555;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gInjectSignalBeforeStep = SIGSTOP;
  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  ASSERT_TRUE(thread->Detach().has_value());

  int status{};
  ASSERT_EQ(waitpid(kChild.pid, &status, WUNTRACED), kChild.pid);
  ASSERT_TRUE(WIFSTOPPED(status));
  EXPECT_EQ(WSTOPSIG(status), SIGSTOP);
  ASSERT_EQ(kill(kChild.pid, SIGCONT), 0);

  const auto kEvent{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kEvent.has_value());
  EXPECT_EQ(kEvent->sig, SIGUSR1);
  EXPECT_EQ(kEvent->sival, 555);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, FailedSinglestepDuringAllocatePreservesSignalAndMask) {
  const ChildHarness kChild{SpawnChild(/*blockWinch=*/true)};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 444;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gFailNext = PTRACE_SINGLESTEP;
  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_FALSE(kPtr.has_value());
  EXPECT_EQ(kPtr.error().operation, TraceOperation::Step);
  EXPECT_EQ(kPtr.error().code, std::make_error_code(std::errc::io_error));
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kEvent{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kEvent.has_value());
  EXPECT_EQ(kEvent->sig, SIGUSR1);
  EXPECT_EQ(kEvent->sival, 444);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, FailedWriteRegsDuringAllocateRestoresMaskAndSignal) {
  const ChildHarness kChild{SpawnChild(/*blockWinch=*/true)};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 666;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gFailNext = PTRACE_SETREGS;
  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_FALSE(kPtr.has_value());
  EXPECT_EQ(kPtr.error().operation, TraceOperation::WriteRegisters);
  EXPECT_EQ(kPtr.error().code, std::make_error_code(std::errc::io_error));
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kFirst{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kFirst.has_value());
  EXPECT_EQ(kFirst->sig, SIGUSR1);
  EXPECT_EQ(kFirst->sival, 666);

  sigval followUp{};
  followUp.sival_int = 667;
  ASSERT_EQ(sigqueue(kChild.pid, SIGUSR1, followUp), 0);
  const auto kSecond{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kSecond.has_value());
  EXPECT_EQ(kSecond->sig, SIGUSR1);
  EXPECT_EQ(kSecond->sival, 667);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, FailedGetSignalMaskDuringAllocatePreservesSignal) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 611;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gFailNext = PTRACE_GETSIGMASK;
  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_FALSE(kPtr.has_value());
  EXPECT_EQ(kPtr.error().operation, TraceOperation::GetSignalMask);
  EXPECT_EQ(kPtr.error().code, std::make_error_code(std::errc::io_error));
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kEvent{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kEvent.has_value());
  EXPECT_EQ(kEvent->sig, SIGUSR1);
  EXPECT_EQ(kEvent->sival, 611);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, SigkillDuringAllocateReturnsNoSuchProcess) {
  const ChildHarness kChild{SpawnChild()};
  ASSERT_GT(kChild.pid, 0);

  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gInjectSignalBeforeStep = SIGKILL;
  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_FALSE(kPtr.has_value());
  EXPECT_EQ(kPtr.error().operation, TraceOperation::Step);
  EXPECT_EQ(kPtr.error().code,
            std::make_error_code(std::errc::no_such_process));
  EXPECT_FALSE(static_cast<bool>(*thread));

  int status{};
  waitpid(kChild.pid, &status, 0);
}

TEST_F(LinuxSignalsUnit, DlopenPreservesPendingSignalAndCustomMask) {
  const ChildHarness kChild{SpawnChild(/*blockWinch=*/true)};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 777;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kHandle{thread->Dlopen(kProbePath)};
  ASSERT_TRUE(kHandle.has_value()) << kHandle.error().code.message();
  EXPECT_NE(*kHandle, nullptr);
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kEvent{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kEvent.has_value());
  EXPECT_EQ(kEvent->sig, SIGUSR1);
  EXPECT_EQ(kEvent->sival, 777);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, FailedContinueDuringDlopenPreservesSignalAndMask) {
  const ChildHarness kChild{SpawnChild(/*blockWinch=*/true)};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 778;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gFailNext = PTRACE_CONT;
  const auto kHandle{thread->Dlopen(kProbePath)};
  ASSERT_FALSE(kHandle.has_value());
  EXPECT_EQ(kHandle.error().operation, TraceOperation::Continue);
  EXPECT_EQ(kHandle.error().code, std::make_error_code(std::errc::io_error));
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kEvent{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kEvent.has_value());
  EXPECT_EQ(kEvent->sig, SIGUSR1);
  EXPECT_EQ(kEvent->sival, 778);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}

TEST_F(LinuxSignalsUnit, FailedFpReadDuringDlopenPreservesSignalAndMask) {
  const ChildHarness kChild{SpawnChild(/*blockWinch=*/true)};
  ASSERT_GT(kChild.pid, 0);

  gSignalOnAttach = SIGUSR1;
  gSignalOnAttachVal = 779;
  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  gFailNext = PTRACE_GETREGSET;
  const auto kHandle{thread->Dlopen(kProbePath)};
  ASSERT_FALSE(kHandle.has_value());
  EXPECT_EQ(kHandle.error().operation, TraceOperation::ReadFpRegisters);
  EXPECT_EQ(kHandle.error().code, std::make_error_code(std::errc::io_error));
  ASSERT_TRUE(thread->Detach().has_value());

  const auto kEvent{ReadEvent(kChild.readFd)};
  ASSERT_TRUE(kEvent.has_value());
  EXPECT_EQ(kEvent->sig, SIGUSR1);
  EXPECT_EQ(kEvent->sival, 779);

  FinishChildAndExpectEof(kChild.pid, kChild.readFd);
}
