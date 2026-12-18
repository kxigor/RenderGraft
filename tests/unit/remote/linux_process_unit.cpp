#include <dlfcn.h>
#include <gtest/gtest.h>
#include <unistd.h>

#include <atomic>
#include <cstdint>
#include <optional>
#include <rgf/remote/process.hpp>
#include <system_error>
#include <thread>
#include <utility>

#include "linux_test_support.hpp"

namespace {

using rgf::remote::FindDlopenInLibc;
using rgf::remote::FindLibcBaseAddr;
using rgf::remote::FindPidByTid;
using rgf::remote::FindSyscall;
using rgf::remote::FindSyscallInLibc;
using rgf::remote::TracedThread;
using rgf::remote::TraceOperation;
using rgf::remote::test::ChildPipe;
using rgf::remote::test::kPageSize;
using rgf::remote::test::SpawnSpinChild;
using rgf::remote::test::StopSpinChild;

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
    StopSpinChild(kChildA.pid);

    const auto kRegs{threadA->ReadRegisters()};
    ASSERT_TRUE(kRegs.has_value()) << kRegs.error().code.message();
    EXPECT_NE(kRegs->rip, 0U);
    EXPECT_NE(kRegs->rsp, 0U);
    ASSERT_TRUE(threadA->WriteRegisters(*kRegs).has_value());
    ASSERT_TRUE(threadA->Step().has_value());
    // Intentionally omit Detach(): ~TracedThread() must release kChildB.
  }

  StopSpinChild(kChildB.pid);
}

TEST(LinuxProcessUnit, TracedThreadDetachIsIdempotent) {
  const ChildPipe kChild{SpawnSpinChild()};
  ASSERT_GT(kChild.pid, 0);

  auto thread{TracedThread::Attach(kChild.pid, kChild.pid)};
  ASSERT_TRUE(thread.has_value()) << thread.error().code.message();

  ASSERT_TRUE(thread->Detach().has_value());
  EXPECT_FALSE(static_cast<bool>(*thread));
  EXPECT_TRUE(thread->Detach().has_value());

  StopSpinChild(kChild.pid);
}
