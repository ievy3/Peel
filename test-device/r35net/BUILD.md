# Peel 0.2.8 cores (r35net.1 with #43)

Use the fixed and dynamic cores from the same build (c028f plus the format guard) with the r29
Mesa driver. SHA256SUMS pins all three runtime files.

Run state/build-core.sh against the verified base. After the r34 patches,
it applies the following patches in core/src with -p1 before the dynamic
build diverges.

1. core-r35net.patch adds local wireless rooms, image camera and amiibo APIs.
2. core-r35net.1-state-guard.patch rejects state loads while joining or in a
   room. It also disables discovery when networking is off. The app checks
   the room before preparing a restore or its backup.
3. core-43-texture-narrow.patch limits copies of frequently written textures
   to pages read by draws in the submitted list. Both cores enable it by
   default. Set PEEL_TEXTURE_COPY_NARROW=0 before launch for comparison.
4. core-43-format-guard.patch keeps the original 32-bit size estimate for
   compressed and unknown texture formats without calling the uncompressed
   size helper. This avoids repeated log writes during gameplay.

The state format, shader cache pin and public API remain unchanged from
r35net. The experimental extra input poll is excluded.
