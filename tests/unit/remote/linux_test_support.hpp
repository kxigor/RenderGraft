#pragma once

#include <gtest/gtest.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <rgf/remote/process.hpp>
#include <sstream>
#include <string>
#include <string_view>

namespace rgf::remote::test {

inline constexpr std::size_t kPageSize{4096};
inline constexpr unsigned kChildAlarmSeconds{5};

inline volatile sig_atomic_t gSpinFinished{0};

inline void SpinStopHandler(int /*sig*/) { gSpinFinished = 1; }

struct ChildPipe {
  pid_t pid{};
  int readFd{-1};

  ~ChildPipe() {
    if (readFd >= 0) {
      close(readFd);
    }
  }
};

inline bool MapsContain(pid_t pid, std::string_view needle) {
  std::ifstream maps{"/proc/" + std::to_string(pid) + "/maps"};
  std::string line;
  while (std::getline(maps, line)) {
    if (line.find(needle) != std::string::npos) {
      return true;
    }
  }
  return false;
}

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

  char ready{};
  if (read(fds[0], &ready, sizeof(ready)) != sizeof(ready)) {
    close(fds[0]);
    kill(kChild, SIGKILL);
    waitpid(kChild, nullptr, 0);
    return {};
  }
  return ChildPipe{.pid = kChild, .readFd = fds[0]};
}

inline pid_t SpawnSleepChild() {
  const pid_t kChild{fork()};
  if (kChild < 0) {
    return -1;
  }
  if (kChild == 0) {
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    execl("/usr/bin/sleep", "sleep", "5", nullptr);
    _exit(127);
  }

  for (int i{0}; i < 100; ++i) {
    std::ifstream comm{"/proc/" + std::to_string(kChild) + "/comm"};
    std::string name;
    if (std::getline(comm, name) && name == "sleep" &&
        FindLibcBaseAddr(kChild) != nullptr) {
      return kChild;
    }
    usleep(10000);
  }

  kill(kChild, SIGKILL);
  waitpid(kChild, nullptr, 0);
  return -1;
}

inline void StopSpinChild(pid_t pid) {
  ASSERT_EQ(kill(pid, SIGUSR2), 0);
  int status{};
  ASSERT_EQ(waitpid(pid, &status, 0), pid);
  EXPECT_TRUE(WIFEXITED(status));
  EXPECT_EQ(WEXITSTATUS(status), 0);
}

inline void TerminateAndWait(pid_t pid) {
  kill(pid, SIGTERM);
  int status{};
  ASSERT_EQ(waitpid(pid, &status, 0), pid);
}

}  // namespace rgf::remote::test
