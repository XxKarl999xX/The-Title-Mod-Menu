# Validation

## Neutral terminology

Source files, paths, compiled release binaries and ZIP contents are checked
for excluded product/project names. Public wording uses The Title. Required
third-party attribution is preserved with creator credits and stable source
references.

## Privacy

Release files are checked against local user, machine and Git identity values,
and scanned for personal home paths, absolute local paths, IP/MAC addresses,
contact details and credential formats. The only email in project setup
instructions is a generic project placeholder. Source ZIPs exclude `.git`;
runtime ZIPs exclude logs, command files, dumps and debug symbols. Archive
timestamps are fixed and PE timestamps are content-derived. Local Git author
configuration uses a project pseudonym.

## Functional checks

The earlier camera implementation was reported to attach successfully and
provide basic first person and controller toggling in The Title. The body
and aiming update keeps the existing character model visible and retains
the camera during aiming; its visual behavior still needs gameplay review.

Automated checks cover camera lifetime, actor visibility restoration,
aim/release continuity, aiming field of view, near clip, direct-look aim
direction, invalid settings, missing bones, keyboard/controller shortcuts,
held-button debounce and input-hook activation ordering.

The neutral distribution additionally tests PE identity matching, malformed
header rejection, and actual host/plugin import loading and cleanup. Read-only
target discovery is checked against an available compatible instance.

Build and offline checks do not establish correct weapon sights alignment,
scoped optics, animation handling, vehicle interiors or camera collision.
The neutral host names require a fresh session of The Title when replacing
an older host build.
