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

Peel 3DS는 Azahar 에뮬레이션 코어와 PeeledOS에서 개발한 Peel 프런트엔드를 사용합니다. RG DS Plus용 빌드는 OpenGL ES로 3DS의 위아래 화면을 렌더링해 기기의 두 화면에 각각 표시합니다.

<p align="center">
  <a href="assets/bananaos-home-mockup.png"><img src="assets/bananaos-home-mockup.png" width="320" alt="BananaOS의 두 화면 중 아래쪽 홈 메뉴에서 Peel 3DS를 선택한 모습"></a><br>
  <em>BananaOS 홈 화면에서 Peel 3DS를 선택한 모습을 보여주는 합성 이미지입니다.</em>
</p>

## 출시 안내

첫 버전은 Anbernic RG DS Plus를 대상으로 개발 중이며, BananaOS 앱스토어에서 배포할 예정입니다. 지금 RG DS Plus에서 기존 에뮬레이터를 사용하려면 [PeeledOS의 3DS 게임 실행 안내](https://github.com/ievy3/PeeledOS#play-3ds-games-with-peel)를 참고하세요.

## 게임 호환성

현재 PeeledOS 버전은 `roms/3ds/`에서 사용자가 소유한 3DS 게임의 복호화된 덤프 파일을 읽습니다. 단독 앱의 RG DS Plus 실기 게임 호환성은 아직 확인되지 않았습니다.

## 크레딧

- [Azahar](https://github.com/azahar-emu/azahar)는 Citra를 기반으로 한 Nintendo 3DS 에뮬레이션 코어를 제공합니다.
- [PeeledOS](https://github.com/ievy3/PeeledOS)는 듀얼 스크린 프런트엔드 Peel을 개발한 프로젝트입니다.
- [BananaOS](https://github.com/Bananalinux/BananaLinux)는 기기의 운영체제와 앱스토어를 제공합니다.
