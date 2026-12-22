<p align="center"><a href="README.md">English</a> · <strong>한국어</strong> · <a href="README.zh-CN.md">简体中文</a></p>

<p align="center"><a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="껍질을 벗긴 귤 안에 Peel 3DS라고 적힌 로고"></a></p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="최신 릴리스"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="https://img.shields.io/github/downloads/ievy3/Peel-3DS/total?label=GitHub%20Downloads&amp;color=176da3&amp;cacheSeconds=3600" alt="GitHub 릴리스 파일 누적 다운로드"></a>
  <a href="https://github.com/ievy3/Peel-3DS/blob/v0.3.0/LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0--or--later-167645" alt="Peel 3DS 라이선스 GPL-3.0-or-later"></a>
</p>

<p align="center">RG DS Plus에 맞춰 코어와 그래픽 드라이버를 최적화한 독립 실행형 듀얼스크린 Nintendo 3DS 에뮬레이터입니다.</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0"><strong>v0.3.0 · 프리릴리즈</strong></a> · BananaOS 0.7.0 및 0.8.0</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/download/v0.3.0/Peel-3DS-v0.3.0-BananaOS-aarch64.zip"><strong>설치 ZIP 다운로드 · AArch64 · 60.5 MiB</strong></a> · <a href="#bananaos에-설치하기">설치 방법</a> · <a href="https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.ko.md">사용 설명서</a></p>

<p align="center">
  <a href="assets/screenshots/v0.1.8/library-top-ko.png"><img src="assets/screenshots/v0.1.8/library-top-ko.png" width="48%" alt="가상 게임 8개가 있는 Peel 3DS 라이브러리에서 선택한 Skybound"></a>
  <a href="assets/screenshots/v0.1.8/fit-top-ko.png"><img src="assets/screenshots/v0.1.8/fit-top-ko.png" width="48%" alt="상단 화면에서 원래 비율과 위아래 여백을 보여 주는 미리보기"></a>
  <br>
  <a href="assets/screenshots/v0.1.8/library-bottom-ko.png"><img src="assets/screenshots/v0.1.8/library-bottom-ko.png" width="48%" alt="Skybound 실행과 해상도, 화면 맞춤을 조작하는 터치 화면"></a>
  <a href="assets/screenshots/v0.1.8/fit-bottom-ko.png"><img src="assets/screenshots/v0.1.8/fit-bottom-ko.png" width="48%" alt="상단 화면 맞춤에서 비율 유지를 선택한 빠른 설정"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · 왼쪽은 게임 목록, 오른쪽은 빠른 설정입니다. 가상 게임 8개의 아이콘은 AI로 만들었으며 설치 파일에 게임은 포함되지 않습니다.</sub></p>

<details><summary>관리 화면 보기</summary>

<p align="center">
  <a href="assets/screenshots/v0.1.8/manage-top-ko.png"><img src="assets/screenshots/v0.1.8/manage-top-ko.png" width="48%" alt="CIA 설치로 본편·업데이트·DLC를 관리할 수 있다는 상단 화면 안내"></a>
  <a href="assets/screenshots/v0.1.8/manage-bottom-ko.png"><img src="assets/screenshots/v0.1.8/manage-bottom-ko.png" width="48%" alt="게임별 모드와 설치 콘텐츠 바로가기가 있는 관리 메뉴"></a>
</p>
</details>

## v0.3.0 변경 사항

- **4:3 시야 확장(Vert+)**은 상단 3D 장면의 위아래를 더 넓게 보여 주는 실험 기능입니다. OpenGL에서 와이드 치트를 끄고 게임별 **그래픽 → 고급 설정 → 4:3 시야 확장 → 자동**을 선택한 뒤 게임을 다시 실행하세요. 2D 장면이 이어지면 5:3으로 돌아갑니다.
- **자동 배율**을 하단에만 적용하거나 두 화면에 모두 적용할 수 있습니다. **F → SELECT**에서 게임별 최소 배율을 정하세요. 두 화면 자동에서 상단 기본 최솟값은 1배이고, OpenGL에서 하단 기본 최솟값은 0.75배입니다. **F + Y**로 두 화면의 현재 배율을 확인하세요.
- **긴급 복구**는 메모리가 부족할 때 진행 상황을 저장하려고 시도합니다. 저장에 성공하면 다음 실행 때 복원할 수 있습니다. 게임 목록에서 저장 상태를 불러오면 저장 당시 자동 배율 모드가 이번 실행에만 적용됩니다. 게임 안에서도 자주 저장하세요.
- **Vulkan**은 실험 기능으로 게임에 따라 느려지거나 화면이 깨질 수 있습니다. 녹화와 Vert+는 기본 그래픽 방식인 OpenGL에서만 지원합니다. LCD 필터와 색감 보정은 두 방식 모두 지원합니다.

