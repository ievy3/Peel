# Peel r35net development build

Use the two r35net cores together with the r29 Mesa driver. The three paths
and expected hashes are in SHA256SUMS. The state/build-core.sh script applies
core-r35net.patch in core/src after the r34 patches and before the dynamic
build diverges. The patch adds the room, image camera and amiibo APIs.

The app checks the live room phase before loading a state. This pair does
not include a second check inside peel_state_v1. The app also gates discovery
when wireless is disabled. Validate both builds on hardware before release.
