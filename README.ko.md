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

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.2.0"><strong>v0.2.0 · 프리릴리즈</strong></a> · BananaOS 0.7.0</p>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases/download/v0.2.0/Peel-3DS-v0.2.0-BananaOS-aarch64.zip"><strong>설치 ZIP 다운로드 · AArch64 · 33.1 MiB</strong></a> · <a href="#bananaos-070에-설치하기">설치 방법</a> · <a href="THIRD_PARTY.md">크레딧과 소스</a>
</p>

<p align="center">
  <a href="assets/screenshots/v0.1.8/library-top-ko.png"><img src="assets/screenshots/v0.1.8/library-top-ko.png" width="48%" alt="가상 게임 8개가 있는 Peel 3DS 라이브러리에서 선택한 Skybound"></a>
  <a href="assets/screenshots/v0.1.8/fit-top-ko.png"><img src="assets/screenshots/v0.1.8/fit-top-ko.png" width="48%" alt="상단 화면에서 원래 비율과 위아래 여백을 보여 주는 미리보기"></a>
  <br>
  <a href="assets/screenshots/v0.1.8/library-bottom-ko.png"><img src="assets/screenshots/v0.1.8/library-bottom-ko.png" width="48%" alt="Skybound 실행과 해상도, 화면 맞춤을 조작하는 터치 화면"></a>
  <a href="assets/screenshots/v0.1.8/fit-bottom-ko.png"><img src="assets/screenshots/v0.1.8/fit-bottom-ko.png" width="48%" alt="상단 화면 맞춤에서 비율 유지를 선택한 빠른 설정"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · 왼쪽은 게임 목록, 오른쪽은 빠른 설정입니다. 가상 게임 8개의 아이콘은 AI로 만들었으며 설치 파일에 게임은 포함되지 않습니다.</sub></p>

## v0.2.0 변경 사항

- **게임별 버튼 배치** — **X → 입력**에서 **버튼 배치**에 커서를 놓고 **Y**로 적용 범위를 고르세요. 십자키와 왼쪽 스틱을 교체하거나 버튼을 바꾸고 다른 게임의 배치를 복사할 수 있어요. **START**로 적용하고 **B**로 취소합니다.
- **게임 이름 변경** — **F → 아래 → 게임 이름 변경**에서 표시 이름을 바꿔도 파일과 세이브는 그대로 유지됩니다.
- **저장·불러오기 단축키** — **F + R1**이나 **F + L1** 사용 후 실제 버튼 상태를 다시 읽어 F를 뗐는데도 입력이 막히던 문제를 수정했습니다.
- **메뉴와 소리** — 긴 제목을 두 줄까지 표시하고, 빠르게 이동할 때 효과음이 부드럽게 이어집니다. **시스템 → SELECT → X**로 빠른 안내를 다시 볼 수 있습니다.
- **첫 실행 끊김 완화** — r29 코어가 컴파일된 정점 셰이더를 재사용하고 내장 드라이버가 캐시 검색과 기록 시간을 줄입니다. 기존 캐시는 그대로 사용하세요.

## v0.1.10 R2 기울이기 수정

일시정지 메뉴에서 **R2 기울이기**를 켜거나 끄면 게임에 돌아오자마자 적용됩니다. **R2**를 누른 채 왼쪽 스틱을 움직이면 기울어지고, R2를 놓으면 수평으로 돌아옵니다. v0.1.9에서는 게임을 다시 시작해야 했습니다.

## v0.1.9 변경 사항

- **게임 키보드**가 필요한 장면에서 터치나 방향키로 입력할 수 있습니다. **Y**로 언어를 바꾸고 **Shift** 또는 **X**를 빠르게 두 번 눌러 대문자를 고정하세요.
- **R2 기울이기**를 입력 설정에서 켜고 **R2**를 누른 채 왼쪽 스틱을 움직이세요. R2를 놓으면 수평으로 돌아옵니다. 기본값은 꺼짐입니다.
- **빠른 이어하기**를 게임별로 켜면 종료 시 수동 슬롯과 별도로 저장합니다. 다음 실행에서 이어하기와 일반 실행 중 선택하세요. 게임 도구는 목록에서 **F → 아래**로 엽니다.
- **게임별 성능 추천**에서 **START**로 직접 사용한 설정을 최대 32개까지 비교하세요. 기록은 기기에만 남고 전체 용량은 10MB 이내입니다.
- **셰이더 끊김 완화**를 위해 r28 코어는 캐시를 백그라운드에서 기록하고 내장 Mesa 드라이버는 더 많은 셰이더를 재사용합니다. 기존 캐시도 유지됩니다.
- **업데이트 백업**은 새 앱의 첫 화면이 정상적으로 뜬 뒤 직전 버전 하나만 남깁니다.

<details>
<summary>관리 화면 보기</summary>

<p align="center">
  <a href="assets/screenshots/v0.1.8/manage-top-ko.png"><img src="assets/screenshots/v0.1.8/manage-top-ko.png" width="48%" alt="CIA 설치로 본편·업데이트·DLC를 관리할 수 있다는 상단 화면 안내"></a>
  <a href="assets/screenshots/v0.1.8/manage-bottom-ko.png"><img src="assets/screenshots/v0.1.8/manage-bottom-ko.png" width="48%" alt="게임별 모드와 설치 콘텐츠 바로가기가 있는 관리 메뉴"></a>
</p>

<p align="center"><sub>RG DS Plus에서 캡처한 관리 메뉴입니다. 왼쪽은 상단 화면, 오른쪽은 터치 화면입니다.</sub></p>

</details>

## Peel 3DS 사용법