[0.3.0 전체 변경 사항과 감사의 글(영문)](https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0) · [이전 릴리즈 · v0.2.11](https://github.com/ievy3/Peel-3DS/releases/tag/v0.2.11)

## 주요 기능

- 위 화면에서 게임을 찾고 아래 터치 화면에서 실행하거나 즐겨찾기에 추가하세요.
- 게임마다 해상도와 화면 맞춤, 모드를 설정할 수 있습니다. 화면 키보드로 글자를 입력하고, 기울기 조작을 켜면 **L2** 또는 **R2**를 누른 채 왼쪽 스틱으로 기울기를 조절할 수 있습니다.
- 게임마다 세이브 스테이트 슬롯 5개를 쓸 수 있습니다. 빠른 이어하기를 켜면 종료한 지점부터 이어 할 수 있습니다. 게임 안에서도 수시로 저장하고 종료 전에 한 번 더 저장하세요.
- 게임마다 내장 목록의 치트를 켜거나 직접 Gateway 코드를 넣을 수 있습니다. 내장 치트는 기본으로 꺼져 있고 작동이 보장되지 않으니 먼저 세이브를 백업하세요.

## 게임별 설정 공유

<p align="center"><a href="https://ievy3.github.io/Peel-3DS-Settings/?lang=ko"><img src="assets/screenshots/settings/site-ko.png" width="720" alt="게임 이름이나 타이틀 ID로 검색하고 기기와 실측 기록으로 필터링하는 Peel 3DS Settings 한국어 화면"></a></p>

게임 이름이나 타이틀 ID로 검색하고 기기별로 설정을 비교해 보세요. 잘 맞는 값은 게임별 설정에 직접 입력할 수 있습니다. 앱에서 설정을 바로 내려받고 공유하는 기능은 [후속 업데이트](https://github.com/ievy3/Peel-3DS/milestone/14)에서 추가할 계획입니다.

[Peel 3DS Settings](https://ievy3.github.io/Peel-3DS-Settings/?lang=ko) · [내 설정 공유하기](https://github.com/ievy3/Peel-3DS-Settings/issues/new?template=share-settings-ko.yml)

<a id="bananaos-070에-설치하기"></a>

## BananaOS에 설치하기

**RG DS Plus**에서 실기 테스트를 진행했습니다. **RG DS**는 실험적으로 지원하며 640×480 화면 배치만 소프트웨어로 확인했습니다.

**v0.1.4 이상에서 업데이트하려면** 먼저 게임 안에서 저장하고 데이터를 백업하세요. Wi-Fi에 연결한 뒤 **X → 시스템 → START → 업데이트 채널 → 베타**를 선택하고 [업데이트를 확인하세요](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.ko.md#자체-업데이트). 구버전에서는 **프리릴리즈 포함**을 켜세요. 안정판 채널에는 v0.3.0이 표시되지 않습니다.

1. [릴리즈 페이지](https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0)에서 BananaOS용 AArch64 설치 ZIP을 받으세요. 기기 전원을 끄고 첫 번째 SD 카드를 꺼낸 뒤 기존 `peel/`과 `3ds-dev/` 폴더가 있다면 백업하세요.
2. **첫 번째 카드의 데이터 파티션 최상위**에 압축을 푸세요. 기존 `store/` 폴더와 병합하고 Peel 파일만 덮어쓰세요. `store/tiles/Peel 3DS.sh`가 있는지 확인하세요.
3. 직접 덤프하고 복호화한 게임이나 홈브루를 첫 번째 또는 두 번째 카드의 `roms/3ds/`에 넣으세요. 설치 파일에는 게임과 본체 키가 없습니다.
4. 카드를 다시 꽂고 전원을 켠 뒤 [**앱 → Peel 3DS**](assets/screenshots/bananaos-apps.png)에서 **A**로 게임을 실행하세요. 목록이 비어 있으면 **홈브루 → 화면 및 입력 테스트**로 조작을 확인할 수 있습니다.

**설치 파일 확인** · v0.2.11부터 앱 내 업데이트는 두 채널 모두 설치 전에 [ZIP 전자서명](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/release-signing.ko.md)을 확인합니다. GitHub의 Verified 표시는 소스 커밋의 서명이 확인됐다는 뜻입니다. 직접 설치할 때는 ZIP의 SHA-256을 아래 값과 비교하세요.

<details><summary>설치 파일 확인 · SHA-256</summary><code>d0a2a8aeb5392bee83d35950750ac6df9e4e7ca2312047ad4e3738ec8423d389</code></details>

## 기본 조작

| 화면 | 버튼 | 동작 |
| --- | --- | --- |
| 게임 목록 | **SELECT** / **X** | 검색 / 설정 열기 |
| 게임 목록 | **F → SELECT** / **START** | 자동 배율 / 수동 저장이 있으면 슬롯 미리보기 |
| 플레이 중 | **F** | 일시정지 메뉴 열기 |
| 플레이 중 | **F + R1** / **F + L1** | 선택한 슬롯에 덮어쓰기 / 불러오기 |
| 플레이 중 | **F + L3** / **F + Y** | 화면 맞춤 전환 / FPS 표시 전환 |
| 플레이 중 | **F + START** | 게임 종료 후 목록으로 복귀 |

[사용 설명서](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.ko.md) · [CIA 설치](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.ko.md#cia) · [그래픽과 모드](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.ko.md#그래픽과-게임별-모드) · [저장 데이터와 문제 해결](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.ko.md#저장-데이터와-문제-해결)

## 크레딧과 라이선스

[Noctil Patchworks (@ievy3)](https://github.com/ievy3)가 RG DS Plus에 맞춰 Azahar RF 코어와 Mesa 드라이버를 수정하고 듀얼스크린 프론트엔드와 독립 앱을 개발했습니다.

Peel 자체 코드는 [GNU GPL 3판 이상](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/LICENSE)으로 배포합니다. 외부 구성 요소는 각자의 라이선스를 따릅니다. [크레딧과 라이선스](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/THIRD_PARTY.md)를 보세요.

[빌드](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/build.md) · [테스트](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/test-device/README.md) · [런타임 소스](https://github.com/ievy3/Peel-3DS/releases/download/v0.3.0/Peel-3DS-v0.3.0-source.tar.gz) · [크레딧과 라이선스](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/THIRD_PARTY.md) · [추가 라이선스 고지문](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/test-device/vendor/THIRD-PARTY-NOTICES.txt) · [치트 데이터베이스](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/cheats/README.md)
