#include "natives.h"
#include "camera.hpp"
#include "controls.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

static_assert(VK_GAMEPAD_A == 0xc3 && VK_GAMEPAD_B == 0xc4 &&
    VK_GAMEPAD_LEFT_SHOULDER == 0xc8 && VK_GAMEPAD_RIGHT_SHOULDER == 0xc7 &&
    VK_GAMEPAD_DPAD_RIGHT == 0xce && VK_GAMEPAD_RIGHT_THUMBSTICK_BUTTON == 0xd2 &&
    VK_GAMEPAD_LEFT_THUMBSTICK_BUTTON == 0xd1);

namespace {
class NativeGame final : public fpm::Game {
public:
    Ped player() override { return PLAYER::PLAYER_PED_ID(); }
    bool exists(Entity e) override { return ENTITY::DOES_ENTITY_EXIST(e) != FALSE; }
    bool available(Ped p) override {
        return PLAYER::IS_PLAYER_PLAYING(PLAYER::GET_PLAYER_INDEX()) &&
            !PED::IS_PED_DEAD_OR_DYING(p, TRUE) && !CAM::IS_CINEMATIC_CAM_RENDERING();
    }
    bool gameplayCamera() override { return CAM::IS_GAMEPLAY_CAM_RENDERING() != FALSE; }
    bool aiming() override { return CAM::IS_AIM_CAM_ACTIVE() != FALSE; }
    Vector3 position(Ped p) override { return ENTITY::GET_ENTITY_COORDS(p, FALSE); }
    bool head(Ped p, Vector3& out) override {
        int index = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(fpm::hash("SKEL_Head")));
        if (index < 0) return false;
        out = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, index);
        return true;
    }
    Vector3 rotation() override { return CAM::GET_GAMEPLAY_CAM_ROT(2); }
    float gameplayFov() override { return CAM::GET_GAMEPLAY_CAM_FOV(); }
    float look(bool vertical) override {
        return PAD::GET_CONTROL_NORMAL(0, vertical ? 0xD2047988u : 0xA987235Fu);
    }
    int createCamera() override {
        int cam = CAM::CREATE_CAMERA(fpm::hash("DEFAULT_SCRIPTED_CAMERA"), FALSE);
        return CAM::DOES_CAM_EXIST(cam) ? cam : -1;
    }
    void updateCamera(int c, Vector3 p, Vector3 r, float fov, float nearClip) override {
        CAM::SET_CAM_COORD(c, p, FALSE);
        CAM::SET_CAM_ROT(c, r, 2, TRUE);
        CAM::SET_CAM_FOV(c, fov);
        CAM::SET_CAM_NEAR_CLIP(c, nearClip);
    }
    void renderCamera(int c, bool on) override {
        if (on) CAM::SET_CAM_ACTIVE(c, TRUE);
        if (on || CAM::IS_CAM_RENDERING(c))
            CAM::RENDER_SCRIPT_CAMS(on, FALSE, 0, TRUE, FALSE, 0);
        if (!on) CAM::SET_CAM_ACTIVE(c, FALSE);
    }
    void destroyCamera(int c) override {
        if (CAM::DOES_CAM_EXIST(c)) CAM::DESTROY_CAM(c, FALSE);
    }
    bool visible(Ped p) override { return ENTITY::IS_ENTITY_VISIBLE(p) != FALSE; }
    void setVisible(Ped p, bool on) override { ENTITY::SET_ENTITY_VISIBLE(p, on); }
} game;
fpm::Camera camera;
fpm::Settings settings;
fpm::Buttons buttons;
HMODULE self;
bool menuOpen = false, stopped = false, supported = false;
int selected = 0;
constexpr int rowCount = 14;
std::wstring ini;

