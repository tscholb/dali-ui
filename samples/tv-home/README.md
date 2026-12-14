# tv-home

Ubuntu용 DALi UI C++ 샘플입니다. 가상 스트리밍 서비스 NOVA의 홈에서 방향키로 왼쪽 메뉴와 추천·라이브·앱 탭을 탐색할 수 있습니다. 이미지 보관 방식, 디코드 요청 크기, 그라디언트 표현을 바꿔 가며 메모리 사용량을 비교해 보세요. 포함된 이미지로 실행하며 네트워크 요청이나 방송 재생은 하지 않습니다.

## 빌드와 실행

명령은 모두 이 브랜치의 `dali-ui` 루트에서 실행합니다. `samples/CMakeLists.txt`가 이 샘플을 자동으로 찾습니다. 기본 실행에는 전용 SDK, Node.js, 이미지 서버가 필요하지 않습니다.

Ubuntu에서 C++17, CMake, pkg-config, 한글 글꼴과 호환되는 DALi 3 core, adaptor, ui-foundation, ui-components가 필요합니다. 기존 DALi 빌드 환경을 사용하세요. `DESKTOP_PREFIX`가 설정되어 있으면 스크립트가 해당 설치 경로 아래의 lib, lib64 및 pkgconfig를 먼저 찾습니다. 여러 버전이 설치되어 있다면 아래 명령으로 실행에 사용할 환경을 확인하세요.

```bash
./samples/tv-home/run.sh --help
./samples/tv-home/run.sh --build --test
```

일반 창 실행은 X11 또는 XWayland에 접근할 수 있는 Ubuntu 터미널에서 합니다. 첫 실행과 코드 변경 직후에는 `--build`를 넣습니다. 이후에는 인수 없이 실행해도 됩니다.

```bash
./samples/tv-home/run.sh --build
```

실행 스크립트는 기본 1920×1080 창으로 엽니다. 기본 빌드 디렉터리는 `samples/tv-home/.cache/build`입니다. `TV_HOME_BUILD_DIR`로 경로를, `JOBS`로 병렬 빌드 수를 지정할 수 있습니다. 직접 CMake를 사용할 경우 다음과 같이 실행합니다.

```bash
cmake -S samples -B build/tv-home -DDALI_UI_SAMPLE_LIST=tv-home -DCMAKE_BUILD_TYPE=Release
cmake --build build/tv-home --target tv-home.example -j4
./samples/tv-home/run.sh --width 1280 --height 720
```

실행 파일은 `samples/tv-home/bin/tv-home.example`입니다. 스크립트는 리소스 폴더를 지정하고 아래 값을 기본으로 설정합니다. 직접 바이너리를 실행할 때는 같은 값으로 맞춰 주세요.

```bash
export DALI_LOAD_IMAGE_YUV_PLANES=1
export DALI_ENABLE_DECODE_JPEG_TO_YUV_420=1
export DALI_ENABLE_DECODE_JPEG_TO_YUV_444=0
```

## 첫 화면에서 해 볼 실험

처음에는 앱 줄에 포커스가 있습니다. M을 누르고 준비 수가 전체와 같아지면 G를 누릅니다. 배너의 왼쪽과 아래쪽 음영이 유지되는지, 텍스처 픽셀 용량이 얼마나 변하는지 확인합니다. G를 다시 눌러 원복합니다. 다음으로 D를 켜고 카드 줄을 이동합니다. 같은 사진을 섬네일, 배너, 상세 화면에 다른 크기로 요청할 때 텍스처가 추가될 수도 있습니다.

