# Peel r34

Use the fixed and dynamic cores from the same build with the r29 Mesa driver.
Both changes are in [04-speed-audio.patch](../../../test-device/patches/core/04-speed-audio.patch) since v0.2.11. The standard
build ([state/build-core.sh](../../../test-device/state/build-core.sh)) applies it to the common source before the dynamic build
diverges. See [the r31 notes](../r31/README.md) for the
profile, toolchain and shader cache pin. The save format and core API are unchanged.

* #27 keeps video clock control active during fast-forward. Set PEEL_FF_GOVERN=0
  for comparison with r31. The default is 1. The frontend also bounds frame
  catch-up to 100 ms and reports the selected fast-forward limit.
* #29 adds optional normal-speed audio during fast-forward. Input settings
  select game (default) or normal globally or per game at launch. Normal can
  delay or skip dialogue when the queue fills. The default limit is 1500 ms.
  The launcher leaves PEEL_FF_AUDIO unset for game speed.
