add_library(rgf_remote STATIC error.cpp)
add_library(rgf::remote ALIAS rgf_remote)

if(WIN32)
  target_sources(rgf_remote PRIVATE
    win/process.cpp
    win/remote.cpp
  )
  target_link_libraries(rgf_remote PUBLIC rgf::win)
elseif(LINUX)
  enable_language(C)
  find_package(LLVM CONFIG REQUIRED)
  target_sources(rgf_remote PRIVATE
    linux/dlopen.cpp
    linux/memory.cpp
    linux/process.cpp
    linux/procfs.cpp
    linux/ptrace.cpp
    linux/remote.cpp
    linux/symbols.cpp
    linux/syscall_step.cpp
    linux/thread_state.cpp
  )
  target_include_directories(rgf_remote SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
  if(LLVM_LINK_LLVM_DYLIB)
    target_link_libraries(rgf_remote PRIVATE LLVM)
  else()
    llvm_map_components_to_libnames(rgf_llvm_libs
      x86disassembler
      x86info
      x86desc
      mc
      mcdisassembler
      support
    )
    target_link_libraries(rgf_remote PRIVATE ${rgf_llvm_libs})
  endif()
endif()

target_link_libraries(rgf_remote PRIVATE rgf::core)
rgf_configure_library(rgf_remote)
