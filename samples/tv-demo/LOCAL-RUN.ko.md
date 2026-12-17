# 받아 둔 리소스로 TV 샘플 실행하기

`feature/tv-home-lab` 브랜치의 **`dali-ui` 루트**에서 실행합니다. 사내 PC에 옮긴 리소스는 Git 밖에 두세요. 실행할 앱에 해당하는 폴더만 지정하면 됩니다.

| 실행할 앱 | 경로를 지정하는 변수 | 지정한 폴더를 열었을 때 보이는 파일 |
| --- | --- | --- |
| Netflix TV | `NETFLIX_TV_MEDIA` | `titles.tsv`, 작품별 WebP와 MP4, 전체 세트라면 `samples/art.tsv`와 `tv-wide/` |
| TV Home | `TV_HOME_RES` | `catalog.tsv`, `ui/`, 목록에서 참조하는 이미지 폴더 |

예를 들어 `/data/netflix/titles.tsv`가 있다면 `NETFLIX_TV_MEDIA=/data/netflix`입니다. 압축을 풀었다면 목록 파일이 바로 들어 있는 폴더를 찾으세요. 하위 폴더와 파일명은 그대로 유지합니다.

## Ubuntu에서 Netflix TV 열기

DALi 3 개발 환경을 설정한 터미널에서 실행합니다. DALi 3를 별도 경로에 설치했다면 먼저 `DESKTOP_PREFIX`에 설치 경로를 지정하세요.

**다운로드한 PC에서 그대로 실행할 때** 아래 명령은 다운로드 스크립트가 사용하는 경로를 찾아 앱에 전달합니다. 이미 지정한 `NETFLIX_TV_MEDIA`가 있으면 그 값이 우선합니다.

```bash
app=./samples/tv-demo/netflix-tv
export NETFLIX_TV_MEDIA="$("$app/download-media.py" --print-dir)"
echo "$NETFLIX_TV_MEDIA"
"$app/run.sh" --build
```

이전 638개 세트는 `"$app/download-media.py" --offline`으로 957×504 와이드 204장을 추가합니다. `"$app/run.sh" --high-res`를 사용하면 기존 크기로 실행합니다. [WebP와 ASTC 비교](netflix-tv/IMAGE-PROFILE.ko.md)에서 규격별 명령을 확인할 수 있습니다.

**다른 PC로 옮겼거나 전체 파일을 검증할 때** 아래 첫 줄을 실제 경로로 바꾸세요. 예를 들어 `dali-ui` 옆에 `tv-home-local`이 있다면 `"$PWD/../tv-home-local/netflix"`를 쓰면 됩니다.

```bash
export NETFLIX_TV_MEDIA="$HOME/tv-home-local/netflix"
app=./samples/tv-demo/netflix-tv
"$app/download-media.py" --check &&
  "$app/run.sh" --build --test &&
  "$app/run.sh"
```

`--check`는 기존 파일만 검사합니다. `--build --test`는 빌드와 화면 없는 검사를 하고 종료합니다. 두 검사가 성공하면 마지막 줄에서 1920×1080 창이 열립니다.

**정상 출력**은 아래와 같습니다. `204 titles`는 로컬 작품 12편과 가상 작품 192편을 합친 수입니다.

| 출력 일부 | 확인한 내용 |
| --- | --- |
| `Verified 842 files` | 전체 리소스 세트 검증 성공 |
| `Catalog: local, 204 titles` | 앱이 지정한 폴더의 작품 목록을 읽음 |
| `576 unique paths, per-title WebP` | 가상 작품 192편에 각각 세 종류의 WebP 적용 |
| `12 previews, 12 trailers` | 영상 지원 빌드에서 미리보기와 예고편 확인 |

**기본 61개만 받은 경우** 첫 검사에 `--check --base-only`를 사용하세요. 나머지 두 줄은 같습니다. 가상 작품에는 공용 JPEG가 표시됩니다. 직접 만든 목록은 배포 세트와 해시가 다를 수 있으므로 앱의 `--build --test`부터 실행하세요.

**다시 실행할 때** 같은 터미널에서는 `./samples/tv-demo/netflix-tv/run.sh`만 실행합니다. 새 터미널이라면 `export`도 다시 실행하세요. 일반 실행은 다운로드 폴더를 자동 선택하지 않습니다. `--prepare`는 누락된 자료를 받으려 할 수 있어 오프라인 실행에서는 생략합니다.

