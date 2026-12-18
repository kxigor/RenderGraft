#include <gtest/gtest.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstdint>
#include <rgf/remote/process.hpp>
#include <span>
#include <string>
#include <system_error>
#include <thread>

#include "linux_test_support.hpp"

namespace {

using rgf::remote::FindPidByTid;
using rgf::remote::TracedThread;
using rgf::remote::TraceOperation;
using rgf::remote::test::ChildPipe;
using rgf::remote::test::gSpinFinished;
using rgf::remote::test::HasMapping;
using rgf::remote::test::kChildAlarmSeconds;
using rgf::remote::test::kPageSize;
using rgf::remote::test::RegsEqual;
using rgf::remote::test::SpawnSleepChild;
using rgf::remote::test::SpawnSpinChild;
using rgf::remote::test::SpinStopHandler;
using rgf::remote::test::WaitUntilInSyscall;

}  // namespace

TEST(LinuxMemoryUnit, AllocateAndDeallocateAcrossDifferentAslrLibcBase) {
  ChildPipe child{SpawnSleepChild()};
  ASSERT_TRUE(static_cast<bool>(child));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kRegsBefore{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsBefore.has_value());

  const auto kAllocated{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kAllocated.has_value()) << kAllocated.error().code.message();
  ASSERT_NE(*kAllocated, nullptr);

  const auto kRegsAfterAlloc{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsAfterAlloc.has_value());
  EXPECT_TRUE(RegsEqual(*kRegsBefore, *kRegsAfterAlloc));

  std::string perms;
  ASSERT_TRUE(HasMapping(child.Pid(), *kAllocated, kPageSize, &perms));
  EXPECT_EQ(perms, "rw-p");

  std::array<char, 20> payload{"rgf-remote-mmap-ok!"};
  std::array<char, payload.size()> readBack{};
  iovec localWrite{payload.data(), payload.size()};
  iovec remoteWrite{*kAllocated, payload.size()};
  ASSERT_EQ(process_vm_writev(child.Pid(), &localWrite, 1, &remoteWrite, 1, 0),
            static_cast<ssize_t>(payload.size()));

  iovec localRead{readBack.data(), readBack.size()};
  iovec remoteRead{*kAllocated, readBack.size()};
  ASSERT_EQ(process_vm_readv(child.Pid(), &localRead, 1, &remoteRead, 1, 0),
            static_cast<ssize_t>(readBack.size()));
  EXPECT_EQ(readBack, payload);

  ASSERT_TRUE(thread->Deallocate(*kAllocated, kPageSize).has_value());
  EXPECT_FALSE(HasMapping(child.Pid(), *kAllocated, kPageSize));

  const auto kRegsAfterDealloc{thread->ReadRegisters()};
  ASSERT_TRUE(kRegsAfterDealloc.has_value());
  EXPECT_TRUE(RegsEqual(*kRegsBefore, *kRegsAfterDealloc));

  ASSERT_TRUE(thread->Detach().has_value());
  child.TerminateAndWait();
}

TEST(LinuxMemoryUnit, AllocateAndDeallocateRejectInvalidArguments) {
  ChildPipe child{SpawnSpinChild()};
  ASSERT_TRUE(static_cast<bool>(child));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kZeroAlloc{thread->Allocate(0)};
  ASSERT_FALSE(kZeroAlloc.has_value());
  EXPECT_EQ(kZeroAlloc.error().operation, TraceOperation::Syscall);
  EXPECT_EQ(kZeroAlloc.error().code,
            std::make_error_code(std::errc::invalid_argument));

  const auto kAllocated{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kAllocated.has_value()) << kAllocated.error().code.message();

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
  ASSERT_TRUE(thread->Detach().has_value());
  child.StopAndExpectCleanExit();
}

