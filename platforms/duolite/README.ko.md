# Peel Duo Lite Alpha 05

Retroid Pocket Duo Lite에서 BananaOS용으로 빌드하는 독립 Peel 앱입니다. [rzrbld의 Duo Lite 포트](https://github.com/rzrbld/bananaos_duo)를 바탕으로 화면 처리를 구현했습니다. 각 배포판의 화면 드라이버, 입력 장치와 앱 실행 방식에 따라 별도 호환성 확인이 필요합니다. 일반 Duo와 Lite Plus는 지원 대상에서 제외합니다. 이 ZIP에는 OS, 부트로더, 펌웨어, 별도 GPU 드라이버가 없습니다.

## Alpha 05 변경 사항

RG DS Plus용 Peel 0.3.3의 공통 코어와 프론트엔드를 사용합니다. 타일에서 Peel 게임 목록을 열고 설정, 게임 실행과 일시 정지 메뉴까지 앱 안에서 처리합니다. 펌웨어별 메뉴 연동은 각 배포판에서 관리합니다.

- OpenGL ES와 Vulkan에서 내부 해상도를 3배까지 선택할 수 있습니다. 기본값은 1배입니다. 3배는 상단 기준 1200×720으로 그리며, 실제 패널 크기와는 별개입니다. 속도가 부족하면 1배부터 다시 비교하세요.
- Vulkan은 코어가 프레임 작성을 마치면 같은 버퍼를 OpenGL ES에서 읽고 GPU로 두 화면을 회전·확대합니다. 코어는 계속 Vulkan을 사용합니다. 화면 출력 단계에서 CPU가 모든 픽셀을 읽던 비용을 줄였습니다.
- Vulkan에서 같은 그림을 한 번 더 보여 준 뒤에는 두 패널을 합성할 시간을 확보하도록 다음 프레임 준비를 앞당겼습니다. 일부 30fps 구간에서 화면이 불규칙하게 바뀌는 현상이 줄었습니다. 셰이더를 처음 만드는 시점이나 부하가 큰 구간에서는 여전히 끊길 수 있습니다.
- 게임 FPS와 에뮬레이션 속도(EMU)를 구분하고, 빠른 이어하기를 켰을 때 잠자기 중 자동 종료에 대비하는 저장 처리를 포함합니다. 메모리가 부족하거나 OS에 종료 신호가 없는 경우 저장이 생략될 수 있습니다.
- Mii 자료를 가져올 때는 본인이 추출한 자료만 SD 카드의 `peel-duolite/mii/`에서 읽습니다. 한국어판 포크의 시스템 글꼴은 포함하지 않습니다.
- 화면 회전, 터치 좌표, 두 스틱, 시스템 Mesa와 Adreno용 셰이더 처리는 Duo Lite 설정을 유지합니다. RG DS용 게임별 그래픽 기본값은 자동으로 적용하지 않습니다.
- 펌웨어 내장판이 `/data/peel-duolite`를 쓰면 두 앱이 저장 자료를 공유합니다. 비교 시험은 별도 데이터 폴더에서 진행하세요. 기존 내장 파일을 덮어쓰지 마세요.

### 독립 실행 경로

설치 ZIP의 `store/tiles/Peel Duo Lite.sh`가 `store/apps/peel-duolite/library`를 엽니다. 게임을 선택하면 앱에 포함된 `play.sh`, `run-peel`, `runtime/peel`을 사용합니다. 펌웨어에 별도 실행기가 없어도 이 경로로 실행할 수 있도록 구성했습니다.

아래 Alpha 04 안내는 이전 개발판의 기록입니다. Alpha 05 빌드는 하단의 전체 앱 빌드 절차를 따릅니다.

## Alpha 04 변경 사항

- OpenGL ES 3.2에서 정점·지오메트리·프래그먼트 셰이더를 함께 비동기로 연결합니다. 조명 보정이 필요한 그리기는 지오메트리 단계를 유지합니다. 선행 컴파일도 같은 구성을 사용하고, 두 단계용 범용 셰이더는 호환되는 그리기에만 사용합니다.
- 컴파일 스레드가 넘긴 바이너리를 사용할 수 없으면 그리기 스레드에서 원래 셰이더를 다시 연결합니다. 기본 설정인 완료까지 대기를 유지합니다. 일부 생략을 직접 선택하면 첫 화면에서 오브젝트가 늦게 나타날 수 있습니다.
- GPU 지오메트리 옵션을 켜면 새 병렬 연산 프로그램의 첫 출력을 CPU 계산과 비교합니다. 차이가 허용 범위를 벗어나거나 읽기에 실패하면 해당 구성만 CPU로 처리합니다. 빈 출력이면 한 번 더 검사합니다. 최초 비교에는 일시적인 비용이 듭니다.
- 축소한 렌더 타깃이 원래 해상도로 필요했던 경우 그 타깃이 추적되는 동안 축소하지 않습니다. 생략하면 안 됐던 최근 메모리 영역 4개에 쓰는 작업도 다시 생략하지 않도록 합니다.
- Alpha 03의 셰이더 블록 보정과 메뉴 이중 버퍼링을 유지합니다. Vulkan 코어는 변경하지 않았습니다. 기존 사용자 데이터나 캐시는 삭제할 필요가 없습니다.

### 개발자 확인 항목

기본 OpenGL ES 설정에서 같은 장면을 두 번 실행해 첫 사용 지연과 재실행 지연을 구분합니다. 실제 Adreno 화면과 조작 지연은 기기에서 확인해야 합니다. 진단 기록은 로컬에서만 확인하세요.

- `DuoGL requested=2 active=2`는 대기 모드의 비동기 컴파일이 켜진 상태입니다. `active=0`이면 동기 경로입니다. `PEEL_DUO_ASYNC_GS=0`으로 GLES 3.2의 기존 동기 경로를 비교할 수 있습니다.
- `compiled`는 성공적으로 가져온 전체 프로그램 수, `gs_jobs`는 고정 지오메트리 단계가 포함된 컴파일 요청 수입니다. `ahead`는 선행 요청, `general`은 범용 셰이더로 그린 횟수입니다.
- `disk_loaded`는 코어 캐시에서 읽은 고유 바이너리 수이고 `disk_used`는 그중 드라이버가 처음 받아들인 수입니다. 미리 불러온 항목도 포함합니다. Mesa 내부 캐시 적중률과 구분하세요. 타이틀 ID가 없는 홈브루는 코어 캐시를 저장하지 않습니다.
- `binary_rejected`는 보관 중인 바이너리의 로드 실패, `sync_retry`는 작업 스레드 실패 후 동기 재시도, `blocked_us`는 누적 대기 시간입니다. `geometry_sample`의 `cpu_only=true`는 해당 연산 구성의 CPU 전환입니다. 비교용으로만 `PEEL_DUO_GS_CHECK=0`을 쓰면 자동 대조를 끌 수 있습니다.

## 앱 설치와 첫 실행

1. 기기 전원을 끄고 기존 `peel-duolite/`와 이전 독립판 앱 폴더를 백업하세요. 시스템 SD 카드의 데이터 파티션 최상위에 `Peel-DuoLite-Alpha-05.zip`을 풉니다. 기존 `store` 폴더에 내용을 합칩니다. 카드에서 `store/tiles/Peel Duo Lite.sh`와 `store/apps/peel-duolite/library`가 보여야 합니다. 카드 포맷이나 이미지 굽기는 필요 없습니다.
2. BananaOS에서 **Peel Duo Lite**를 엽니다. 라이브러리에 기본으로 표시되는 입력 테스트 홈브루부터 실행합니다. 별도 게임 파일은 필요 없습니다. 사용자가 추가한 파일은 `roms/3ds/`에서 찾습니다.
3. 기본 렌더러는 OpenGL ES입니다. 설정에서 Vulkan을 선택할 수 있습니다. 첫 화면 전에 Vulkan 실행이 실패하면 OpenGL ES로 재시도하며, 같은 커널과 앱 버전에서는 실패 기록을 기억합니다. 재검사하려면 앱을 종료하고 `peel-duolite/vulkan-failed` 파일만 지웁니다.
4. 설정과 저장 데이터, 실행 기록은 데이터 파티션의 `peel-duolite/` 아래에 있습니다. 시작 오류는 `standalone.log`, 실행기 오류는 `last.log`, Vulkan 재시도 직전 기록은 `vulkan.log`에서 확인합니다. 이 기록은 기기와 로컬 PC에만 보관합니다.

앱을 제거하려면 `store/apps/peel-duolite/`, `store/tiles/Peel Duo Lite.sh`와 `store/tiles/media/`의 `label`, `box` 안에 있는 `Peel Duo Lite.png`만 지웁니다. 저장 데이터는 따로 남습니다.

## 이식 범위와 제한

- 라이브러리의 1280×960 화면을 상단에서 270도 회전하고 가운데 정렬합니다. 게임 실행기는 두 패널에 별도의 프레임 버퍼를 사용하며, 화면 교체 시 터치 좌표도 변환합니다.
- 시스템 Mesa를 사용합니다. OpenGL ES는 GPU로 화면을 합성합니다. Vulkan은 실험 기능입니다. DMA 버퍼를 가져오지 못하면 첫 설정에서 CPU 복사로 돌아갈 수 있습니다. 이 경로는 매우 느립니다. 로그의 `Duo Vulkan compositor=dma-gles` 또는 `cpu`로 구분할 수 있습니다. 개발자가 원래 경로를 비교할 때만 `PEEL_DUO_VK_GPU=0`을 사용하세요.
- 기존 RG DS용 자동 업데이트를 껐습니다. 배경은 단색 위주로 지원하며, PNG 테두리와 별도 여백 HUD는 지원하지 않습니다.
- Duo Lite 한 대에서 자체 목록과 한국어 설정의 패널 전환, 내장 입력 테스트와 GPU 합성을 확인했습니다. 실제 버튼과 터치 위치, 스피커 음질, 전원 버튼을 이용한 절전 복귀는 별도 확인이 필요합니다. 펌웨어별 호환성에는 차이가 있을 수 있습니다.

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

출력 폴더에 `Peel-DuoLite-local.zip`과 `SHA256SUMS`가 생성됩니다. Alpha 05의 내부 버전은 `0.3.3-duolite.5`입니다. 기본 명령과 `--target rgds`는 기존 RG DS용 패키지를 생성합니다.

코어는 ARMv8-A와 Cortex-A73 튜닝을 적용하고 PGO를 끕니다. 별도 작업 폴더에서만 원본 소스를 가공합니다. 로컬에서 빌드한 코어를 재사용하는 경우 마지막 인수로 `--reuse-cores RUN`을 붙입니다. RUN은 `base/`와 `cores/`가 있는 현재 버전의 Duo Lite 작업 폴더입니다. 두 코어의 소스 검사에 `cores/core-src/`와 `cores/vulkan/core-src/`도 필요합니다. 이전 Alpha 코어는 재사용할 수 없습니다. 이 옵션은 코어 빌드를 생략하므로 소스나 CPU 옵션이 바뀌면 새로 빌드합니다. 검증은 QEMU의 라이브러리와 두 코어 로드, Mesa 소프트웨어 화면 비교, 실행기 재시도 모의 검사를 포함합니다. `PEEL_PROBE=1`을 지정하면 두 코어에서 내장 홈브루를 소프트웨어 렌더러로 실행하는 검사도 추가합니다.
