# Netflix TV 사내 테스트 RPM

`dali-ui` 루트에서 아래 명령을 실행합니다. 예시는 ARM 32비트 TV용입니다. 기기에 맞게 `-A`와 GBS 프로필을 선택하세요.

```sh
./samples/tv-demo/netflix-tv/gbs-build.sh -A armv7l
```

스크립트가 빌드 PC에서 파일을 준비하고 임시 작업 폴더에서 `gbs build --include-all --skip-srcrpm`을 실행합니다. 일반 `dali-ui` 라이브러리 패키지와 별개로 `com.samsung.dali.netflix-tv` RPM을 만듭니다. 실행 파일, 아이콘, 공용 데모 리소스와 아래 61개 파일이 포함됩니다. 설치된 앱은 `/usr/apps/com.samsung.dali.netflix-tv/res/netflix`를 기본으로 읽습니다. TV에서 외부 접속이나 별도 미디어 복사 작업은 필요하지 않습니다.

|리소스|개수|준비 방법|
|---|---:|---|
|포스터, 가로 이미지, 투명 로고|36|Netflix 이미지 CDN 원본 링크에서 다운로드|
|소리 있는 예고편|12|AsianWiki MP4 7편과 IMDb 공개 영상 페이지 5편에서 다운로드|
|무음 미리보기|12|같은 작품 예고편의 영상 트랙에서 약 7.5초 추출|
|작품 목록|1|작품 순서, 설명, 로고 크기를 담은 `titles.tsv` 생성|

기본 설정에서는 [가상 작품용 WebP](IMAGE-PROFILE.ko.md) 576개와 `art.tsv`, TV용 957×504 와이드 WebP 204장을 생성해 총 842개를 패키지에 넣습니다. 이전 638개 세트가 있으면 `download-media.py --offline`으로 변환본을 추가할 수 있습니다. 61개만 준비하려면 다운로드, 검증, GBS 빌드에 각각 `--base-only`를 지정합니다. HAR, 해시 캐시와 분석 보고서는 패키지에 복사하지 않습니다.

[원본 목록](tools/sources.json)에 이미지 주소, 영상 출처, 파일 해시와 작품 정보를 기록합니다. IMDb는 매번 공개 페이지에서 지정된 영상 ID와 파일명이 일치하는 MP4 주소를 찾습니다. 임시 서명 URL이나 로그인 정보는 저장하지 않습니다. 원본이 변경되거나 접근이 제한되면 작품명과 파일명을 출력하고 빌드를 중단합니다. 출처와 사용 권한을 확인한 뒤 해당 항목을 갱신하세요.

## 다운로드와 재사용

빌드 PC에는 Python 3과 FFmpeg가 필요합니다. `ffmpeg` 명령이 없으면 `cc`, `pkg-config`와 FFmpeg 개발 라이브러리(`libavformat-dev`, `libavcodec-dev`, `libavutil-dev`)로 작은 미리보기 추출기를 빌드합니다. 완성된 캐시를 재사용할 때는 미리보기 추출기가 필요 없습니다.

더미 이미지 생성에는 C++17, Pillow, Cairo, GdkPixbuf, libwebp와 한글 글꼴이 필요합니다. Ubuntu에서 처음 준비할 때는 아래 개발 패키지를 사용합니다.

```sh
sudo apt install python3-pil ffmpeg g++ pkg-config libcairo2-dev libgdk-pixbuf-2.0-dev libwebp-dev fonts-noto-cjk
```

자료만 준비하는 명령은 `./samples/tv-demo/netflix-tv/download-media.py`입니다. 보관 경로를 선택해 오프라인 검증과 패키징까지 하려면 아래 순서를 따르세요.

```sh
app=./samples/tv-demo/netflix-tv
export NETFLIX_TV_MEDIA="$HOME/.cache/dali/netflix-tv"
"$app/download-media.py"
"$app/download-media.py" --check
"$app/gbs-build.sh" --offline -A armv7l
```

- 캐시는 `NETFLIX_TV_MEDIA`, 기존 작업공간의 `tv-home-local/netflix`, `$XDG_CACHE_HOME/dali/netflix-tv` 순으로 선택합니다. `XDG_CACHE_HOME`이 비어 있으면 `$HOME/.cache`를 사용합니다. 다운로드만 할 때는 `--output DIR`도 가능합니다.
- 정상 파일은 다시 받지 않습니다. 일시적인 통신 오류는 최대 세 번까지 시도합니다. 완료한 파일은 유지하며 다시 실행하면 누락되거나 SHA-256이 다른 파일만 교체합니다. 손상된 더미는 임시 폴더에서 한 세트를 재생성한 뒤 차이가 있는 파일만 교체합니다. 직접 편집한 목록은 덮어쓰지 않습니다.
- `--offline`은 미디어를 다시 받지 않고 검증합니다. GBS의 패키지 저장소 설정은 별도입니다. 사내 GBS 설정 파일은 `GBS_CONF=/절대경로/gbs.conf`로 지정할 수 있습니다. 상대 경로 옵션은 임시 폴더 기준이므로 `-B`, `-D` 등에는 절대 경로를 사용하세요.
- Tizen에서는 DALi 3의 `VideoView`, `dali3-extension-video-player-plugin`과 `capi-media-player`를 사용합니다. 실행 후 리모컨으로 미리보기와 전체 화면 재생, 일시 정지, 이어보기를 확인하세요. 음소거 키는 `M`입니다.

## 이미지 계측과 ASTC 선택 실행

