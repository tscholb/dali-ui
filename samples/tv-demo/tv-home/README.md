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

[삼성 앱 목록 편집 안내](https://www.samsung.com/hk_en/support/tv-audio-video/how-to-install-and-uninstall-apps-on-your-samsung-tv/), [편성표 시청 예약 설명서](https://eu.community.samsung.com/bgros26334/attachments/bgros26334/uk-tv/90709/1/BN81-24055C-401_EM_OSPDVBEUC_EU_ENG_230720.0.pdf#page=119), [블루투스 연결 안내](https://www.samsung.com/uk/support/tv-audio-video/how-to-connect-bluetooth-devices-to-your-samsung-tv/)를 참고했습니다. 모델과 지역에 따라 메뉴가 다를 수 있습니다. 두 줄 편집기의 저장·취소 방식, 가상 기기 목록과 팝업 배치, Enter를 길게 누르는 시간은 샘플에서 정했습니다.

포커스 확대와 전환 시간은 이 샘플에서 직접 정했습니다. 카드를 선택하면 테두리와 옅은 빛이 나타나고, 사진과 글자가 같은 중심을 기준으로 160ms 동안 확대됩니다. 확대율은 최대 8.5%이며 양쪽으로 각각 8픽셀 이내에서 커집니다. 이미지 요청 크기는 유지합니다. 행을 스크롤할 때는 240ms 동안 이동과 확대를 함께 처리합니다. 이동 중 방향을 바꾸면 공통으로 보이는 항목은 현재 위치에서 출발합니다.

## 빌드와 실행

명령은 모두 이 브랜치의 `dali-ui` 루트에서 실행합니다. [TV 데모](../README.md)에서 TV Home만 선택하거나 두 앱을 함께 빌드할 수 있습니다. 기본 실행에는 전용 SDK, Node.js, 이미지 서버가 필요하지 않습니다.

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
- 첫 카드에서 아래로 이동하면 앱 줄입니다. 앱을 선택하면 해당 앱의 추천 순서로 다음 줄을 보여 줍니다. 앱에서 Enter를 0.6초간 누르거나 F2를 누르면 바로 편집할 수 있습니다. 맨 오른쪽 연필이나 프로필의 앱 목록 편집으로 들어가면 먼저 Enter로 앱을 고릅니다.
- **앱 목록 편집**에서 선택한 앱을 좌우로 옮기거나 ↓ 로 숨깁니다. 아래쪽 숨김 줄에서 좌우로 고르고 ↑ 로 복원한 뒤 위치를 정합니다. 선택한 앱이 없을 때 ↓ 를 누르면 숨김 줄로 이동합니다. Enter로 저장하고 Esc로 변경 내용을 취소합니다. 홈 표시 상태는 앱 설치와 별개입니다. 모든 앱을 숨겨도 연필 버튼으로 복원할 수 있습니다.
- 앱 줄에서 아래로 이동하면 추천 질문이 나옵니다. 질문에서 Enter로 검색 결과를 열거나 맨 오른쪽 새로고침으로 질문을 바꿉니다. 상단 추천 탭에서 ↑ 를 눌러 파란 별을 선택하고 Enter로 바로 이동할 수도 있습니다.

**F1**을 누르면 화면 탐색 키와 이미지 실험 방법, 메모리 수치를 읽는 법이 표시됩니다. F1, Esc 또는 Backspace로 닫으면 보고 있던 화면으로 돌아갑니다. 가이드가 열려 있는 동안에는 다른 단축키 입력, 자동 탐색과 CSV 기록이 일시 정지됩니다. CSV의 경과 시간에는 가이드를 본 시간도 포함됩니다.

## 탭별로 해 볼 일

| 탭 | 리모컨 조작 |
| --- | --- |
| 추천 | 시청 카드와 콘텐츠를 탐색하고 앱 줄의 순서를 편집합니다. |
| 아트 | 작품 상세에서 오른쪽 하트로 즐겨찾기에 추가하거나 아래 관련 작품을 선택합니다. 아트 모드에서는 좌우로 작품을 바꾸고 Enter로 즐겨찾기, F2로 자동 넘김을 전환합니다. |
| 라이브 | 방송 카드 아래의 편성표에서 상하로 채널을, 좌우로 시간대를 선택합니다. Enter로 현재 방송을 미리 봅니다. 미래 방송은 확인창에서 예약 또는 예약 취소를 선택합니다. Esc로 원래 칸에 돌아옵니다. Enter를 길게 누르거나 F2를 누르면 재생이나 예약 없이 방송 정보를 봅니다. |
| 게임 | Enter로 [게이밍 허브](#게이밍-허브-첫-진입)에 들어갑니다. 추천 게임 아래에서 컨트롤러, 콘솔, 앱을 선택합니다. 마지막 줄에서 게임 등급, 맞춤 추천, 취향, 오디오, 음악 플레이어의 예시 값을 변경합니다. |
| 데일리 | 아이콘 아래 가로 배너를 좌우로 바꿉니다. Enter로 서비스를 열고 아래로 내려가면 서비스별 목록이 나옵니다. |
| 앱 | 상단 배너에서 설치와 업데이트 대상을 확인합니다. 추천, 에디터 추천, 다운로드한 앱을 탐색하고 앱 상세에서 설치, 업데이트, 열기, 삭제를 실행합니다. 맨 아래에 앱 설정, 모두 업데이트, 자동 업데이트, 저작권 메뉴가 있습니다. |

모든 채널, 시간표, 기기, 예약, 앱 설치 및 서비스 동작은 실행 중에만 유지되는 시뮬레이션입니다. 방송과 게임은 정지 이미지로 미리 봅니다. 실제 하드웨어나 네트워크, 설치된 프로그램을 변경하지 않습니다.

## 추천 탭의 미디어 옵션

[미국 S95H 설명서 사본 47쪽](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=This%20menu%20can%20be%20found%20at%20the%20bottom%20of%20the%20For%20You%20home)과 [S99H 설명서 사본 53쪽](https://storage.googleapis.com/habitech_product_information/Samsung/2026%20New%20Models/S99H/User%20Manual.pdf#page=53)에서 추천 탭 맨 아래의 미디어 옵션을 확인했습니다. 서비스와 지원 여부는 지역별로 달라질 수 있습니다. 버튼의 모양과 순서, 추천 방식, 잠금 범위는 NOVA에서 조작을 재현하기 위해 정했습니다.

추천 탭 마지막 콘텐츠 줄에서 ↓ 를 한 번 더 누릅니다. ← → 로 항목을 선택하고 Enter로 엽니다. 설정에서 Esc로 돌아와 ↑ 를 누르면 마지막 콘텐츠 줄에 포커스가 복원됩니다.

- **선호 서비스**에서 서비스 하나를 고르면 첫 추천 줄의 순서와 제목이 바뀝니다. 기본 추천으로 되돌릴 수 있습니다.
- **이어보기**에서 여러 서비스를 골라 마지막 줄에 서비스별 예시 콘텐츠를 한 장씩 표시합니다. 다시 선택하면 제외됩니다. 홈 첫 카드의 마지막 방송·입력 기록은 그대로 유지됩니다.
- **나중에 보기**에서 기존 보관함을 엽니다. **자녀 보호**는 데모 PIN `1234`로 추천 탭 하단 카드의 상세 화면에 접근하는 연습용입니다. 이 잠금은 프로필에 관계없이 적용됩니다. 실제 시청 제한 기능은 없습니다.
- **미리보기 소리**는 설정값만 전환합니다. 선호 서비스, 이어보기, 미리보기 소리는 실행 중 각 프로필에 따로 저장됩니다.

## 게이밍 허브 첫 진입

[2026 Micro RGB 95H 설명서 사본 72~73쪽](https://storage.googleapis.com/habitech_product_information/Samsung/2026%20New%20Models/Micro%20RGB%2095H/User%20Guide.pdf#page=72)의 상단 게임 탭, 추천 카드, 컨트롤러와 앱 및 기기 구분을 반영했습니다. [삼성전자서비스 2022년형 시작 안내](https://www.samsungsvc.co.kr/solution/1010881#:~:text=게이밍%20허브에서%20컨트롤러%20아이콘)와 [삼성 캐나다 Tutorial 항목](https://www.samsung.com/ca/support/tv-audio-video/use-gaming-hub-on-your-samsung-smart-tv/#:~:text=Tutorial)에서도 기기 연결과 사용 안내를 확인할 수 있습니다. [삼성 독일 QN90F 영상](https://www.youtube.com/watch?v=s5sSD6IbQiY)은 설명만 참고했습니다. 국내 TV의 첫 실행 순서, 화면 디자인, 이미지 규격, 로딩 정책은 확인하지 못했습니다. 아래 세 단계와 메모리 비교 조건은 NOVA에서 가설을 검증하기 위해 정했습니다.

1. 홈에서 ↑ ↑ → → → 로 게임 탭을 미리 봅니다. Enter 또는 ↓ 로 들어갑니다. **F7**은 아트와 라이브를 경유하지 않고 바로 진입하는 실험용 키입니다.
2. 처음 들어가면 시작 안내 → 컨트롤러 설정 → 게임 취향이 열립니다. 좌우로 선택하고 Enter로 진행합니다. 마지막 단계에서 선택한 값이 적용됩니다. 시작 안내에서 → Enter로 건너뜁니다. Esc는 이전 단계로, 첫 단계에서는 게임 탭으로 돌아갑니다. 취소하면 다시 안내가 나오고 완료하거나 건너뛰면 이 프로세스를 종료할 때까지 생략합니다.
3. 추천 게임에서 좌우로 이동하고 Enter로 상세, → Enter로 정지 화면 미리보기를 엽니다. ↓ 로 컨트롤러와 앱 및 기기를 탐색합니다. HDMI 2는 해당 입력을 바로 열고 Esc로 같은 아이콘에 복귀합니다. 앱은 카탈로그의 첫 네 개까지 사용합니다. ↑ 로 직전에 고른 게임으로 돌아갑니다.

### 첫 설정 이미지와 가려진 허브 분리 측정

매번 새 프로세스로 시작합니다. `--measure --gaming`은 홈 → F7 → 시작 안내 → 컨트롤러 → 취향 → 허브 → 홈 → 허브 재진입 → 상세·미리보기·컨트롤러 메뉴 → 홈 순서로 18개 지점을 기록합니다. 안내를 생략하는 두 조건은 13개입니다. 전체 탭 순회인 `--tabs`와 동시에 쓸 수 없습니다.

| `--game-entry=` 값 | 첫 방문에 표시하는 내용 |
| --- | --- |
| `overlay` (기본) | 게임 허브 위에 불투명한 안내와 단계별 그림 한 장을 표시합니다. |
| `window` | 허브는 기본 창에 두고 안내·도움말·진단은 별도 1920×1080 창에 그립니다. 처음부터 UHD로 실행해도 보조 창은 FHD로 요청합니다. 다중 창을 지원하지 않는 환경에서는 오류로 종료합니다. |
| `plain` | 같은 허브와 안내를 유지하고 안내 그림만 뺍니다. |
| `solo` | 안내와 그림만 표시하고 허브는 완료 후 구성합니다. 앞선 탭 미리보기까지 배제하려면 F7로 진입하세요. |
| `off` | 첫 설정을 생략하고 새 허브로 바로 들어갑니다. |
| `legacy` | 첫 설정을 생략하고 종전의 게임 탭을 표시합니다. |

보조 창은 단계 사이에 재사용합니다. 완료, 건너뛰기, 첫 단계에서 Esc 또는 Home으로 안내를 닫으면 블러와 안내 이미지의 URL 연결을 해제하고 뷰를 분리합니다. 입력 콜백이 끝난 뒤 기본 창으로 포커스를 돌리고 보조 창의 레이아웃 컨트롤러와 핸들을 정리합니다. 닫기 전에 다시 진입하면 예정된 닫기를 취소합니다. V로 탭을 유지해도 안내는 보관하지 않습니다. 드라이버가 버퍼를 반환하는 시점은 기기마다 다를 수 있습니다.

| 실험 옵션 | 동작 |
| --- | --- |
| `--game-layers=0\|1\|2\|4\|8` | 기본 1장입니다. 0은 안내 그림만 뺍니다. 첫 장은 기존 단계별 사진, 2~8번째는 외부 카탈로그의 `gameLayer2`~`gameLayer8`을 씁니다. 지정하지 않은 추가 레이어는 각각 1920×1080 RGBA8888 텍스처를 생성합니다. `plain`·`off`·`legacy`에서는 0만 허용합니다. |
| `--game-shared` | 모든 레이어에 첫 장의 URL과 같은 요청 크기를 사용합니다. 뷰 수를 유지한 채 텍스처 공유 효과를 비교할 수 있습니다. |
| `--game-blur` | 기본은 꺼짐입니다. 값 없이 켜면 1배, `=0.25`, `=0.5`, `=1`은 가로·세로 렌더 배율, `=0`은 끄기입니다. 같은 창의 안내 바탕과 사진 위, 문자와 버튼 아래에 `BackgroundBlurEffect`를 배치해 로딩 중에도 갱신합니다. 0장일 때는 단색 바탕을 처리합니다. `off`·`legacy`에서는 켤 수 없습니다. |

생성 레이어는 한 번에 만든 CPU 픽셀 버퍼 하나를 각각의 텍스처에 업로드합니다. 파일 디코드 비용은 생기지 않습니다. 파일을 쓴 경우 화면에 꽉 차게 그려도 실제 텍스처 크기는 원본과 크기 옵션에 따라 달라집니다. 직접 실행 시 환경 변수는 각각 `TV_HOME_GAME_LAYERS`, `TV_HOME_GAME_SHARED=1`, `TV_HOME_GAME_BLUR`입니다.

### 창·그림·블러의 영향 비교

같은 해상도, 탭 유지 상태, 탐색 순서로 아래 조건을 비교합니다. TV에서는 `--mock`을 빼고 같은 PID의 memps와 `[HomeMemory]`의 `checkpoint`를 맞춥니다. 모의 환경은 두 DALi 테스트 창과 렌더 작업을 구동합니다. 실제 창 시스템의 표면 할당량과 포커스는 실기에서 확인하세요.

```bash
demo=./samples/tv-demo/tv-home/run.sh
"$demo" --measure --gaming --mock --game-layers=0
"$demo" --measure --gaming --mock --game-layers=4
"$demo" --measure --gaming --mock --game-layers=4 --game-shared
"$demo" --measure --gaming --mock --game-entry=window --game-layers=0
"$demo" --measure --gaming --mock --game-layers=0 --game-blur
"$demo" --measure --gaming --mock --game-entry=window --game-layers=4 --game-blur
"$demo" --measure --gaming-cancel --mock --game-entry=window --game-layers=4 --game-blur
"$demo" --measure --gaming-cycle --mock
"$demo" --measure --gaming-cycle --mock --game-entry=window --game-blur
"$demo" --measure --gaming --mock --game-entry=off
```

- `game_before`와 `game_welcome`을 비교합니다. `game_layers`는 현재 안내 그림 뷰 수, `game_generated_layers`는 생성한 레이어 수, `game_art_textures`는 연결된 고유 텍스처 수입니다. `game_shared`는 같은 URL 사용 여부, `game_blur`는 활성 배율입니다. `game_window_w`와 `game_window_h`는 보조 창이 보고한 크기이며 닫히면 0입니다.
- `offscreen_textures`와 `offscreen_mib`는 두 창의 렌더 작업에 연결된 고유 색상 텍스처 개수와 픽셀 용량 추정치입니다. 블러 중간 버퍼를 포함합니다. 깊이·스텐실과 창 표면은 제외합니다. `pixel_mib`와 별도로 표시하며 `tex_live_B`에는 중복될 수 있으므로 더하지 마세요. M으로 화면에서도 확인할 수 있습니다.
- 마지막 Enter 직후 첫 표본은 `game_closed`이며 `status=snapshot`입니다. 같은 입력에서 안정화한 `game_enter`, 5초 경과 후의 `game_enter_5s`까지 추가 키 입력 없이 기록합니다. 세 행의 경과·준비 시간은 마지막 Enter 기준이며 피크는 각 구간별로 나뉩니다. 모의 창에서 5초는 16ms씩 진행하는 테스트 시간입니다. `elapsed_ms`는 실제 경과 시간입니다.

### 안내 취소·완료 후 복귀와 텍스처 해제 확인

일반 실행에서 `--memory-log --game-entry=window --game-layers=2`를 사용합니다. 홈에서 ↑ 두 번, → 세 번으로 게임 탭에 이동하고 Enter를 누릅니다. 시작하기 → 컨트롤러 설정에서 연결하기 → 선호 게임에서 다른 항목 선택 → Enter로 완료합니다. 기본 창에 추천 게임이 남고 좌우로 카드를 이동할 수 있어야 합니다. 같은 동작을 4·8장과 `--game-shared`로 반복합니다.

- `[HomeWindow]`에서 `close_queued` → `close_begin` → `closed`와 `phase=hub quit=none`을 확인합니다. 샘플이 종료를 요청하면 `quit_requested`와 사유를 기록합니다. 자동 측정의 마지막 `measurement_done`은 정상 종료입니다.
- **Esc 취소**는 `--measure --gaming-cancel`로 측정합니다. 게임 탭 미리보기(`game_tab`) → Enter → 시작하기에서 Esc → 첫 표본(`game_cancelled`) → 안정화(`game_cancel_tab`) → 5초 후(`game_cancel_5s`)를 비교합니다. 앱 직접 실행 시 `TV_HOME_MEASURE_GAMING=cancel`과 `TV_HOME_MEASURE` 경로를 지정합니다. 안내가 없는 `off`와 `legacy`는 제외합니다. 수동 조작에서 선호 게임 화면의 Esc는 한 단계씩 돌아가므로 취소까지 세 번 누릅니다.
- **Enter 완료**는 `--measure --gaming`으로 F7과 기본 선택을 사용합니다. 같은 탭 유지 조건으로 `--game-entry=off`의 `game_enter`와 `window`의 `game_enter_5s`를 비교합니다. 허브 배경·카드·기기는 완료 후에도 표시되므로 허브 전체 용량을 안내 잔류량으로 해석하지 않습니다.
- **같은 탭에서 두 경로 비교**는 `--measure --gaming-cycle`로 실행합니다. 앱 직접 실행 시 `TV_HOME_MEASURE_GAMING=cycle`과 쓰기 가능한 `TV_HOME_MEASURE` 경로를 지정합니다. Esc 취소 5초 후 다시 진입하고 연결하기와 두 번째 취향을 선택합니다. Enter 완료 후 입력 없이 5초를 기다린 뒤 ↑ 두 번으로 게임 탭에 복귀합니다. 탭 유지·해상도·카탈로그 설정은 고정합니다.
  - `game_tab`, `game_cancel_5s`, `game_return_tab`은 같은 탭 포커스입니다. 세 지점의 `tex_live_B`와 `pixel_mib`를 비교합니다. `game_enter_5s`는 카드에 포커스가 있어 텍스트와 포커스 표시가 다를 수 있습니다.
  - `game_enter_5s`에서 남아 있던 텍스처가 `game_return_tab`에서만 사라진다면 추가 입력 전후의 차이를 기록합니다. 측정 실행의 PASS는 경로를 정상적으로 마쳤다는 의미입니다.

안내 종료 시 화면 배치를 기다리지 않고 안내 뷰를 분리합니다. 안내 전용 블러 작업에서 프레임버퍼를 분리하고 이미지 뷰를 트리에서 뺀 뒤 URL을 비웁니다. 보조 창은 키 처리 후 닫습니다. `--memory-log` 또는 자동 측정의 `[HomeSetup]`에서 `drawable=0`이면 종료 시 기본 창의 너비나 높이가 0입니다. `held_blur_tasks`는 효과를 제거했을 때 여전히 프레임버퍼를 갖고 있어 직접 연결을 끊은 작업 수입니다. 아래 값은 제거 직전 연결돼 있던 DALi 객체를 약한 참조로 추적합니다.

| 로그·CSV 열 | 해석 |
|---|---|
| `game_window_closing` / `game_retired_window` | 보조 창 정리 대기 여부 / 정리한 마지막 창의 DALi 객체 생존 여부 |
| `game_retired_live` | 생성 레이어의 살아 있는 텍스처 수 |
| `game_retired_art_mib` | 현재 이미지·그라디언트에 쓰이지 않지만 살아 있는 안내 그림. 파일과 생성 레이어 포함 |
| `game_reused_art_mib` | 현재 화면, 숨긴 탭, 미리 읽기, 전환 중인 뷰 등에서도 사용하는 안내 그림. `pixel_mib`에 포함 |
| `game_retired_blur_mib` | 제거한 블러 작업의 중간·출력 색상 텍스처 중 살아 있는 용량 |

5초 후에도 `game_retired_art_mib`나 `game_retired_blur_mib`가 남으면 해당 객체의 참조를 확인합니다. `game_reused_art_mib`가 남으면 `--keep-tabs`를 끄고 같은 경로로 비교합니다. 이 값들은 GPU 할당량, 창 표면, 드라이버 내부의 해제 완료 시점을 보여 주지 않습니다. 같은 PID의 GPU 프로파일러와 `tex_live_B` 변화량을 함께 확인합니다.

기존 진입 방식은 다음 순서로 비교합니다.

```bash
for mode in overlay plain solo off legacy; do
  TV_HOME_KEEP_TABS=0 ./samples/tv-demo/tv-home/run.sh --measure --gaming --mock --game-entry="$mode"
done
```

- 일반 창에서는 `--mock`을 빼고, 탭 유지 실험에서는 같은 순서로 `TV_HOME_KEEP_TABS=1`을 씁니다. 앱을 직접 실행할 때는 `--game-entry=solo`처럼 전달하거나 `TV_HOME_GAME_ENTRY`를 지정합니다. 자동 측정은 `TV_HOME_MEASURE_GAMING=1`과 쓰기 가능한 로컬 CSV 경로 `TV_HOME_MEASURE`를 함께 설정합니다.
- TV에서는 동일한 리소스와 해상도로 실행하고 `--memory-log`의 `[HomeMemory]`와 같은 PID의 memps를 비교합니다. 수동 측정 시 `game_phase`가 welcome, controller, preference, hub로 바뀔 때 각각 로딩이 끝난 뒤 같은 시간만큼 기다립니다. 허브에서 Home → F7로 돌아와 안내 생략과 탭 재사용을 확인하세요. M은 안내 그림의 전체·전용 추정치를 표시합니다.
- `game_welcome`에서 overlay와 plain의 `pixel_mib` 차이는 그림의 추가 비용, overlay와 solo의 차이는 뒤에서 함께 준비하는 허브의 영향을 보여 줍니다. `game_enter`, `game_exit`, `game_reentry`도 비교합니다. 뒤의 허브를 늦게 만들면 완료 후 `ready_observed_ms`가 길어질 수 있습니다. `peak_pixel_mib`는 표본에서 본 전환 최대치입니다. [Core 추적](../README.md#텍스처-추적)의 `tex_peak_B`에는 구간 시작 때 살아 있던 텍스처와 글자 등도 포함됩니다.
- `game_art_bound_mib`는 안내 그림에 연결된 텍스처 전체, `game_setup_mib`는 그중 안내 전용입니다. 홈에 같은 그림이 남아 있으면 전용 값이 0일 수 있습니다. `game_backdrop_mib`, `game_cards_mib`, `game_devices_mib`는 허브 배경·추천·기기 영역의 전용 값이고, 여러 영역에 걸친 핸들은 `game_shared_mib`에 한 번만 셉니다. 이 값들은 `pixel_mib`에 이미 포함됩니다. 숨긴 탭·가려진 화면 분류와 중복해서 합산하지 마세요. 실제 GPU 할당, 프로세스 메모리, 이미지 파일 크기는 각각 별개입니다.

## HDMI 게임 바

[삼성전자서비스 재생/일시정지 버튼 안내](https://www.samsungsvc.co.kr/solution/4419138#:~:text=게임%20모드가%20활성화된)와 [삼성 호주 2026년형 게임 바 안내](https://www.samsung.com/au/support/tv-audio-video/game-bar-features-on-2026-samsung-smart-tv/#:~:text=Open%20the%20Game%20Bar)를 참고했습니다.

1. 홈에서 ↑ ↑ ← Enter → Enter로 게임 모드를 엽니다. 켜짐 또는 자동을 선택하고 Enter를 누릅니다.
2. Home → ↑ ↑ ← ← Enter로 연결된 기기를 엽니다. ↓ Enter로 HDMI 2의 게임 콘솔, ↓ → Enter로 HDMI 3의 PC를 선택합니다. HDMI의 기기 유형을 바꿨다면 게임 콘솔 또는 PC로 지정한 입력을 선택합니다.
3. F6 또는 재생/일시정지 키를 길게 눌러 게임 바를 엽니다. 샘플은 `PlayPause`, `XF86AudioPlay`, `XF86AudioPlayPause`의 1초 이상 누르기를 인식합니다. ← → 로 이동하고 ↑ ↓ 나 Enter로 설정을 변경합니다. 콘솔에서는 PC 전용 화면 비율을 건너뜁니다. Esc로 게임 바만 닫고 기존 입력을 유지합니다.

장르와 비율은 설정 상태를 재현합니다. 실제 신호 전환, 화면 비율 변경, 재생 및 오디오 처리는 하지 않습니다. 게임 바의 해상도, FPS, HDR, VRR은 고정된 예시입니다. 측정 CSV의 창 크기와 구분하세요.

## 검색과 연결 기기 및 설정

- **통합 검색**에서 가상 키보드를 방향키와 Enter로 조작합니다. 한글 자모를 조합하거나 초성으로 찾을 수 있고 영문과 숫자는 직접 입력할 수 있습니다. 키보드 오른쪽 끝에서 오른쪽으로 이동하거나 F2를 누르면 결과에 진입합니다. Esc로 돌아옵니다. 검색 중 영문 단축키는 검색어로 입력됩니다. Home은 검색을 종료하고 홈으로 이동합니다.
- **연결된 기기**에서 Enter로 입력 화면을 엽니다. Enter를 0.6초간 누르거나 F2를 누르면 홈 바로가기 추가·삭제, 기기 이름과 아이콘 선택, 통합 리모컨 연결 메뉴가 열립니다. 추가한 기기는 추천 탭의 앱 줄 끝에 표시됩니다.
- **빠른 설정**은 홈 첫 카드에서 ↑ ↑ ← 로 펼치고 ↓ 또는 Enter로 진입합니다. 셋째 줄로 내려가면 네 줄이 보입니다. 첫 줄에서 ↑ 로 네트워크와 블루투스, 다시 ↑ 로 멀티뷰·알림·편집에 접근합니다. 편집 중 두 항목을 골라 자리를 바꾼 뒤 맨 아래의 완료로 확정합니다. 초기화로 기본 순서를 불러오고 Esc로 편집을 취소합니다.
- **전체 설정**에서는 상하로 분류를 고르고 → 또는 Enter로 하위 목록에 들어갑니다. ← 또는 Esc로 이전 단계로 돌아갑니다. 화면·음향 모드에서 AI 최적화·AI 축구 모드 프로를 선택할 수 있습니다. 방향키로 값을 바꾸면 즉시 반영되며 Enter 또는 Esc로 선택창을 닫습니다. 밝기는 샘플 배경에 적용됩니다.
- **블루투스 기기**는 전체 설정 → 연결에서 엽니다. 가상 기기를 선택하고 페어링 및 연결, 연결 해제 또는 돌아가기를 선택합니다. 빠른 설정의 블루투스 스위치를 끄면 연결도 해제합니다.
- **설정 검색**은 전체 설정의 첫 분류에서 ↑ 를 누르고 돋보기를 선택합니다. F2로 결과 목록에 진입하고 Enter로 설정을 변경합니다. 검색어가 비어 있을 때 최근 검색 목록에서 Delete로 선택한 기록을 지웁니다.

## 채널 목록과 앱 관리

[삼성전자서비스의 채널 버튼 설명](https://www.samsungsvc.co.kr/solution/4419138#:~:text=채널%20버튼)과 [앱 잠금 안내](https://www.samsungsvc.co.kr/solution/40533?sns=Y)를 참고했습니다. 아래 쪽수는 [미국용 QN55S95HAFXZA 설명서 사본](https://manualsfile.com/product/k6gjdyqj2gj.html) 기준입니다. 국내 모델의 특정 펌웨어에서 동일한 화면이 확인된 것은 아닙니다. 키보드 단축키, 팝업 배치, 미리보기 크기, 사용 횟수 산정과 PIN 재확인 범위는 이 샘플에서 정했습니다.

- **채널 탐색**은 홈이나 방송 미리보기에서 F3을 짧게 눌러 편성표를, 1초간 눌러 채널 목록을 엽니다. F4로도 목록을 엽니다. ↑ ↓ 로 다른 채널의 현재 방송을 미리 보고 Enter로 전환합니다. Esc로 닫으면 기존 방송이 유지됩니다. 목록 밖에서는 Page Up과 Page Down으로 채널을 바꿉니다. [29쪽 리모컨](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=When%20pressed%20for%201%20second%20or%20more%2C%20the%20Channel%20List)
- **검색에서 방송 보기**는 홈 첫 카드에서 ↑ ↑ ← ← ← Enter 후 `muse`를 입력하고 F2 → Enter로 채널을 선택해 보세요. 편성표에서 시청할 때처럼 F3·F4와 채널 전환을 쓸 수 있습니다. 편성표에서 Esc를 누르면 방송으로, 다시 Esc를 누르면 원래 검색 결과로 돌아갑니다. Home → Enter로 마지막 방송을 다시 엽니다. [45쪽 최근 시청과 입력](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=Access%20your%20last%20watched%20TV%20program). 검색 결과로 돌아가는 방식은 샘플에서 정했습니다.
- **분류와 편집**은 목록에서 ← 를 누르고 ↑ ↓ 로 전체, 즐겨찾기, 채널 편집 중 하나를 골라 Enter로 엽니다. F2로 현재 프로필의 즐겨찾기를 변경합니다. 채널 편집에서 Enter로 숨기거나 복원합니다. 한 채널은 항상 남습니다. 숨김은 프로필 간에 공유되며 채널 목록과 빠른 채널 전환에만 적용됩니다. 편성표에는 모든 채널이 남습니다. [138~139쪽 채널 목록과 편집](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=Using%20the%20functions%20on%20the%20channel%20list%20screen)
- **자주 사용하는 순**은 홈 앱 줄에서 F2 → ↑ → Enter로 미리 봅니다. 완료를 선택하면 저장하고, 실행 취소를 선택하면 정렬 직전의 편집 상태로 돌아옵니다. 표시 중인 앱 두 개 이상이 필요합니다. 홈의 추천 바로가기 선택과 같은 이름의 설치 앱 실행을 합산하며 동률이면 편집 순서를 유지합니다. 숨긴 앱과 고정한 외부입력은 정렬 대상에서 제외됩니다. [46쪽 목록 편집](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=Automatically%20sort%20items%20by%20frequency%20of%20use)
- **잠금과 재설치**는 앱 탭 아래 앱 관리에서 설치한 앱 목록을 열고 F2 또는 Enter 길게 누르기로 실행합니다. 앱 카드의 F2와 상세 화면의 ↓ 또는 더보기에서도 열 수 있습니다. 잠금과 해제에는 체험용 PIN `1234`를 씁니다. 방향키와 Enter 또는 숫자키로 입력하고 Backspace로 한 자리, Delete로 전체를 지웁니다. 잠긴 앱의 열기, 최근 실행 카드, 같은 이름의 홈 바로가기, 삭제와 재설치에서도 PIN을 확인합니다. 재설치는 잠금을 유지하고 업데이트 표시만 지웁니다. 실제 설치나 인증을 수행하지 않으며 잠금과 사용 횟수는 실행 중에만 모든 프로필이 공유합니다. [69~70쪽 설치된 앱 관리](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=Locking%20and%20unlocking%20apps)

채널 미리보기는 표시할 사진 한 장을 요청합니다. 이미 화면에서 같은 경로의 원본을 요청했다면 그 크기를 유지하고, 그 외에는 512×288 표시 영역과 창 배율을 기준으로 크기를 요청합니다. `--mock`에서는 Home → F4 → ↓ 5회 → Esc를 기본 상태와 D를 켠 상태로 반복합니다. `pixel_mib`는 안정된 시점의 추정치이고 `peak_pixel_mib`는 해당 입력 후 관찰한 최대 추정치입니다. 같은 파일도 배경 카드와 미리보기의 요청 크기가 다르면 텍스처 수가 늘어날 수 있습니다. `--scene`의 경로와 요청 크기를 함께 비교하세요. 닫은 후의 값이 복원되어도 GPU 메모리 반환 시점은 확인할 수 없습니다.

## 멀티뷰와 화면 공유

[삼성전자서비스의 멀티뷰 안내](https://www.samsungsvc.co.kr/solution/1582960), [화면 공유 승인](https://www.samsungsvc.co.kr/solution/75770?sns=Y#:~:text=연결%20승인%20메시지), [미국 S95H 설명서 사본 99~100쪽](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=You%20can%20view%20multiple%20content%20items%20through%20Multi%20View)을 참고했습니다. TV에 따라 지원 소스와 화면 수가 달라집니다. 여기서는 정지 이미지 두 장으로 조작을 재현합니다. 실제 방송 수신, 스마트폰 연결, 음성 믹싱은 하지 않습니다. 버튼·크기·위치는 샘플에서 정했습니다.

1. 홈 첫 카드에서 ↑ ↑ ← Enter ↑ ↑ ← Enter로 빠른 설정의 멀티뷰를 선택합니다. 홈·방송·HDMI 미리보기에서는 F5로 바로 열 수 있습니다.
2. ← → 로 함께 볼 화면을 골라 Enter를 누릅니다. NOVA Phone은 허용한 뒤에만 휴대폰 미리보기가 나타납니다. 연결된 기기의 화면 공유에서도 승인 창을 엽니다.
3. ← → 로 화면을 선택하고 Enter로 메뉴를 엽니다. 최대화한 뒤 Enter 또는 Esc로 돌아옵니다. PIP를 고르면 선택한 화면이 작은 창이 됩니다. 크기와 위치를 바꾸거나 두 화면을 맞바꿀 수 있습니다.
4. 메뉴 밖에서 ↓ 로 선택한 기기를 바꿉니다. 화면을 삭제한 뒤에는 Enter로 다시 추가합니다. Esc는 한 단계 돌아가고 F5는 멀티뷰를 닫습니다.

**이미지 비교**는 C와 P를 끈 상태에서 Home → F5 → NOVA Phone 허용 → 최대화 → 복귀 → PIP → 크기 → 위치 → 맞바꾸기 순으로 진행합니다. D를 바꿔 같은 순서를 반복하세요. 멀티뷰가 열리면 홈과 미리 읽기용 이미지 뷰를 분리합니다. 최대화 시 다른 쪽 이미지도 분리합니다. C로 명시한 전체 로드는 유지합니다. 작은 창에서 비용이 줄어도 최대화할 때 큰 이미지가 다시 필요할 수 있습니다.

## USB에서 아트 모드로 보내기

[미국 S95H 설명서 사본 55쪽 감상 기록](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=View%20the%20content%20you%20recently%20viewed%20in%20Art%20mode), [57쪽 USB에서 보내기](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=After%20selecting%20an%20image%2C%20select%20Send), [삼성 홍콩의 테두리 편집 안내](https://www.samsung.com/hk_en/support/tv-audio-video/how-to-use-art-mode-on-your-samsung-tv/#:~:text=Select%20the%20Mat%20icon)를 참고했습니다. 샘플에서는 사진 필터에 전송 버튼을 두고 여러 장을 한 번에 고르도록 했습니다.

1. USB 1에서 첫 줄 ↑ → 사진 → Enter → ↓ 로 사진만 표시합니다. F2 또는 정렬 오른쪽의 ‘아트 모드로 보내기’로 선택을 시작합니다. Enter로 사진을 선택하거나 해제합니다.
2. F2 또는 첫 줄 위의 보내기 버튼으로 전송합니다. 전송 전 Esc로 전체 선택을 취소합니다. 전송 후 ‘내 사진 보기’를 열면 Esc로 USB에 돌아옵니다. 프로필별로 사진 식별자만 보관하며 같은 사진을 다시 보내도 중복되지 않습니다.
3. 아트 탭 아래 ‘내 사진’에서 Enter로 감상합니다. ↑ 를 눌러 테두리를 열고 ↑ ↓ 로 스타일, ← → 로 색을 고릅니다. Enter로 저장하거나 Esc로 취소합니다. 편집 중에는 슬라이드 쇼가 잠시 멈춥니다.
4. ‘최근 감상’은 마지막 작품을 바로 열고 ‘감상 기록’은 실제로 감상한 작품을 최근 순으로 보여 줍니다. 상세 화면만 연 작품은 기록하지 않습니다. 내 사진과 감상 기록에서는 보이는 두 줄만 썸네일로 요청합니다.

## USB 미디어와 프로필

[미국 S95H 설명서 사본 94~95쪽](https://manualsfile.com/product/k6gjdyqj2gj.html#:~:text=Playing%20multimedia%20content%20on%20a%20USB%20device)의 USB 목록과 필터·정렬, [삼성전자서비스의 삼성 계정 안내](https://www.samsungsvc.co.kr/solution/4446138)의 계정 추가·편집·로그아웃 흐름을 참고했습니다. 배치, 버튼, 시간, 프로필 수와 공유 범위는 이 샘플에서 정했습니다.

- **USB**는 홈 첫 카드에서 ↑ ↑ ← ← Enter ↓ ↓ Enter로 엽니다. 첫 줄에서 ↑ 로 필터와 정렬로 이동하세요. ← → 로 항목을 고르고 Enter로 적용합니다. 정렬 버튼은 기본 순서, 이름순, 이름 역순을 순환합니다. ↓ 로 목록에 돌아오면 같은 항목에 포커스가 복원됩니다.
- **미리보기**는 Enter로 엽니다. ← → 로 이전·다음 항목을 선택하고 Enter로 사진 슬라이드 쇼를 시작하거나 재생 상태를 바꿉니다. Esc로 목록에 돌아갑니다. 홈에 고정한 USB와 최근 시청 카드에서도 같은 목록을 엽니다.
- **프로필**은 홈 첫 카드에서 ↑ ↑ ← ← ← ← Enter로 엽니다. 좌우로 프로필을 고르고 Enter로 전환합니다. +로 추가하고 프로필 바로 아래 편집에서 이름과 사진을 바꿉니다. 이름을 입력할 때 Delete로 초기화하고 화면 키보드의 완료 또는 F2로 편집 화면에 돌아옵니다. 저장 전 Esc로 변경을 취소할 수 있습니다.
- **로그아웃**은 편집 화면에서 확인 후 적용합니다. 사용 중인 계정에서 로그아웃하면 게스트로 전환됩니다. 해당 프로필을 다시 선택해 로그인하면 보관함, 아트 즐겨찾기·감상 기록·내 사진·테두리, 최근 시청 항목, USB 필터와 위치가 복원됩니다. 최대 네 프로필을 지원하며 앱 설치·홈 앱 순서, 기기 설정과 예약은 공유합니다. 프로필 하단에는 현재 사용자의 보관함, 앱 목록 편집과 TV 홈 가이드가 있습니다.

실제 USB 파일을 읽거나 계정 인증 정보를 수집하지 않습니다. 기존 카탈로그의 사진으로 가상 미디어 목록을 구성합니다. 사진은 약 5초 간격으로 넘기고, 동영상과 음악은 정지 이미지와 30초 진행 표시로 시뮬레이션합니다. 종료하면 모든 프로필과 변경 내역이 초기화됩니다.

이미지 실험은 M을 켜고 USB 목록 → 첫 항목 열기 → Esc로 목록 복귀를 반복하세요. 목록에서는 보이는 두 줄의 썸네일을 최대 8개 요청합니다. 미리보기에서는 해당 썸네일 뷰를 분리하고 큰 이미지 한 장을 요청합니다. 뒤쪽 홈 화면과 공통 이미지, C·P의 추가 뷰도 집계되므로 같은 모드에서 비교하세요.

## 첫 화면에서 해 볼 실험

M을 누르고 준비 수가 전체와 같아지면 G를 누릅니다. 배너의 왼쪽과 아래쪽 음영이 유지되는지, 텍스처 픽셀 용량이 얼마나 변하는지 확인합니다. G를 다시 눌러 원복합니다. 다음으로 D를 켜고 카드 줄을 이동합니다. 같은 사진을 섬네일, 배너, 상세 화면에 다른 크기로 요청할 때 텍스처가 추가될 수도 있습니다.

| 키 | 동작 |
| --- | --- |
| F1 | 가이드 열기 또는 닫기 |
| F2 | 앱 편집 및 관리, 채널 즐겨찾기, 편성표 상세 정보, 검색 결과로 이동, 기기 메뉴 열기, USB 사진 선택 및 보내기, 작품 자동 넘김 전환 |
| F3 / F4 | 편성표 / 채널 목록. F3을 1초 이상 누르면 목록이 열립니다. |
| F5 | 멀티뷰 열기 또는 닫기 |
| F6 | 게임 모드가 켜짐 또는 자동인 HDMI 게임 콘솔·PC에서 게임 바 열기 또는 닫기 |
| F7 | 게임 탭으로 바로 진입하고 첫 실행 안내 보기 |
| Page Up / Page Down | 채널 전환. 채널 목록 안에서는 첫 항목과 마지막 항목으로 이동합니다. |
| 방향키 | 줄과 항목 이동. 첫 화면에서 위로 한 번은 배너, 두 번은 상단 탭입니다. |
| Enter / Space | 앱별 추천, 탭 선택, 상세 보기. 상세에서 한 번 더 누르면 현재 프로필의 보관함에 추가하거나 삭제합니다. |
| Esc / Backspace | 가이드, 상세, 진단 화면, 메뉴를 닫거나 홈으로 돌아갑니다. 기본 홈에서는 종료합니다. |
| H / Home, Q | 홈 복귀, 종료 |
| M | 텍스처 추정치, 가려진 배경, 공유 영역, 프로세스 RSS와 누적 최대 RSS 표시 |
| G | 알려진 단색 알파 마스크를 원본 PNG·WebP와 `Gradient::Linear`로 전환 |
| D | 원본 크기와 화면 크기 요청 전환. 각 축을 원본 이내로 제한하며 그라디언트와 보조 UI는 제외합니다. |
| E | 편성표 미리보기만 표시 크기로 요청합니다. 같은 경로의 원본을 현재 화면의 다른 뷰가 요청하면 해당 크기를 유지합니다. D를 함께 켜면 D가 우선합니다. |
| T | 포커스 확대, 행 스크롤 애니메이션, 배너 전환 효과를 함께 켜거나 끕니다. 끈 상태에서도 포커스 테두리는 남습니다. |
| R | 스크롤로 사라지는 행의 뷰를 전환이 끝날 때 분리할지, 즉시 분리할지 바꿉니다. 배너에는 적용하지 않습니다. 모션을 끄면 항상 즉시 분리합니다. |
| V | 방문한 탭의 행 유지. 탭을 떠날 때 배너와 콘텐츠 행을 숨겨 두고 다시 방문하면 재사용합니다. 기본값은 끔입니다. |
| P | 화면 밖 다음 한 줄의 카드 최대 4개 또는 앱 아이콘 최대 6개를 배경 뒤에 미리 준비합니다. 스크롤 시 같은 뷰를 옮겨 씁니다. C가 켜져 있으면 P 동작을 보류합니다. |
| C | 기본 화면 뒤에 카탈로그의 모든 항목을 8×8 뷰로 추가합니다. 별도 원본 크기를 요청합니다. 다시 누르면 추가 뷰를 분리합니다. |
| B | 자동 탐색 시작 또는 중지. 홈 복귀, 가로·세로 스크롤과 탭 전환을 수행합니다. |

## 같은 조작으로 메모리 기록하기

`--measure`는 실험 단축키를 끈 기본 상태로 시작합니다. 기본값은 행 스크롤이 끝날 때 이전 행을 해제합니다. `--immediate`만 추가하면 R 키 실험처럼 이전 행을 즉시 분리합니다. 이미지 크기, 미리 읽기 및 불투명 화면 뒤의 이미지 유지 정책은 그대로입니다. 기본 경로의 입력은 일반 창과 모의 창 모두 63개입니다. `--tabs`를 지정하면 탭 비교 경로를 사용합니다. 측정 중 자동 탐색이나 HUD가 끼어들지 않도록 별도 경로로 실행합니다.

```bash
export TV_HOME_RESULTS="$HOME/tv-home-results"
./samples/tv-demo/tv-home/run.sh --build --measure
./samples/tv-demo/tv-home/run.sh --measure --uhd
./samples/tv-demo/tv-home/run.sh --measure --mock
./samples/tv-demo/tv-home/run.sh --measure --mock --uhd
./samples/tv-demo/tv-home/run.sh --measure --mock --immediate
```

- 기본 창은 1920×1080, `--uhd`는 3840×2160을 요청합니다. 논리 좌표는 1920×1080으로 같습니다. 표본에는 실제 창 크기를 씁니다. 운영체제의 창 크기 제한과 스케일링을 확인하세요. UHD 창에서 같은 원본 크기 요청을 쓰면 텍스처 용량이 같을 수 있습니다.
- 일반 창은 X11 또는 XWayland 세션이 필요합니다. Q 또는 Esc를 누르면 도중 종료되어 일부 기록만 남습니다. 모의 창은 디스플레이가 필요 없습니다. 두 환경의 시간과 메모리는 따로 해석하세요.
- 매번 새 폴더를 만들고 터미널에 CSV 경로를 출력합니다. `TV_HOME_RESULTS`를 생략하면 외부 빌드 디렉터리 옆의 기존 results 폴더 또는 임시 디렉터리를 씁니다. `--measure` 기록에는 정해진 조작과 수치만 담습니다. 대체 이미지 경로, 검색어, 프로필 이름과 PIN은 담지 않습니다.
- `home-measurement.cpp`의 경로는 홈 → 편성표 왕복 → 방송 → 앱 줄과 하단 추천 → 아트 → 빠른 설정과 전체 설정 → HDMI 게임 바 → USB → 멀티뷰 → 편성표 왕복입니다. 주요 화면마다 해당 뷰가 생성됐는지 검사합니다. 실패나 15초 초과, 예상 화면 불일치가 생기면 오류를 기록하고 중단합니다.

### 방문한 탭의 행 유지

`V`를 누르거나 시작할 때 `--keep-tabs` 또는 `TV_HOME_KEEP_TABS=1`을 지정합니다. 수동 탐색에서는 `M`으로 숨긴 탭 수와 전용 텍스처 추정량, 뷰 재사용 횟수를 확인합니다.

- 탭을 떠날 때 마지막으로 표시하던 배너와 콘텐츠 행을 탭당 한 화면씩, 최대 다섯 탭까지 보관합니다. 뷰를 창에 붙인 채 숨기므로 분리 시점의 이미지 해제 요청이 발생하지 않습니다. 돌아오면 현재 데이터와 표시 조건이 맞는 뷰를 다시 표시하고 나머지는 분리합니다.
- 포커스와 스크롤 규칙은 그대로입니다. 같은 탭에서 스크롤로 벗어난 행은 기존 R 정책을 따릅니다. 공통 탐색 막대, 편집 화면, 팝업, P 미리 읽기와 C 전체 로드는 보관 대상에서 제외합니다. V를 끄거나 프로필, 표시 배율, D 또는 G 설정을 바꾸면 숨긴 뷰를 비웁니다.

같은 리소스와 창 크기로 아래 두 조건을 각각 새 프로세스에서 실행합니다. 모의 창에서 확인할 때는 두 명령에 모두 `--mock`을 추가합니다.

```bash
TV_HOME_KEEP_TABS=0 ./samples/tv-demo/tv-home/run.sh --measure --tabs
TV_HOME_KEEP_TABS=1 ./samples/tv-demo/tv-home/run.sh --measure --tabs
```

TV에서 실행 파일을 직접 호출할 때는 `out`에 앱이 쓸 수 있는 로컬 디렉터리를 지정합니다. 측정용 CSV는 매 실행마다 새 파일을 사용하세요.

```bash
TV_HOME_MEASURE_TABS=1 TV_HOME_KEEP_TABS=0 TV_HOME_MEASURE="$out/off.csv" ./tv-home.example
TV_HOME_MEASURE_TABS=1 TV_HOME_KEEP_TABS=1 TV_HOME_MEASURE="$out/on.csv" ./tv-home.example
```

총 23단계로 홈에서 ↑ ↑를 누른 뒤 추천 → 아트 → 라이브 → 게임 → 데일리 → 앱을 두 번 왕복합니다. `tabs`, `home_back`, `final_home`은 포커스가 같은 추천 탭입니다. 첫 방문 전의 차이, 첫 왕복 후의 증가량, 두 번째 왕복 후 추가 증가 여부를 구분합니다. 실제 TV와 비교할 때는 같은 계측 도구와 프로세스 범위로 같은 지점을 비교합니다. 텍스처 추정량은 RSS, PSS, 드라이버가 보고한 메모리와 별도로 봅니다.

### 측정값 읽기

`--measure`는 매 단계 종료 시 [공통 GPU 진단과 텍스처 추적](../README.md#gpu와-텍스처-측정)을 켭니다. CSV의 `step`과 `[HomeMemory]`의 `sample`은 0부터 시작하며 같은 지점을 가리킵니다. 수동 탐색에는 `--memory-log` 또는 `TV_HOME_MEMORY_LOG=1`을 사용합니다.

동일한 창과 리소스로 `--measure`와 `--measure --immediate`를 번갈아 실행하세요. `shelf`에서 `tex_peak_B`와 정지 후 `tex_live_B`, `ready_observed_ms`를 비교한 뒤 전체 경로의 최대치도 확인합니다. 이전 행이 일찍 사라지거나 역방향 복귀 시 다시 로드되는지도 일반 창에서 살펴보세요.


| 필드 | 해석 |
| --- | --- |
| `runtime`, `width`, `height`, `step`, `checkpoint` | 실행 환경, 창 크기, 입력 순번과 현재 단계. 서로 다른 실행을 비교할 때는 같은 순번과 단계를 맞춥니다. |
| `status`, `ready`, `views`, `failed`, `pending` | 안정화 시 settled, 안내 종료 직후 첫 표본은 snapshot입니다. 실패는 failed, timeout 또는 wrong_screen으로 구분합니다. |
| `keep_tabs`, `hidden_tabs`, `hidden_views` | 옵션 상태, 숨긴 탭 수, 숨긴 뷰 수입니다. 뷰 수에는 텍스트와 박스도 들어갑니다. 숨긴 탭은 현재 화면의 준비 판정에서 제외합니다. |
| `hidden_tab_mib` | 숨긴 탭에서만 참조하는 이미지·그라디언트의 고유 텍스처 추정량입니다. 여러 숨긴 탭에서 같은 핸들을 쓰면 한 번만 세고, 다른 영역과도 공유하면 `shared_mib`에만 포함합니다. |
| `reused_tab_views` | 탭 재방문 시 다시 표시한 뷰의 누적 수입니다. 보관 목록을 비우면 초기화됩니다. |
| `release` | `after_scroll`은 스크롤 종료 시, `immediate`는 즉시 이전 행을 분리합니다. |
| `tex_mode`, `tex_live_B`, `tex_peak_B`, `tex_unknown`, `tex_seen`, `tex_released`, `tex_uploads` | [공통 추적 지표](../README.md#텍스처-추적)입니다. 텍스트 등도 포함하므로 이미지·그라디언트만 세는 `pixel_mib`와 구분하세요. |
| `pixel_mib`, `peak_pixel_mib` | 단계 종료 시의 연결된 텍스처 픽셀 추정량과 해당 입력 이후 관찰한 최대치입니다. 표본 사이의 피크는 놓칠 수 있습니다. |
| `front_mib`, `covered_mib`, `shared_mib` | 앞 화면 전용, 가려진 배경 전용, 둘 이상 영역에서 공유한 텍스처입니다. 공유분은 한 번만 셉니다. |
| `prefetch_mib`, `retiring_mib`, `all_mib` | 미리 읽기, 전환 중 분리 대기, 전체 로드 실험에만 연결된 텍스처입니다. 앞 화면, 배경, 공유, 미리 읽기, 전환 대기, 전체 로드, 숨긴 탭 전용 값을 더하면 반올림 오차 내에서 `pixel_mib`와 같습니다. |
| `covered_images` | 불투명한 전체 화면 사각형 뒤의 이미지 뷰 개수입니다. 미리 읽기와 강제 전체 로드는 제외합니다. |
| `rss_mib`, `peak_rss_mib`, `vm_hwm_mib`, `pss_mib` | Linux 프로세스 RSS, 단계 내 RSS 표본 최대치, 프로세스 시작 후 누적 RSS 최대치, 공유 페이지를 비례 배분한 PSS입니다. 사용할 수 없는 값은 -1로 기록합니다. |
| `ready_observed_ms`, `elapsed_ms`, `samples` | 입력부터 모든 대상 뷰의 준비를 처음 확인한 시간, 단계 종료까지 걸린 시간, 표본 수입니다. 단독 디코드 시간이나 실제 표시 지연이 아닙니다. |

가려짐은 그리기 순서상 논리 화면 전체를 덮는 불투명 사각형으로 판정합니다. 반투명 팝업, 일부 겹침, 클리핑이나 화면 밖 픽셀까지 계산하지는 않습니다. 예를 들어 편성표와 그 뒤 홈이 같은 사진을 요청해 공유하면 그 사진은 공유분으로만 집계됩니다. 배경 전용 용량이 그대로 회수 가능한 메모리를 뜻하지는 않습니다.

안정화 지점에서는 일반 창을 약 33ms마다 확인하고 최소 750ms간 머뭅니다. 모의 창은 테스트 시간을 16ms씩 진행하고 약 5ms 대기한 뒤 한 번씩 확인하며 최소 12개 표본을 모읍니다. 양쪽 모두 이미지 준비와 모션 종료 후 연속 네 표본을 확인합니다. 안내 종료 직후의 `game_closed`는 첫 표본을 즉시 기록합니다. PSS는 단계마다 한 번만 읽습니다. 로그 수집과 모의 렌더러 자체의 비용이 포함되므로 실기 FPS나 드라이버의 GPU 할당량을 이 값으로 추정할 수 없습니다.

같은 데이터와 창 크기로 새 프로세스를 여러 번 실행하고 `home` → `guide` → `guide_back`의 정지 상태, 구간 피크, 복귀 준비 시간을 따로 비교하세요. 실제 기기에서는 동일한 입력과 체류 시간을 맞춘 뒤 프로세스 및 GPU 측정 도구의 기록과 대조하세요.

## 측정 방법

**편성표 비교**는 기본 상태에서 ↑ ↑ → → Enter ↓ Enter ↓ → → 순서로 이동합니다. 공개 예시의 두 번째 채널 세 번째 시간대입니다. M을 켜고 준비가 끝나면 E로 전환합니다. 같은 파일을 참조하는 경우도 확인하려면 D를 끄고 C를 켠 뒤 E를 전환합니다. E는 현재 화면 구성에서 동일한 경로와 원본 크기를 찾습니다. 내부 캐시나 전환 중인 이전 화면의 텍스처까지 조회하지는 않습니다.

```bash
./samples/tv-demo/tv-home/run.sh --scene original.tsv Up Up Right Right Return Down Return Down Right Right
./samples/tv-demo/tv-home/run.sh --scene guide.tsv Up Up Right Right Return Down Return Down Right Right e
grep '^epgPreview' original.tsv guide.tsv
```

이미지의 TSV 행 끝에 있는 `request` 다음 두 값이 요청 폭과 높이입니다. 실제 디코드 결과와 다를 수 있습니다. 창 실행 시 CSV의 `size`는 original, guide, fit 중 하나입니다. `guide_channel`과 `guide_slot`은 0부터 센 번호이고 편성표 밖에서는 −1입니다. `preview_width`와 `preview_height`는 편성표 미리보기의 요청 크기입니다.

**전환 중 메모리 비교**는 홈 첫 카드에서 M을 켜고 ↓ 를 눌러 시작합니다. 앱 줄이 멈추면 전환 중 최대 용량과 해제 대기 수를 확인합니다. Home으로 돌아와 이미지가 다 준비되면 R을 누르고 다시 ↓ 를 누릅니다. 같은 방법으로 P를 켜고 다음 줄을 미리 읽는 경우도 비교할 수 있습니다.

```bash
./samples/tv-demo/tv-home/run.sh --compare
TV_HOME_MODES=md TV_HOME_CSV="$PWD/fit.csv" ./samples/tv-demo/tv-home/run.sh
```

첫 명령은 기본 모드와 G 모드에서 같은 키 순서를 각각 새 프로세스로 실행합니다. 실행한 위치에 고유한 `tv-home-ab.*` 폴더와 `raster.csv`, `linear.csv`가 생깁니다. 각 실행은 약 25초입니다. 한 단계에 약 1.2초를 쓰며 300ms마다 기록합니다. `ready == views`인 같은 step의 마지막 기록을 비교하세요. 모든 이미지가 준비되기 전에 다음 단계로 넘어갈 수 있습니다.

- `TV_HOME_MODES`는 시작할 때 적용할 소문자 g, d, e, c, m, p, t, r, v 조합입니다. t는 모션 끄기, r은 즉시 분리, v는 방문한 탭의 행 유지입니다. `TV_HOME_TOUR=1`은 자동 탐색 후 종료합니다. `TV_HOME_RES`는 대체 res 경로입니다.
- `state`는 탭, 행, 열, 메뉴, 배너, 상세 항목 순서입니다. 행 -5는 추천 하단 미디어 옵션, -4는 게임 하단 옵션, -3은 추천 질문, -2는 상단 탐색, -1은 배너나 카테고리, 0은 첫 카드 줄, 1은 탭별 기능, 2 이상은 하단 콘텐츠입니다. 앱 탭에서는 행 1이 목록 맨 아래에 있습니다. 상단 열 -4~−1은 왼쪽 도구, 0~5는 탭, 6~7은 보관함과 도움말입니다.
- 기본 설정에서는 탭 전환 시 공통 뷰를 재사용하고 사라진 뷰를 분리합니다. 검색, 편성표, USB, 프로필, 설정 등은 기존 탭 위에 표시해 뒤쪽 이미지도 집계합니다. 탭별 이미지 비용을 비교하려면 패널을 닫고 M을 켜세요.
- 이미지 뷰는 화면 트리에 연결되면 비동기로 읽고(`ATTACHED`), 분리되면 리소스 해제를 요청합니다(`DETACHED`). 사진을 읽는 동안에는 단색 배경을 표시합니다. C로 추가한 부하 시험용 뷰는 배경이 없습니다. 공유 텍스처와 내부 캐시 때문에 분리 시점과 실제 메모리 반환 시점이 다를 수 있습니다.
- `residency`는 visible, preload, all 중 하나입니다. `prefetched`는 다음 행에 미리 준비한 이미지 뷰 수입니다. `failed`는 로딩에 실패한 뷰 수입니다.
- `motion`은 모션 사용 여부이고 `release`는 행 분리 시점(immediate, after_scroll)입니다. `retiring`은 사라지는 행과 이전 배너에 남은 이미지·그라디언트 뷰 수입니다. 모션을 켜면 새 배너가 준비될 때까지 이전 사진을 최대 한 장 유지하고 220ms 동안 전환합니다. 안정된 화면을 비교할 때는 `transitioning == 0`이고 `ready == views`인 기록을 사용하세요.
- M 또는 CSV 기록을 켜면 마지막 입력 이후 전환 중에 약 33ms 간격으로 텍스처와 해제 대기 수를 읽습니다. `peak_pixel_mib`와 `peak_retiring`에는 전환 중 표본과 현재 값 중 큰 값을 기록합니다. 짧은 피크나 연속 입력 사이의 값은 누락될 수 있습니다. 프로세스 RSS는 300ms 간격으로 읽습니다.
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
./samples/tv-demo/tv-home/run.sh --mock /tmp/game-complete.csv --game-entry=window --game-layers=4 --game-blur
./samples/tv-demo/tv-home/run.sh --mock /tmp/game-skip.csv --game-entry=window --game-layers=4 --game-blur --game-shared
```

위 두 보조 창 검사 모두 Esc 취소, 닫기 직전 재진입, Home 복귀를 확인합니다. 첫 취소 때 그림과 블러 텍스처를 한 프레임 더 보유해 잔류 추적이 동작하는지 검사합니다. 블러 작업 핸들을 계속 보유해도 프레임버퍼 연결이 끊어져야 합니다. 이어서 게임 탭에서 선호 게임까지 진입한 뒤 Esc 세 번으로 취소하는 동작을 두 차례 반복합니다. 매번 모의 GL의 텍스처 개수가 진입 전과 같아야 합니다. 마지막에는 컨트롤러와 취향을 변경하고 독립 레이어에서는 완료를, 공유 모드에서는 건너뛰기를 실행합니다. 두 번째 취소와 마지막 완료·건너뛰기는 기본 창을 0×0으로 만든 뒤 크기를 복원하기 전에 자원 해제를 검사합니다. 모의 CSV에서 키가 빈 행은 복원 후 추가 입력 없이 측정한 값입니다.

`--mock`은 16ms씩 테스트 시간을 진행하면서 포커스 확대, 행 이동, 연속 입력, 이전 뷰 분리와 미리 읽은 뷰의 재사용을 확인합니다. 채널 버튼의 짧게 누르기와 길게 누르기, 채널 미리보기 해제, 앱 정렬과 PIN 확인, USB 미리보기 전후의 목록 복귀, 프로필 이름 입력과 재로그인, 계정 전환 후 최근 시청 카드 복원도 검사합니다. 이어서 검색한 방송 재개, 화면 공유 승인, 멀티뷰 두 가지 크기 정책, 사진 전송과 테두리 및 감상 기록을 검사합니다.

모의 실행 CSV의 `ready_observed_ms`는 키 입력 직전부터 모든 대상 뷰가 준비되고 텍스처가 연결된 것을 처음 관찰할 때까지의 경과 시간입니다. 키 처리, 캐시, 테스트 렌더링과 약 5ms 간격의 확인 대기가 포함됩니다. 디코더 단독 시간이나 화면에 실제로 표시된 시점을 나타내지는 않습니다. CSV에는 각 동작이 끝난 시점의 값과 프레임별로 관찰한 최대값이 함께 기록됩니다. `frames`는 안정 상태를 확인하기까지 진행한 테스트 프레임 수입니다. 이 값으로 실제 기기의 초당 프레임 수나 지연 시간을 추정할 수 없습니다.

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
- `role`은 photo, logo, icon, art, gradient, soft, game-setup 중 하나입니다. 라이브는 J420 사진, 추천은 그 밖의 사진, 앱은 logo·icon·art를 사용합니다. 이 세 그룹에 각각 한 개 이상 필요합니다. 아트·게임·데일리는 추천 사진을 제목 번호별로 재구성합니다.
- `still`은 예시 제목 번호입니다. 0에서 16까지 허용합니다. 카드에 포커스를 옮길 때 배너에는 같은 번호의 가장 큰 사진을 사용합니다. 크기가 같으면 해당 카드의 사진을 그대로 사용합니다. 첫 화면과 배너 탐색에는 별도로 지정된 배너 사진을 사용합니다.
- `axis`, `start`, `end`는 그라디언트의 방향과 시작·끝 비율입니다. 일반 이미지는 각각 `-`, `0`, `1`입니다.
- `binding`은 사진에 hero0, hero1, hero2를 하나씩, 그라디언트에 shadeX와 shadeY를 하나씩 부여합니다. 아래 선택 항목 외의 나머지와 반복 행은 `-`로 둡니다.
- 선택 사항으로 외부 카탈로그에 `role=game-setup` 행을 추가하고 `binding`에 `gameWelcome`, `gameController`, `gamePreference`를 각각 최대 한 번 지정합니다. 일반 사진 목록에 섞이지 않으며 별도 지정이 없는 단계는 순서대로 hero1, hero2, hero0을 재사용합니다. `gameLayer2`~`gameLayer8`도 같은 역할로 각각 한 번 지정할 수 있으며 세 단계에서 공통으로 씁니다. C 전체 로드와 디코드 검사에는 안내 전용 파일도 포함하므로 첫 진입 비교 때는 C를 끄세요. 외부 카탈로그, 사진과 측정 로그는 저장소 밖에 둡니다.

앱에 여러 버전의 아이콘이 있으면 리소스 폴더에 선택적으로 `app-names.tsv`를 넣을 수 있습니다. 헤더 없이 한 줄에 이미지 ID와 표시 이름을 탭으로 구분합니다. 같은 이름은 앱 목록에서 한 번 표시하며 C와 디코드 검사에서는 원래 카탈로그를 모두 사용합니다.

G는 지정된 단색 알파 마스크를 변환합니다. 파일에서 그라디언트를 자동 검출하지 않습니다. 외부 리소스를 사용할 때 M을 켠 상세 화면과 디코드 CSV에는 파일명, 해상도 등이 표시되므로 화면과 로그를 공유하기 전 확인하세요.

## 문제 해결

- `Cannot open DISPLAY`가 나오면 현재 로그인한 Ubuntu 데스크톱의 터미널에서 실행하세요. 디스플레이를 쓸 수 없는 세션에서는 `--test`, `--audit`, `--mock`을 사용할 수 있습니다.
- `dali3-*` 모듈을 찾지 못하면 DALi 세 모듈을 빌드한 환경에서 `DESKTOP_PREFIX`와 `PKG_CONFIG_PATH`를 확인하세요. 설치 경로를 바꿨다면 `TV_HOME_BUILD_DIR`에 새 빌드 디렉터리를 지정한 뒤 `--build`로 다시 빌드하세요.
- 한글이 네모로 보이면 `fc-match :lang=ko`로 한글 글꼴을 확인하세요. Ubuntu에서는 `fonts-noto-cjk`를 사용할 수 있습니다.
