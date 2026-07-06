# Libunwindstack: Android Call Stack Unwinding Library

## Overview

`libunwindstack` is the core library in Android responsible for unwinding call
stacks. It provides a unified, robust interface for unwinding through different
types of frames (DWARF, Arm Exidx, JIT) and across multiple architectures (Arm,
Arm64, Riscv64, x86, x86_64).

It supports both high-level APIs for easy integration (`AndroidUnwinder`) and
low-level APIs for fine-grained control (`Unwinder`).

--------------------------------------------------------------------------------

## Key Components & Architecture

The library is structured into several key components:

```
libunwindstack/
├── include/unwindstack/
│   ├── AndroidUnwinder.h  - High-level API (Local/Remote)
│   ├── Unwinder.h         - Core unwinding engine
│   ├── Maps.h             - Process memory maps representation
│   ├── Memory.h           - Process memory reading abstraction
│   ├── Regs.h             - Architecture-specific register state
│   ├── Elf.h              - ELF parsing and interface
│   ├── ElfInterface.h     - Core interface for ELF parsing
│   ├── DwarfSection.h     - DWARF debug frame parsing
│   ├── DexFiles.h         - DEX file frame handling
│   └── JitDebug.h         - JIT'd code unwinding support
├── ArmExidx.h             - ARM-specific exidx unwinding (Internal)
```

--------------------------------------------------------------------------------

## Exhaustive API Reference

### 1. High-Level API (`AndroidUnwinder.h`)

#### `struct AndroidUnwinderData`

Holds the results of an unwind operation.

*   **Fields**:
    *   `frames`: Vector of `FrameData` objects.
    *   `error`: Error information if the unwind failed.
    *   `saved_initial_regs`: Initial register state if requested.
    *   `max_frames`: Maximum number of frames to unwind.
    *   `show_all_frames`: Boolean indicating whether to show all frames.

#### `class AndroidUnwinder` (Abstract Base Class)

*   **Static Methods**:
    *   `static AndroidUnwinder* Create(pid_t pid)`: Factory method to create an
        unwinder.
*   **Methods**:
    *   `bool Initialize(ErrorData& error)`: Initializes maps and memory.
        Returns true on success.
    *   `bool Unwind(AndroidUnwinderData& data)`: Unwinds the current thread.
        Returns true on success.
    *   `bool Unwind(std::optional<pid_t> tid, AndroidUnwinderData& data)`:
        Unwinds a specific thread. Returns true on success.
    *   `bool Unwind(void* ucontext, AndroidUnwinderData& data)`: Unwinds using
        a provided `ucontext`. Returns true on success.
    *   `bool Unwind(Regs* initial_regs, AndroidUnwinderData& data)`: Unwinds
        using provided initial registers. Returns true on success.
    *   `std::string FormatFrame(const FrameData& frame) const`: Returns a
        formatted string for a frame.
    *   `FrameData BuildFrameFromPcOnly(uint64_t pc)`: Builds a frame for
        symbolization from PC only.

#### `class AndroidLocalUnwinder`

Specialized for unwinding the local process. Automatically skips frames within
`libunwindstack.so`.

#### `class AndroidRemoteUnwinder`

Specialized for unwinding a remote process using its PID.

--------------------------------------------------------------------------------

### 2. Low-Level API (`Unwinder.h`)

#### `struct FrameData`

Represents a single stack frame.

*   **Fields**:
    *   `num`: Frame index.
    *   `rel_pc`: Relative PC within the ELF.
    *   `pc`: Absolute PC.
    *   `sp`: Stack pointer.
    *   `function_name`: Demangled function name (stored as `SharedString`).
    *   `function_offset`: Offset from the start of the function.
    *   `map_info`: Associated `MapInfo`.

#### `class Unwinder`

The core engine that performs the actual unwinding step-by-step.

*   **Methods**:
    *   `Unwind(const std::vector<std::string>* initial_map_names_to_skip, const
        std::vector<std::string>* map_suffixes_to_ignore)`: Performs the full
        unwind.
    *   `FormatFrame(size_t frame_num)`: Returns a formatted string for a frame.

#### `class ThreadUnwinder`

Used by `AndroidLocalUnwinder` to unwind other threads in the same process using
signals.

--------------------------------------------------------------------------------

### 3. Core Abstractions

#### Memory (`Memory.h`)

Abstracts reading process memory.

*   **Implementations**: `MemoryLocal`, `MemoryRemote`, `MemoryBuffer`,
    `MemoryOffline`, `MemoryRange`.

#### Maps (`Maps.h`)

Parses and represents `/proc/<pid>/maps`.

*   **Implementations**: `LocalUpdatableMaps`, `RemoteMaps`, `FileMaps`,
    `BufferMaps`, `LocalMaps`.

#### Registers (`Regs.h`)

Abstracts architecture-specific CPU registers.

*   **Implementations**: `RegsArm`, `RegsArm64`, `RegsRiscv64`, `RegsX86`,
    `RegsX86_64`.

#### ELF & DWARF (`Elf.h`, `ElfInterface.h`, `DwarfSection.h`)

Handles parsing of ELF files and execution of DWARF CFA and Op instructions.

--------------------------------------------------------------------------------

## Linux Kernel & Architecture APIs Reference

`libunwindstack` relies on and parses several kernel and architecture features:

*   **`/proc/<pid>/maps`**: Parsed to understand the memory layout and identify
    loaded libraries.
*   **`/proc/<pid>/mem`**: Used for remote memory reading (falling back to
    `ptrace` if needed).