| 키 | 동작 |
| --- | --- |
| 방향키 | 줄과 항목 이동. 첫 항목에서 왼쪽으로 가면 메뉴가 열립니다. 시작 위치에서 위로 한 번은 탭, 두 번은 배너입니다. |
| Enter / Space | 앱별 추천, 탭 선택, 상세 보기. 상세에서 한 번 더 누르면 현재 세션의 보관함에 추가하거나 삭제합니다. |
| Esc / Backspace | 상세, 진단 화면, 메뉴를 닫거나 홈으로 돌아갑니다. 기본 홈에서는 종료합니다. |
| H / Home, Q | 홈 복귀, 종료 |
| M | 텍스처와 프로세스 RSS 표시 |
| G | 알려진 단색 알파 마스크를 원본 PNG·WebP와 `Gradient::Linear`로 전환 |
| D | 원본 크기와 화면 크기 요청 전환. 각 축을 원본 이내로 제한하며 그라디언트와 보조 UI는 제외합니다. |
| C | 기본 화면 뒤에 카탈로그의 모든 항목을 8×8 뷰로 추가합니다. 별도 원본 크기를 요청합니다. 다시 누르면 추가 뷰를 분리합니다. |
| B | 자동 탐색 시작 또는 중지. 홈 복귀, 가로·세로 스크롤과 탭 전환을 수행합니다. |

## 측정 방법

```bash
./samples/tv-home/run.sh --compare
TV_HOME_MODES=md TV_HOME_CSV="$PWD/fit.csv" ./samples/tv-home/run.sh
```

첫 명령은 기본 모드와 G 모드에서 같은 키 순서를 각각 새 프로세스로 실행합니다. 실행한 위치에 고유한 `tv-home-ab.*` 폴더와 `raster.csv`, `linear.csv`가 생깁니다. 각 실행은 약 25초입니다. 한 단계에 약 1.2초를 쓰며 300ms마다 기록합니다. `ready == views`인 같은 step의 마지막 기록을 비교하세요. 모든 이미지가 준비되기 전에 다음 단계로 넘어갈 수 있습니다.

- `TV_HOME_MODES`는 시작할 때 적용할 소문자 g, d, c, m 조합입니다. `TV_HOME_TOUR=1`은 자동 탐색 후 종료합니다. `TV_HOME_RES`는 대체 res 경로입니다.
- `state`는 탭, 행, 열, 메뉴, 배너, 상세 항목 순서입니다. 행 -2는 배너, -1은 탭, 0은 앱, 1 이상은 콘텐츠입니다.
- `pixel_mib`는 현재 이미지와 그라디언트 뷰의 각 renderer에서 TextureSet을 읽어 동일한 Texture 객체를 한 번만 합산합니다. 식은 너비 × 높이 × Pixel 포맷의 바이트 수입니다. YUV는 여러 텍스처로 셉니다. 여러 뷰가 한 텍스처를 가리키면 수량이 줄어듭니다.
- 글꼴, 화면 버퍼, 연결이 끊긴 캐시, 드라이버 정렬, 밉맵은 집계하지 않습니다. `rss_mib`는 Linux /proc/self/status의 VmRSS입니다. 두 값으로 GPU 실사용량이나 메모리 누수를 확정할 수 없습니다. 특히 C를 해제했을 때 집계에서 사라진 텍스처가 실제로 반환됐는지는 별도로 확인해야 합니다.
- `GetNaturalSize()`로 레이아웃 전 이미지 비주얼을 준비합니다. 파일 헤더 조회 비용이 생길 수 있어 이 샘플의 로딩 시간은 실서비스 기준으로 쓰기 어렵습니다.

## 디스플레이 없는 검증

```bash
./samples/tv-home/run.sh --test
./samples/tv-home/run.sh --audit decode.csv
./samples/tv-home/run.sh --scene scene.tsv Down Right Return
```

`--test`는 탐색과 보관함, 중복 키, 리소스 접근, 그라디언트 교체를 검사합니다. `--audit`는 adaptor devel API인 `LoadImagePlanesFromFile`로 카탈로그의 고유 파일을 한 번씩 읽고 플레인과 버퍼 크기를 출력합니다. 순차 합계는 동시에 상주하는 메모리가 아닙니다. 알파 오차는 원본과 수학식 사이의 오차입니다. 실제 화면의 밴딩이나 색 차이는 실기기에서 확인해야 합니다. `--scene`은 동일한 C++ 모델의 화면 요소와 좌표를 내보냅니다.