↓로 추천 행에 들어가 첫 작품에 잠시 머물면 무음 미리보기가 시작됩니다. Enter로 상세 화면을 열고 재생을 선택하면 해당 작품의 예고편을 볼 수 있습니다. Esc로 돌아가고 Q로 종료합니다. 자동 시연은 `./samples/tv-demo/netflix-tv/run.sh --tour`로 시작합니다.

## Ubuntu에서 TV Home 열기

```bash
export TV_HOME_RES="$HOME/tv-home-local/res"
./samples/tv-demo/tv-home/run.sh --build --test &&
  ./samples/tv-demo/tv-home/run.sh
```

`PASS`가 출력되고 홈이 열리면 F1로 조작법을 확인하세요. 사용한 이미지 경로와 디코드 결과는 `./samples/tv-demo/tv-home/run.sh --audit "$HOME/tv-home-decode.csv"`로 저장할 수 있습니다. CSV의 `path` 열을 `catalog.tsv`의 이미지 경로와 대조하세요. 기본 샘플로 돌아가려면 `unset TV_HOME_RES` 후 다시 실행합니다.

## Tizen 개발 TV에서 Netflix TV 열기

빌드 PC에서 위와 같이 `NETFLIX_TV_MEDIA`를 지정합니다. Ubuntu용 앱을 먼저 빌드할 필요는 없습니다. 아래는 ARM 32비트 예시입니다. 사내 GBS 설정과 대상 아키텍처에 맞게 바꾸세요.

```bash
export NETFLIX_TV_MEDIA="$HOME/tv-home-local/netflix"
export GBS_CONF="$HOME/gbs.conf"
./samples/tv-demo/netflix-tv/gbs-build.sh --offline -A armv7l
```

기본 61개 세트는 `--offline --base-only -A armv7l`을 사용합니다. `--offline`은 미디어 다운로드만 끕니다. GBS 의존성 저장소는 별도로 설정해야 합니다. [GBS 설정과 패키지 구성](netflix-tv/GBS.ko.md)을 참고하세요.

SDB로 연결된 개발 TV에서 RPM 설치 권한이 있을 때만 아래 명령을 사용합니다. `RPM`에는 방금 빌드한 앱 RPM의 실제 경로를 넣습니다.

```bash
RPM=/path/to/com.samsung.dali.netflix-tv.rpm
rpm -qpl "$RPM" | grep -Ec '/res/netflix/.*\.(webp|mp4|tsv)$'
```

ASTC를 제외한 파일 수가 842 또는 61인지 확인한 다음 같은 터미널에서 설치하고 실행하세요.

```bash
sdb root on
sdb push "$RPM" /tmp/netflix-tv.rpm
sdb shell rpm -Uvh /tmp/netflix-tv.rpm
sdb shell /usr/apps/com.samsung.dali.netflix-tv/bin/netflix-tv.example --test
sdb shell app_launcher -s com.samsung.dali.netflix-tv
```

RPM에 리소스가 포함되므로 TV에 원본 폴더를 따로 복사할 필요가 없습니다. TV에서 `PASS: TV catalog and video paths`가 나오면 리모컨으로 영상 재생까지 확인하세요. TV Home은 이 RPM에 앱으로 포함되지 않습니다.

## 실행이 안 될 때

| 증상 | 확인할 항목 |
| --- | --- |
| `Catalog: synthetic` | 실행 중인 앱을 닫고 같은 터미널에서 `export NETFLIX_TV_MEDIA=...` 후 다시 시작하세요. |
| `Expected 12 slots` 또는 `Missing` | `ls "$NETFLIX_TV_MEDIA/titles.tsv"`로 경로를 확인하고 오류에 표시된 파일을 점검하세요. |
| 전체 세트인데 `shared JPEG` 표시 | `samples/art.tsv`가 있는지 확인하고 `unset NETFLIX_TV_ART` 후 다시 실행하세요. |
| `Video support disabled, stills only` | Ubuntu에서 FFmpeg 개발 패키지를 갖춘 뒤 `--build`로 다시 빌드하세요. [영상과 오디오 의존성](README.md#작품-이미지-미리보기와-전체-예고편)을 참고하세요. |
| DALi 패키지를 찾지 못함 | `DESKTOP_PREFIX` 아래의 `lib/pkgconfig` 또는 `lib64/pkgconfig`에 DALi 3 core, adaptor, ui-foundation, ui-components가 있는지 확인하세요. |
| `No catalog in` | `TV_HOME_RES`가 `catalog.tsv`가 있는 폴더를 가리키는지 확인하세요. |
| `Cannot open DISPLAY` | Ubuntu 데스크톱 터미널에서 실행하세요. 화면이 없는 세션에서는 창을 여는 마지막 줄을 빼고 `--test`까지만 실행하세요. |
