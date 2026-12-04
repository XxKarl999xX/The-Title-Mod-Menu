#pragma once
#include "types.h"
#include "title_profile.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace fpm {
constexpr uint32_t supportedBuild = title_profile::timestamp;
constexpr float pi = 3.14159265358979323846f;
constexpr uint32_t hash(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) {
        unsigned char c = static_cast<unsigned char>(*s);
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        h += c; h += h << 10; h ^= h >> 6;
    }
    h += h << 3; h ^= h >> 11; h += h << 15;
    return h;
}
struct Settings {
    float fov = 80, aimFov = 65, nearClip = .10f;
    float height = .65f, forward = .12f, lookSpeed = 2.4f;
    bool hideBody = false, keepFirstPersonAiming = true;
    bool directLook = false, invertY = false;
    void clamp() {
        auto bound = [](float v, float lo, float hi, float fallback) {
            return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
        };
        fov = bound(fov, 50, 110, 80);
        aimFov = bound(aimFov, 30, 100, 65);
        nearClip = bound(nearClip, .04f, .25f, .10f);
        height = bound(height, .2f, 1.8f, .65f);
        forward = bound(forward, 0, .35f, .12f);
        lookSpeed = bound(lookSpeed, .2f, 6, 2.4f);
    }
};
inline bool finite(Vector3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
struct Game {
    virtual ~Game() = default;
    virtual Ped player() = 0;
    virtual bool exists(Entity) = 0;
    virtual bool available(Ped) = 0;
    virtual bool gameplayCamera() = 0;
    virtual bool aiming() = 0;
    virtual Vector3 position(Ped) = 0;
    virtual bool head(Ped, Vector3&) = 0;
    virtual Vector3 rotation() = 0;
    virtual float gameplayFov() = 0;
    virtual float look(bool vertical) = 0;
    virtual int createCamera() = 0;
    virtual void updateCamera(int, Vector3, Vector3, float fov, float nearClip) = 0;
    virtual void renderCamera(int, bool) = 0;
    virtual void destroyCamera(int) = 0;
    virtual bool visible(Ped) = 0;
    virtual void setVisible(Ped, bool) = 0;
};
class Camera {
    int cam_ = -1;
    Ped owner_{};
    bool visibilitySaved_ = false, originalVisibility_ = true;
    Vector3 rotation_{};
    bool radiansFov_ = true;
public:
    bool requested = false;
    const char* status = "Third person";
    bool active() const { return cam_ != -1; }
    void restoreBody(Game& game) {
        if (visibilitySaved_ && game.exists(owner_)) game.setVisible(owner_, originalVisibility_);
        visibilitySaved_ = false;
    }
    void release(Game& game) {
        if (active()) {
            game.renderCamera(cam_, false);
            game.destroyCamera(cam_);
            cam_ = -1;
        }
        restoreBody(game);
        owner_ = {};
    }
    void stop(Game& game) {
        requested = false;
        release(game);
        status = "Third person";
    }
    void tick(Game& game, Settings settings, float seconds, bool menuOpen) {
        settings.clamp();
        if (!requested) { release(game); status = "Third person"; return; }
        Ped ped = game.player();
        if (!ped.valid() || !game.exists(ped) || !game.available(ped)) {
            release(game); status = "Waiting for the player"; return;
        }
        bool aiming = game.aiming();
        if (aiming && !settings.keepFirstPersonAiming) {
            release(game); status = "Game aiming camera"; return;
        }
        if (active() && ped != owner_) release(game);
        if (!active() && !game.gameplayCamera()) {
            status = "Waiting for the gameplay camera"; return;
        }
        Vector3 origin = game.position(ped), eye{};
        if (!finite(origin)) { stop(game); status = "Invalid player position"; return; }
        bool bone = game.head(ped, eye) && finite(eye);
        float distance2 = (eye.x-origin.x)*(eye.x-origin.x) + (eye.y-origin.y)*(eye.y-origin.y);
        if (!bone || eye.z-origin.z < .15f || eye.z-origin.z > 2.1f || distance2 > 4) {
            eye = origin; eye.z += settings.height;
        }
        Vector3 rot = game.rotation();
        if (!finite(rot)) { stop(game); status = "Invalid camera rotation"; return; }
        bool started = !active();
        if (started) {
            cam_ = game.createCamera();
            if (cam_ == -1) { requested = false; status = "Camera creation failed; see log"; return; }
            owner_ = ped;
            rotation_ = rot;
            float fov = game.gameplayFov();
            radiansFov_ = fov > 0 && fov <= pi;
        }
        // The game's aim camera drives weapon direction. Follow that rotation
        // while aiming even when independent direct-look mode is selected.
        if (settings.directLook && !aiming) {
            if (!menuOpen) {
                float dt = std::clamp(seconds, 0.f, .1f);
                float x = game.look(false), y = game.look(true);
                if (std::isfinite(x)) rotation_.z = std::remainder(rotation_.z - x * settings.lookSpeed * dt, 2*pi);
                if (std::isfinite(y)) rotation_.x = std::clamp(rotation_.x - y * settings.lookSpeed * dt *
                    (settings.invertY ? -1.f : 1.f), -1.35f, 1.35f);
                rotation_.y = 0;
            }
            rot = rotation_;
        } else {
            rotation_ = rot;
        }
        // Move along the complete view direction, including pitch, so looking
        // down does not move the camera back inside the character's head.
        float horizontal = std::cos(rot.x) * settings.forward;
        eye.x -= std::sin(rot.z) * horizontal;
        eye.y += std::cos(rot.z) * horizontal;
        eye.z += std::sin(rot.x) * settings.forward;
        float fov = aiming ? settings.aimFov : settings.fov;
        game.updateCamera(cam_, eye, rot, radiansFov_ ? fov * pi / 180.f : fov, settings.nearClip);
        if (settings.hideBody && !visibilitySaved_) {
            originalVisibility_ = game.visible(ped);
            visibilitySaved_ = true;
            game.setVisible(ped, false);
        } else if (!settings.hideBody) restoreBody(game);
        if (started) game.renderCamera(cam_, true);
        status = aiming ? "First-person aim (game model)" : "First person (experimental)";
    }
};
}
