# libunwindstack

`libunwindstack` is the Android library responsible for unwinding call stacks.
It provides a unified interface for unwinding through different types of frames
and architectures.

## Features

-   **Multi-Format Support**:
    -   **DWARF**: Supports Dwarf unwinding information (up to Dwarf 4, minimal
        Dwarf 5).
    -   **Arm Exidx**: Supports Arm exidx unwinding.
    -   **JIT**: Supports the gdb JIT unwinding interface, used by ART for JIT'd
        Java frames.
-   **Special Frame Handling**:
    -   Handles special frames to represent ART Java interpreter frames.
    -   Supports displaying the soname that are embedded in APK (e.g.,
        `app.apk!libexample.so`).
-   **Robustness**:
    -   Permissive of badly formed ELF files to ensure unwinding can continue if
        enough valid information is available.

## Supported Architectures

`libunwindstack` supports the following architectures:

-   Arm (32-bit)
-   Arm64
-   Riscv64
-   X86 (32-bit)
-   X86_64

## API Overview

The library provides two main levels of API:

### High-Level API (`AndroidUnwinder`)

This is the recommended API for most use cases on Android. It simplifies
initialization and handles local or remote unwinding automatically.

-   **`AndroidUnwinder`**: Abstract base class.
    -   **`AndroidLocalUnwinder`**: Used for unwinding the current process or
        threads within it.
    -   **`AndroidRemoteUnwinder`**: Used for unwinding another process
        (requires PID).
-   **`AndroidUnwinderData`**: Structure that holds the results of an unwind,
    including the frames and error information.

### Low-Level API (`Unwinder`)

This is the core unwinding engine used by `AndroidUnwinder`. It provides more
control but requires manual setup of `Maps`, `Regs`, and `Memory` objects.

-   **`Unwinder`**: The main class to perform unwinding.

## Code Flow (Local Unwinding)

Here is the typical code flow when using `AndroidLocalUnwinder` to unwind a
thread:

1.  **Initialization**:
    -   `AndroidLocalUnwinder::InternalInitialize()` is called.
    -   It creates a `LocalUpdatableMaps` object to parse `/proc/self/maps`.
    -   It creates a `Memory` object to read the process memory.
2.  **Unwind Call**:
    -   `AndroidUnwinder::Unwind(AndroidUnwinderData& data)` is called.
    -   It ensures initialization is complete.
3.  **Register Capture**:
    -   If unwinding the *current* thread:
        -   It gets the current register state using `Regs::CreateFromLocal()`
            and `RegsGetLocal()`.
    -   If unwinding a *different* thread in the same process:
        -   It uses `ThreadUnwinder` which sends a signal (on android it uses
            `BIONIC_SIGNAL_BACKTRACE` on the host linux system it uses
            `SIGRTMIN`) to the target thread.
        -   The signal handler captures the register state of that thread.
4.  **Core Unwinding**:
    -   `AndroidUnwinder::Unwind(Regs* initial_regs, ...)` is called.
    -   It creates a low-level `Unwinder` object.
    -   `Unwinder::Unwind()` is executed, which iterates through frames using
        ELF and DWARF information to recover the call stack.
5.  **Result Processing**:
    -   Frames are consumed and stored in `AndroidUnwinderData`.

## Command-line Tools

### `share_common_elfs.sh`

A script to eliminate duplicate ELF files in `offline_files/` by moving them to
a common directory.

**Usage:**

```
share_common_elfs.sh [-m] [-a] <path>
```

**Options:**

*   `-m`: Move the ELF to the `common` directory and rename it if not already
    there.
*   `-a`: Process all ELFs in the specified directory.
*   `<path>`: Path to a dump directory or elf

--------------------------------------------------------------------------------

### `strip.py`

A tool to reduce ELF size by zeroing out specific sections and compressing the
file.

**Usage:**

```
strip.py <target> [<target> ...]
```

*   `<target>`: ELF file or directory containing ELF files to process.

--------------------------------------------------------------------------------

### `unwind`

A tool to unwind a specific process or thread.

**Usage:**

```
unwind <PID>
```

*   `<PID>`: Process ID of the live process to unwind.

--------------------------------------------------------------------------------

### `unwind_for_offline`

Captures data necessary for offline unwinding.

**Usage:**

```
unwind_for_offline [-t] [-e FILE] [-f[FILE]] <PID>
```

*   `-t`: Dump offline snapshot for all threads of the process.
*   `-e FILE`: Wait until the PC lies within the specified shared library before
    taking the snapshot.
*   `-f [FILE]`: Write logs to a file instead of standard output (defaults to
    `output.txt`).
*   `<PID>`: Process ID of the live process to unwind.

--------------------------------------------------------------------------------

### `unwind_info`

Displays unwind information for a given ELF file.

**Usage:**

```
unwind_info ELF_FILE [OFFSET]
```

*   `ELF_FILE`: Path to the ELF file.
*   `[OFFSET]`: Optional offset into the file where the ELF starts.

--------------------------------------------------------------------------------

### `unwind_reg_info`

Displays register information for a given PC in an ELF file.

**Usage:**

```
unwind_reg_info ELF_FILE PC [OFFSET]
```

*   `ELF_FILE`: Path to the ELF file.
*   `PC`: Program Counter address (in hex) to look up register info for.
*   `[OFFSET]`: Optional offset into the file where the ELF starts.

--------------------------------------------------------------------------------

### `unwind_symbols`

Displays symbols for a given ELF file.

**Usage:**

```
unwind_symbols <ELF_FILE> [<FUNC_ADDRESS>]
```

*   `<ELF_FILE>`: Path to the ELF file.
*   `[<FUNC_ADDRESS>]`: Optional function address (in hex). Dumps all symbols if
    omitted.

## Testing

The library has extensive unit tests located in the `tests` directory. These
tests cover various components including Dwarf decoding, Elf interface, and the
unwinder itself.

You can run the unit tests using `atest`:

```bash
atest libunwindstack_unit_test
```

## Documentation

For detailed information about support and changes across different Android
releases, see: - AndroidVersions.md