앞으로 Peel 개발은 **Peel 3DS**에서 이어갑니다. [PeeledOS 펌웨어](https://github.com/ievy3/PeeledOS) 개발은 종료했습니다. 이 ZIP은 BananaOS 0.7.0용 독립 앱 설치 파일입니다.

- **v0.1.4~v0.1.10 사용자**는 프리릴리즈 포함을 켜고 업데이트를 확인하세요. 그보다 오래된 버전에서는 ZIP으로 직접 설치하세요.
- **[자체 업데이트](docs/guide.ko.md#자체-업데이트)** · 라이브러리에서 **X → R 두 번 → START**를 누르세요. 새 버전이 나오면 **다운로드 및 설치**를 선택하고 **A**를 두 번 누르세요.
- **[이전 버전 복구](docs/guide.ko.md#이전-버전-복구)** · 앱 안에서 업데이트한 뒤에는 같은 메뉴에서 백업 버전을 확인하고 되돌릴 수 있습니다. ZIP으로 직접 설치하면 복구본이 생기지 않습니다.
- **세이브 스테이트** · 일시정지 메뉴에서 **좌우**로 슬롯 1~5를 선택하고 **A**를 두 번 눌러 저장하거나 불러옵니다. **F + R1**은 선택한 슬롯에 바로 덮어쓰고 **F + L1**은 불러옵니다. 수동 로드 직전으로 돌아가려면 불러오기 1번 슬롯에서 왼쪽을 눌러 **실행 취소**를 선택하세요.
- **CIA** · 직접 덤프한 파일만 지원하며, 암호화된 파일은 설치되지 않습니다. 사용 권한이 있는 `.cia`를 `roms/3ds`에 넣고 **설치** 탭에서 **A**로 내용을 확인한 뒤 게임·업데이트·DLC를 설치하세요. 해시가 일치하지 않으면 설치가 중단됩니다. DLC에는 타이틀과 일치하는 티켓이 필요합니다. 업데이트나 DLC를 설치하면 이전 세이브 스테이트가 호환되지 않을 수 있습니다.
- 게임 목록에서 **F**로 플레이 카드를 열어 저장한 장면과 플레이 시간, 최근 기록을 보고 설정을 비교하세요. 추천을 직접 적용하고 되돌릴 수 있습니다.
- **메뉴 메모리 회수**는 BananaOS 0.7.0을 쓰는 RG DS Plus에서 게임 실행 시 동작합니다. 홈 메뉴 복귀에 문제가 있으면 **X → 시스템**에서 끄세요.
- **자동 배율**은 기본으로 꺼져 있는 실험 기능입니다. 내부 해상도 1배에서 **F → Select**로 게임별로 켭니다. 목록과 일시정지 메뉴에 공통 아이콘과 효과음 5종을 적용했습니다.
- **기본값**은 정밀 곱셈 끔, 모드 끔, 드라이버 캐시 한도 2GB입니다. 기존 설정은 유지됩니다.

[그래픽과 게임별 모드](docs/guide.ko.md#그래픽과-게임별-모드) · [런타임 소스 묶음](https://github.com/ievy3/Peel-3DS/releases/download/v0.2.0/Peel-3DS-v0.2.0-source.tar.gz)

## Peel은 무엇이 다른가요?

- **듀얼스크린 게임 목록** — 위 화면에서 게임을 고르고 아래 화면을 터치해 실행하거나 즐겨찾기에 추가하세요.
- **게임별 설정** — 게임마다 해상도, 상단 화면 비율, 업스케일링을 따로 설정할 수 있습니다.
- **RG DS Plus 최적화** — Peel r29 코어와 수정한 Mesa 드라이버는 Mali-G52에서 셰이더를 재사용하고 CPU와 GPU 사이의 데이터 복사를 줄입니다. 이 드라이버는 Peel에서만 사용합니다.
- **프레임 건너뛰기** — 자동 프레임 건너뛰기는 게임 속도가 떨어질 때 상단 화면의 그리기 횟수를 줄입니다.

[코어와 드라이버 변경 내역 · r1–r20 개발 이력과 실측 결과](docs/r20.ko.md)

## BananaOS 0.7.0에 설치하기

**RG DS Plus**에서는 메뉴 조작과 짧은 게임 플레이를 확인했습니다. **RG DS**는 640×480 화면 배치만 소프트웨어로 확인했으며, 실기에서는 아직 테스트하지 않았습니다.

1. [v0.2.0 ZIP](https://github.com/ievy3/Peel-3DS/releases/download/v0.2.0/Peel-3DS-v0.2.0-BananaOS-aarch64.zip)을 받으세요. 이전 버전에서 업데이트할 때는 기존 앱 파일을 덮어쓰세요.
2. 기기 전원을 끄고 첫 번째 SD 카드를 꺼내세요. 기존 `peel/`과 `3ds-dev/` 폴더가 있다면 백업하세요.
3. **첫 번째 카드의 데이터 파티션 최상위**에 압축을 푸세요. 다른 앱은 유지한 채 기존 `store/` 폴더와 병합하고 `store/tiles/Peel 3DS.sh`가 있는지 확인하세요.
4. 직접 덤프하고 복호화한 게임이나 홈브루를 첫 번째 또는 두 번째 카드의 `roms/3ds/`에 넣으세요. 설치 파일에는 상용 게임과 본체 키가 없습니다.
5. 카드를 다시 꽂고 [**앱 → Peel 3DS**](assets/screenshots/bananaos-apps.png)를 열어 **A**로 게임을 실행하세요.

**게임 없이 테스트하려면** 빈 게임 목록에서 **Test controls**를 선택해 버튼과 터치 입력을 확인하세요.

<details>
<summary>설치 파일 확인 · SHA-256</summary>

```text
cba79019f503d27e5bf3831a09b36d9a7ca293d73b5615d71bbdc86c84a4c194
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
