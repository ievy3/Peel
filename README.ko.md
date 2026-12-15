<p align="center"><a href="README.md">English</a> · <strong>한국어</strong> · <a href="README.zh-CN.md">简体中文</a></p>

<p align="center">
  <a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="껍질을 벗긴 귤 안에 Peel 3DS라고 적힌 로고"></a>
</p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="최신 릴리스"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="https://img.shields.io/github/downloads/ievy3/Peel-3DS/total?label=GitHub%20Downloads&amp;color=176da3&amp;cacheSeconds=3600" alt="GitHub 릴리스 파일 누적 다운로드"></a>
</p>

<p align="center">RG DS Plus에 맞춰 코어와 그래픽 드라이버를 최적화한 독립 실행형 듀얼스크린 Nintendo 3DS 에뮬레이터입니다.</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.1.8"><strong>v0.1.8 · 프리릴리즈</strong></a> · BananaOS 0.7.0</p>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases/download/v0.1.8/Peel-3DS-v0.1.8-BananaOS-aarch64.zip"><strong>설치 ZIP 다운로드 · AArch64 · 32.9 MiB</strong></a> · <a href="#bananaos-070에-설치하기">설치 방법</a> · <a href="THIRD_PARTY.md">크레딧과 소스</a>
</p>

<p align="center">
  <a href="assets/screenshots/v0.1.8/library-top-ko.png"><img src="assets/screenshots/v0.1.8/library-top-ko.png" width="48%" alt="가상 게임 8개가 있는 Peel 3DS 라이브러리에서 선택한 Skybound"></a>
  <a href="assets/screenshots/v0.1.8/library-bottom-ko.png"><img src="assets/screenshots/v0.1.8/library-bottom-ko.png" width="48%" alt="Skybound 실행과 해상도, 화면 맞춤을 조작하는 터치 화면"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · 가상 게임 8개로 꾸민 라이브러리입니다. 아이콘은 AI로 만들었으며 설치 파일에 게임은 포함되지 않습니다.</sub></p>

## v0.1.8 변경 사항

- **설정 그림 설명** · 화면 비율, 프레임 건너뛰기, 하단 해상도 등 17개 설정을 상단 화면에서 그림으로 확인할 수 있습니다. 관리 카드에는 게임, SD 카드, 기기 중 어디에 적용되는지 표시합니다.
- **모드 미리보기** · **X → 관리 → Y**에서 방향키로 파일 구성을 확인한 뒤 **A**로 적용하거나 **B**로 취소하세요. 이제 개별 프로필의 `exheader.bin`도 읽고 검사합니다.
- **3DS 시작 언어** · 시스템에서 다음 실행에 적용될 언어와 지역을 확인하세요. 지역을 고정해도 게임이 처음 언어를 요청할 때부터 선택값을 전달합니다.
- **플레이 카드** · 실행 기록이나 추천에서 **Y**를 누르면 두 화면의 상세 기록을 볼 수 있습니다. 렌더 타깃 축소도 비교할 수 있고, 측정값이 부족하면 추천을 보류합니다.

<details>
<summary>빠른 설정과 관리 화면 보기</summary>

<p align="center">
  <a href="assets/screenshots/v0.1.8/fit-top-ko.png"><img src="assets/screenshots/v0.1.8/fit-top-ko.png" width="44%" alt="상단 화면에서 원래 비율과 위아래 여백을 보여 주는 미리보기"></a>
  <a href="assets/screenshots/v0.1.8/manage-top-ko.png"><img src="assets/screenshots/v0.1.8/manage-top-ko.png" width="44%" alt="CIA 설치로 본편·업데이트·DLC를 관리할 수 있다는 상단 화면 안내"></a>
  <br>
  <a href="assets/screenshots/v0.1.8/fit-bottom-ko.png"><img src="assets/screenshots/v0.1.8/fit-bottom-ko.png" width="44%" alt="상단 화면 맞춤에서 비율 유지를 선택한 빠른 설정"></a>
  <a href="assets/screenshots/v0.1.8/manage-bottom-ko.png"><img src="assets/screenshots/v0.1.8/manage-bottom-ko.png" width="44%" alt="게임별 모드와 설치 콘텐츠 바로가기가 있는 관리 메뉴"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · RG DS Plus에서 캡처한 빠른 설정(왼쪽)과 관리 메뉴(오른쪽)입니다. 각 열에서 위는 상단 화면, 아래는 터치 화면입니다.</sub></p>