*   **`ptrace`**: Used for remote register reading (`PTRACE_GETREGSET`).
*   **Signals**: Uses `BIONIC_SIGNAL_BACKTRACE` (Android) or `SIGRTMIN` (Host
    Linux) to interrupt threads and capture their registers for in-process
    thread unwinding.

*   **DWARF**: Supports Dwarf unwinding information (up to Dwarf 4, minimal
    Dwarf 5).

*   **Arm Exidx**: Supports ARM-specific unwind tables (`.ARM.exidx` and
    `.ARM.extab`).

*   **JIT Interface**: Supports the standard GDB JIT registration interface for
    JIT'd ART frames.

--------------------------------------------------------------------------------

## Critical Code Paths & Design Decisions

1.  **DEX Frame Injection**: ART uses a magic "dex pc" register in its
    interpreter. `libunwindstack` detects this and injects a virtual frame
    representing the Java source location (VDex file) just before the native
    interpreter frame.

2.  **Thread Unwinding via Signals**: To unwind another thread in the same
    process reliably, `ThreadUnwinder` sends a reserved signal to the target
    thread. The signal handler captures the register state into a thread-local
    structure and returns, allowing the unwinder to proceed.

3.  **Permissive ELF Parsing**: The library is designed to tolerate badly formed
    ELF files. It will continue unwinding as long as the necessary unwind tables
    (`eh_frame`, `ARM.exidx`) are reachable, even if section headers or symbol
    tables are corrupted.

4.  **speculative unwinding**: Handles fallback paths and speculative frame
    generation, specifically around signal handlers and context switches.

--------------------------------------------------------------------------------

## Unit Test Suite Reference

The library has an extensive test suite in the `tests/` directory covering all
components. Key tests include:

*   `AndroidUnwinderTest.cpp`: Tests high-level local and remote unwinding.
*   `UnwinderTest.cpp`: Tests the core unwinding engine with mocked maps and
    memory.
*   `ElfInterfaceTest.cpp` & `ElfTest.cpp`: Exhaustive tests for ELF parsing.
*   `DwarfCfaTest.cpp` & `DwarfOpTest.cpp`: Tests for DWARF instruction
    execution.
*   `ArmExidxDecodeTest.cpp`: Tests for ARM exidx table decoding.
*   `UnwindOfflineTest.cpp`: Tests unwinding against pre-captured offline dumps
    (frozen snapshots).

--------------------------------------------------------------------------------

## Development Guidelines & Session Defaults

1.  **`ANDROID_BUILD_TOP` Environment Variable**:

    *   The `ANDROID_BUILD_TOP` directory is the root of the Android checkout.
    *   Always ensure the build environment is initialized by sourcing
        `build/envsetup.sh` and running `lunch`.

2.  **Commit Requirements**:

    *   All commits must include Gerrit `Change-Id` trailers. Use the standard
        git hooks to generate them.

3.  **Markdown Formatting**:

    *   All generated markdown files must be wrapped to approximately 100
        columns.

4.  **Code Formatting**:

    *   Use `git-clang-format` to format **only** the modified or added lines.
        Avoid introducing unrelated formatting changes to existing code.

5.  **Host-Side Portability**:

    *   Ensure that core unwinding logic and parsers remain portable and run on
        both the Linux host and Android devices. Host tests (`atest
        libunwindstack_unit_test --host`) should be used for rapid iteration.

6.  **Code Coverage Requirement**:

    *   All CLs **must** achieve 100% code coverage.
    *   Every new or modified line of code must be executed by at least one
        test.

7.  **Documentation Synchronization (MANDATORY)**:

    *   Anytime functional code modifications (new features, bug fixes, or API
        changes) are made in this repository, you **MUST** review and update
        both `README.md` and `AGENTS.md`.
    *   This requirement is strictly enforced for AI agents by the
        **`agent-doc-sync-gate`** skill.
    *   Ensure that all API references, architectural diagrams, usage
        instructions, and coverage metrics reflect the new state of the codebase
        before proposing a diff or committing.

--------------------------------------------------------------------------------

## Custom Skills

*   **`agent-doc-sync-gate`**: Enforces automatic documentation synchronization
    for AI agents using Jetski Hooks.

--------------------------------------------------------------------------------

## On-Device Regression Verification (Frozen Snapshot Strategy)

When modifying core unwinding logic or ELF/DWARF parsers, use the **Frozen
Snapshot Strategy** to verify changes without live system interference.

1.  **Dump a Snapshot**: Use the `unwind_for_offline` tool on a live process on
    the device:

    ```bash
    adb shell /data/local/tmp/unwind_for_offline <PID>
    ```

    This generates a directory containing a maps dump, memory dumps, and
    stripped ELFs.

2.  **Add to `offline_files`**: Push the generated directory to the host
    workstation under `system/unwinding/libunwindstack/offline_files/`.

3.  **Create an Offline Test**: Add a new test case in
    `tests/UnwindOfflineTest.cpp` using the newly captured data.

4.  **Verify Baseline**: Run the test with the unmodified library to establish
    the expected frame output.

5.  **Verify New Code**: Run the same test with your modifications. The output
    frames **must be completely identical** to the baseline (except for expected
    intentional changes).

6.  **Live Verification**: Use the `unwind` command-line tool on the device to
    verify live unwinding:

    ```bash
    adb shell LD_LIBRARY_PATH=/data/local/tmp /data/local/tmp/unwind <PID>
    ```

--------------------------------------------------------------------------------

## Test Suite Execution Instructions

### 1. Host-Side Testing (Recommended for quick iteration)

```bash
source build/envsetup.sh
lunch <target>
atest libunwindstack_unit_test --host
```

### 2. Device-Side Testing

```bash
source build/envsetup.sh
lunch <target>
adb root
adb sync
atest libunwindstack_unit_test
```
