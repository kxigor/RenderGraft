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
| `linux/process.cpp` | Linux `ptrace`-based thread tracing, syscall injection (`Allocate`/`Deallocate`), and `libc`/`/proc` lookup helpers. |
| `linux/remote.cpp` | Reserved for the Linux high-level library injection operations. |

The current public `remote.hpp` and injector runner still expose Windows
types. Their transition to a common interface belongs to the implementation
work. The injector executables remain Windows-only until that work is complete.
