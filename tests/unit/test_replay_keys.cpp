#include "check.h"
#include "online/replays/ReplayKeys.h"

using online::replays::flashToMobile;
using online::replays::mobileToFlash;

// Flash key bits (most significant first): left, right, up, down, space, shift, ctrl, z.
static const uint8_t kLeft = 0x80, kRight = 0x40;

TEST(replay_keys_riding) {
    CHECK_EQ(flashToMobile(kLeft), (uint8_t)0x08);   // lean back
    CHECK_EQ(flashToMobile(kRight), (uint8_t)0x04);  // lean forward
    CHECK_EQ(mobileToFlash(0x08), kLeft);
    CHECK_EQ(mobileToFlash(0x04), kRight);
}

// Issue #56: ejected, the left key is the left crawling pose (arch, 0x04), as it is live
// (input/ControlBridge.cpp, issue #24).
TEST(replay_keys_ejected) {
    CHECK_EQ(flashToMobile(kLeft, true), (uint8_t)0x04);
    CHECK_EQ(flashToMobile(kRight, true), (uint8_t)0x08);
    CHECK_EQ(mobileToFlash(0x04, true), kLeft);
    CHECK_EQ(mobileToFlash(0x08, true), kRight);
}

TEST(replay_keys_other_bits_and_round_trip) {
    for (int f = 0; f < 256; ++f) {
        for (int e = 0; e < 2; ++e) {
            CHECK_EQ(mobileToFlash(flashToMobile((uint8_t)f, e != 0), e != 0), (uint8_t)f);
            // Only the two lean bits depend on the layout.
            CHECK_EQ(flashToMobile((uint8_t)f, e != 0) & 0xF3, flashToMobile((uint8_t)f) & 0xF3);
        }
    }
}
