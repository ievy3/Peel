<p align="center"><a href="README.md">English</a> · <strong>한국어</strong> · <a href="README.zh-CN.md">简体中文</a></p>

<p align="center">
  <a href="assets/logo.png"><img src="assets/logo.png" width="256" height="256" alt="껍질을 벗긴 귤 안에 Peel 3DS라고 적힌 로고"></a>
</p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="최신 정식 릴리스"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/github-downloads.svg" alt="GitHub 릴리스 파일 누적 다운로드"></a>
</p>

<p align="center">RG DS Plus처럼 RAM이 적은 기기에서도 효율적으로 동작하도록 설계한 독립 실행형 Nintendo 3DS 에뮬레이터입니다.</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.1.0"><strong>v0.1.0 · 시험판</strong></a> · BananaOS 0.7.0 수동 설치</p>

Peel 3DS는 Azahar 에뮬레이션 코어와 듀얼 스크린용 Peel 프런트엔드를 사용합니다. RG DS Plus용 빌드는 OpenGL ES로 3DS의 위아래 화면을 렌더링해 기기의 두 화면에 각각 표시합니다.

<p align="center">
  <a href="assets/bananaos-home-mockup.png"><img src="assets/bananaos-home-mockup.png" width="46%" alt="BananaOS의 두 화면 중 아래쪽 홈 메뉴에서 Peel 3DS를 선택한 모습"></a>
  <a href="assets/peel-display-test-pause-menu.png"><img src="assets/peel-display-test-pause-menu.png" width="46%" alt="Peel 3DS 게임 일시정지 메뉴에서 Screen fit을 Half-way로 선택한 모습"></a><br>
  <em>왼쪽은 BananaOS 홈 화면, 오른쪽은 Peel 3DS의 게임 일시정지 메뉴를 보여주는 목업입니다.</em>
</p>

## 설치 방법

1. [Peel 3DS v0.1.0](https://github.com/ievy3/Peel-3DS/releases/tag/v0.1.0)의 **Assets**에서 `Peel-3DS-v0.1.0-BananaOS-aarch64.zip`을 받으세요.
2. 세이브를 백업하고 기기를 끈 뒤 첫 번째 SD 카드의 데이터 파티션 최상위에 압축을 푸세요. 기존 `store` 폴더에 병합하고 다른 앱은 그대로 두세요.
3. **앱 → Peel 3DS**를 여세요. **SELECT**로 게임을 검색하고 **X**로 설정을 엽니다. 설정에서 **R**을 두 번 누르면 인터페이스 언어를 바꿀 수 있습니다.

**RG DS Plus**는 순정 BananaOS 0.7.0 실기에서 테스트했습니다. **RG DS**는 실험적으로 지원합니다. 640×480 메뉴는 소프트웨어로 확인했고, 게임 구동과 터치는 실기 검증이 남아 있습니다.

## 에뮬레이터와 배포 버전

Peel 3DS v0.1.0은 **Peel r20**을 기반으로 합니다. 자동 프레임 건너뛰기는 기본으로 켜져 있습니다.

RG DS Plus용 r20은 수정된 Azahar 코어와 Mesa 26.3.1의 Panfrost 사용자 공간 드라이버를 함께 사용합니다. Peel은 자체 프로세스에서 이 드라이버의 패치 버전을 로드합니다. 패치를 통해 정점 셰이더와 캐시된 GPU 버퍼의 CPU 매핑을 재사용합니다.

내부 렌더링 해상도와 상단 화면의 표시 크기를 조절할 수 있고, 프레임 생성도 선택할 수 있습니다.

## 게임 호환성

Peel r20은 직접 소유한 Nintendo 3DS 게임의 복호화된 덤프 파일을 읽습니다.

**앱 → Peel 3DS**에서 두 SD 카드의 `roms/3ds` 폴더를 탐색할 수 있습니다. 목록에는 `.3ds`, `.cci`, `.cxi`, `.3dsx`, `.zcci` 파일이 표시됩니다. 게임이 없어도 내장 홈브루로 두 화면과 입력을 테스트할 수 있습니다. [테스트 빌드 안내](test-device/README.md)

**순정 BananaOS 0.7.0의 메모리 제약.** RG DS Plus용 순정 커널은 스왑과 zram을 비활성화하므로 앱을 설치해도 압축 스왑을 켤 수 없습니다. 메모리 사용량이 큰 게임은 장시간 플레이 중 메모리 부족으로 종료될 수 있습니다. 순정 실기에서의 게임별 호환성은 검증 중입니다. [순정 커널 설정](https://github.com/Bananalinux/BananaLinux/blob/v0.7.0/buildroot/board/rgds/linux-banana.fragment#L177-L180)

## 크레딧

- [Azahar](https://github.com/azahar-emu/azahar)는 Citra를 기반으로 한 Nintendo 3DS 에뮬레이션 코어를 제공합니다.
- [PeeledOS](https://github.com/ievy3/PeeledOS)는 듀얼 스크린 프런트엔드 Peel을 개발한 프로젝트입니다.
- [BananaOS](https://github.com/Bananalinux/BananaLinux)는 기기의 운영체제와 앱스토어를 제공합니다.
