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

#include <unwindstack/Error.h>

#include <gtest/gtest.h>

namespace unwindstack {

TEST(ErrorTest, GetErrorCodeString) {
  EXPECT_STREQ("None", GetErrorCodeString(ERROR_NONE));
  EXPECT_STREQ("Memory Invalid", GetErrorCodeString(ERROR_MEMORY_INVALID));
  EXPECT_STREQ("Unwind Info", GetErrorCodeString(ERROR_UNWIND_INFO));
  EXPECT_STREQ("Unsupported", GetErrorCodeString(ERROR_UNSUPPORTED));
  EXPECT_STREQ("Invalid Map", GetErrorCodeString(ERROR_INVALID_MAP));
  EXPECT_STREQ("Maximum Frames Exceeded", GetErrorCodeString(ERROR_MAX_FRAMES_EXCEEDED));
  EXPECT_STREQ("Repeated Frame", GetErrorCodeString(ERROR_REPEATED_FRAME));
  EXPECT_STREQ("Invalid Elf", GetErrorCodeString(ERROR_INVALID_ELF));
  EXPECT_STREQ("Thread Does Not Exist", GetErrorCodeString(ERROR_THREAD_DOES_NOT_EXIST));
  EXPECT_STREQ("Thread Timeout", GetErrorCodeString(ERROR_THREAD_TIMEOUT));
  EXPECT_STREQ("System Call Failed", GetErrorCodeString(ERROR_SYSTEM_CALL));
  EXPECT_STREQ("Invalid arch detected", GetErrorCodeString(ERROR_BAD_ARCH));
  EXPECT_STREQ("Failed to parse maps", GetErrorCodeString(ERROR_MAPS_PARSE));
  EXPECT_STREQ("Invalid parameter", GetErrorCodeString(ERROR_INVALID_PARAMETER));
  EXPECT_STREQ("Ptrace Call Failed", GetErrorCodeString(ERROR_PTRACE_CALL));
}

}  // namespace unwindstack
