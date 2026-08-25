/*
 * Copyright (C) 2018 The Android Open Source Project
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

#include <elf.h>
#include <sys/mman.h>
#include <unistd.h>

#include <memory>

#include <android-base/file.h>

#include <gtest/gtest.h>

#include <unwindstack/Elf.h>
#include <unwindstack/MapInfo.h>
#include <unwindstack/Maps.h>

#include "ElfTestUtils.h"
#include "utils/MemoryFake.h"

namespace unwindstack {

class ElfCacheTest : public ::testing::Test {
 protected:
  static void SetUpTestSuite() { memory_.reset(new MemoryFake); }

  void SetUp() override {
    Elf::SetCachingEnabled(true);

    static const char kMapData[] =
        "1000-2000 r-xs 00000000 00:00 0 elf_one.so\n"
        "2000-3000 r-xs 00000000 00:00 0 elf_two.so\n"
        "3000-4000 ---s 00000000 00:00 0\n"
        "4000-5000 r--s 00000000 00:00 0 elf_three.so\n"
        "5000-6000 r-xs 00001000 00:00 0 elf_three.so\n"
        "6000-7000 ---s 00000000 00:00 0\n"
        "7000-8000 r--s 00001000 00:00 0 app_one.apk\n"
        "8000-9000 r-xs 00005000 00:00 0 app_one.apk\n"
        "9000-a000 r--s 00004000 00:00 0 app_two.apk\n"
        "a000-b000 r-xs 00005000 00:00 0 app_two.apk\n"
        "b000-c000 r--s 00008000 00:00 0 app_two.apk\n"
        "c000-d000 r-xs 00009000 00:00 0 app_two.apk\n"
        "d000-e000 ---s 00000000 00:00 0\n"
        "e000-f000 r-xs 00000000 00:00 0 invalid\n"
        "f000-10000 r-xs 00000000 00:00 0 invalid\n"
        "10000-11000 r-xs 00000000 00:00 0 elf_two.so\n"
        "11000-12000 r-xs 00000000 00:00 0 elf_one.so\n"
        "12000-13000 r--s 00000000 00:00 0 elf_three.so\n"
        "13000-14000 r-xs 00001000 00:00 0 elf_three.so\n"
        "14000-15000 ---s 00000000 00:00 0\n"
        "15000-16000 r--s 00001000 00:00 0 app_one.apk\n"
        "16000-17000 r-xs 00005000 00:00 0 app_one.apk\n"
        "17000-18000 r--s 00004000 00:00 0 app_two.apk\n"
        "18000-19000 r-xs 00005000 00:00 0 app_two.apk\n"
        "19000-1a000 r--s 00008000 00:00 0 app_two.apk\n"
        "1a000-1b000 r-xs 00009000 00:00 0 app_two.apk\n";

    // Create maps for testing.
    maps_.reset(new BufferMaps(kMapData));
    // The enable check global elf cache needs to be on by default. If the
    // caching tests start failing, that indicates that the default is wrong
    // and needs to be fixed.
    ASSERT_TRUE(maps_->Parse());

    maps_no_elf_cache_.reset(new BufferMaps(kMapData));
    // Global elf caching is on by default, so disable it for these maps.
    maps_no_elf_cache_->set_use_global_elf_cache(false);
    ASSERT_TRUE(maps_no_elf_cache_->Parse());

    std::unordered_map<std::string, std::string> renames;

    temps_.emplace_back(new TemporaryFile);
    renames["elf_one.so"] = temps_.back()->path;
    WriteElfFile(0, temps_.back().get());

    temps_.emplace_back(new TemporaryFile);
    renames["elf_two.so"] = temps_.back()->path;
    WriteElfFile(0, temps_.back().get());

    temps_.emplace_back(new TemporaryFile);
    renames["elf_three.so"] = temps_.back()->path;
    WriteElfFile(0, temps_.back().get());

    temps_.emplace_back(new TemporaryFile);
    renames["app_one.apk"] = temps_.back()->path;
    WriteElfFile(0x1000, temps_.back().get());
    WriteElfFile(0x5000, temps_.back().get());

    temps_.emplace_back(new TemporaryFile);
    renames["app_two.apk"] = temps_.back()->path;
    WriteElfFile(0x4000, temps_.back().get());
    WriteElfFile(0x8000, temps_.back().get());

    for (auto& map_info : *maps_) {
      if (!map_info->name().empty()) {
        if (renames.contains(map_info->name())) {
          // Replace the name with the temporary filename.
          map_info->name() = renames.at(map_info->name());
        }
      }
    }

    for (auto& map_info : *maps_no_elf_cache_) {
      if (!map_info->name().empty()) {
        if (renames.contains(map_info->name())) {
          // Replace the name with the temporary filename.
          map_info->name() = renames.at(map_info->name());
        }
      }
    }
  }

  // Make sure the cache is cleared between runs.
  void TearDown() override { Elf::SetCachingEnabled(false); }

  void WriteElfFile(uint64_t offset, TemporaryFile* tf) {
    Elf32_Ehdr ehdr;
    TestInitEhdr(&ehdr, ELFCLASS32, EM_ARM);
    Elf32_Shdr shdr = {};
    shdr.sh_type = SHT_NULL;

    ehdr.e_shnum = 1;
    ehdr.e_shoff = 0x2000;
    ehdr.e_shentsize = sizeof(shdr);

    ASSERT_EQ(offset, static_cast<uint64_t>(lseek(tf->fd, offset, SEEK_SET)));
    ASSERT_TRUE(android::base::WriteFully(tf->fd, &ehdr, sizeof(ehdr)));
    ASSERT_EQ(offset + 0x2000, static_cast<uint64_t>(lseek(tf->fd, offset + 0x2000, SEEK_SET)));
    ASSERT_TRUE(android::base::WriteFully(tf->fd, &shdr, sizeof(shdr)));
  }

  std::vector<std::unique_ptr<TemporaryFile>> temps_;
  std::unique_ptr<Maps> maps_;
  std::unique_ptr<Maps> maps_no_elf_cache_;
  static std::shared_ptr<Memory> memory_;
};

std::shared_ptr<Memory> ElfCacheTest::memory_;

TEST_F(ElfCacheTest, verify_elf_caching) {
  Elf* elf_one = maps_->Find(0x1000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_one->valid());
  Elf* elf_two = maps_->Find(0x2000)->GetElf(memory_, ARCH_ARM);
  EXPECT_TRUE(elf_two->valid());
  Elf* elf_three = maps_->Find(0x4000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_three->valid());

  // Check that the caching is working for elf files.
  EXPECT_EQ(maps_->Find(0x5000)->GetElf(memory_, ARCH_ARM), elf_three);
  EXPECT_EQ(0U, maps_->Find(0x5000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x5000)->elf_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x5000)->offset());

  EXPECT_EQ(maps_->Find(0x10000)->GetElf(memory_, ARCH_ARM), elf_two);
  EXPECT_EQ(0U, maps_->Find(0x10000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x10000)->elf_offset());
  EXPECT_EQ(0U, maps_->Find(0x10000)->offset());

  EXPECT_EQ(maps_->Find(0x11000)->GetElf(memory_, ARCH_ARM), elf_one);
  EXPECT_EQ(0U, maps_->Find(0x11000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x11000)->elf_offset());
  EXPECT_EQ(0U, maps_->Find(0x11000)->offset());

  EXPECT_EQ(maps_->Find(0x12000)->GetElf(memory_, ARCH_ARM), elf_three);
  EXPECT_EQ(0U, maps_->Find(0x12000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x12000)->elf_offset());
  EXPECT_EQ(0U, maps_->Find(0x12000)->offset());

  EXPECT_EQ(maps_->Find(0x13000)->GetElf(memory_, ARCH_ARM), elf_three);
  EXPECT_EQ(0U, maps_->Find(0x13000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x13000)->elf_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x13000)->offset());
}

TEST_F(ElfCacheTest, verify_elf_caching_ro_first_ro_second) {
  Elf* elf_three = maps_->Find(0x4000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_three->valid());

  EXPECT_EQ(maps_->Find(0x12000)->GetElf(memory_, ARCH_ARM), elf_three);
  EXPECT_EQ(0U, maps_->Find(0x12000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x12000)->elf_offset());
  EXPECT_EQ(0U, maps_->Find(0x12000)->offset());
}

TEST_F(ElfCacheTest, verify_elf_caching_ro_first_rx_second) {
  Elf* elf_three = maps_->Find(0x4000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_three->valid());

  EXPECT_EQ(maps_->Find(0x13000)->GetElf(memory_, ARCH_ARM), elf_three);
  EXPECT_EQ(0U, maps_->Find(0x13000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x13000)->elf_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x13000)->offset());
}

TEST_F(ElfCacheTest, verify_elf_caching_rx_first_ro_second) {
  Elf* elf_three = maps_->Find(0x5000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_three->valid());

  EXPECT_EQ(maps_->Find(0x12000)->GetElf(memory_, ARCH_ARM), elf_three);
  EXPECT_EQ(0U, maps_->Find(0x12000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x12000)->elf_offset());
  EXPECT_EQ(0U, maps_->Find(0x12000)->offset());
}

TEST_F(ElfCacheTest, verify_elf_caching_rx_first_rx_second) {
  Elf* elf_three = maps_->Find(0x5000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_three->valid());

  EXPECT_EQ(maps_->Find(0x13000)->GetElf(memory_, ARCH_ARM), elf_three);
  EXPECT_EQ(0U, maps_->Find(0x13000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x13000)->elf_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x13000)->offset());
}

TEST_F(ElfCacheTest, verify_elf_apk_caching) {
  Elf* app_one_elf1 = maps_->Find(0x7000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_one_elf1->valid());
  Elf* app_one_elf2 = maps_->Find(0x8000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_one_elf2->valid());
  Elf* app_two_elf1 = maps_->Find(0x9000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf1->valid());
  Elf* app_two_elf2 = maps_->Find(0xb000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf2->valid());

  // Check that the caching is working for elf files in apks.
  EXPECT_EQ(maps_->Find(0xa000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_EQ(0x4000U, maps_->Find(0xa000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0xa000)->elf_offset());
  EXPECT_EQ(0x5000U, maps_->Find(0xa000)->offset());

  EXPECT_EQ(maps_->Find(0xc000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
  EXPECT_EQ(0x8000U, maps_->Find(0xc000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0xc000)->elf_offset());
  EXPECT_EQ(0x9000U, maps_->Find(0xc000)->offset());

  EXPECT_EQ(maps_->Find(0x15000)->GetElf(memory_, ARCH_ARM), app_one_elf1);
  EXPECT_EQ(0x1000U, maps_->Find(0x15000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x15000)->elf_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x15000)->offset());

  EXPECT_EQ(maps_->Find(0x16000)->GetElf(memory_, ARCH_ARM), app_one_elf2);
  EXPECT_EQ(0x1000U, maps_->Find(0x16000)->elf_start_offset());
  EXPECT_EQ(0x4000U, maps_->Find(0x16000)->elf_offset());
  EXPECT_EQ(0x5000U, maps_->Find(0x16000)->offset());

  EXPECT_EQ(maps_->Find(0x17000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_EQ(0x4000U, maps_->Find(0x17000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x17000)->elf_offset());
  EXPECT_EQ(0x4000U, maps_->Find(0x17000)->offset());

  EXPECT_EQ(maps_->Find(0x18000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_EQ(0x4000U, maps_->Find(0x18000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x18000)->elf_offset());
  EXPECT_EQ(0x5000U, maps_->Find(0x18000)->offset());

  EXPECT_EQ(maps_->Find(0x19000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
  EXPECT_EQ(0x8000U, maps_->Find(0x19000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x19000)->elf_offset());
  EXPECT_EQ(0x8000U, maps_->Find(0x19000)->offset());

  EXPECT_EQ(maps_->Find(0x1a000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
  EXPECT_EQ(0x8000U, maps_->Find(0x1a000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x1a000)->elf_offset());
  EXPECT_EQ(0x9000U, maps_->Find(0x1a000)->offset());
}

TEST_F(ElfCacheTest, verify_elf_apk_caching_ro_first_ro_second) {
  Elf* app_two_elf1 = maps_->Find(0x9000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf1->valid());
  Elf* app_two_elf2 = maps_->Find(0xb000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf2->valid());

  EXPECT_EQ(maps_->Find(0x17000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_EQ(0x4000U, maps_->Find(0x17000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x17000)->elf_offset());
  EXPECT_EQ(0x4000U, maps_->Find(0x17000)->offset());

  EXPECT_EQ(maps_->Find(0x19000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
  EXPECT_EQ(0x8000U, maps_->Find(0x19000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x19000)->elf_offset());
  EXPECT_EQ(0x8000U, maps_->Find(0x19000)->offset());
}

TEST_F(ElfCacheTest, verify_elf_apk_caching_ro_first_rx_second) {
  Elf* app_two_elf1 = maps_->Find(0x9000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf1->valid());
  Elf* app_two_elf2 = maps_->Find(0xb000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf2->valid());

  EXPECT_EQ(maps_->Find(0x18000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_EQ(0x4000U, maps_->Find(0x18000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x18000)->elf_offset());
  EXPECT_EQ(0x5000U, maps_->Find(0x18000)->offset());

  EXPECT_EQ(maps_->Find(0x1a000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
  EXPECT_EQ(0x8000U, maps_->Find(0x1a000)->elf_start_offset());
  EXPECT_EQ(0x1000U, maps_->Find(0x1a000)->elf_offset());
  EXPECT_EQ(0x9000U, maps_->Find(0x1a000)->offset());
}

TEST_F(ElfCacheTest, verify_elf_apk_caching_rx_first_ro_second) {
  Elf* app_two_elf1 = maps_->Find(0xa000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf1->valid());
  Elf* app_two_elf2 = maps_->Find(0xc000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf2->valid());

  EXPECT_EQ(maps_->Find(0x17000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_EQ(0x4000U, maps_->Find(0x17000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x17000)->elf_offset());
  EXPECT_EQ(0x4000U, maps_->Find(0x17000)->offset());

  EXPECT_EQ(maps_->Find(0x19000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
  EXPECT_EQ(0x8000U, maps_->Find(0x19000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x19000)->elf_offset());
  EXPECT_EQ(0x8000U, maps_->Find(0x19000)->offset());
}

TEST_F(ElfCacheTest, verify_elf_apk_caching_rx_first_rx_second) {
  Elf* app_two_elf1 = maps_->Find(0x9000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf1->valid());
  Elf* app_two_elf2 = maps_->Find(0xb000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf2->valid());

  EXPECT_EQ(maps_->Find(0x17000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_EQ(0x4000U, maps_->Find(0x17000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x17000)->elf_offset());
  EXPECT_EQ(0x4000U, maps_->Find(0x17000)->offset());

  EXPECT_EQ(maps_->Find(0x19000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
  EXPECT_EQ(0x8000U, maps_->Find(0x19000)->elf_start_offset());
  EXPECT_EQ(0U, maps_->Find(0x19000)->elf_offset());
  EXPECT_EQ(0x8000U, maps_->Find(0x19000)->offset());
}

// Verify that with global elf caching disabled, we aren't caching improperly.
TEST_F(ElfCacheTest, verify_disable_global_elf_caching) {
  Elf::SetCachingEnabled(false);

  Elf* elf_one = maps_->Find(0x1000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_one->valid());
  Elf* elf_two = maps_->Find(0x2000)->GetElf(memory_, ARCH_ARM);
  EXPECT_TRUE(elf_two->valid());
  Elf* elf_three = maps_->Find(0x4000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_three->valid());
  EXPECT_EQ(maps_->Find(0x5000)->GetElf(memory_, ARCH_ARM), elf_three);

  EXPECT_NE(maps_->Find(0x10000)->GetElf(memory_, ARCH_ARM), elf_two);
  EXPECT_NE(maps_->Find(0x11000)->GetElf(memory_, ARCH_ARM), elf_one);
  EXPECT_NE(maps_->Find(0x12000)->GetElf(memory_, ARCH_ARM), elf_three);
  EXPECT_NE(maps_->Find(0x13000)->GetElf(memory_, ARCH_ARM), elf_three);

  Elf* app_one_elf1 = maps_->Find(0x7000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_one_elf1->valid());
  Elf* app_one_elf2 = maps_->Find(0x8000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_one_elf2->valid());
  Elf* app_two_elf1 = maps_->Find(0x9000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf1->valid());
  EXPECT_EQ(maps_->Find(0xa000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  Elf* app_two_elf2 = maps_->Find(0xb000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf2->valid());
  EXPECT_EQ(maps_->Find(0xc000)->GetElf(memory_, ARCH_ARM), app_two_elf2);

  EXPECT_NE(maps_->Find(0x15000)->GetElf(memory_, ARCH_ARM), app_one_elf1);
  EXPECT_NE(maps_->Find(0x16000)->GetElf(memory_, ARCH_ARM), app_one_elf2);
  EXPECT_NE(maps_->Find(0x17000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_NE(maps_->Find(0x18000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_NE(maps_->Find(0x19000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
  EXPECT_NE(maps_->Find(0x1a000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
}

// Verify if the global elf cache should not be checked, no elf objects are cached.
TEST_F(ElfCacheTest, verify_use_global_elf_cache) {
  Elf* elf_one = maps_no_elf_cache_->Find(0x1000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_one->valid());
  Elf* elf_two = maps_no_elf_cache_->Find(0x2000)->GetElf(memory_, ARCH_ARM);
  EXPECT_TRUE(elf_two->valid());
  Elf* elf_three = maps_no_elf_cache_->Find(0x4000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(elf_three->valid());
  EXPECT_EQ(maps_no_elf_cache_->Find(0x5000)->GetElf(memory_, ARCH_ARM), elf_three);

  EXPECT_NE(maps_no_elf_cache_->Find(0x10000)->GetElf(memory_, ARCH_ARM), elf_two);
  EXPECT_NE(maps_no_elf_cache_->Find(0x11000)->GetElf(memory_, ARCH_ARM), elf_one);
  EXPECT_NE(maps_no_elf_cache_->Find(0x12000)->GetElf(memory_, ARCH_ARM), elf_three);
  EXPECT_NE(maps_no_elf_cache_->Find(0x13000)->GetElf(memory_, ARCH_ARM), elf_three);

  Elf* app_one_elf1 = maps_no_elf_cache_->Find(0x7000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_one_elf1->valid());
  Elf* app_one_elf2 = maps_no_elf_cache_->Find(0x8000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_one_elf2->valid());
  Elf* app_two_elf1 = maps_no_elf_cache_->Find(0x9000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf1->valid());
  EXPECT_EQ(maps_no_elf_cache_->Find(0xa000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  Elf* app_two_elf2 = maps_no_elf_cache_->Find(0xb000)->GetElf(memory_, ARCH_ARM);
  ASSERT_TRUE(app_two_elf2->valid());
  EXPECT_EQ(maps_no_elf_cache_->Find(0xc000)->GetElf(memory_, ARCH_ARM), app_two_elf2);

  EXPECT_NE(maps_no_elf_cache_->Find(0x15000)->GetElf(memory_, ARCH_ARM), app_one_elf1);
  EXPECT_NE(maps_no_elf_cache_->Find(0x16000)->GetElf(memory_, ARCH_ARM), app_one_elf2);
  EXPECT_NE(maps_no_elf_cache_->Find(0x17000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_NE(maps_no_elf_cache_->Find(0x18000)->GetElf(memory_, ARCH_ARM), app_two_elf1);
  EXPECT_NE(maps_no_elf_cache_->Find(0x19000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
  EXPECT_NE(maps_no_elf_cache_->Find(0x1a000)->GetElf(memory_, ARCH_ARM), app_two_elf2);
}

// Verify that invalid elf objects are not cached.
TEST_F(ElfCacheTest, verify_invalid_not_cached) {
  Elf* invalid_elf1 = maps_->Find(0xe000)->GetElf(memory_, ARCH_ARM);
  ASSERT_FALSE(invalid_elf1->valid());
  Elf* invalid_elf2 = maps_->Find(0xf000)->GetElf(memory_, ARCH_ARM);
  ASSERT_FALSE(invalid_elf2->valid());
  ASSERT_NE(invalid_elf1, invalid_elf2);
}

// Verify that maps with empty names are not cached.
TEST_F(ElfCacheTest, verify_empty_name_not_cached) {
  auto map_info1 = MapInfo::Create(0x20000, 0x21000, 0, PROT_READ | PROT_EXEC, "");
  auto map_info2 = MapInfo::Create(0x21000, 0x22000, 0, PROT_READ | PROT_EXEC, "");

  MemoryFake* fake_memory = new MemoryFake;
  std::shared_ptr<Memory> mem(fake_memory);
  Elf32_Ehdr ehdr;
  TestInitEhdr(&ehdr, ELFCLASS32, EM_ARM);
  Elf32_Shdr shdr = {};
  shdr.sh_type = SHT_NULL;
  ehdr.e_shnum = 1;
  ehdr.e_shoff = 0x200;
  ehdr.e_shentsize = sizeof(shdr);
  fake_memory->SetMemory(0x20000, &ehdr, sizeof(ehdr));
  fake_memory->SetMemory(0x20200, &shdr, sizeof(shdr));
  fake_memory->SetMemory(0x21000, &ehdr, sizeof(ehdr));
  fake_memory->SetMemory(0x21200, &shdr, sizeof(shdr));

  Elf* elf1 = map_info1->GetElf(mem, ARCH_ARM);
  ASSERT_TRUE(elf1->valid());
  Elf* elf2 = map_info2->GetElf(mem, ARCH_ARM);
  ASSERT_TRUE(elf2->valid());
  EXPECT_NE(elf1, elf2);
}

// Verify direct calls to CacheAdd and CacheGet with edge cases (empty name, null elf, offsets not
// in cache).
TEST_F(ElfCacheTest, direct_cache_add_get_edge_cases) {
  // Populate cache for "liboffset.so" at offset 0x1000 before acquiring lock.
  auto map_cached = MapInfo::Create(0x4000, 0x5000, 0x1000, PROT_READ, "liboffset.so");
  MemoryFake* fake_memory = new MemoryFake;
  std::shared_ptr<Memory> mem(fake_memory);
  Elf32_Ehdr ehdr;
  TestInitEhdr(&ehdr, ELFCLASS32, EM_ARM);
  Elf32_Shdr shdr = {};
  shdr.sh_type = SHT_NULL;
  ehdr.e_shnum = 1;
  ehdr.e_shoff = 0x200;
  ehdr.e_shentsize = sizeof(shdr);
  fake_memory->SetMemory(0x4000, &ehdr, sizeof(ehdr));
  fake_memory->SetMemory(0x4200, &shdr, sizeof(shdr));
  Elf* elf = map_cached->GetElf(mem, ARCH_ARM);
  ASSERT_TRUE(elf->valid());

  Elf::ScopedCacheLock lock;

  // 1. Direct CacheAdd with empty name -> should early return without caching.
  auto map_empty_name = MapInfo::Create(0x1000, 0x2000, 0, PROT_READ, "");
  Elf::CacheAdd(*map_empty_name);
  EXPECT_FALSE(Elf::CacheGet(*map_empty_name));

  // 2. Direct CacheAdd with null elf() -> should early return without caching.
  auto map_null_elf = MapInfo::Create(0x2000, 0x3000, 0, PROT_READ, "libnull.so");
  ASSERT_EQ(nullptr, map_null_elf->elf());
  Elf::CacheAdd(*map_null_elf);
  EXPECT_FALSE(Elf::CacheGet(*map_null_elf));

  // 3. Direct CacheGet with empty name -> returns false immediately.
  EXPECT_FALSE(Elf::CacheGet(*map_empty_name));

  // 4. Direct CacheGet with name not in cache -> returns false.
  auto map_not_cached = MapInfo::Create(0x3000, 0x4000, 0, PROT_READ, "libnot_cached.so");
  EXPECT_FALSE(Elf::CacheGet(*map_not_cached));

  // 5. Direct CacheGet with name in cache but non-zero offset not found and no prev read-only map.
  // Try to look up offset 0x2000 for "liboffset.so" without a previous read-only map.
  auto map_offset_not_found = MapInfo::Create(0x6000, 0x7000, 0x2000, PROT_READ, "liboffset.so");
  EXPECT_FALSE(Elf::CacheGet(*map_offset_not_found));

  // 6. Direct CacheGet with name in cache, offset not found, prev read-only map exists but prev
  // offset also not in cache.
  auto prev_map = MapInfo::Create(0x7000, 0x8000, 0x3000, PROT_READ, "liboffset.so");
  auto curr_map =
      MapInfo::Create(prev_map, 0x8000, 0x9000, 0x4000, PROT_READ | PROT_EXEC, "liboffset.so");
  EXPECT_FALSE(Elf::CacheGet(*curr_map));
}

}  // namespace unwindstack
