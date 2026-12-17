# Netflix TV 이미지 규모 비교

가상 작품 192편의 이미지 파일을 따로 만들어 같은 경로를 반복 사용할 때와 비교한다. 기준은 [원본 목록](tools/sources.json)에 있는 공개 작품 12편의 포스터, 가로 스틸, 투명 로고다. 로컬 원본 36개의 SHA-256을 확인하고 각 종류별 크기와 용량을 표본으로 쓴다. 계정별 웹 홈과 삼성 TV 앱의 요청량은 따로 측정해야 한다.

## 로컬 이미지 준비

저장소의 `samples/tv-demo/netflix-tv`에서 실행한다. 호스트에 Python 3과 Pillow가 필요하다. 이미지 생성에는 C++17, pkg-config, libcairo2-dev, libgdk-pixbuf-2.0-dev, libwebp-dev와 한국어 글꼴 Noto Sans/Serif CJK를 사용한다.

```sh
# 기존 로컬 폴더가 있다면 해당 경로를 지정한다.
export NETFLIX_TV_MEDIA="$HOME/.cache/dali/netflix-tv"
./download-media.py
./download-media.py --check
./run.sh --build --test
./run.sh
```

- 생성에는 TV Home의 16가지 가상 장면과 샘플의 제목을 사용한다. 기존 12편의 원본 파일과 영상은 보존한다. 실제 웹에서 받은 이미지 본문을 복사하지 않는다.
- 생성 결과는 192편 × 3종과 `art.tsv`다. 표본의 해상도를 그대로 쓰고 WebP 인코더에 목표 파일 크기를 전달한다. 글꼴, 이미지 내용과 압축기에 따라 파일 용량은 달라진다. 모든 파일의 디코딩과 크기, 투명 채널, 중복 여부를 검사한 뒤 새 폴더에 설치한다.
- 앱은 시작 시 목록만 읽고 이미지 로드는 기존 뷰 수명에 따른다. `samples/art.tsv`가 없는 로컬 설치와 기본 데모는 공유 JPEG를 그대로 사용한다. 직접 분석한 HAR로 만든 세트는 별도 폴더에 두고 `NETFLIX_TV_ART`로 지정한다. 기본 생성 폴더는 다운로드 스크립트가 누락과 손상을 검사하고 복구한다.
- [GBS 빌드](GBS.ko.md)는 전체 세트에 `samples/`와 `tv-wide/`를 포함한다. 별도 생성 폴더와 HAR는 들어가지 않는다.

## 요청과 현재 텍스처 수 확인

```sh
./run.sh --image-log --build 2>&1 | grep --line-buffered -F '[NetflixImage]'
./run.sh --image-log --image-audit > /tmp/tv.csv 2> /tmp/tv.log
grep -F '[NetflixImage] event=settled' /tmp/tv.log
```

`--image-log` 또는 `NETFLIX_TV_IMAGE_LOG=1`을 켜면 [이미지 계측 코드](image-trace.h)가 정적 이미지의 `SetResourceUrl` 호출과 준비 신호를 기록한다. 데스크톱은 표준 오류, Tizen은 DALi 로그로 출력한다. 영상 프레임은 제외한다. 로그가 필요한 실행에서만 켠다.

| 항목 | 읽는 법 |
| --- | --- |
| `event=SetResourceUrl` | `requests`는 URL 설정 누계, `unique_requests`는 중복 경로를 뺀 누계다. `file`은 파일명이다. |
| `event=ready`, `event=failed` | `ready_events`는 준비 신호 누계, `unique_ready`는 한 번이라도 준비된 고유 경로 수, `failures`는 실패 신호 누계다. 재부착과 캐시 재사용으로 신호가 반복되거나 교체로 요청이 취소될 수 있다. |
| `event=loading`, `event=settled` | 전환 또는 준비 중인 표본과 안정된 표본이다. `row`와 `column`은 0부터 센다. 홈 대표작은 `row=-1`이다. |
| `current_cards`, `next_cards`, `prefetch` | 현재 줄과 아래 줄의 카드 수에 여유분이 포함된다. `prefetch`는 그중 숨겨 둔 카드 합계다. |
| `views`, `ready_views`, `pending`, `failed_views` | 로고와 UI 아이콘까지 포함한 현재 정적 이미지 뷰의 전체, 준비, 대기, 실패 수다. |
| `bound_textures`, `peak_bound` | 현재 렌더러에 연결된 서로 다른 DALi 텍스처 핸들 수와 관측 표본 중 최댓값이다. 두 뷰가 같은 텍스처를 쓰면 한 번 센다. |