아래 테스트는 선택 사항입니다. 동일한 DALi UI 저장소의 `automated-tests/src`를 사용해 UiTestApplication과 애플리케이션의 HomeController를 함께 실행합니다. 앱과 별도로 UI 테스트 환경에 YUV 설정을 주입합니다. 시작 화면의 위치와 크기, 모드 전환 및 탐색 중의 이미지 준비 상태를 검사합니다. GPU 화면 출력 검증에는 일반 창에서 직접 테스트해야 합니다.

```bash
./samples/tv-home/run.sh --mock mock.csv
```

## 기본 데이터와 외부 리소스

기본 예시는 생성한 배너, 스틸 이미지, 앱 타일, 두 방향의 알파 그라디언트로 구성합니다. 서로 다른 인코딩과 반복 참조를 시험하기 위한 합성 예시입니다. 샘플의 수치로 특정 기기의 실제 사용량을 추정할 수 없습니다.

다른 리소스를 쓰려면 저장소 밖에 폴더를 만들고 그 안에 `catalog.tsv`, 참조 이미지, `ui/`를 함께 놓으세요. 지정한 폴더만 사용합니다. 외부 데이터는 빌드나 설치 시 복사하지 않습니다.

```bash
export TV_HOME_RES="$HOME/tv-home-data/res"
./samples/tv-home/run.sh --test
./samples/tv-home/run.sh --audit "$HOME/tv-home-data/decode.csv"
./samples/tv-home/run.sh
unset TV_HOME_RES
```

`res/catalog.tsv` 첫 줄은 헤더이며 이후 한 줄이 이미지 사용 위치 하나를 나타냅니다. 모든 열은 공백 없는 값으로 채웁니다.

- `id`와 `path`는 음수가 아닌 ID와 폴더 기준 상대 경로입니다. 한 이미지를 반복 사용하려면 같은 ID와 같은 메타데이터를 재사용하세요.
- `width`, `height`, `codec`은 원본 가로·세로 픽셀 수와 J444, J420, P, W, WA 중 하나입니다.
- `role`은 photo, logo, icon, art, gradient, soft 중 하나입니다. 추천 탭은 J444 사진, 라이브 탭은 J420 사진, 앱 탭은 logo·icon·art를 사용합니다. 각 탭에 한 개 이상 필요합니다.
- `still`은 예시 제목 번호입니다. 0에서 16까지 허용합니다.
- `axis`, `start`, `end`는 그라디언트의 방향과 시작·끝 비율입니다. 일반 이미지는 각각 `-`, `0`, `1`입니다.
- `binding`은 사진에 hero0, hero1, hero2를 하나씩, 그라디언트에 shadeX와 shadeY를 하나씩 부여합니다. 나머지와 반복 행은 `-`로 둡니다.

G는 지정된 단색 알파 마스크를 변환합니다. 파일에서 그라디언트를 자동 검출하지 않습니다. 외부 리소스를 사용할 때 상세 화면과 CSV에는 파일명, 해상도 등이 표시되므로 화면과 로그를 공유하기 전 확인하세요.

## 문제 해결

- `Cannot open DISPLAY`가 나오면 현재 로그인한 Ubuntu 데스크톱의 터미널에서 실행하세요. 디스플레이를 쓸 수 없는 세션에서는 `--test`, `--audit`, `--mock`을 사용할 수 있습니다.
- `dali3-*` 모듈을 찾지 못하면 DALi 세 모듈을 빌드한 환경에서 `DESKTOP_PREFIX`와 `PKG_CONFIG_PATH`를 확인하세요. 설치 경로를 바꿨다면 `TV_HOME_BUILD_DIR`에 새 빌드 디렉터리를 지정한 뒤 `--build`로 다시 빌드하세요.
- 한글이 네모로 보이면 `fc-match :lang=ko`로 한글 글꼴을 확인하세요. Ubuntu에서는 `fonts-noto-cjk`를 사용할 수 있습니다.
