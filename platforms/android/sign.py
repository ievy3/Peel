#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Sign a release APK with the owner's key. Only the key's owner runs this.

  python sign.py Peel-Android-<version>-unsigned.apk

The key is ~/peel-keys/peel-android.p12, or PEEL_ANDROID_KEY. The first run creates it. The password is
asked for here, is not stored, and reaches the Java tools through their environment only.
"""
import getpass
import os
import subprocess
import sys
from pathlib import Path


def newest(pattern, base):
    found = sorted(base.glob(pattern), key=lambda p: [int(n) for n in p.name.split('.') if n.isdigit()])
    if not found:
        sys.exit(f'Not found: {base / pattern}')
    return found[-1]


def main():
    if len(sys.argv) != 2 or not sys.argv[1].endswith('-unsigned.apk'):
        sys.exit(__doc__)
    source = Path(sys.argv[1]).resolve()
    output = source.with_name(source.name.replace('-unsigned.apk', '.apk'))
    if not source.is_file():
        sys.exit(f'Not found: {source}')
    if output.exists():
        sys.exit(f'이미 있습니다: {output}')
    exe = '.exe' if os.name == 'nt' else ''
    java = Path(os.environ.get('JAVA_HOME', 'D:/Android/jdk-17')) / 'bin'
    sdk = Path(os.environ.get('SDK', 'D:/Android/Sdk'))
    signer = [str(java / f'java{exe}'), '-jar', str(newest('*', sdk / 'build-tools') / 'lib/apksigner.jar')]
    key = Path(os.environ.get('PEEL_ANDROID_KEY', Path.home() / 'peel-keys/peel-android.p12')).resolve()
    if Path(__file__).resolve().parents[2] in key.parents:
        sys.exit('키는 저장소 밖에 두어야 합니다.')
    env = dict(os.environ)
    if key.exists():
        env['PEEL_KEY_PASSWORD'] = getpass.getpass('서명 키 암호: ')
    else:
        print(f'새 서명 키를 만듭니다: {key}\n이 키와 암호를 잃으면 이미 설치한 사람에게 업데이트를 줄 수 없습니다.')
        password = getpass.getpass('새 암호 (12자 이상, 입력해도 보이지 않음): ')
        if len(password) < 12:
            sys.exit('암호가 너무 짧습니다. 아무것도 만들지 않았습니다.')
        if getpass.getpass('한 번 더: ') != password:
            sys.exit('두 암호가 다릅니다. 아무것도 만들지 않았습니다.')
        env['PEEL_KEY_PASSWORD'] = password
        key.parent.mkdir(mode=0o700, exist_ok=True)
        subprocess.run([str(java / f'keytool{exe}'), '-genkeypair', '-storetype', 'PKCS12', '-keystore', str(key),
                        '-storepass:env', 'PEEL_KEY_PASSWORD', '-alias', 'peel', '-dname', 'CN=Peel', '-keyalg', 'RSA',
                        '-keysize', '4096', '-validity', '12000'], env=env, check=True)
    partial = output.with_suffix('.partial')
    try:
        done = subprocess.run(signer + ['sign', '--ks', str(key), '--ks-key-alias', 'peel', '--ks-pass',
                                        'env:PEEL_KEY_PASSWORD', '--v4-signing-enabled', 'false',
                                        '--out', str(partial), str(source)], env=env).returncode
        if done:
            sys.exit('서명하지 못했습니다. 암호를 확인하세요.')
        report = subprocess.run(signer + ['verify', '--print-certs', str(partial)], check=True, text=True,
                                capture_output=True).stdout
        partial.rename(output)
    finally:
        partial.unlink(missing_ok=True)
    print(next(line for line in report.splitlines() if 'certificate SHA-256' in line))
    print(f'완성: {output}\n키 파일({key})을 USB 같은 다른 곳에도 복사해 두세요. 암호는 따로 보관하세요.')


if __name__ == '__main__':
    main()