실행 중에는 전환을 시작하면 100ms 간격으로 안정될 때까지 표본을 수집한다. 모의 창은 전환과 로드가 끝난 뒤 직접 표본을 수집한다. 씬에서 분리된 캐시, 드라이버 내부 할당, 물리 GPU 메모리 상주량은 이 로그로 알 수 없다.

## 와이드 이미지 규격과 ASTC 비교

전체 세트에서는 포스터와 로고를 그대로 두고 와이드 204장만 두 가지 크기로 준비한다. 기본 규격은 TV 부하를 재현하기 위한 실험 조건이다. 기존 1279×585 WebP를 가운데 기준으로 자르고 종횡비를 유지해 957×504로 축소한다. Pillow의 Lanczos 필터와 WebP 품질 90을 사용한다. 좌우 가장자리의 일부가 잘리며, 화면에서 카드의 크기와 위치는 유지한다.

| 실행 옵션 | 와이드 | ASTC 블록 | 한 장의 ASTC 데이터 |
| --- | --- | --- | --- |
| 없음 | 957×504 WebP | 해당 없음 | 해당 없음 |
| `--astc` | 957×504 ASTC | 8×8 | 120,960 B |
| `--high-res` | 1279×585 WebP 원본 | 해당 없음 | 해당 없음 |
| `--high-res --astc` | 1279×585 ASTC | 6×6 | 335,552 B |

각 ASTC는 같은 규격의 WebP에서 인코딩한다. 포스터는 6×6, 로고와 UI 아이콘은 4×4를 두 모드에서 공유한다. ASTC 데이터 크기는 가로와 세로를 블록 크기로 각각 나눠 올림한 뒤 곱하고 16바이트를 곱한 값이다. 파일 헤더 16바이트와 드라이버의 추가 할당은 제외한다.

기존 638개 파일이 있으면 다운로드 없이 아래 명령으로 준비할 수 있다. 새 WebP만 필요할 때는 첫 줄만 실행한다. ASTC 변환에는 Arm `astcenc`가 필요하다. PATH에 없다면 `ASTCENC`에 실행 파일의 절대 경로를 지정한다.

```sh
./download-media.py --offline
./download-media.py --offline --astc --high-res
./download-media.py --check --astc --high-res
export NETFLIX_TV_MEDIA="$(./download-media.py --print-dir)"
./run.sh --build --test
./run.sh --astc --test
./run.sh --high-res --test
./run.sh --high-res --astc --test
```

- 기본 와이드 WebP는 `tv-wide/`, 8×8 ASTC는 `astc/tv-wide/`에 저장한다. 각 폴더에서 가상 작품은 `samples/` 아래에 있다. 원본 크기 WebP와 6×6 ASTC는 기존 경로를 유지한다.
- 변환 명령에서 `--high-res`를 생략하면 원본 크기 ASTC 204장을 추가로 만들지 않는다. 원본 크기 WebP는 항상 보존한다. 12편 전용 세트, 공유 JPEG 비교와 별도 `NETFLIX_TV_ART` 세트는 기존 해상도를 쓴다.
- 앱에서 `--high-res`와 `--astc`는 독립적으로 선택한다. 각각 `NETFLIX_TV_HIGH_RES=1`, `NETFLIX_TV_ASTC=1`로도 지정할 수 있다. ASTC를 실행할 때는 `NETFLIX_TV_ART`를 해제하고 ASTC 지원 GPU를 사용한다.
- 압축 형식의 영향만 비교할 때는 같은 해상도로 맞춘다. 두 ASTC 모드 사이에서는 해상도와 블록 크기가 함께 바뀐다. `--test`는 모든 와이드 이미지의 크기를 확인하고 ASTC 모드에서 614장의 형식과 데이터 크기를 검증한다.

