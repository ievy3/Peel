# App assets

These are the app files that no build step makes: the font, the logo, the icon, the input test and the license notices. Packaging used to copy them from the v0.1.0 installation ZIP.

[assets.lock](assets.lock) lists each file with its SHA-256, size, place in the app, place in this repository, license and origin. Files that the repository already had in `vendor/` stay there. The others are in `files/`. [package.py](../package.py) pins the SHA-256 of the whole list in `ASSETS_SHA256`. It refuses a missing, changed or unlisted file, a link and a changed list. The finished package must also have exactly the files in [package-files.txt](../package-files.txt).

```sh
python3 test-device/assets/bundle.py
python3 test-device/assets/test-bundle.py
```

## License column

- `notice` is a license text that ships with the app. The origin names the component it covers. Keep every notice.
- `OFL-1.1` is the font. Its notice is `NotoSansKR-OFL.txt`.
- `Peel-artwork` is original artwork by Noctil Patchworks. The repository does not state a license for other uses. See the [license guide](../../THIRD_PARTY.md#license-guide).
- `see-notices` is the input test. It is built from this repository's [probe.c](../probe.c) and links libctru and Newlib. Their texts are in [THIRD-PARTY-NOTICES.txt](../../vendor/THIRD-PARTY-NOTICES.txt).

## Input test

`probe.3dsx` is a build result in the repository, so that a normal build does not need devkitPro. [build-probe.sh](build-probe.sh) builds it again and compares it. It lists the tool versions that give the same bytes. CI does not run it.

```sh
bash test-device/assets/build-probe.sh /path/to/new-probe.3dsx
```

## Change an asset

1. Replace the file and update its line in `assets.lock`. Check that the license allows changes and redistribution, and keep the notice.
2. Run `bundle.py` and put the new SHA-256 in `ASSETS_SHA256`.
3. Update `package-files.txt` if a file is added or removed.
4. Say in the pull request why the file changed.
