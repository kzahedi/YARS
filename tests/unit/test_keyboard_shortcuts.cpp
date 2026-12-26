#include <gtest/gtest.h>
#include <yars/configuration/container/KeyboardShortcuts.h>

// The numbers of SDL for arrow right, left, down and up.
static const int ARROWS[] = {0x4000004F, 0x40000050, 0x40000051, 0x40000052};

TEST(KeyboardShortcutsTest, LettersAreFound)
{
  KeyboardShortcuts keys;
  keys.process();
  ASSERT_NE(nullptr, keys.get(false, false, false, 'r'));
  EXPECT_EQ(YarsKeyFunction::Realtime, keys.get(false, false, false, 'r')->id);
  EXPECT_EQ(YarsKeyFunction::Reset, keys.get(false, true, false, 'r')->id);
  EXPECT_EQ(YarsKeyFunction::OnScreenDisplay_FramesPerSecond, keys.get(false, true, false, 'f')->id);
}

TEST(KeyboardShortcutsTest, ArrowKeysAreNoLetters)
{
  KeyboardShortcuts keys;
  keys.process();
  for (int key : ARROWS)
    EXPECT_EQ(nullptr, keys.get(false, false, false, key));
}