void notify(const char* message) { showNotification(message); logLine(message); }
float readFloat(const wchar_t* name, float fallback) {
    wchar_t value[64];
    GetPrivateProfileStringW(L"Camera", name, L"", value, 64, ini.c_str());
    if (!value[0]) return fallback;
    wchar_t* end = nullptr;
    float result = std::wcstof(value, &end);
    return end != value && *end == 0 ? result : fallback;
}
void loadSettings() {
    wchar_t path[32768];
    DWORD length = GetModuleFileNameW(self, path, 32768);
    if (!length || length >= 32768) return;
    ini = (std::filesystem::path(path).parent_path() / L"TitleMenu.ini").wstring();
    settings.fov = readFloat(L"FovDegrees", 80);
    settings.aimFov = readFloat(L"AimFovDegrees", 65);
    settings.nearClip = readFloat(L"NearClip", .10f);
    settings.height = readFloat(L"FallbackEyeHeight", .65f);
    settings.forward = readFloat(L"ForwardOffset", .12f);
    settings.lookSpeed = readFloat(L"DirectLookSpeed", 2.4f);
    settings.hideBody = GetPrivateProfileIntW(L"Camera", L"HideBody", 0, ini.c_str()) != 0;
    settings.keepFirstPersonAiming = GetPrivateProfileIntW(L"Camera", L"KeepFirstPersonAiming", 1, ini.c_str()) != 0;
    settings.directLook = GetPrivateProfileIntW(L"Camera", L"DirectLook", 0, ini.c_str()) != 0;
    settings.invertY = GetPrivateProfileIntW(L"Camera", L"InvertDirectLookY", 0, ini.c_str()) != 0;
    settings.clamp();
}
void saveSettings() {
    bool ok = true;
    auto write = [&](const wchar_t* name, float value) {
        wchar_t text[64]; swprintf_s(text, L"%.4f", static_cast<double>(value));
        if (!WritePrivateProfileStringW(L"Camera", name, text, ini.c_str())) ok = false;
    };
    write(L"FovDegrees", settings.fov); write(L"FallbackEyeHeight", settings.height);
    write(L"AimFovDegrees", settings.aimFov); write(L"NearClip", settings.nearClip);
    write(L"ForwardOffset", settings.forward); write(L"DirectLookSpeed", settings.lookSpeed);
    write(L"HideBody", settings.hideBody ? 1.f : 0.f);
    write(L"KeepFirstPersonAiming", settings.keepFirstPersonAiming ? 1.f : 0.f);
    write(L"DirectLook", settings.directLook ? 1.f : 0.f);
    write(L"InvertDirectLookY", settings.invertY ? 1.f : 0.f);
    notify(ok ? "Camera settings saved" : "Cannot save settings; check folder permissions");
}
void toggleCamera() {
    if (!supported) { notify("This game build is unsupported; first person is disabled"); return; }
    camera.requested = !camera.requested;
    notify(camera.requested ? "First person ON. Click both sticks (L3 + R3) for the menu." : "Third person restored");
}
void stop() {
    camera.stop(game);
    menuOpen = false;
    stopped = true;
    notify("TitleMenu stopped. Insert reloads it; restarting also removes hooks.");
}
void change(int direction, bool activate) {
    switch (selected) {
    case 0: toggleCamera(); break;
    case 1: settings.fov += 5.f * static_cast<float>(direction); break;
    case 2: settings.aimFov += 5.f * static_cast<float>(direction); break;
    case 3: settings.height += .05f * static_cast<float>(direction); break;
    case 4: settings.forward += .01f * static_cast<float>(direction); break;
    case 5: settings.nearClip += .01f * static_cast<float>(direction); break;
    case 6: settings.hideBody = !settings.hideBody; break;
    case 7: settings.keepFirstPersonAiming = !settings.keepFirstPersonAiming; break;
    case 8: settings.directLook = !settings.directLook; break;
    case 9: settings.lookSpeed += .2f * static_cast<float>(direction); break;
    case 10: settings.invertY = !settings.invertY; break;
    case 11: if (activate) saveSettings(); break;
    case 12: if (activate) { camera.stop(game); notify("Third person restored"); } break;
    case 13: if (activate) stop(); break;
    }
    settings.clamp();
}
void drawMenu() {
    char rows[rowCount][112]{};
    snprintf(rows[0], sizeof(rows[0]), "First person             %s", camera.requested ? "ON" : "OFF");
    snprintf(rows[1], sizeof(rows[1]), "Field of view            %.0f degrees", settings.fov);
    snprintf(rows[2], sizeof(rows[2]), "Aiming field of view     %.0f degrees", settings.aimFov);
    snprintf(rows[3], sizeof(rows[3]), "Fallback eye height      %.2f m", settings.height);
    snprintf(rows[4], sizeof(rows[4]), "Forward offset           %.2f m", settings.forward);
    snprintf(rows[5], sizeof(rows[5]), "Near clipping distance   %.2f m", settings.nearClip);
    snprintf(rows[6], sizeof(rows[6]), "Show body + hands        %s", settings.hideBody ? "OFF" : "ON");
    snprintf(rows[7], sizeof(rows[7]), "Stay first person aiming %s", settings.keepFirstPersonAiming ? "ON" : "OFF");
    snprintf(rows[8], sizeof(rows[8]), "Look source              %s", settings.directLook ? "Direct input" : "Game camera");
    snprintf(rows[9], sizeof(rows[9]), "Direct look speed        %.1f", settings.lookSpeed);
    snprintf(rows[10], sizeof(rows[10]), "Invert direct look Y     %s", settings.invertY ? "YES" : "NO");
    snprintf(rows[11], sizeof(rows[11]), "Save settings");
    snprintf(rows[12], sizeof(rows[12]), "Restore third person");
    snprintf(rows[13], sizeof(rows[13]), "Stop mod for this session");
    drawRect(.045f, .07f, .44f, .775f, 0x101822F2);
    drawRect(.045f, .07f, .44f, .065f, 0x18C9ACFF);
    drawText("TITLEMENU / THE TITLE", .061f, .085f, .025f, 0x071B21FF, 0);
    drawText("Body + aim update  |  L3 + R3 / F6: menu", .061f, .145f, .015f, 0xA1B3C5FF, 0);
    for (int i = 0; i < rowCount; ++i) {
        float y = .19f + static_cast<float>(i) * .033f;
        if (i == selected) drawRect(.052f, y-.003f, .425f, .032f, 0x274551FF);
        drawText(rows[i], .063f, y, .018f, i == selected ? 0x72FFE4FF : 0xE2EAF2FF, 0);
    }
    drawText(supported ? camera.status : "Unsupported build: camera locked", .061f, .672f, .017f,
        supported ? 0x72FFE4FF : 0xFF9A72FF, 0);
    drawText("D-pad / arrows: move + adjust    A / Enter: select", .061f, .713f, .014f, 0xB0BECFFF, 0);
    drawText("B / Esc: close    F8 / R3 + Right: camera", .061f, .743f, .014f, 0xB0BECFFF, 0);
    drawText("Click both sticks (L3 + R3) to open / close", .061f, .773f, .014f, 0xB0BECFFF, 0);
    drawText("F10: restore + stop    F9: save settings", .061f, .803f, .014f, 0xB0BECFFF, 0);
}
void keyboard(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL, BOOL up) {
    if (key < buttons.held.size()) buttons.held[key] = !up;
}
void scriptMain() {
    loadSettings();
    supported = getGameVersion() == fpm::supportedBuild;
    // Check every binding used by the camera, including optional direct look.
    const uint64_t required[] = {
        0x15B993B9A8320786ull, 0x2802AEBAB1981F49ull, 0x89B028FBEAC52BA8ull,
        0x9EC7FF3778D6A435ull, 0x1B6BD1B0CCD7EE98ull, 0x611B6219061182BEull,
        0xF52878E69C20597Eull, 0x77262BD6D89991A6ull, 0x8D59EC9B56DBFD7Dull,
        0xA7D6A859FDAD2D4Aull, 0x311391AF095691A5ull, 0xB7CB1BED799F158Eull,
        0x3AC92C60BBEA0759ull, 0x46F61F889670BA90ull, 0xCE552407408387F8ull,
        0xD1F0E9882BD42914ull, 0x7736AFC7CCE82124ull, 0x3893EDB145357016ull,
        0xCB97E35A7D305AF1ull, 0x805BFB3500369134ull, 0x37B27ED0E86B4B03ull,
        0xACD84A9C13C36472ull, 0x93551A734004CA67ull,
        0x26A8372BB81C7A4Full, 0x6C660BB25792A0F9ull, 0x6471F11FF69D8A77ull
    };
    for (auto id : required) if (!nativeExists(id)) supported = false;
    notify(supported ? "Body/aim update ready: click BOTH sticks (L3 + R3) or F6 for the menu. F8: camera." :
        "TitleMenu: unsupported build or missing natives. Camera is disabled.");
    ULONGLONG last = GetTickCount64();
    for (;;) {
        ULONGLONG now = GetTickCount64();
        float dt = static_cast<float>(now-last) / 1000.f; last = now;
        auto action = buttons.poll();
        if (!stopped) {
            if (action.stop) stop();
            if (!stopped) {
                if (action.menu) {
                    menuOpen = !menuOpen;
                    logLine(menuOpen ? "TitleMenu opened" : "TitleMenu closed");
                }
                if (action.camera) toggleCamera();
                if (action.save) saveSettings();
                if (menuOpen) {
                    blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
                    if (action.back) menuOpen = false;
                    if (action.up) selected = (selected + rowCount-1) % rowCount;
                    if (action.down) selected = (selected + 1) % rowCount;
                    if (action.left) change(-1, false);
                    if (action.right || action.select) change(1, action.select);
                    if (menuOpen) drawMenu();
                }
                if (buttons.down(VK_GAMEPAD_RIGHT_THUMBSTICK_BUTTON) && buttons.down(VK_GAMEPAD_DPAD_RIGHT))
                    blockGameInput(VH_BLOCK_PAD_NAV);
                if (supported) camera.tick(game, settings, dt, menuOpen);
            }
        }
        WAIT(0);
    }
}
}
// Invoked by our bundled TitleHook on its script tick, before unloading fibers.
extern "C" __declspec(dllexport) void TitleHookPluginShutdown() { camera.stop(game); }
BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = module;
        DisableThreadLibraryCalls(module);
        keyboardHandlerRegister(keyboard);
        scriptRegister(module, scriptMain);
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(keyboard);
        scriptUnregister(module);
    }
    return TRUE;
}
