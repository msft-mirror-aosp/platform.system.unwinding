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

#include <unwindstack/SharedString.h>

#include <gtest/gtest.h>
#include <unordered_set>

namespace unwindstack {

TEST(SharedStringTest, constructors) {
  // Default
  SharedString s1;
  EXPECT_TRUE(s1.empty());
  EXPECT_EQ(0U, s1.size());
  EXPECT_STREQ("", s1.c_str());

  // const std::string&
  std::string str = "hello";
  SharedString s2(str);
  EXPECT_FALSE(s2.empty());
  EXPECT_EQ(5U, s2.size());
  EXPECT_STREQ("hello", s2.c_str());

  // std::string&&
  SharedString s3(std::string("world"));
  EXPECT_STREQ("world", s3.c_str());

  // std::string_view
  std::string_view sv = "view";
  SharedString s4(sv);
  EXPECT_STREQ("view", s4.c_str());

  std::string_view sv_empty("");
  SharedString s4_empty(sv_empty);
  EXPECT_TRUE(s4_empty.empty());

  // const char*
  SharedString s5("char");
  EXPECT_STREQ("char", s5.c_str());

  SharedString s6(nullptr);
  EXPECT_TRUE(s6.empty());
  EXPECT_STREQ("", s6.c_str());
  const char* null_char_ptr = nullptr;
  SharedString s5_null(null_char_ptr);
  EXPECT_TRUE(s5_null.empty());
  EXPECT_STREQ("", s5_null.c_str());

  SharedString s6_empty("");
  EXPECT_TRUE(s6_empty.empty());
  EXPECT_EQ(0U, s6_empty.size());
  EXPECT_STREQ("", s6_empty.c_str());

  // copy constructor
  SharedString s7(s2);
  EXPECT_STREQ("hello", s7.c_str());

  // move constructor
  SharedString s8(std::move(s7));
  EXPECT_STREQ("hello", s8.c_str());
  EXPECT_TRUE(s7.empty());
}

TEST(SharedStringTest, assignment) {
  SharedString s;

  // copy
  SharedString s2("test");
  s = s2;
  EXPECT_STREQ("test", s.c_str());

  // move
  s = std::move(s2);
  EXPECT_STREQ("test", s.c_str());
  EXPECT_TRUE(s2.empty());

  // const std::string&
  std::string str = "std::string";
  s = str;
  EXPECT_STREQ("std::string", s.c_str());
  std::string str_empty = "";
  s = str_empty;
  EXPECT_TRUE(s.empty());

  // std::string&&
  s = std::string("std::string&&");
  EXPECT_STREQ("std::string&&", s.c_str());

  // std::string_view
  std::string_view sv = "string_view";
  s = sv;
  EXPECT_STREQ("string_view", s.c_str());
  std::string_view sv_empty = "";
  s = sv_empty;
  EXPECT_TRUE(s.empty());

  // const char*
  s = "const char*";
  EXPECT_STREQ("const char*", s.c_str());
  const char* null_char_ptr = nullptr;
  s = null_char_ptr;
  EXPECT_TRUE(s.empty());

  s = nullptr;
  EXPECT_TRUE(s.empty());
}

TEST(SharedStringTest, clear) {
  SharedString s("hello");
  EXPECT_FALSE(s.empty());
  s.clear();
  EXPECT_TRUE(s.empty());
}

TEST(SharedStringTest, cast_to_string_view) {
  SharedString s("hello");
  std::string_view sv = s;
  EXPECT_EQ("hello", sv);

  SharedString empty_s;
  std::string_view empty_sv = empty_s;
  EXPECT_TRUE(empty_sv.empty());
}

TEST(SharedStringTest, cast_to_string_ref) {
  auto expect_string_ref = [](const std::string& ref) { EXPECT_EQ("hello", ref); };

  SharedString s("hello");
  expect_string_ref(s);

  SharedString empty_s;
  const std::string& ref = empty_s;
  EXPECT_EQ("", ref);
}

TEST(SharedStringTest, comparison_shared_string) {
  SharedString s1("hello");
  SharedString s2("hello");
  SharedString s3("world");
  SharedString s4;
  SharedString s5;

  EXPECT_TRUE(s1 == s2);
  EXPECT_FALSE(s1 == s3);
  EXPECT_TRUE(s4 == s5);
  EXPECT_FALSE(s1 == s4);

  EXPECT_TRUE((s1 <=> s2) == 0);
  EXPECT_TRUE((s1 <=> s3) < 0);
  EXPECT_TRUE((s3 <=> s1) > 0);
  EXPECT_TRUE((s1 <=> s4) > 0);
  EXPECT_TRUE((s4 <=> s1) < 0);
}

TEST(SharedStringTest, comparison_string_view) {
  SharedString s1("hello");
  std::string_view sv1("hello");
  std::string_view sv2("world");

  EXPECT_TRUE(s1 == sv1);
  EXPECT_FALSE(s1 == sv2);

  EXPECT_TRUE((s1 <=> sv1) == 0);
  EXPECT_TRUE((s1 <=> sv2) < 0);
}

TEST(SharedStringTest, comparison_std_string) {
  SharedString s1("hello");
  std::string str1("hello");
  std::string str2("world");

  EXPECT_TRUE(s1 == str1);
  EXPECT_FALSE(s1 == str2);
  EXPECT_TRUE(str1 == s1);
  EXPECT_FALSE(str2 == s1);

  EXPECT_TRUE((s1 <=> str1) == 0);
  EXPECT_TRUE((s1 <=> str2) < 0);
  EXPECT_TRUE((str1 <=> s1) == 0);
  EXPECT_TRUE((str2 <=> s1) > 0);
}

TEST(SharedStringTest, comparison_char_ptr) {
  SharedString s1("hello");

  EXPECT_TRUE(s1 == "hello");
  EXPECT_FALSE(s1 == "world");

  EXPECT_TRUE((s1 <=> "hello") == 0);
  EXPECT_TRUE((s1 <=> "world") < 0);
}

TEST(SharedStringTest, operator_plus) {
  SharedString s1("hello");
  std::string result = s1 + " world";
  EXPECT_EQ("hello world", result);

  result = "world " + s1;
  EXPECT_EQ("world hello", result);
}

TEST(SharedStringTest, hash) {
  SharedString s1("hello");
  SharedString s2("hello");
  SharedString s3("world");

  std::hash<SharedString> hasher;
  EXPECT_EQ(hasher(s1), hasher(s2));
  EXPECT_NE(hasher(s1), hasher(s3));

  std::unordered_set<SharedString> set;
  set.insert(s1);
  EXPECT_TRUE(set.find(s2) != set.end());
  EXPECT_TRUE(set.find(s3) == set.end());
}

}  // namespace unwindstack