TEST(LinuxMemoryUnit, AllocateAndDeallocateOnSecondaryWorkerThread) {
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

    struct sigaction action{};
    action.sa_handler = SpinStopHandler;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGUSR2, &action, nullptr) != 0) {
      _exit(20);
    }

    std::thread worker{[&] {
      const pid_t kTid{gettid()};
      if (write(fds[1], &kTid, sizeof(kTid)) != sizeof(kTid)) {
        _exit(21);
      }
      while (gSpinFinished == 0) {
      }
    }};

    while (gSpinFinished == 0) {
      usleep(1000);
    }
    worker.join();
    _exit(0);
  }
  close(fds[1]);
  ChildPipe child{kPid, fds[0]};

  pid_t workerTid{};
  ASSERT_EQ(read(child.ReadFd(), &workerTid, sizeof(workerTid)),
            static_cast<ssize_t>(sizeof(workerTid)));

  ASSERT_NE(workerTid, child.Pid());
  EXPECT_EQ(FindPidByTid(workerTid), child.Pid());

  auto thread{TracedThread::Attach(child.Pid(), workerTid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();
  EXPECT_EQ(thread->Pid(), child.Pid());
  EXPECT_EQ(thread->Tid(), workerTid);

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(HasMapping(child.Pid(), *kPtr, kPageSize));

  std::array<char, 16> payload{"worker-tid-test"};
  std::array<char, payload.size()> readBack{};
  iovec localWrite{payload.data(), payload.size()};
  iovec remoteWrite{*kPtr, payload.size()};
  ASSERT_EQ(process_vm_writev(child.Pid(), &localWrite, 1, &remoteWrite, 1, 0),
            static_cast<ssize_t>(payload.size()));
  iovec localRead{readBack.data(), readBack.size()};
  iovec remoteRead{*kPtr, readBack.size()};
  ASSERT_EQ(process_vm_readv(child.Pid(), &localRead, 1, &remoteRead, 1, 0),
            static_cast<ssize_t>(readBack.size()));
  EXPECT_EQ(readBack, payload);

  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  EXPECT_FALSE(HasMapping(child.Pid(), *kPtr, kPageSize));
  ASSERT_TRUE(thread->Detach().has_value());

  child.StopAndExpectCleanExit();
}

TEST(LinuxMemoryUnit, AllocateAndDeallocatePreserveNanosleepRestart) {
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
  ChildPipe child{kPid, fds[0]};

  char ready{};
  ASSERT_EQ(read(child.ReadFd(), &ready, sizeof(ready)),
            static_cast<ssize_t>(sizeof(ready)));
  ASSERT_TRUE(
      WaitUntilInSyscall(child.Pid(), SYS_clock_nanosleep, SYS_nanosleep));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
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
  ASSERT_EQ(read(child.ReadFd(), result.data(), sizeof(result)),
            static_cast<ssize_t>(sizeof(result)));
  EXPECT_EQ(result[0], 0);

  child.WaitForCleanExit();
}

TEST(LinuxMemoryUnit, AllocateAndDeallocatePreserveCustomSignalMask) {
  ChildPipe child{SpawnSpinChild(/*blockWinch=*/true)};
  ASSERT_TRUE(static_cast<bool>(child));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();
  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  ASSERT_TRUE(thread->Detach().has_value());

  child.StopAndExpectCleanExit();
}

TEST(LinuxMemoryUnit, ReadAndWriteMemoryRoundTripAndEmptySpans) {
  ChildPipe child{SpawnSpinChild()};
  ASSERT_TRUE(static_cast<bool>(child));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  const auto kPtr{thread->Allocate(kPageSize)};
  ASSERT_TRUE(kPtr.has_value()) << kPtr.error().code.message();

  EXPECT_TRUE(thread->WriteMemory(*kPtr, {}).has_value());
  EXPECT_TRUE(thread->ReadMemory(*kPtr, {}).has_value());

  std::array<char, 24> payload{"rgf-read-write-mem-ok!"};
  std::array<char, payload.size()> readBack{};
  ASSERT_TRUE(thread->WriteMemory(*kPtr, std::as_bytes(std::span{payload}))
                  .has_value());
  ASSERT_TRUE(
      thread->ReadMemory(*kPtr, std::as_writable_bytes(std::span{readBack}))
          .has_value());
  EXPECT_EQ(readBack, payload);

  ASSERT_TRUE(thread->Deallocate(*kPtr, kPageSize).has_value());
  ASSERT_TRUE(thread->Detach().has_value());
  child.StopAndExpectCleanExit();
}

TEST(LinuxMemoryUnit, ReadAndWriteMemoryRejectInvalidAddress) {
  ChildPipe child{SpawnSpinChild()};
  ASSERT_TRUE(static_cast<bool>(child));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  std::array<char, 16> payload{"invalid-address"};
  std::array<char, payload.size()> readBack{};

  const auto kBadWrite{
      thread->WriteMemory(nullptr, std::as_bytes(std::span{payload}))};
  ASSERT_FALSE(kBadWrite.has_value());
  EXPECT_EQ(kBadWrite.error().operation, TraceOperation::WriteMemory);
  EXPECT_EQ(kBadWrite.error().code,
            std::make_error_code(std::errc::bad_address));

  const auto kBadRead{
      thread->ReadMemory(nullptr, std::as_writable_bytes(std::span{readBack}))};
  ASSERT_FALSE(kBadRead.has_value());
  EXPECT_EQ(kBadRead.error().operation, TraceOperation::ReadMemory);
  EXPECT_EQ(kBadRead.error().code,
            std::make_error_code(std::errc::bad_address));

  ASSERT_TRUE(thread->Detach().has_value());
  child.StopAndExpectCleanExit();
}

TEST(LinuxMemoryUnit, ReadAndWriteMemoryRejectDetachedThread) {
  ChildPipe child{SpawnSpinChild()};
  ASSERT_TRUE(static_cast<bool>(child));

  auto thread{TracedThread::Attach(child.Pid(), child.Pid())};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();
  ASSERT_TRUE(thread->Detach().has_value());

  std::array<char, 16> payload{"detached-thread"};
  std::array<char, payload.size()> readBack{};
  auto* const kDummyAddr{reinterpret_cast<void*>(kPageSize)};

  const auto kDetachedWrite{
      thread->WriteMemory(kDummyAddr, std::as_bytes(std::span{payload}))};
  ASSERT_FALSE(kDetachedWrite.has_value());
  EXPECT_EQ(kDetachedWrite.error().operation, TraceOperation::WriteMemory);
  EXPECT_EQ(kDetachedWrite.error().code,
            std::make_error_code(std::errc::no_such_process));

  const auto kDetachedRead{thread->ReadMemory(
      kDummyAddr, std::as_writable_bytes(std::span{readBack}))};
  ASSERT_FALSE(kDetachedRead.has_value());
  EXPECT_EQ(kDetachedRead.error().operation, TraceOperation::ReadMemory);
  EXPECT_EQ(kDetachedRead.error().code,
            std::make_error_code(std::errc::no_such_process));

  child.StopAndExpectCleanExit();
}