## 화면별 파일 비교

```sh
NETFLIX_TV_ART=off ./run.sh --image-audit > /tmp/tv-shared.csv
./run.sh --image-audit > /tmp/tv-webp.csv
```

1920×1080 DALi 모의 창에서 영상 자동 재생을 끄고 홈 전체의 각 줄에서 모든 작품을 오른쪽으로 탐색한 뒤 첫 작품으로 순환한다. 첫 줄에서는 마지막 작품의 상세 진입과 복귀도 검사한다. 매번 화면 전환과 이미지 로드가 끝난 뒤 뷰에 연결된 작품 이미지 경로를 집계한다. 숨은 포스터를 포함하며 UI 아이콘과 영상은 제외한다.

| 열 | 의미 |
| --- | --- |
| row, column | 0부터 시작하는 선반과 열 번호. 대표작은 둘 다 -1이다. |
| unique_active | 현재 연결된 서로 다른 작품 이미지 경로 수 |
| added_since_previous | 직전 화면에 없었던 경로 수. 이전에 본 경로가 다시 추가될 수 있다. |
| unique_seen | 시나리오 시작부터 현재까지 연결된 고유 경로 수 |
| file_bytes_active | 현재 연결된 이미지의 중복 제외 압축 파일 크기 합계 |

집계한 파일이 캐시에 남아 있을 수 있다. 이 수치로 실제 네트워크 요청 수, 디코딩 횟수, GPU 상주량을 판단할 수 없다. 전환 중 잠깐 보였다가 사라진 이미지도 포함하지 않는다.

## Chrome HAR와 비교

로그인한 웹 홈에서 개발자 도구를 별도 창으로 열어 해상도, 배율과 창 크기를 고정한다. Network에서 Img를 선택한다. 첫 진입은 Disable cache를 켜고 새로고침한다. 일상 탐색은 캐시를 다시 켜고 홈을 한 번 로드한 다음 각 동작 직전에 로그를 비운다. 각 구간은 같은 시간 동안 기다리고 [Chrome의 민감 정보 제거 HAR 내보내기](https://developer.chrome.com/docs/devtools/network/reference#save-as-har)를 사용한다. URL과 응답 본문에 개인 정보가 남을 수 있으므로 HAR는 Git 외부에서 로컬로만 처리한다.

```sh
python3 tools/image-profile.py --har home=/tmp/home.har --har right=/tmp/right.har \
  --har down=/tmp/down.har --har detail=/tmp/detail.har > /tmp/tv-summary.json
```

- 각 구간은 선택 사항이다. `warm`과 `back`도 지원한다. 선택 구간마다 한 파일을 사용한다. 넷플릭스 관련 도메인에서 이미지로 표시된 요청을 집계한다. URL은 메모리에서 중복 확인에만 쓰며 재요청하지 않는다.
- `requests`에는 재검증과 오류 응답도 포함한다. `known_transfer_bytes`는 Chrome이 전송량을 제공한 `transfer_known`건의 합계다. 전송량 0과 명시적인 캐시 적중은 따로 센다. 본문이 없는 HAR는 해상도가 빠질 수 있으므로 `dimensions_known`을 확인한다.
- `rgba8_bytes_known_responses`는 확인한 성공 응답별 원본 가로 × 세로 × 4의 합이다. 중복 응답도 들어가므로 기기 메모리와 다르다.
- `--generate /새/폴더`를 함께 주면 HAR 본문에서 판별한 WebP 중 가로세로 비율, 해상도, 투명 여부가 기존 용도에 맞는 후보를 사용한다. 역할은 추정이며 다른 비율의 썸네일과 다른 코덱은 통계에만 포함한다. 해당 종류의 후보가 없으면 원본 표본을 쓴다. JSON의 `source`로 적용 근거를 확인한다. 웹 요청량만으로 TV의 사전 로딩 범위를 바꾸지 않는다.
