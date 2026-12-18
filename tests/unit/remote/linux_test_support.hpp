#pragma once

#include <gtest/gtest.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <rgf/remote/process.hpp>
#include <sstream>
#include <string>
#include <utility>

namespace rgf::remote::test {

inline constexpr std::size_t kPageSize{4096};
inline constexpr unsigned kChildAlarmSeconds{5};

inline volatile sig_atomic_t gSpinFinished{0};

inline void SpinStopHandler(int /*sig*/) { gSpinFinished = 1; }

class ChildPipe final {
 public:
  ChildPipe() = default;
  explicit ChildPipe(pid_t pid, int readFd = -1) noexcept
      : pid_{pid}, readFd_{readFd} {}

  ChildPipe(const ChildPipe&) = delete;
  ChildPipe& operator=(const ChildPipe&) = delete;

  ChildPipe(ChildPipe&& other) noexcept
      : pid_{std::exchange(other.pid_, 0)},
        readFd_{std::exchange(other.readFd_, -1)} {}

  ChildPipe& operator=(ChildPipe&& other) noexcept {
    if (this != &other) {
      Reset();
      pid_ = std::exchange(other.pid_, 0);
      readFd_ = std::exchange(other.readFd_, -1);
    }
    return *this;
  }

  ~ChildPipe() { Reset(); }

  [[nodiscard]] pid_t Pid() const noexcept { return pid_; }
  [[nodiscard]] int ReadFd() const noexcept { return readFd_; }
  [[nodiscard]] explicit operator bool() const noexcept { return pid_ > 0; }

  void StopAndExpectCleanExit() {
    ASSERT_GT(pid_, 0);
    ASSERT_EQ(kill(pid_, SIGUSR2), 0);
    WaitForCleanExit();
  }

  void WaitForCleanExit() {
    ASSERT_GT(pid_, 0);
    int status{};
    ASSERT_EQ(WaitPid(pid_, &status), pid_);
    pid_ = 0;
    EXPECT_TRUE(WIFEXITED(status));
    EXPECT_EQ(WEXITSTATUS(status), 0);
  }

  void WaitForAnyExit() {
    ASSERT_GT(pid_, 0);
    int status{};
    ASSERT_EQ(WaitPid(pid_, &status), pid_);
    pid_ = 0;
  }

  void WaitForStop(int expectedSignal) {
    ASSERT_GT(pid_, 0);
    int status{};
    ASSERT_EQ(WaitPid(pid_, &status, WUNTRACED), pid_);
    if (!WIFSTOPPED(status)) {
      pid_ = 0;
    }
    ASSERT_TRUE(WIFSTOPPED(status));
    EXPECT_EQ(WSTOPSIG(status), expectedSignal);
  }

  void TerminateAndWait() {
    ASSERT_GT(pid_, 0);
    kill(pid_, SIGTERM);
    WaitForAnyExit();
  }

  void KillAndWait() {
    ASSERT_GT(pid_, 0);
    kill(pid_, SIGKILL);
    WaitForAnyExit();
  }

  void ReapIfAlive() noexcept {
    if (pid_ > 0) {
      WaitPid(pid_, nullptr);
      pid_ = 0;
    }
  }

 private:
  static pid_t WaitPid(pid_t pid, int* status, int options = 0) noexcept {
    pid_t result{};
    do {
      result = waitpid(pid, status, options);
    } while (result == -1 && errno == EINTR);
    return result;
  }

  void Reset() noexcept {
    if (readFd_ >= 0) {
      close(readFd_);
      readFd_ = -1;
    }
    if (pid_ > 0) {
      kill(pid_, SIGKILL);
      WaitPid(pid_, nullptr);
      pid_ = 0;
    }
  }

  pid_t pid_{};
  int readFd_{-1};
};

inline bool HasMapping(pid_t pid, void* addr, std::size_t size,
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

inline bool RegsEqual(const user_regs_struct& lhs,
                      const user_regs_struct& rhs) {
  return std::memcmp(&lhs, &rhs, sizeof(user_regs_struct)) == 0;
}

inline bool WaitUntilInSyscall(pid_t pid, long syscallA, long syscallB) {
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

[[noreturn]] inline void RunSpinChild(int readyFd, bool blockWinch) {
  if (prctl(PR_SET_PDEATHSIG, SIGKILL) != 0) {
    _exit(10);
  }
  alarm(kChildAlarmSeconds);

  struct sigaction action{};
  action.sa_handler = SpinStopHandler;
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

  while (gSpinFinished == 0) {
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

inline ChildPipe SpawnSpinChild(bool blockWinch = false) {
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

  ChildPipe child{kChild, fds[0]};
  char ready{};
  if (read(child.ReadFd(), &ready, sizeof(ready)) != sizeof(ready)) {
    return {};
  }
  return child;
}

inline ChildPipe SpawnSleepChild() {
  const pid_t kChild{fork()};
  if (kChild < 0) {
    return {};
  }
  if (kChild == 0) {
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    execl("/usr/bin/sleep", "sleep", "5", nullptr);
    _exit(127);
  }

  ChildPipe child{kChild};
  for (int i{0}; i < 100; ++i) {
    std::ifstream comm{"/proc/" + std::to_string(kChild) + "/comm"};
    std::string name;
    if (std::getline(comm, name) && name == "sleep" &&
        FindLibcBaseAddr(kChild) != nullptr) {
      return child;
    }
    usleep(10000);
  }

  return {};
}

}  // namespace rgf::remote::test
