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

- 생성에는 TV Home의 16가지 가상 장면과 샘플의 제목을 사용한다. 첫 12편과 영상은 바뀌지 않는다. 실제 웹에서 받은 이미지 본문을 복사하지 않는다.
- 생성 결과는 192편 × 3종과 `art.tsv`다. 표본의 해상도를 그대로 쓰고 WebP 인코더에 목표 파일 크기를 전달한다. 글꼴, 이미지 내용과 압축기에 따라 파일 용량은 달라진다. 모든 파일의 디코딩과 크기, 투명 채널, 중복 여부를 검사한 뒤 새 폴더에 설치한다.
- 앱은 시작 시 목록만 읽고 이미지 로드는 기존 뷰 수명에 따른다. `samples/art.tsv`가 없는 로컬 설치와 기본 데모는 공유 JPEG를 그대로 사용한다. 직접 분석한 HAR로 만든 세트는 별도 폴더에 두고 `NETFLIX_TV_ART`로 지정한다. 기본 생성 폴더는 다운로드 스크립트가 누락과 손상을 검사하고 복구한다.
- [GBS 빌드](GBS.ko.md)는 기본 미디어 폴더 아래의 `samples`만 함께 묶는다. 별도 생성 폴더와 HAR는 들어가지 않는다.

## 화면별 파일 비교

```sh
NETFLIX_TV_ART=off ./run.sh --image-audit > /tmp/tv-shared.csv
./run.sh --image-audit > /tmp/tv-webp.csv
```

1920×1080 DALi 모의 창에서 영상 자동 재생을 끄고 홈 → 첫 추천 행 → 오른쪽 199회 → 마지막 작품 상세 → 복귀 순으로 이동한다. 매번 화면 전환과 이미지 로드가 끝난 뒤 뷰에 연결된 작품 이미지 경로를 집계한다. UI 아이콘과 영상은 제외한다.

| 열 | 의미 |
| --- | --- |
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
