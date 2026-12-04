#pragma once
#include <array>
#include <cstdint>
namespace fpm {
// Values are Win32 virtual keys, including VK_GAMEPAD_* from TitleHook.
struct Buttons {
    std::array<bool, 256> held{};
    std::array<bool, 256> previous{};
    bool previousMenuChord = false, previousCameraChord = false;
    bool down(unsigned key) const { return key < held.size() && held[key]; }
    bool edge(unsigned key) const { return down(key) && !previous[key]; }
    struct Actions { bool menu, camera, up, down, left, right, select, back, stop, save; };
    Actions poll() {
        bool mc = (down(0xd1) && down(0xd2)) || // click both sticks (L3 + R3)
            (down(0xc8) && down(0xc7) && down(0xd0)); // legacy LB + RB + View
        bool cc = down(0xd2) && down(0xce); // R3 + D-pad right
        Actions a{
            edge(0x75) || (mc && !previousMenuChord), // F6
            edge(0x77) || (cc && !previousCameraChord && !mc), // F8
            edge(0x26) || edge(0x68) || edge(0xcb),
            edge(0x28) || edge(0x62) || edge(0xcc),
            edge(0x25) || edge(0x64) || edge(0xcd),
            (edge(0x27) || edge(0x66) || edge(0xce)) && !cc,
            edge(0x0d) || edge(0x65) || edge(0xc3),
            edge(0x1b) || edge(0x60) || edge(0xc4),
            edge(0x79), edge(0x78) // F10, F9
        };
        previous = held; previousMenuChord = mc; previousCameraChord = cc;
        return a;
    }
};
}