기본 실행은 957×504 WebP를 사용합니다. [ASTC 변환 방법](IMAGE-PROFILE.ko.md)에 따라 빌드 PC에서 인코더를 준비하세요. ASTC를 추가할 때는 `--base-only`를 함께 쓸 수 없습니다.

| 빌드 옵션 | 미디어 파일 수 | 설치 후 선택 가능한 와이드 |
| --- | ---: | --- |
| `--base-only` | 61 | 기존 12편의 원본 WebP와 공용 JPEG |
| 기본 | 842 | 957×504 WebP와 기존 1279×585 WebP |
| `--astc` | 1,456 | 기본 구성과 957×504 ASTC 8×8 |
| `--astc --high-res` | 1,660 | 위 구성과 1279×585 ASTC 6×6 |

두 해상도를 한 패키지에서 비교하려면 `"$app/gbs-build.sh" --offline --astc --high-res -A armv7l`로 빌드합니다. 설치된 리소스 중 앱은 선택한 규격만 로드합니다.

설치 후 TV에서 아래 명령 중 하나로 실행합니다. 이미지 로그는 `dlogutil`에서 `[NetflixImage]`로 필터링합니다. ASTC는 지원하는 GPU에서만 선택하세요.

```sh
exe=/usr/apps/com.samsung.dali.netflix-tv/bin/netflix-tv.example
"$exe" --image-log
"$exe" --astc --image-log
"$exe" --high-res --image-log
"$exe" --high-res --astc --image-log
```

## Tizen에서 영상 합성 방식과 FPS 비교하기

같은 RPM에서 기본 `NATIVE_IMAGE`와 `--underlay`를 선택할 수 있습니다. 기본 모드에서는 DALi가 영상 프레임을 텍스처로 그립니다. `UNDERLAY`에서는 플랫폼이 UI 아래에 영상을 표시하고 `VideoView`가 해당 영역을 투명하게 만듭니다. 카드 미리보기, 상세 미리보기, 전체 화면 재생에 같은 옵션이 적용됩니다. 이미지 형식과 해상도는 별도로 선택합니다.

TV 셸에서 아래 세 조건을 한 번에 하나씩 실행합니다. 각 실행을 종료하고 다음 조건을 시작하세요. 첫 두 조건은 같은 작품에서 같은 입력을 반복하고, 마지막 조건에서는 미리보기를 끈 채 같은 선반을 연속 스크롤합니다. 이미지 로그는 끄고 해상도와 이미지 옵션은 고정하세요.

```sh
exe=/usr/apps/com.samsung.dali.netflix-tv/bin/netflix-tv.example
DALI_FPS_TRACKING=1 NETFLIX_TV_UNDERLAY=0 NETFLIX_TV_AUTOPLAY=1 "$exe"
DALI_FPS_TRACKING=1 NETFLIX_TV_AUTOPLAY=1 "$exe" --underlay
DALI_FPS_TRACKING=1 NETFLIX_TV_UNDERLAY=0 NETFLIX_TV_AUTOPLAY=0 "$exe"
```

- `NETFLIX_TV_UNDERLAY=1`은 `--underlay`와 같습니다. `--underlay --test`는 요청한 모드와 리소스를 확인합니다. 실제 영상 재생은 일반 실행에서 확인하세요. Ubuntu의 FFmpeg 경로에서는 이 옵션을 지원하지 않습니다.
- `dlogutil`에서 `[NetflixVideo]`를 검색하면 소스에 요청한 모드와 `preview`, `detail-preview`, `trailer` 구간을 확인할 수 있습니다. 로그만으로 실제 합성 성공을 판단할 수 없습니다. 카드 모서리, 상세 버튼과 그라데이션, 일시 정지 후 복귀, 화면 이동 시 영상 잔상이 없는지 확인하세요.
- `DALI_FPS_TRACKING=1`은 DALi의 업데이트 및 렌더 루프를 약 1초 간격으로 집계합니다. 영상 자체의 표시 FPS와 구분하세요. 특히 `UNDERLAY`에서 UI가 정지하면 영상 재생 중에도 DALi 프레임 수가 줄 수 있습니다. 같은 구간의 UI 프레임 간격과 영상 드롭 수를 함께 비교하세요.
- 홈에서는 이동을 시작할 때 영상을 멈추고 포커스가 약 850ms 유지된 뒤 미리보기를 시작합니다. 미리보기를 꺼도 연속 스크롤이 60fps 대신 30fps에 고정된다면 `DALI_REFRESH_RATE=2` 또는 `DALI_MAXIMUM_RENDER_FRAME_RATE=30` 설정이 있는지 먼저 확인하세요.

## 패키지 확인

```sh
rpm -qpl "$RPM" | grep -Ec '/res/netflix/.*\.(webp|mp4|tsv|astc)$'  # 위 표의 파일 수와 비교
/usr/apps/com.samsung.dali.netflix-tv/bin/netflix-tv.example --test  # 설치한 TV에서 경로와 탐색 검사
```

호스트 다운로드 테스트는 `python3 samples/tv-demo/netflix-tv/tests/test_media.py`로 실행합니다. 실제 원본에 접속하지 않습니다.

사용이 허용된 환경에서만 실행하세요. 스크립트는 서버에 파일을 올리지 않습니다. RPM, GBS의 로컬 소스 아카이브, 빌드 캐시에도 원본 미디어가 포함됩니다. Git에 추가하거나 외부에 공유하지 마세요.
