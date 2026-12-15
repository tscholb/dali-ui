# tv-home

Ubuntu용 DALi UI C++ 샘플입니다. 가상 스트리밍 서비스 NOVA의 홈에서 추천·아트·라이브·게임·데일리·앱 탭을 탐색하며 이미지 로딩 범위, 디코드 요청 크기, 그라디언트 표현에 따른 메모리 차이를 비교할 수 있습니다. 모든 채널과 앱은 로컬 이미지로 구성한 데모입니다. 실제 방송 재생, 기기 전환, 네트워크 요청은 하지 않습니다.

## 화면 구현 기준

2026년형 TV의 공개 영상과 설명서를 바탕으로 만든 로컬 샘플입니다. 화면 구성의 기준은 [TV Calibration with Darko의 55QN70H 시연](https://www.youtube.com/watch?v=ADxFzKCJb5k)입니다. 영상은 해외 모델의 영문 UI와 소프트웨어 1214를 보여 줍니다. 2026년 12월 14일 [삼성전자 국내 OLED SH95 지원 페이지](https://www.samsung.com/sec/support/model/KQ65SH95-WL5/)에서 확인한 TV용 USB 펌웨어는 1252.4(2026년 11월 18일)입니다. 국내 1252.4 실기 화면과 2027년형 UI는 확인하지 못했습니다.

| 화면 | 공개 자료에서 확인한 내용 | NOVA에서 직접 정한 부분 |
| --- | --- | --- |
| 추천 홈 | [0분 24초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=24s)의 아이콘 탭과 큰 시청 카드, [2분](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=120s)의 앱과 추천 질문, 서비스별 가로 목록 | 여섯 탭을 모두 노출하고 우측 보관함과 F1을 유지합니다. 질문은 정해진 단어로 로컬 이미지를 검색합니다. |
| 앱 아이콘 | [삼성 TV 개발자 가이드 그림 2](https://developer.samsung.com/smarttv/design/app-icons-and-screenshots.html)의 스쿼클 마스크와 영상의 앱 간격 | 홈은 한 줄에 13개를 그립니다. 가로·세로 102, 반경 51, `SetCornerSquareness(0.83f)`와 같은 곡률의 포커스 선을 사용합니다. |
| 빠른 설정 | [8분 30초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=510s)의 상단 알림·편집, 연결 상태, 원형 3열 2행과 [9분 1초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=541s)의 4행 확장 | 투명도와 색상, 옵션 순서, 확장 시점, 편집 중 교환과 초기화 방식 |
| 전체 설정 | [9분 41초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=581s)의 왼쪽 단일 패널, 계정과 분류, [10분 13초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=613s)의 하위 목록과 옆 설명 | 단축 항목, 분류별 세부 옵션, 설명 문구, 밝기와 모드 선택창 |
| 화면·음향 모드 | [삼성 영국 지원 공지](https://www.samsung.com/uk/support/newsalert/129977/)의 1247 이상 지원 모델 변경 사항을 우선합니다. 빠른 설정의 AI 바로가기가 사라지고 화면·음향 모드에 AI 옵션이 들어갑니다. | 한국어 명칭과 순서, 선택 상태를 저장하는 방식. 실제 영상·음향 보정은 실행하지 않습니다. |
| 검색 | [9분 52초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=592s)에 **설정 검색**의 왼쪽 목록과 오른쪽 키보드가 보입니다. | 홈 **통합 검색**도 같은 틀을 응용했습니다. 한글 키 배열, 결과 표시, 검색 기록의 동작을 직접 구성했습니다. |
| 외부입력 | [14분 33초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=873s)의 2열 3행, 길게 누른 항목 옆 메뉴, 기기 유형과 체크 표시 | 가상 기기 종류, 고정한 포트 순서, 모든 기기에서 동일하게 보이는 세 가지 메뉴와 리모컨 연결 화면 |
| 아트 | [3분 50초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=230s)의 작품·작가명과 개인 영역, [4분 5초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=245s)의 작품 상세와 관련 작품 | 가상 작가명, 추천 순서와 즐겨찾기. 멤버십 결제 기능은 없습니다. |
| 데일리·앱 | [5분 45초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=345s)의 서비스 아이콘과 가로 배너, [6분 25초](https://www.youtube.com/watch?v=ADxFzKCJb5k&t=385s)의 추천 앱·제공 앱과 에디터 추천 | 서비스, 설치 상태, 배너 동작, 추천 사진과 앱의 조합 |
| 라이브·게임 | [S99H 설명서 54~55쪽](https://storage.googleapis.com/habitech_product_information/Samsung/2026%20New%20Models/S99H/User%20Manual.pdf#page=54)의 방송 탐색과 [72~73쪽](https://storage.googleapis.com/habitech_product_information/Samsung/2026%20New%20Models/S99H/User%20Manual.pdf#page=72)의 게임 목록·하단 옵션 | 두 탭의 배치와 색상, 편성표, 추천 규칙과 게임 옵션의 값. 영상에서 이 두 탭의 동일한 구성은 확인하지 못했습니다. |

패널 크기, 좌표, 글꼴, 여백, 아이콘과 색상은 시연 화면을 참고해 추정했습니다. 실제 TV의 지역, 모델, 서비스와 메뉴 스타일에 따라 달라질 수 있습니다.

## 빌드와 실행

명령은 모두 이 브랜치의 `dali-ui` 루트에서 실행합니다. `samples/CMakeLists.txt`가 이 샘플을 자동으로 찾습니다. 기본 실행에는 전용 SDK, Node.js, 이미지 서버가 필요하지 않습니다.

Ubuntu에서 C++17, CMake, pkg-config, 한글 글꼴과 호환되는 DALi 3 core, adaptor, ui-foundation, ui-components가 필요합니다. 기존 DALi 빌드 환경을 사용하세요. `DESKTOP_PREFIX`가 설정되어 있으면 스크립트가 해당 설치 경로 아래의 lib, lib64 및 pkgconfig를 먼저 찾습니다. 여러 버전이 설치되어 있다면 아래 명령으로 실행에 사용할 환경을 확인하세요.

```bash
./samples/tv-demo/tv-home/run.sh --help
./samples/tv-demo/tv-home/run.sh --build --test
```

일반 창 실행은 X11 또는 XWayland에 접근할 수 있는 Ubuntu 터미널에서 합니다. 첫 실행과 코드 변경 직후에는 `--build`를 넣습니다. 이후에는 인수 없이 실행해도 됩니다.

```bash
./samples/tv-demo/tv-home/run.sh --build
```

실행 스크립트는 기본 1920×1080 창으로 엽니다. 기본 빌드 디렉터리는 `samples/tv-demo/tv-home/.cache/build`입니다. `TV_HOME_BUILD_DIR`로 경로를, `JOBS`로 병렬 빌드 수를 지정할 수 있습니다. 직접 CMake를 사용할 경우 다음과 같이 실행합니다.

```bash
cmake -S samples -B build/tv-home -DDALI_UI_SAMPLE_LIST=tv-home -DCMAKE_BUILD_TYPE=Release
cmake --build build/tv-home --target tv-home.example -j4
./samples/tv-demo/tv-home/run.sh --width 1280 --height 720
```

실행 파일은 `samples/tv-demo/tv-home/bin/tv-home.example`입니다. 스크립트는 리소스 폴더를 지정하고 아래 값을 기본으로 설정합니다. 직접 바이너리를 실행할 때는 같은 값으로 맞춰 주세요.

```bash
export DALI_LOAD_IMAGE_YUV_PLANES=1
export DALI_ENABLE_DECODE_JPEG_TO_YUV_420=1
export DALI_ENABLE_DECODE_JPEG_TO_YUV_444=0
```

## 홈 화면 탐색

첫 화면은 **지금 시청 중** 카드에서 시작합니다. 위로 한 번 이동하면 배너의 ‘자세히 보기’가 선택되고 좌우로 배너를 바꿀 수 있습니다. 한 번 더 올라가면 상단 탭입니다. 좌우로 탭을 바꾸고 Enter를 누르면 해당 탭의 첫 카드로 이동합니다.

- 상단 탭 왼쪽에 프로필, 통합 검색, 연결된 기기, 빠른 설정이 있습니다. 추천 탭에서 왼쪽으로 한 번 이동하면 빠른 설정이 펼쳐집니다. 계속 왼쪽으로 이동하면 패널이 닫히고 기기, 검색, 프로필 순서로 이동합니다.
- 라이브 시청, 앱 상세에서 앱 열기, 외부입력 미리보기 후 Home을 누르면 첫 카드가 바뀝니다. Enter로 해당 화면을 다시 엽니다. 홈의 앱 줄에서 추천 목록만 보는 동작은 최근 시청 이력을 바꾸지 않습니다.
- 탭 오른쪽에는 보관함과 도움말이 있습니다. 카드 상세 화면에서 Enter로 보관함에 추가하거나 삭제할 수 있습니다.
- 첫 카드에서 아래로 이동하면 앱 줄입니다. 앱을 선택하면 해당 앱의 추천 순서로 다음 줄을 보여 줍니다. 맨 오른쪽 연필 버튼에서 Enter로 앱을 고른 후 좌우로 이동합니다. Enter로 확정하고 Esc로 취소합니다. 앱 순서와 보관함은 실행 중에만 유지됩니다.
- 앱 줄에서 아래로 이동하면 추천 질문이 나옵니다. 질문에서 Enter로 검색 결과를 열거나 맨 오른쪽 새로고침으로 질문을 바꿉니다. 상단 추천 탭에서 ↑ 를 눌러 파란 별을 선택하고 Enter로 바로 이동할 수도 있습니다.

**F1**을 누르면 화면 탐색 키와 이미지 실험 방법, 메모리 수치를 읽는 법이 표시됩니다. F1, Esc 또는 Backspace로 닫으면 보고 있던 화면으로 돌아갑니다. 가이드가 열려 있는 동안에는 다른 단축키 입력, 자동 탐색과 CSV 기록이 일시 정지됩니다. CSV의 경과 시간에는 가이드를 본 시간도 포함됩니다.

## 탭별로 해 볼 일

| 탭 | 리모컨 조작 |
| --- | --- |
| 추천 | 시청 카드와 콘텐츠를 탐색하고 앱 줄의 순서를 편집합니다. |
| 아트 | 작품 상세에서 오른쪽 하트로 즐겨찾기에 추가하거나 아래 관련 작품을 선택합니다. 아트 모드에서는 좌우로 작품을 바꾸고 Enter로 즐겨찾기, F2로 자동 넘김을 전환합니다. |
| 라이브 | 방송 카드 아래의 편성표에서 상하로 채널을, 좌우로 시간대를 선택합니다. Enter로 현재 방송을 미리 보거나 이후 프로그램의 시청 예약을 전환합니다. |
| 게임 | 추천 카드 아래에서 컨트롤러와 연결 기기를 선택합니다. 맨 아래에서 게임 등급, 맞춤 추천, 취향, 오디오, 음악 플레이어의 예시 값을 변경합니다. 실제 연령 제한과 음악 재생 기능은 없습니다. |
| 데일리 | 아이콘 아래 가로 배너를 좌우로 바꿉니다. Enter로 서비스를 열고 아래로 내려가면 서비스별 목록이 나옵니다. |
| 앱 | 상단 배너에서 설치와 업데이트 대상을 확인합니다. 추천, 에디터 추천, 다운로드한 앱을 탐색하고 앱 상세에서 설치, 업데이트, 열기, 삭제를 실행합니다. 맨 아래에 앱 설정, 모두 업데이트, 자동 업데이트, 저작권 메뉴가 있습니다. |

모든 채널, 시간표, 기기, 예약, 앱 설치 및 서비스 동작은 실행 중에만 유지되는 시뮬레이션입니다. 방송과 게임은 정지 이미지로 미리 봅니다. 실제 하드웨어나 네트워크, 설치된 프로그램을 변경하지 않습니다.

## 검색과 연결 기기 및 설정

- **통합 검색**에서 가상 키보드를 방향키와 Enter로 조작합니다. 한글 자모를 조합하거나 초성으로 찾을 수 있고 영문과 숫자는 직접 입력할 수 있습니다. 키보드 오른쪽 끝에서 오른쪽으로 이동하거나 F2를 누르면 결과에 진입합니다. Esc로 돌아옵니다. 검색 중 영문 단축키는 검색어로 입력됩니다. Home은 검색을 종료하고 홈으로 이동합니다.
- **연결된 기기**에서 Enter로 입력 화면을 엽니다. Enter를 0.6초간 누르거나 F2를 누르면 홈 바로가기 추가·삭제, 기기 이름과 아이콘 선택, 통합 리모컨 연결 메뉴가 열립니다. 추가한 기기는 추천 탭의 앱 줄 끝에 표시됩니다.
- **빠른 설정**은 홈 첫 카드에서 ↑ ↑ ← 로 펼치고 ↓ 또는 Enter로 진입합니다. 셋째 줄로 내려가면 네 줄이 보입니다. 첫 줄에서 ↑ 로 네트워크와 블루투스, 다시 ↑ 로 알림과 편집에 접근합니다. 편집 중 두 항목을 골라 자리를 바꾼 뒤 맨 아래의 완료로 확정합니다. 초기화로 기본 순서를 불러오고 Esc로 편집을 취소합니다.
- **전체 설정**에서는 상하로 분류를 고르고 → 또는 Enter로 하위 목록에 들어갑니다. ← 또는 Esc로 이전 단계로 돌아갑니다. 화면·음향 모드에서 AI 최적화·AI 축구 모드 프로를 선택할 수 있습니다. 방향키로 값을 바꾸면 즉시 반영되며 Enter 또는 Esc로 선택창을 닫습니다. 밝기는 샘플 배경에 적용됩니다.
- **설정 검색**은 전체 설정의 첫 분류에서 ↑ 를 누르고 돋보기를 선택합니다. F2로 결과 목록에 진입하고 Enter로 설정을 변경합니다. 검색어가 비어 있을 때 최근 검색 목록에서 Delete로 선택한 기록을 지웁니다.

## 첫 화면에서 해 볼 실험

M을 누르고 준비 수가 전체와 같아지면 G를 누릅니다. 배너의 왼쪽과 아래쪽 음영이 유지되는지, 텍스처 픽셀 용량이 얼마나 변하는지 확인합니다. G를 다시 눌러 원복합니다. 다음으로 D를 켜고 카드 줄을 이동합니다. 같은 사진을 섬네일, 배너, 상세 화면에 다른 크기로 요청할 때 텍스처가 추가될 수도 있습니다.

| 키 | 동작 |
| --- | --- |
| F1 | 가이드 열기 또는 닫기 |
| F2 | 검색 결과로 이동, 기기 메뉴 열기, 작품 자동 넘김 전환 |
| 방향키 | 줄과 항목 이동. 첫 화면에서 위로 한 번은 배너, 두 번은 상단 탭입니다. |
| Enter / Space | 앱별 추천, 탭 선택, 상세 보기. 상세에서 한 번 더 누르면 현재 세션의 보관함에 추가하거나 삭제합니다. |
| Esc / Backspace | 가이드, 상세, 진단 화면, 메뉴를 닫거나 홈으로 돌아갑니다. 기본 홈에서는 종료합니다. |
| H / Home, Q | 홈 복귀, 종료 |
| M | 텍스처와 프로세스 RSS 표시 |
| G | 알려진 단색 알파 마스크를 원본 PNG·WebP와 `Gradient::Linear`로 전환 |
| D | 원본 크기와 화면 크기 요청 전환. 각 축을 원본 이내로 제한하며 그라디언트와 보조 UI는 제외합니다. |
| P | 화면 밖 다음 한 줄의 카드 최대 4개 또는 앱 아이콘 최대 6개를 배경 뒤에 미리 준비합니다. 스크롤 시 같은 뷰를 옮겨 씁니다. C가 켜져 있으면 P 동작을 보류합니다. |
| C | 기본 화면 뒤에 카탈로그의 모든 항목을 8×8 뷰로 추가합니다. 별도 원본 크기를 요청합니다. 다시 누르면 추가 뷰를 분리합니다. |
| B | 자동 탐색 시작 또는 중지. 홈 복귀, 가로·세로 스크롤과 탭 전환을 수행합니다. |

## 측정 방법

```bash
./samples/tv-demo/tv-home/run.sh --compare
TV_HOME_MODES=md TV_HOME_CSV="$PWD/fit.csv" ./samples/tv-demo/tv-home/run.sh
```

첫 명령은 기본 모드와 G 모드에서 같은 키 순서를 각각 새 프로세스로 실행합니다. 실행한 위치에 고유한 `tv-home-ab.*` 폴더와 `raster.csv`, `linear.csv`가 생깁니다. 각 실행은 약 25초입니다. 한 단계에 약 1.2초를 쓰며 300ms마다 기록합니다. `ready == views`인 같은 step의 마지막 기록을 비교하세요. 모든 이미지가 준비되기 전에 다음 단계로 넘어갈 수 있습니다.

- `TV_HOME_MODES`는 시작할 때 적용할 소문자 g, d, c, m, p 조합입니다. `TV_HOME_TOUR=1`은 자동 탐색 후 종료합니다. `TV_HOME_RES`는 대체 res 경로입니다.
- `state`는 탭, 행, 열, 메뉴, 배너, 상세 항목 순서입니다. 행 -4는 게임 하단 옵션, -3은 추천 질문, -2는 상단 탐색, -1은 배너나 카테고리, 0은 첫 카드 줄, 1은 탭별 기능, 2 이상은 하단 콘텐츠입니다. 앱 탭에서는 행 1이 목록 맨 아래에 있습니다. 상단 열 -4~−1은 왼쪽 도구, 0~5는 탭, 6~7은 보관함과 도움말입니다.
- 탭 전환 시 공통 뷰는 재사용하고 사라진 뷰는 분리합니다. 검색, 편성표, 설정 등은 기존 탭 위에 표시해 뒤쪽 이미지도 집계합니다. 탭별 이미지 비용을 비교하려면 패널을 닫고 M을 켜세요.
- `residency`는 visible, preload, all 중 하나입니다. 배너 교체 시 새 사진이 준비될 때까지 이전 사진을 최대 한 장 유지합니다. 220ms 전환이 끝날 때까지 두 뷰를 집계하므로 안정 상태를 비교할 때는 전환이 끝난 후의 값을 쓰세요.
- `pixel_mib`는 현재 이미지와 그라디언트 뷰의 각 renderer에서 TextureSet을 읽어 동일한 Texture 객체를 한 번만 합산합니다. 식은 너비 × 높이 × Pixel 포맷의 바이트 수입니다. YUV는 여러 텍스처로 셉니다. 여러 뷰가 한 텍스처를 가리키면 수량이 줄어듭니다.
- 글꼴, 화면 버퍼, 연결이 끊긴 캐시, 드라이버 정렬, 밉맵은 집계하지 않습니다. `rss_mib`는 Linux /proc/self/status의 VmRSS입니다. 두 값으로 GPU 실사용량이나 메모리 누수를 확정할 수 없습니다. 특히 C를 해제했을 때 집계에서 사라진 텍스처가 실제로 반환됐는지는 별도로 확인해야 합니다.
- `GetNaturalSize()`로 레이아웃 전 이미지 비주얼을 준비합니다. 파일 헤더 조회 비용이 생길 수 있어 이 샘플의 로딩 시간은 실서비스 기준으로 쓰기 어렵습니다.

## 디스플레이 없는 검증

```bash
./samples/tv-demo/tv-home/run.sh --test
./samples/tv-demo/tv-home/run.sh --audit decode.csv
./samples/tv-demo/tv-home/run.sh --scene live.tsv Up Up Right Right Return
./samples/tv-demo/tv-home/run.sh --scene guide.tsv Up Up Right Right Return Down Return
./samples/tv-demo/tv-home/run.sh --scene search.tsv Up Up Left Left Left Return p l a y F2
./samples/tv-demo/tv-home/run.sh --scene quick.tsv Up Up Left
./samples/tv-demo/tv-home/run.sh --scene picture.tsv Up Up Left Down Right Right Return Down
./samples/tv-demo/tv-home/run.sh --scene sound.tsv Up Up Left Return Return Down Right Return Down
```

`--test`는 탐색과 보관함, 중복 키, 리소스 접근, 그라디언트 교체를 검사합니다. `--audit`는 adaptor devel API인 `LoadImagePlanesFromFile`로 카탈로그의 고유 파일을 한 번씩 읽고 플레인과 버퍼 크기를 출력합니다. 순차 합계는 동시에 상주하는 메모리가 아닙니다. 알파 오차는 원본과 수학식 사이의 오차입니다. 실제 화면의 밴딩이나 색 차이는 실기기에서 확인해야 합니다. `--scene`은 동일한 C++ 모델의 화면 요소와 좌표를 내보냅니다.

아래 테스트는 선택 사항입니다. 동일한 DALi UI 저장소의 `automated-tests/src`를 사용해 UiTestApplication과 애플리케이션의 HomeController를 함께 실행합니다. 앱과 별도로 UI 테스트 환경에 YUV 설정을 주입합니다. 시작 화면의 위치와 크기, 모드 전환 및 탐색 중의 이미지 준비 상태를 검사합니다. GPU 화면 출력 검증에는 일반 창에서 직접 테스트해야 합니다.

```bash
./samples/tv-demo/tv-home/run.sh --mock mock.csv
```

## 기본 데이터와 외부 리소스

기본 예시는 생성한 배너, 스틸 이미지, 앱 타일, 두 방향의 알파 그라디언트로 구성합니다. 서로 다른 인코딩과 반복 참조를 시험하기 위한 합성 예시입니다. 샘플의 수치로 특정 기기의 실제 사용량을 추정할 수 없습니다.

다른 리소스를 쓰려면 저장소 밖에 폴더를 만들고 그 안에 `catalog.tsv`, 참조 이미지, 앱 타일과 프로필 이미지가 있는 `ui/`를 함께 놓으세요. 탐색 아이콘(`ui/nav-*.png`)은 항상 샘플에 포함된 파일을 씁니다. 외부 데이터는 빌드나 설치 시 복사하지 않습니다.

```bash
export TV_HOME_RES="$HOME/tv-home-data/res"
./samples/tv-demo/tv-home/run.sh --test
./samples/tv-demo/tv-home/run.sh --audit "$HOME/tv-home-data/decode.csv"
./samples/tv-demo/tv-home/run.sh
unset TV_HOME_RES
```

`res/catalog.tsv` 첫 줄은 헤더이며 이후 한 줄이 이미지 사용 위치 하나를 나타냅니다. 모든 열은 공백 없는 값으로 채웁니다.

- `id`와 `path`는 음수가 아닌 ID와 폴더 기준 상대 경로입니다. 한 이미지를 반복 사용하려면 같은 ID와 같은 메타데이터를 재사용하세요.
- `width`, `height`, `codec`은 원본 가로·세로 픽셀 수와 J444, J420, P, W, WA 중 하나입니다.
- `role`은 photo, logo, icon, art, gradient, soft 중 하나입니다. 라이브는 J420 사진, 추천은 그 밖의 사진, 앱은 logo·icon·art를 사용합니다. 이 세 그룹에 각각 한 개 이상 필요합니다. 아트·게임·데일리는 추천 사진을 제목 번호별로 재구성합니다.
- `still`은 예시 제목 번호입니다. 0에서 16까지 허용합니다. 카드에 포커스를 옮길 때 배너에는 같은 번호의 가장 큰 사진을 사용합니다. 크기가 같으면 해당 카드의 사진을 그대로 사용합니다. 첫 화면과 배너 탐색에는 별도로 지정된 배너 사진을 사용합니다.
- `axis`, `start`, `end`는 그라디언트의 방향과 시작·끝 비율입니다. 일반 이미지는 각각 `-`, `0`, `1`입니다.
- `binding`은 사진에 hero0, hero1, hero2를 하나씩, 그라디언트에 shadeX와 shadeY를 하나씩 부여합니다. 나머지와 반복 행은 `-`로 둡니다.

앱에 여러 버전의 아이콘이 있으면 리소스 폴더에 선택적으로 `app-names.tsv`를 넣을 수 있습니다. 헤더 없이 한 줄에 이미지 ID와 표시 이름을 탭으로 구분합니다. 같은 이름은 앱 목록에서 한 번 표시하며 C와 디코드 검사에서는 원래 카탈로그를 모두 사용합니다.

G는 지정된 단색 알파 마스크를 변환합니다. 파일에서 그라디언트를 자동 검출하지 않습니다. 외부 리소스를 사용할 때 M을 켠 상세 화면과 디코드 CSV에는 파일명, 해상도 등이 표시되므로 화면과 로그를 공유하기 전 확인하세요.

## 문제 해결

- `Cannot open DISPLAY`가 나오면 현재 로그인한 Ubuntu 데스크톱의 터미널에서 실행하세요. 디스플레이를 쓸 수 없는 세션에서는 `--test`, `--audit`, `--mock`을 사용할 수 있습니다.
- `dali3-*` 모듈을 찾지 못하면 DALi 세 모듈을 빌드한 환경에서 `DESKTOP_PREFIX`와 `PKG_CONFIG_PATH`를 확인하세요. 설치 경로를 바꿨다면 `TV_HOME_BUILD_DIR`에 새 빌드 디렉터리를 지정한 뒤 `--build`로 다시 빌드하세요.
- 한글이 네모로 보이면 `fc-match :lang=ko`로 한글 글꼴을 확인하세요. Ubuntu에서는 `fonts-noto-cjk`를 사용할 수 있습니다.
