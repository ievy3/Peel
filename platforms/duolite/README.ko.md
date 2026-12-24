# Peel Duo Lite Alpha 03

[rzrbld의 Duo Lite용 BananaOS](https://github.com/rzrbld/bananaos_duo)가 이미 부팅되는 Retroid Pocket Duo Lite에 설치하는 Peel 앱입니다. 일반 Duo와 Lite Plus는 지원 대상에서 제외합니다. 이 ZIP에는 OS, 부트로더, 펌웨어, 별도 GPU 드라이버가 없습니다.

## Alpha 03 변경 사항

- OpenGL ES의 정점 셰이더와 지오메트리 셰이더가 같은 크기의 `vs_data`를 사용합니다. 새 OpenGL 프로그램 캐시를 별도로 생성하므로 이전 캐시를 지울 필요가 없습니다. 최초 실행에서 셰이더를 다시 만들 수 있습니다.
- 일시정지 메뉴에서 다음 화면을 별도 버퍼에 그리고 커서 애니메이션은 아래 화면만 갱신합니다. 실기에서 그래픽과 메뉴 반응을 다시 확인해야 합니다.
- Vulkan 코어와 사용자 데이터 경로는 Alpha 02와 같습니다.

## 앱 설치와 첫 실행

1. 전원을 끄고 시스템 SD 카드의 데이터 파티션 최상위에 `Peel-DuoLite-Alpha-03.zip`을 풉니다. 기존 `store` 폴더에 내용을 합칩니다. 카드에서 `store/tiles/Peel Duo Lite.sh`와 `store/apps/peel-duolite/library`가 보여야 합니다. 카드 포맷이나 이미지 굽기는 필요 없습니다.
2. BananaOS에서 **Peel Duo Lite**를 엽니다. 라이브러리에 기본으로 표시되는 입력 테스트 홈브루부터 실행합니다. 별도 게임 파일은 필요 없습니다. 사용자가 추가한 파일은 `roms/3ds/`에서 찾습니다.
3. 기본 렌더러는 OpenGL ES입니다. 설정에서 Vulkan을 선택할 수 있습니다. 첫 화면 전에 Vulkan 실행이 실패하면 OpenGL ES로 재시도하며, 같은 커널과 앱 버전에서는 실패 기록을 기억합니다. 재검사하려면 앱을 종료하고 `peel-duolite/vulkan-failed` 파일만 지웁니다.
4. 설정과 저장 데이터, 실행 기록은 데이터 파티션의 `peel-duolite/` 아래에 있습니다. 시작 오류는 `standalone.log`, 실행기 오류는 `last.log`, Vulkan 재시도 직전 기록은 `vulkan.log`에서 확인합니다. 이 기록은 기기와 로컬 PC에만 보관합니다.

앱을 제거하려면 `store/apps/peel-duolite/`, `store/tiles/Peel Duo Lite.sh`와 `store/tiles/media/`의 `label`, `box` 안에 있는 `Peel Duo Lite.png`만 지웁니다. 저장 데이터는 따로 남습니다.

## 이식 범위와 제한

- 라이브러리의 1280×960 화면을 상단에서 270도 회전하고 가운데 정렬합니다. 게임 실행기는 두 패널에 별도의 프레임 버퍼를 사용하며, 화면 교체 시 터치 좌표도 변환합니다.
- 시스템 Mesa를 사용합니다. OpenGL ES는 GPU로 화면을 합성합니다. 실험적인 Vulkan 경로는 DMA 버퍼 쓰기가 끝나기를 기다렸다가 CPU로 회전과 색상 변환을 수행합니다. 추가 복사 비용이 있습니다.
- 기존 RG DS용 자동 업데이트를 껐습니다. 배경은 단색 위주로 지원하며, PNG 테두리와 별도 여백 HUD는 지원하지 않습니다.
- 실제 Adreno 가속, 듀얼 화면 전환, 터치와 물리 버튼, 음향, 성능, 절전 복귀는 실기 확인이 필요합니다. 소프트웨어 렌더링 검사로는 이 항목을 확인할 수 없습니다.

## 별도 점검 앱 Check 01

점검 전용 ZIP은 코어 없이 화면 출력, 입력, 그래픽 드라이버를 확인합니다. Alpha 앱과 함께 설치할 수 있습니다.

1. 전원을 끄고 시스템 SD 카드의 데이터 파티션 최상위에 `Peel-DuoLite-Check-01.zip`을 풉니다. 기존 `store` 폴더와 병합하고 다른 앱은 유지합니다.
2. BananaOS의 앱 목록에서 **Peel Duo Lite Check**를 실행합니다. 그래픽 검사 두 건이 끝날 때까지 최대 약 10초 걸릴 수 있습니다.
3. 위 화면에서 글자가 똑바로 보이는지 확인합니다. GLES 3 행은 실제 픽셀을 그려 읽은 뒤 렌더러 이름을 표시합니다. Vulkan 행은 인식한 장치 이름을 표시합니다. 소프트웨어 렌더러 이름이 보이면 하드웨어 가속은 확인되지 않은 상태입니다.
4. 각 버튼을 눌러 아래 화면의 해당 칸이 주황색이 되고 손을 떼면 초록색으로 남는지 확인합니다. 두 스틱 수치와 각 화면의 터치 십자선 위치를 확인합니다. F는 드라이버의 BTN_MODE에 대응합니다.
5. **SELECT와 START를 함께 누르면 종료**합니다. 버튼이나 터치 입력이 약 2분간 없어도 종료됩니다.

기기 점검 결과는 카드의 `peel-duolite-check/last.log`에만 남습니다. 기존 Peel 설정이나 저장 파일을 읽을 필요가 없고 게임 폴더도 검색하지 않습니다. 삭제하려면 ZIP에 들어 있던 전용 앱 폴더와 런처, 아이콘 두 개만 지웁니다. 점검 로그와 캐시는 `peel-duolite-check/`에 따로 있습니다.

## 개발

Peel의 공통 라이브러리와 실행기, 코어 패치를 사용합니다. [BananaLinux](https://github.com/Bananalinux/BananaLinux/tree/54123092f4cb8195d01b82ad12c880d35de059d0)의 KMS 코드에 [Duo Lite 포트](https://github.com/rzrbld/bananaos_duo/tree/3abcbcdd57b2da5f85d7cf4a56ed97a124f7d90d)의 화면 패치를 적용합니다. 기존 RG DS 계열의 앱과 분리된 경로에 설치되고, 커널 모듈을 교체하지 않습니다.

Ubuntu 24.04에서 AArch64용 g++, arm64용 libdrm·FreeType·libpng 개발 파일, curl, patch, Python 3, QEMU user가 필요합니다. 빌드 폴더는 리눅스 파일 시스템에 두고 출력 ZIP은 새 이름으로 지정합니다. 정적 QEMU를 쓸 때는 QEMU 환경 변수에 실행 파일의 절대 경로를 지정합니다.

```sh
bash platforms/duolite/build.sh ~/build/peel-duolite ~/Peel-DuoLite-Check-01.zip
```

기본 빌드는 압축 전에 Cortex-A53 모드로 ARMv8-A 자체 검사를 실행합니다. 실제 패널 연결, 드라이버 가속, 버튼 인쇄 위치, 터치 정확도는 실기 확인이 필요합니다.

점검 빌드의 `--configure-cores`는 양쪽 렌더러의 소스 해시 확인과 OpenGL 코어의 CMake 설정까지 진행합니다. `--build-cores`는 두 코어까지 빌드합니다. 코어 바이너리는 점검 ZIP에 넣지 않습니다.

### 전체 앱 빌드

추가로 CMake, Ninja, pkg-config, ARM64 ALSA·Zstandard 개발 파일, ARM64 GLES 런타임과 호스트 Mesa EGL·GLES 소프트웨어 드라이버가 필요합니다. ARM64 GLES 라이브러리를 별도 경로에 풀었다면 `GLES_LIBDIR`을 지정합니다.

```sh
JOBS=4 PEEL_PROBE=1 bash build.sh --target duolite ~/build/peel-duolite
```

출력 폴더에 `Peel-DuoLite-local.zip`과 `SHA256SUMS`가 생성됩니다. Alpha 03는 이 ZIP의 설치용 이름입니다. 기본 명령과 `--target rgds`는 기존 RG DS용 패키지를 생성합니다.

코어는 ARMv8-A와 Cortex-A73 튜닝을 적용하고 PGO를 끕니다. 별도 작업 폴더에서만 원본 소스를 가공합니다. 로컬에서 빌드한 코어를 재사용하는 경우 마지막 인수로 `--reuse-cores RUN`을 붙입니다. RUN은 `base/`와 `cores/`가 있는 현재 버전의 Duo Lite 작업 폴더입니다. OpenGL 소스 검사에 `cores/core-src/`도 필요합니다. Alpha 02 코어는 재사용할 수 없습니다. 이 옵션은 코어 빌드를 생략하므로 소스나 CPU 옵션이 바뀌면 새로 빌드합니다. 검증은 QEMU의 라이브러리와 두 코어 로드, Mesa 소프트웨어 화면 비교, 실행기 재시도 모의 검사를 포함합니다. `PEEL_PROBE=1`을 지정하면 두 코어에서 내장 홈브루를 소프트웨어 렌더러로 실행하는 검사도 추가합니다.
