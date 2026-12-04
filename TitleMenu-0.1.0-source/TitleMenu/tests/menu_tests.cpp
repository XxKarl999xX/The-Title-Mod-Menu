#include "camera.hpp"
#include "controls.hpp"
#include <cstdio>
#include <limits>
#include <vector>

namespace {
int failures = 0;
void check(bool value, const char* text) {
    if (!value) { ++failures; std::printf("FAIL: %s\n", text); }
}
struct Fake final : fpm::Game {
    Ped ped{1,1};
    bool alive = true, playing = true, aim = false, gameplay = true, creationFails = false;
    bool body = true, boneValid = true;
    int created = 0, destroyed = 0, enabled = 0, disabled = 0;
    float lastFov = 0, lastNearClip = 0, fov = 1.2f;
    Vector3 pos{100,200,30}, bone{100,200,30.7f}, rot{0,0,.4f}, lastRot{}, lastPos{};
    std::vector<std::pair<Ped,bool>> visibility;
    Ped player() override { return ped; }
    bool exists(Entity e) override { return alive && e.valid(); }
    bool available(Ped) override { return playing; }
    bool gameplayCamera() override { return gameplay; }
    bool aiming() override { return aim; }
    Vector3 position(Ped) override { return pos; }
    bool head(Ped, Vector3& out) override { out = bone; return boneValid; }
    Vector3 rotation() override { return rot; }
    float gameplayFov() override { return fov; }
    float look(bool) override { return 1; }
    int createCamera() override { ++created; return creationFails ? -1 : 7; }
    void updateCamera(int, Vector3 p, Vector3 r, float f, float clip) override {
        lastPos=p; lastRot=r; lastFov=f; lastNearClip=clip;
    }
    void renderCamera(int, bool on) override { if (on) ++enabled; else ++disabled; }
    void destroyCamera(int) override { ++destroyed; }
    bool visible(Ped) override { return body; }
    void setVisible(Ped p, bool on) override { body=on; visibility.push_back({p,on}); }
};
void cameraCases() {
    fpm::Settings s;
    check(!s.hideBody && s.keepFirstPersonAiming, "default keeps body visible and first person while aiming");
    s.hideBody = true;
    s.keepFirstPersonAiming = false;
    Fake g; fpm::Camera c; c.requested = true;
    c.tick(g,s,.016f,false); c.tick(g,s,.016f,false);
    check(c.active() && g.created==1 && g.enabled==1 && !g.body, "enable once and hide body");
    check(std::abs(g.lastFov-80*fpm::pi/180)<.001f, "convert degree setting to radians");
    c.stop(g); c.stop(g);
    check(!c.active() && !c.requested && g.destroyed==1 && g.disabled==1 && g.body, "stop is idempotent and restores visibility");
    g.body=false; c.requested=true; c.tick(g,s,.016f,false); c.stop(g);
    check(!g.body, "preserve initially invisible player");
    g.body=true; c.requested=true; c.tick(g,s,.016f,false); g.aim=true; c.tick(g,s,.016f,false);
    check(!c.active() && c.requested && g.body, "aiming suspends camera and restores actor");
    g.aim=false; c.tick(g,s,.016f,false);
    check(c.active(), "resume after aiming");
    Ped old=g.ped; g.ped={2,2}; c.tick(g,s,.016f,false);
    check(g.visibility[g.visibility.size()-2].first==old && g.visibility[g.visibility.size()-2].second,
        "protagonist change restores old actor first");
    s.hideBody=false; c.tick(g,s,.016f,false); check(g.body, "turning off body hiding restores immediately");
    c.stop(g); g.gameplay=false; c.requested=true; int before=g.created; c.tick(g,s,.016f,false);
    check(!c.active() && g.created==before, "do not take over a cutscene or another scripted camera");
    g.gameplay=true; g.boneValid=false; s.forward=0; c.tick(g,s,.016f,false);
    check(std::abs(g.lastPos.z-g.pos.z-s.height)<.001f, "missing bone uses configurable eye offset");
    g.alive=false; c.tick(g,s,.016f,false); check(!c.active(), "player disappearance destroys camera");
    g.alive=true; g.creationFails=true; c.tick(g,s,.016f,false);
    check(!c.active() && !c.requested, "creation failure disables request");
    g.creationFails=false; g.fov=65; c.requested=true; c.tick(g,s,.016f,false);
    check(g.lastFov==80, "degree-based camera API preserves degrees");
    g.pos.x=std::numeric_limits<float>::quiet_NaN(); c.tick(g,s,.016f,false);
    check(!c.active() && !c.requested, "invalid coordinates return to third person");
    g.pos.x=100; s.directLook=true; c.requested=true; c.tick(g,s,30,false);
    check(std::abs(g.lastRot.z-g.rot.z)<=.25f, "clamp direct-look step after a long frame");
    Vector3 previous=g.lastRot; c.tick(g,s,.1f,true);
    check(g.lastRot.x==previous.x && g.lastRot.z==previous.z, "menu freezes direct look");
    c.stop(g);
    s.hideBody=false; s.keepFirstPersonAiming=true; s.directLook=true;
    g.aim=true; c.requested=true; int aimCreated=g.created, aimDestroyed=g.destroyed;
    c.tick(g,s,.016f,false); c.tick(g,s,.016f,false);
    check(c.active() && g.created==aimCreated+1 && g.destroyed==aimDestroyed,
        "aiming keeps one first-person camera instead of falling back to third person");
    check(g.body && g.lastRot.z==g.rot.z && g.lastRot.x==g.rot.x,
        "aiming keeps body visible and follows the game weapon direction even in direct-look mode");
    check(g.lastFov==s.aimFov && g.lastNearClip==s.nearClip, "aim FOV and near clip are applied");
    g.aim=false; c.tick(g,s,.016f,false);
    check(c.active() && g.created==aimCreated+1 && g.lastFov==s.fov,
        "releasing aim preserves camera and restores normal FOV");
    c.stop(g);
    s.directLook=false; g.rot.x=-.8f; s.forward=.12f; c.requested=true;
    c.tick(g,s,.016f,false);
    check(g.lastPos.z < g.bone.z, "pitched forward offset moves the eye out of the head when looking down");
    c.stop(g);
    s.fov=std::numeric_limits<float>::infinity(); s.height=-9; s.forward=200; s.clamp();
    check(s.fov==80 && s.height==.2f && s.forward==.35f, "invalid settings are bounded");
}
void controlsCases() {
    fpm::Buttons b;
    b.held[0xc8]=true; b.held[0xc7]=true; b.held[0xd0]=true;
    check(b.poll().menu, "controller menu chord opens");
    check(!b.poll().menu, "holding menu chord does not repeat");
    b.held[0xd0]=false; b.poll(); b.held[0xd0]=true;
    check(b.poll().menu, "menu chord re-arms after release");
    b={}; b.held[0xd2]=true; b.held[0xce]=true; auto a=b.poll();
    check(a.camera && !a.right, "camera chord fires without menu-value edit");
    check(!b.poll().camera, "holding camera chord does not flicker");
    b={}; b.held[0x75]=true; b.held[0x77]=true; b.held[0x0d]=true; a=b.poll();
    check(a.menu && a.camera && a.select, "keyboard menu, camera and select");
    b={}; b.held[0xc3]=true; a=b.poll(); check(a.select && !a.menu, "Xbox A selects");
    b={}; b.held[0xc4]=true; check(b.poll().back, "Xbox B closes");
    b={}; b.held[0xd1]=true; b.held[0xd2]=true;
    check(b.poll().menu && !b.poll().menu, "both stick clicks open the menu once while held");
    b.held[0xd1]=false; b.poll(); b.held[0xd1]=true;
    check(b.poll().menu, "both-stick menu chord re-arms after release");
    b={}; b.held[0xd1]=true; b.held[0xd2]=true; b.held[0xce]=true; a=b.poll();
    check(a.menu && !a.camera && !a.right, "menu chord takes priority over camera chord and menu editing");
}
}
int main() {
    cameraCases(); controlsCases();
    std::printf("%s: camera lifecycle, restoration, settings and controller/keyboard input\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}
