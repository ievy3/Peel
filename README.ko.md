<p align="center"><a href="README.md">English</a> · <strong>한국어</strong> · <a href="README.zh-CN.md">简体中文</a></p>

<p align="center"><a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="껍질을 벗긴 귤 안에 Peel라고 적힌 로고"></a></p>

<h1 align="center">Peel</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel/releases"><img src="assets/current-release.svg" alt="최신 릴리스"></a>
  <a href="https://github.com/ievy3/Peel/releases"><img src="https://img.shields.io/github/downloads/ievy3/Peel/total?label=GitHub%20Downloads&amp;color=176da3&amp;cacheSeconds=3600" alt="GitHub 릴리스 파일 누적 다운로드"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0--or--later-167645" alt="Peel 라이선스 GPL-3.0-or-later"></a>
</p>

<p align="center">독립 실행형 Nintendo 3DS 에뮬레이터입니다. Anbernic RG DS series를 지원하며 Retroid Pocket Duo Lite와 안드로이드 폰·두 화면 게임기용 시험판을 제공합니다.</p>
<p align="center"><sub>Peel은 Nintendo와 제휴하지 않은 독립 프로젝트입니다. Nintendo 3DS는 Nintendo의 상표입니다.</sub></p>

## 내 기기 고르기

| 기기 | 운영체제 | 지원 상태 | 다운로드 |
| --- | --- | --- | --- |
| Anbernic **RG DS Plus** | BananaOS 0.7.0, 0.8.0, 0.8.1 | **정식판.** 실기 테스트 완료 | [ZIP](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-3DS-v0.3.5-BananaOS-aarch64.zip) · [설치 방법](#rg-ds-series) |
| Anbernic **RG DS** | BananaOS 0.7.0, 0.8.0, 0.8.1 | 실험적 지원. 640×480 화면 배치만 소프트웨어로 확인 | [ZIP](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-3DS-v0.3.5-BananaOS-aarch64.zip) · [설치 방법](#rg-ds-series) |
| Retroid Pocket **Duo Lite** | SD 카드에서 실행하는 Duo Lite용 BananaOS | 시험판. 기기 한 대에서 확인 | [ZIP](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-DuoLite-v0.3.5-beta1.zip) · [설치 방법](#duo-lite-시험판) |
| **안드로이드** 폰, 두 화면 게임기 | 안드로이드 9 이상, 64비트 ARM, OpenGL ES 3.2 | 시험판. LG V50과 AYN Thor에서 확인 | [APK](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-Android-v0.3.5-beta1.apk) · [설치 방법](#안드로이드-시험판) |

Duo Lite용 설치 파일은 Retroid Pocket Duo와 Lite Plus를 지원하지 않습니다.

<p align="center">
  <a href="assets/screenshots/v0.3.1/library-rally-top-ko.png"><img src="assets/screenshots/v0.3.1/library-rally-top-ko.png" width="48%" alt="가상 게임 8개가 있는 Peel 라이브러리에서 선택한 Night Rally"></a>
  <a href="assets/screenshots/v0.3.1/resume-top-ko.png"><img src="assets/screenshots/v0.3.1/resume-top-ko.png" width="48%" alt="Night Rally를 종료할 때 저장하고 다음 실행 때 이어한다는 안내"></a>
  <br>
  <a href="assets/screenshots/v0.3.1/library-rally-bottom-ko.png"><img src="assets/screenshots/v0.3.1/library-rally-bottom-ko.png" width="48%" alt="Night Rally 실행과 해상도, 화면 맞춤을 조작하는 터치 화면"></a>
  <a href="assets/screenshots/v0.3.1/resume-bottom-ko.png"><img src="assets/screenshots/v0.3.1/resume-bottom-ko.png" width="48%" alt="게임 도구에서 빠른 이어하기를 자동 이어하기로 설정한 화면"></a>
</p>

<p align="center">RG DS series의 Peel v0.3.1 · 왼쪽 게임 목록에서 게임을 고르고 <kbd>F</kbd> → <kbd>↓</kbd>를 누르면 오른쪽 게임 도구가 열립니다. ‘빠른 이어하기’에서 ‘자동 이어하기’를 선택하세요.<br><sub>가상 게임 8개의 아이콘은 AI로 만들었으며 설치 파일에 게임은 포함되지 않습니다.</sub></p>

<details><summary>빠른 설정 화면 보기</summary>

<p align="center">
  <a href="assets/screenshots/v0.3.1/fit-top-ko.png"><img src="assets/screenshots/v0.3.1/fit-top-ko.png" width="48%" alt="상단 화면에서 원래 비율과 위아래 여백을 보여 주는 미리보기"></a>
  <a href="assets/screenshots/v0.3.1/fit-bottom-ko.png"><img src="assets/screenshots/v0.3.1/fit-bottom-ko.png" width="48%" alt="상단 화면 맞춤에서 비율 유지를 선택한 빠른 설정"></a>
</p>
</details>

<details><summary>관리 화면 보기</summary>

<p align="center">
  <a href="assets/screenshots/v0.3.1/manage-top-ko.png"><img src="assets/screenshots/v0.3.1/manage-top-ko.png" width="48%" alt="CIA 설치로 본편·업데이트·DLC를 관리할 수 있다는 상단 화면 안내"></a>
  <a href="assets/screenshots/v0.3.1/manage-bottom-ko.png"><img src="assets/screenshots/v0.3.1/manage-bottom-ko.png" width="48%" alt="설치, 진단, 치트와 세이브 관리 바로가기가 있는 관리 메뉴"></a>
</p>
</details>

## v0.3.5 변경 사항

- **안드로이드** 시험판을 처음 공개했습니다. 화면이 하나면 여러 배치와 터치 버튼을 쓸 수 있고, 두 개면 3DS 화면을 하나씩 나눠 보여 줍니다.

RG DS series에서 바뀐 점:

- **Vulkan**에서 처음 보는 장면의 멈춤이 짧아졌습니다. 느린 카드 때문에 멈추는 시간도 두 렌더러 모두에서 줄었습니다.
- **Vulkan 드라이버**를 게임별로 Arm과 MaliSX2(시험) 중에서 고를 수 있습니다. 드라이버마다 게임 성능이 다를 수 있습니다. 기본 렌더러는 그대로 OpenGL ES입니다.
- 4:3 시야 확장을 켰을 때 일부 컷신에 생기던 색 띠를 고쳤습니다.
- 본체에 Mii가 있어야 하는 게임을 Mii를 만들지 않고도 할 수 있습니다.

[Duo Lite와 안드로이드를 포함한 0.3.5 전체 변경 사항(영문)](https://github.com/ievy3/Peel/releases/tag/v0.3.5) · [이전 버전 · v0.3.4](https://github.com/ievy3/Peel/releases/tag/v0.3.4)

## 주요 기능

- 위 화면에서 게임을 찾고 아래 터치 화면에서 실행하거나 즐겨찾기에 추가하세요.
- 게임마다 해상도와 화면 맞춤, 모드를 설정할 수 있습니다. 화면 키보드로 글자를 입력하고, 기울기 조작을 켜면 **L2** 또는 **R2**를 누른 채 왼쪽 스틱으로 기울기를 조절할 수 있습니다.
- 게임마다 세이브 스테이트 슬롯 5개를 쓸 수 있습니다. 빠른 이어하기를 켜면 종료한 지점부터 이어 할 수 있습니다. 게임 안에서도 수시로 저장하고 종료 전에 한 번 더 저장하세요.
- 게임마다 내장 목록의 치트를 켜거나 직접 Gateway 코드를 넣을 수 있습니다. 내장 치트는 안드로이드에서 아직 쓸 수 없습니다. 기본으로 꺼져 있고 작동이 보장되지 않으니 먼저 세이브를 백업하세요.

### 기기별 차이

| | RG DS series | Duo Lite (시험판) | 안드로이드 (시험판) |
| --- | --- | --- | --- |
| 화면 | 두 개 | 두 개 | 한 개 또는 두 개 |
| 최대 내부 해상도 | 2배 | 3배 | 6배 |
| Vulkan 드라이버 | Arm 또는 MaliSX2(시험) | 시스템 드라이버 | 시스템 드라이버. 퀄컴 기기는 직접 받은 ZIP도 가능 |
| 업데이트 | 앱에서 | 수동 | 수동 |
| CIA 설치, 백업, 내장 치트 | 지원 | 지원 | 아직 없음 |
| 세이브와 설정 | `peel/` | `peel-duolite/` | 내장 저장소의 `Peel/` |

기본 렌더러는 모든 기기에서 OpenGL ES입니다.

## 게임별 설정 공유

<p align="center"><a href="https://ievy3.github.io/Peel-Settings/?lang=ko"><img src="assets/screenshots/settings/peel-settings.png" width="720" alt="Peel Settings · 게임별 설정 공유"></a></p>

게임 이름이나 타이틀 ID로 검색하고 기기별로 설정을 비교해 보세요. 잘 맞는 값은 게임별 설정에 직접 입력할 수 있습니다. 앱에서 설정을 바로 내려받고 공유하는 기능은 [후속 업데이트](https://github.com/ievy3/Peel/milestone/14)에서 추가할 계획입니다.

[Peel Settings](https://ievy3.github.io/Peel-Settings/?lang=ko) · [내 설정 공유하기](https://github.com/ievy3/Peel-Settings/issues/new?template=share-settings-ko.yml)

<a id="bananaos-070에-설치하기"></a>

<a id="bananaos에-설치하기"></a>

## 설치하기

### RG DS series

**v0.1.4 이상에서 업데이트하려면** Wi-Fi에 연결하고 **X → 시스템 → START**에서 [업데이트를 확인하세요](docs/guide.ko.md#자체-업데이트). 시험판도 받으려면 **업데이트 채널 → 베타**를 선택하세요. 구버전에서는 **프리릴리즈 포함**을 켜세요.

1. [릴리즈 페이지](https://github.com/ievy3/Peel/releases/tag/v0.3.5)에서 BananaOS용 AArch64 설치 ZIP을 받으세요. 기기 전원을 끄고 첫 번째 SD 카드를 꺼낸 뒤 기존 `peel/`과 `3ds-dev/` 폴더가 있다면 백업하세요.
2. **첫 번째 카드의 데이터 파티션 최상위**에 압축을 푸세요. 기존 `store/` 폴더와 병합하고 Peel 파일만 덮어쓰세요. `store/tiles/`에 있는 런처 파일의 이름은 그대로 두세요.
3. 직접 덤프하고 복호화한 게임이나 홈브루를 첫 번째 또는 두 번째 카드의 `roms/3ds/`에 넣으세요. 설치 파일에는 게임과 본체 키가 없습니다.
4. 카드를 다시 꽂고 전원을 켠 뒤 [**앱 → Peel**](test-device/tile.png)에서 **A**로 게임을 실행하세요. 목록이 비어 있으면 **홈브루 → 화면 및 입력 테스트**로 조작을 확인할 수 있습니다.

처음 실행한 뒤 런처를 다시 시작하면 **앱 → Peel**로 표시됩니다. 직접 지정한 이름은 유지됩니다.

### Duo Lite (시험판)

SD 카드에서 실행하는 Duo Lite용 BananaOS에만 설치하세요.

1. 기기 전원을 끄고 카드에 `peel-duolite/` 폴더가 있다면 백업하세요.
2. Duo Lite용 ZIP을 **시스템 카드의 데이터 파티션 최상위**에 풀고 `store/` 폴더를 병합하세요.
3. 직접 덤프하고 복호화한 게임이나 홈브루를 `roms/3ds/`에 넣고 BananaOS에서 **Peel**을 여세요. 보이지 않으면 BananaOS 홈 화면으로 한 번 이동하세요.

세이브와 설정은 `peel-duolite/`에 저장됩니다. 앱에서 업데이트를 확인하지 않습니다. 그래픽 드라이버는 운영체제에 있는 것을 사용하며 PNG 여백 배경은 지원하지 않습니다. [자세한 안내](platforms/duolite/README.ko.md)

### 안드로이드 (시험판)

안드로이드 9 이상, 64비트 ARM, OpenGL ES 3.2 기기에서 쓸 수 있습니다. 화면이 하나인 폰(LG V50)과 두 개인 기기(AYN Thor) 한 대씩에서만 확인했습니다.

1. [APK](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-Android-v0.3.5-beta1.apk)를 받아 설치하고, 처음 열 때 파일 접근 권한을 허용하세요.
2. 직접 덤프하고 복호화한 게임이나 홈브루를 내장 저장소나 SD 카드의 `roms/3ds/`에 넣으세요. 세이브와 설정은 내장 저장소의 `Peel/`에 저장됩니다.
3. 게임 중 **화면** 버튼으로 배치를 고르고, **F** 버튼으로 메뉴를 엽니다. 두 화면 기기나 게임패드를 써서 버튼이 안 보이면 위 화면의 그림 바깥을 누르세요.

퀄컴 기기에서는 목록의 **화면 → GPU 드라이버**에서 직접 받은 Vulkan 드라이버 ZIP을 설치할 수 있습니다. 앱에서 업데이트를 확인하지 않으며, 휴대기판의 일부 기능은 아직 없습니다. [자세한 안내](docs/android.ko.md)

<details><summary>받은 파일 확인 · SHA-256</summary>

RG DS series: `5ec52825e24353aefb36c386c36178e205f269e05ae53b28a00002408fa34776`

다른 파일: [Duo Lite](https://github.com/ievy3/Peel/releases/download/v0.3.5/SHA256SUMS-DuoLite) · [안드로이드](https://github.com/ievy3/Peel/releases/download/v0.3.5/SHA256SUMS-Android)

</details>

## Mii 설정 (v0.3.2)

Peel에는 Mii Maker와 본체 시스템 파일이 포함되어 있지 않습니다. 본인이 합법적으로 확보한 파일을 사용하세요. 안드로이드 시험판에서는 아직 시스템 파일을 가져올 수 없습니다.

1. Mii 얼굴을 표시하려면 SD2의 `peel/mii/`(Duo Lite는 `peel-duolite/mii/`)에 암호화되지 않은 `.app` 파일 하나를 넣으세요. 파일명은 `00000000.app`과 달라도 됩니다. 타이틀 ID는 `0004009B00010202`여야 합니다.
2. 라이브러리에서 **X**로 전체 설정을 열고 **시스템 → Mii → 시스템 파일 가져오기**로 이동하세요. **Mii 얼굴 데이터**를 선택하고 **X**를 누른 뒤 **설치됨** 표시를 확인하세요.
3. Mii를 만들거나 편집하려면 복호화된 `MiiMaker.cxi`도 두 카드 중 하나의 `roms/3ds/`에 넣으세요. Peel을 다시 열고 **시스템 → Mii → Mii Maker**를 선택하세요.

`system.zip`으로 설치하는 방법은 [Mii 설정 가이드](docs/guide.ko.md#mii-설정)를 참고하세요.

## 기본 조작

| 화면 | 버튼 | 동작 |
| --- | --- | --- |
| 게임 목록 | **SELECT** / **X** | 검색 / 설정 열기 |
| 게임 목록 | **F → SELECT** / **START** | 자동 배율 / 수동 저장이 있으면 슬롯 미리보기 |
| 플레이 중 | **F** | 일시정지 메뉴 열기 |
| 플레이 중 | **F + R1** / **F + L1** | 선택한 슬롯에 덮어쓰기 / 불러오기 |
| 플레이 중 | **F + L3** / **F + Y** | 화면 맞춤 전환 / FPS 표시 전환 |
| 플레이 중 | **F + START** | 게임 종료 후 목록으로 복귀 |

**안드로이드**에서는 게임을 누르면 선택되고 한 번 더 누르면 실행됩니다. 길게 누르면 플레이 카드가 열리고 옆으로 밀면 페이지가 넘어갑니다. 게임 중에는 화면의 **F** 버튼을 똑같이 쓰면 됩니다. 버튼이 안 보이면 위 화면의 그림 바깥을 누르세요.

[사용 설명서](docs/guide.ko.md) · [CIA 설치](docs/guide.ko.md#cia) · [그래픽과 모드](docs/guide.ko.md#그래픽과-게임별-모드) · [저장 데이터와 문제 해결](docs/guide.ko.md#저장-데이터와-문제-해결)

## 크레딧과 라이선스

[Noctil Patchworks (@ievy3)](https://github.com/ievy3)가 듀얼스크린 게임기에 맞춰 Azahar RF 코어를, RG DS Plus에 맞춰 Mesa 드라이버를 수정하고 듀얼스크린 프론트엔드와 독립 앱, 안드로이드판을 개발했습니다. Duo Lite의 화면 출력 코드는 [@rzrbld](https://github.com/rzrbld)의 [Duo Lite 포트](https://github.com/rzrbld/bananaos_duo)를 바탕으로 합니다.

Peel 자체 코드는 [GNU GPL 3판 이상](LICENSE)으로 배포합니다. 외부 구성 요소는 각자의 라이선스를 따릅니다. [크레딧과 라이선스](THIRD_PARTY.md)를 보세요.

[빌드](docs/build.md) · [테스트](test-device/README.md) · 소스: [RG DS series](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-3DS-v0.3.5-source.tar.gz), [Duo Lite](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-DuoLite-v0.3.5-beta1-source.tar.gz), [안드로이드](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-Android-v0.3.5-beta1-source.tar.gz) · [크레딧과 라이선스](THIRD_PARTY.md) · [추가 라이선스 고지문](vendor/THIRD-PARTY-NOTICES.txt) · [치트 데이터베이스](cheats/README.md)