</details>

## Peel 3DS 사용법

앞으로 Peel 개발은 **Peel 3DS**에서 이어갑니다. [PeeledOS 펌웨어](https://github.com/ievy3/PeeledOS) 개발은 종료했습니다. 이 ZIP은 BananaOS 0.7.0용 독립 앱 설치 파일입니다.

- **v0.1.4~v0.1.7 사용자**는 프리릴리즈 포함을 켜고 업데이트를 확인하세요. 그보다 오래된 버전에서는 ZIP으로 직접 설치하세요.
- **[자체 업데이트](docs/guide.ko.md#자체-업데이트)** · 라이브러리에서 **X → R 두 번 → START**를 누르세요. 새 버전이 나오면 **다운로드 및 설치**를 선택하고 **A**를 두 번 누르세요.
- **[이전 버전 복구](docs/guide.ko.md#이전-버전-복구)** · 앱 안에서 업데이트한 뒤에는 같은 메뉴에서 백업 버전을 확인하고 되돌릴 수 있습니다. ZIP으로 직접 설치하면 복구본이 생기지 않습니다.
- **세이브 스테이트** · 일시정지 메뉴에서 **좌우**로 슬롯 1~5를 선택하고 **A**를 두 번 눌러 저장하거나 불러옵니다. **F + R1**은 선택한 슬롯에 바로 덮어쓰고 **F + L1**은 불러옵니다. 수동 로드 직전으로 돌아가려면 불러오기 1번 슬롯에서 왼쪽을 눌러 **실행 취소**를 선택하세요.
- **CIA** · 직접 덤프한 파일만 지원하며, 암호화된 파일은 설치되지 않습니다. 사용 권한이 있는 `.cia`를 `roms/3ds`에 넣고 **설치** 탭에서 **A**로 내용을 확인한 뒤 게임·업데이트·DLC를 설치하세요. 해시가 일치하지 않으면 설치가 중단됩니다. DLC에는 타이틀과 일치하는 티켓이 필요합니다. 업데이트나 DLC를 설치하면 이전 세이브 스테이트가 호환되지 않을 수 있습니다.
- 게임 목록에서 **F**로 플레이 카드를 열어 저장한 장면과 플레이 시간, 최근 기록을 보고 설정을 비교하세요. 추천을 직접 적용하고 되돌릴 수 있습니다.
- **메뉴 메모리 회수**는 BananaOS 0.7.0을 쓰는 RG DS Plus에서 게임 실행 시 동작합니다. 홈 메뉴 복귀에 문제가 있으면 **X → 시스템**에서 끄세요.
- **자동 배율**은 기본으로 꺼져 있는 실험 기능입니다. 내부 해상도 1배에서 **F → Select**로 게임별로 켭니다. 목록과 일시정지 메뉴에 공통 아이콘과 효과음 5종을 적용했습니다.
- **기본값**은 정밀 곱셈 끔, 모드 끔, 드라이버 캐시 한도 2GB입니다. 기존 설정은 유지됩니다.

[그래픽과 게임별 모드](docs/guide.ko.md#그래픽과-게임별-모드) · [런타임 소스 묶음](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.8/Peel-3DS-v0.1.8-source.tar.gz)

## Peel은 무엇이 다른가요?

- **듀얼스크린 게임 목록** — 위 화면에서 게임을 고르고 아래 화면을 터치해 실행하거나 즐겨찾기에 추가하세요.
- **게임별 설정** — 게임마다 해상도, 상단 화면 비율, 업스케일링을 따로 설정할 수 있습니다.
- **RG DS Plus 최적화** — Peel r27 코어와 수정한 Mesa 드라이버는 Mali-G52에서 셰이더를 재사용하고 CPU와 GPU 사이의 데이터 복사를 줄입니다. 이 드라이버는 Peel에서만 사용합니다.
- **프레임 건너뛰기** — 자동 프레임 건너뛰기는 게임 속도가 떨어질 때 상단 화면의 그리기 횟수를 줄입니다.

[코어와 드라이버 변경 내역 · r1–r20 개발 이력과 실측 결과](docs/r20.ko.md)

## BananaOS 0.7.0에 설치하기

**RG DS Plus**에서는 메뉴 조작과 짧은 게임 플레이를 확인했습니다. **RG DS**는 640×480 화면 배치만 소프트웨어로 확인했으며, 실기에서는 아직 테스트하지 않았습니다.

1. [v0.1.8 ZIP](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.8/Peel-3DS-v0.1.8-BananaOS-aarch64.zip)을 받으세요. 이전 버전에서 업데이트할 때는 기존 앱 파일을 덮어쓰세요.
2. 기기 전원을 끄고 첫 번째 SD 카드를 꺼내세요. 기존 `peel/`과 `3ds-dev/` 폴더가 있다면 백업하세요.
3. **첫 번째 카드의 데이터 파티션 최상위**에 압축을 푸세요. 다른 앱은 유지한 채 기존 `store/` 폴더와 병합하고 `store/tiles/Peel 3DS.sh`가 있는지 확인하세요.
4. 직접 덤프하고 복호화한 게임이나 홈브루를 첫 번째 또는 두 번째 카드의 `roms/3ds/`에 넣으세요. 설치 파일에는 상용 게임과 본체 키가 없습니다.
5. 카드를 다시 꽂고 [**앱 → Peel 3DS**](assets/screenshots/bananaos-apps.png)를 열어 **A**로 게임을 실행하세요.

**게임 없이 테스트하려면** 빈 게임 목록에서 **Test controls**를 선택해 버튼과 터치 입력을 확인하세요.

<details>
<summary>설치 파일 확인 · SHA-256</summary>

```text
387d6d22a7ac88c9eb670b1e9df8fefdce2579b782ddc9d5d170bdb64096116b
```

</details>

## 기본 조작

| 화면 | 버튼 | 동작 |
| --- | --- | --- |
| 일시정지 중 | **X** | 그래픽 및 모드 열기 |
| 게임 목록 | **Select** | 현재 탭에서 검색 |
| 게임 목록 | **X** → **Y** | 전체 설정을 열고 선택한 게임의 설정으로 전환 |
| 플레이 중 | **F** | 일시정지 메뉴 열기 |
| 플레이 중 | **F + L3** | 상단 화면 맞춤 전환 |
| 플레이 중 | **F + Y** | FPS 표시 전환 |
| 플레이 중 | **F + Start** | 게임 종료 후 목록으로 복귀 |

메모리를 많이 쓰는 게임은 장시간 플레이 중에 종료될 수 있습니다. 수시로 저장하고, 종료 전에도 게임 안에서 저장하세요.

[사용 설명서](docs/guide.ko.md) · [그래픽과 언어 설정](docs/guide.ko.md#전체-설정과-게임별-설정) · [저장 데이터와 문제 해결](docs/guide.ko.md#저장-데이터와-문제-해결)

## 크레딧과 라이선스

[Noctil Patchworks (@ievy3)](https://github.com/ievy3)가 RG DS Plus에 맞춰 Azahar RF 코어와 Mesa 드라이버를 수정하고 듀얼스크린 프론트엔드와 독립 앱을 개발했습니다.

[빌드와 테스트](test-device/README.md) · [크레딧, 라이선스와 소스 코드](THIRD_PARTY.md) · [추가 라이선스 고지문](test-device/vendor/THIRD-PARTY-NOTICES.txt)
