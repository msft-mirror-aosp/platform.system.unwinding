/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

// This guards against non-ELF host targets do, so this file is compiled as a no-op on those
// platforms.
#if defined(__ELF__)

#include <elf.h>
#include <stddef.h>
#include <stdint.h>

namespace {

// The logical name of the Android note.
constexpr char kNoteName[] = "Android";

// Physical storage size for the note name, ensuring 4-byte alignment.
constexpr size_t kNameStorageSize = __builtin_align_up(sizeof(kNoteName), 4);

// Structure representing the layout of the ELF note.
// Packed to ensure no compiler-injected padding, and aligned to 4 bytes to meet ELF specs.
struct [[gnu::packed, gnu::aligned(4)]] FramePtrNote {
  Elf64_Nhdr hdr;  // Note header (namesz, descsz, type) we are only supporting unwinding for 64 bit
  char name[kNameStorageSize];  // Padded name buffer
  uint32_t flag;                // 4-byte descriptor (the payload)
};

// Define the note instance and place it in the specific section.
// Attribute breakdown:
// - [[gnu::used]]: Prevents the compiler frontend/optimizer from dead-stripping
//   this unreferenced static variable.
// - [[gnu::retain]]: Emits the SHF_GNU_RETAIN ELF section flag to prevent the
//   linker's garbage collection (--gc-sections) from discarding this section.
// - [[gnu::section(...)]]: Places the variable in the designated ELF note section.
//   Because the section name begins with ".note.", Clang automatically sets the
//   section type to SHT_NOTE and marks it with SHF_ALLOC to map into PT_NOTE.
[[gnu::used, gnu::retain, gnu::section(".note.android.frame_pointer")]]
const FramePtrNote g_flag_note = {
    .hdr =
        {
            .n_namesz = sizeof(kNoteName),  // Logical name size (including null terminator)
            .n_descsz = sizeof(FramePtrNote::flag),  // Descriptor size (4 bytes)
            .n_type = 0,                             // Default/generic note type
        },
    .name = "Android",  // Initializer pads the rest of the char array with zeroes
    .flag = 1,          // Value 1 indicates frame pointers are enabled
};

}  // namespace

#endif  // defined(__ELF__)
