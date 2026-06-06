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

#include <gtest/gtest.h>
#include <sys/ptrace.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
#include <csignal>

#include <procinfo/process.h>

#include "tests/TestUtils.h"

#include "utils/PidUtils.h"

namespace unwindstack {

static bool Ready(pid_t pid) {
  android::procinfo::ProcessInfo info;
  while (true) {
    usleep(1000);
    if (android::procinfo::GetProcessInfo(pid, &info)) {
      return true;
    }
  }
}

TEST(PidUtilsTest, attach_detach) {
  pid_t child = fork();
  if (child == 0) {
    while (true) {
      usleep(1000);
    }
    _exit(0);
  }
  ASSERT_NE(-1, child);
  TestScopedPidReaper reap(child);
  // Sometimes attaching while the process is starting causes errors, so wait
  // for the process to be ready.
  ASSERT_TRUE(Ready(child));

  ASSERT_TRUE(Attach(child));

  // Verify that attaching twice fails.
  ASSERT_FALSE(Attach(child));

  ASSERT_TRUE(Detach(child));
}

TEST(PidUtilsTest, wait_for_pid_state_pass) {
  pid_t child = fork();
  if (child == 0) {
    while (true) {
      usleep(1000);
    }
    _exit(0);
  }
  ASSERT_NE(-1, child);
  TestScopedPidReaper reap(child);
  // Sometimes attaching while the process is starting causes errors, so wait
  // for the process to be ready.
  ASSERT_TRUE(Ready(child));

  int calls = 0;
  auto check_func = [&calls]() -> PidRunEnum {
    calls++;
    if (calls < 3) {
      return PID_RUN_KEEP_GOING;
    }
    return PID_RUN_PASS;
  };

  ASSERT_TRUE(WaitForPidState(child, check_func));
  ASSERT_EQ(3, calls);
}

TEST(PidUtilsTest, wait_for_pid_state_fail) {
  pid_t child = fork();
  if (child == 0) {
    while (true) {
      usleep(1000);
    }
    _exit(0);
  }
  ASSERT_NE(-1, child);
  TestScopedPidReaper reap(child);
  // Sometimes attaching while the process is starting causes errors, so wait
  // for the process to be ready.
  ASSERT_TRUE(Ready(child));

  auto check_func = []() -> PidRunEnum { return PID_RUN_FAIL; };

  ASSERT_FALSE(WaitForPidState(child, check_func));
}

TEST(PidUtilsTest, wait_for_pid_state_after_attach_pass) {
  pid_t child = fork();
  if (child == 0) {
    while (true) {
      usleep(1000);
    }
    _exit(0);
  }
  ASSERT_NE(-1, child);
  TestScopedPidReaper reap(child);
  // Sometimes attaching while the process is starting causes errors, so wait
  // for the process to be ready.
  ASSERT_TRUE(Ready(child));

  // Do the attch ourselves.
  ASSERT_TRUE(Attach(child));

  int calls = 0;
  auto check_func = [&calls]() -> PidRunEnum {
    calls++;
    if (calls < 3) {
      return PID_RUN_KEEP_GOING;
    }
    return PID_RUN_PASS;
  };

  ASSERT_TRUE(WaitForPidStateAfterAttach(child, check_func));
  ASSERT_EQ(3, calls);
}

TEST(PidUtilsTest, wait_for_pid_state_after_attach_fail) {
  pid_t child = fork();
  if (child == 0) {
    while (true) {
      usleep(1000);
    }
    _exit(0);
  }
  ASSERT_NE(-1, child);
  TestScopedPidReaper reap(child);
  // Sometimes attaching while the process is starting causes errors, so wait
  // for the process to be ready.
  ASSERT_TRUE(Ready(child));

  // Do the attch ourselves.
  ASSERT_TRUE(Attach(child));

  auto check_func = []() -> PidRunEnum { return PID_RUN_FAIL; };

  ASSERT_FALSE(WaitForPidStateAfterAttach(child, check_func));
}

}  // namespace unwindstack
