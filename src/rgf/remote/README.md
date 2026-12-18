# Remote process scaffolding

The injector applications live in `injector/`. Their shared runner calls
`rgf::remote`. Platform implementations live under this directory and are
selected by CMake.

| File | Role |
| --- | --- |
| `include/rgf/remote/process.hpp` | Process tracing and remote memory interface (Linux `TracedThread` and symbol/proc helpers; guarded for non-Linux builds). |
| `include/rgf/remote/remote.hpp` | Existing Windows operation declarations, pending a common interface. |
| `include/rgf/remote/error.hpp` | Shared error declarations. |
| `win/process.cpp` | Reserved for the Windows process implementation. |
| `win/remote.cpp` | Existing Windows implementation, moved without logic changes. |
| `linux/process.cpp` | `TracedThread` lifetime, attach, detach, single stepping, and register access. |
| `linux/ptrace.cpp` | Shared helpers for wait status, registers, FP/XSTATE regsets, signal masks, and signal information. |
| `linux/thread_state.cpp` | Shared thread state capture and signal/register restoration across injected syscalls and calls. |
| `linux/memory.cpp` | `Allocate`, `Deallocate`, `ReadMemory`, and `WriteMemory`. |
| `linux/dlopen.cpp` | Remote `dlopen` invocation in a traced thread. |
| `linux/syscall_step.cpp` | Stop classification and deferred signals during a system call. |
| `linux/procfs.cpp` | PID lookup by thread ID and libc mappings from `/proc`. |
| `linux/symbols.cpp` | Local `dlopen` lookup and syscall instruction discovery with LLVM. |
| `linux/remote.cpp` | Reserved for the Linux high-level library injection operations. |

The current public `remote.hpp` and injector runner still expose Windows
types. Their transition to a common interface belongs to the implementation
work. The injector executables remain Windows-only until that work is complete.
