# Release signing

[한국어](release-signing.ko.md)

The in-app updater installs a release only if it carries an Ed25519 signature from a key built into the installed app. The check works the same on Stable and Beta. It is in addition to the GitHub SHA-256 digest, the file hashes in the manifest and the launch test, which all stay in place.

The SHA-256 digest and the ZIP both come from GitHub, so anyone who takes over the GitHub account can change both. The private key is not on GitHub, so they cannot also produce a valid signature.

## Signature file

Each release has one more asset, named after the ZIP with `.sig` added, for example `Peel-3DS-v0.2.11-BananaOS-aarch64.zip.sig`. It is ASCII text with LF line ends.

```text
peel3ds-release-v1
tag v0.2.11
asset Peel-3DS-v0.2.11-BananaOS-aarch64.zip
size 33533224
sha256 <64 hex digits>
sig <key id> <base64 signature>
```

The signature covers the first five lines exactly, including the last line end. The key id is the first 16 hex digits of the SHA-256 of the 32-byte public key. More than one `sig` line is allowed. One valid signature from a trusted key is enough.

After the user confirms, the updater reads the release list again and builds the five lines itself from the tag, size and digest it found there. The file may be up to 4096 bytes and must start with those same bytes. A signature for another version, size or ZIP therefore never matches. Only then does it download the ZIP, which must match the signed size and SHA-256.

Verification uses `libcrypto` from the OpenSSL 3 that BananaOS ships for Python and curl. Nothing is added to the install ZIP apart from the code in `update.py`. If OpenSSL cannot be loaded, the updater refuses to install. It never skips the check.

## What users see

| Message | Cause |
| --- | --- |
| This release is not signed | The release has no `.sig` file. Uploading the right one fixes it |
| Signature does not match | The file is damaged, was made with another key, or belongs to another ZIP |
| Cannot check the signature | OpenSSL 3 is missing from the system, or the app was built without keys |

In every case the installed app, its backup, saves and settings are left alone.

## Moving from unsigned versions

- v0.1.4 to the last version without signing look only for the ZIP by its exact name. They ignore the `.sig` file and update as before. That first update to a signing version is protected by HTTPS and SHA-256 only.
- From the first signing version on, every release must be signed. There is no warning-only period, because leaving out the `.sig` file would be enough to get past it.
- **Restore previous version** still accepts the local backup without a signature, after the usual file checks. If the backup is from before signing, the screen says that it does not check update signatures. The launcher's automatic recovery does not depend on signatures.
- The BananaOS Store and manual ZIP installs do not use this check.

## Keys

There are two key pairs, the one in use and a spare. `KEYS` in `test-device/update.py` holds both public keys. `package.py` refuses to build a release without two different public keys.

**The private keys never go into the repository, GitHub secrets, CI, a chat or an issue.** Only the owner creates and uses them. CI and the tests make throwaway keys for each run.

### Create a key pair

Run this yourself on a computer you trust, on Linux or WSL with OpenSSL 3. Do it once for the key in use and once for the spare, with different file names (`peel-main.pem`, `peel-spare.pem`) and passphrases. Work in a folder of its own outside the repository. The signing script refuses a key inside it. Never write over an existing key file.

```sh
umask 077
mkdir -p ~/peel-keys && cd ~/peel-keys
name=peel-main.pem
if [ -e "$name" ]; then
  echo "$name already exists. Nothing was changed."
else
  openssl genpkey -algorithm ed25519 | openssl pkcs8 -topk8 -scrypt -out "$name"
fi
```

```sh
openssl pkey -in peel-main.pem -pubout -outform DER | tail -c 32 | od -An -v -tx1 | tr -d ' \n'; echo
```

The first block writes only the encrypted key. OpenSSL asks for a passphrase twice. If that fails, check that no unusable file is left before you try again. The second block prints 64 hex digits, the public key. That value is not secret and goes into `KEYS`.

### Store them

- Use a long passphrase and keep it in a password manager, not next to the key file.
- Keep the two keys in different places, each with a second copy. The spare should stay offline, for example on a USB drive in a drawer.
- Test each copy once by printing its public key again.

## Sign a release

1. Build the ZIP with its release file name. Build it from the commit that will be tagged.
2. The key owner signs it. OpenSSL asks for the passphrase. The script does not see it.

   Run it from the root of the repository and give the ZIPs by path. This example releases v0.2.12 when v0.2.11 was the last signed version.

   ```sh
   python3 tools/release/sign-update.py \
     --key ~/peel-keys/peel-main.pem \
     --previous ~/peel-release/Peel-3DS-v0.2.11-BananaOS-aarch64.zip \
     ~/peel-release/Peel-3DS-v0.2.12-BananaOS-aarch64.zip
   ```

   Only the first signed release has no `--previous`. The script checks the version and the keys inside the ZIP, then checks its own result with the code the updater uses. `--previous` also checks it against the keys in an earlier release.
3. Create the GitHub release as a draft. Upload the ZIP, the `.sig`, the source archive and `SHA256SUMS`.
4. Download the ZIP and `.sig` from the draft into an empty folder and check them, again from the root of the repository. No key is needed. Repeat **every** `--previous` used for signing. Without them the check proves only that the new version trusts the file, not that installed versions do.

   ```sh
   python3 tools/release/sign-update.py --check \
     --previous ~/peel-release/Peel-3DS-v0.2.11-BananaOS-aarch64.zip \
     ~/peel-draft/Peel-3DS-v0.2.12-BananaOS-aarch64.zip
   ```

   Publish only if it passes.

Any change to the ZIP needs a new signature. Delete the old `.sig` file first.

## Replace a key

A release that changes `KEYS` must be signed by a key that the versions already installed trust. Pass the last release with the old keys as `--previous` to check this.

| Situation | What to do |
| --- | --- |
| Planned change, or the key in use is lost | Put the spare and a new public key in `KEYS`. Sign with the spare. From then on the spare is the key in use and the new one is the spare |
| The key in use leaked | The same, at once. The leaked public key must be gone from `KEYS` |
| The spare leaked | At once, replace it in `KEYS` with a new public key. Sign with the key in use |
| The spare is lost | Replace it in the next release. Sign with the key in use |
| Both are lost | In-app updates cannot continue. Release a build with two new keys and ask users to install it from the Store or the ZIP. The app shows "Signature does not match" for this release, so say in the announcement that this is expected. Saves and settings are outside the app folder and stay |

After a leak, users who have not updated still trust the leaked key. Check the GitHub account and its releases, and tell users to update.

An installed version knows only its own two keys. After two replacements, versions from before the first one may trust neither current key. To let them update directly, sign with one old and one new key by giving `--key` twice, and pass the oldest version you support as another `--previous`, both when signing and when checking the draft.

## Limits

- Signing does not protect a first install, a Store install or the first update to a signing version.
- It cannot reveal that a newer release is being hidden. An older version is never installed, because the updater accepts only higher version numbers.
- The Stable or Beta label comes from GitHub and is not signed. Someone with the account could relabel a signed pre-release as a full release, but could not change its contents.
- The update notes preview is not signed. It is shown as text only.
