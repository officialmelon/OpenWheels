#pragma once
// ONLINE (PC addition): the browser replay key byte <-> the mobile control byte. Engine-free so the
// unit tests can check it (tests/unit/test_replay_keys.cpp).
//
// Flash byte, from the most significant bit: left, right, up, down, space, shift, ctrl, z (eject).
// Mobile byte: 0x01 forward, 0x02 back, 0x04 / 0x08 the two lean buttons, 0x10 space, 0x20 shift,
// 0x40 ctrl, 0x80 eject.
//
// The two lean bits change sides with the layout. Riding, 0x04 is lean forward (right button) and
// 0x08 lean back (left). Ejected, 0x04 is the arch pose on the LEFT and 0x08 the push-up pose on
// the right, which is what the left / right keys press live (input/ControlBridge.cpp, issue #24).
// So a browser replay's left key is 0x08 while riding but 0x04 while ejected (issue #56: replays
// from the site had the crawl controls swapped).

#include <cstdint>

namespace online {
namespace replays {

inline uint8_t flashToMobile(uint8_t f, bool ejected = false) {
    uint8_t m = 0;
    if (f & 0x80) m |= ejected ? 0x04 : 0x08;  // left:  lean back / arch
    if (f & 0x40) m |= ejected ? 0x08 : 0x04;  // right: lean forward / push-up
    if (f & 0x20) m |= 0x01;  // up    -> forward
    if (f & 0x10) m |= 0x02;  // down  -> back
    if (f & 0x08) m |= 0x10;  // space
    if (f & 0x04) m |= 0x20;  // shift
    if (f & 0x02) m |= 0x40;  // ctrl
    if (f & 0x01) m |= 0x80;  // z (eject)
    return m;
}

inline uint8_t mobileToFlash(uint8_t m, bool ejected = false) {
    uint8_t f = 0;
    if (m & 0x08) f |= ejected ? 0x40 : 0x80;
    if (m & 0x04) f |= ejected ? 0x80 : 0x40;
    if (m & 0x01) f |= 0x20;
    if (m & 0x02) f |= 0x10;
    if (m & 0x10) f |= 0x08;
    if (m & 0x20) f |= 0x04;
    if (m & 0x40) f |= 0x02;
    if (m & 0x80) f |= 0x01;
    return f;
}

}  // namespace replays
}  // namespace online
