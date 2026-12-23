# Image Tracker

DALi 앱에서 이미지가 어떤 경로로 요청되고, 어느 크기로 업로드되고, 언제 캐시에서 빠지는지 확인하는 로컬 진단 도구입니다. 원본을 PC에서 읽을 수 있으면 포맷과 투명도를 확인하고 WebP 변환 효과도 비교합니다. 앱의 로딩 정책과 원본 파일은 바꾸지 않습니다.

## 바로 실행

Linux PC에서 Python 3.10 이상과 Pillow가 필요합니다. WebP 비교에는 WebP 지원 Pillow를 사용합니다. 기기를 사용할 때만 PATH의 sdb 또는 `--sdb /path/to/sdb`가 필요합니다. 아래 명령은 `tools/image-tracker`에서 실행합니다.

```sh
./image-tracker demo
./image-tracker devices
./image-tracker analyze --images ../../samples/tv-demo/tv-home/res --compare --quality 85
python3 -B -m unittest discover -s tests -v
```

출력된 `report.html`을 브라우저에서 엽니다. 파일은 새 임시 폴더에 만들며, `-o /path/to/new-folder`로 보존할 경로를 지정할 수 있습니다. 기존 폴더는 덮어쓰지 않습니다. CSV와 JSON 다운로드를 사용하려면 `images.csv`와 `report.json`을 HTML 옆에 둡니다. 행을 선택하면 대조 근거, 상대 경로, 디코더, 요청 크기와 업로드 이력을 확인할 수 있습니다. 상단 카드 수치는 전체 보고서 기준입니다.

## 실행 로그와 폴더 대조

TV의 앱 캐시 경로를 지정하면 로그 수집이 끝난 시점부터 하위 폴더를 한 번 탐색합니다. 수집 중 삭제된 파일은 로그에만 남을 수 있고, 탐색 중에도 파일이 바뀔 수 있습니다. PC에 보관한 같은 세션의 로그나 캐시 사본도 사용할 수 있습니다.

```sh
./image-tracker capture --seconds 60 --device-dir /opt/apps/demo/cache
./image-tracker analyze --log session.log --device-dir /opt/apps/demo/cache
./image-tracker analyze --log session.log --map "/opt/apps/demo/cache=$HOME/demo/cache"
./image-tracker analyze --log desktop.log --cache-dir "$HOME/demo/cache"
```

| 보고서 탭 | JSON·CSV 상태 | 판정 근거 |
| --- | --- | --- |
| Matched | `matched` | 실행 기록과 파일의 전체 경로 키가 일치하거나 동일 PID의 다운로드 요청·완료 이력으로 URL과 캐시 경로가 연결됨 |
| Log only | `log_only` | 로딩 시도나 HAR 요청 등 관측 이력이 있지만 지정 폴더에서 연결된 파일을 찾지 못함 |
| Untracked | `untracked` | 폴더에서만 찾은 이미지 후보. 관측 이전에 쓰였거나 로그가 누락됐을 수도 있어 미사용·삭제 대상으로 확정할 수 없음 |

파일 열기·다운로드·디코딩 실패도 기록합니다. Matched만으로 로딩 성공이나 화면 표시를 판단하지 마세요. 이름·확장자·크기가 같아도 자동 연결하지 않습니다. 여러 URL이 같은 캐시 경로를 재사용하면 그 경로의 연결을 보류합니다. 한 파일이 여러 PID에 나타나거나 한 URL이 여러 파일에 연결될 수 있어 상태별 행 수와 실제 파일 수는 다를 수 있습니다.

## TV에서 수집

1. 요청·업로드·캐시 제거는 **dali-ui-foundation**, 다운로드·파일 열기 실패·디코딩은 **dali-adaptor**의 계측 버전이 필요합니다. 대상 앱이 실제로 로드하는 라이브러리를 확인하세요. 두 계측은 각각 단독으로도 사용할 수 있고 기본값은 꺼짐입니다. 같은 Adaptor 로더를 쓰는 Toolkit 경로에서도 디코딩을 확인할 수 있습니다.
2. 먼저 PC에서 수집을 시작합니다. 기기가 여러 대이면 `--serial`이 필요합니다. 특정 프로세스만 볼 때는 `--pid 1234`를 추가하세요.
3. 대상 **앱 프로세스의 시작 환경**에 `DALI_IMAGE_TRACKER=1`을 설정한 상태에서 새로 실행합니다. PC 분석기에 설정해도 기기의 기존 앱에는 적용되지 않습니다. 평소 사용하던 개발용 실행 경로를 사용하세요. Tizen에서는 해당 앱의 INFO 로그를 SDB로 읽을 수 있어야 합니다.
4. 홈 → 게임 → 안내 취소 → 재진입 → 완료 → 홈처럼 같은 동작을 반복합니다. 기본 수집 시간은 30초입니다. Ctrl+C로 조기 종료하고 분석할 수 있습니다.

```sh
./image-tracker capture --seconds 60 --astc 8 --scale 1
./image-tracker capture --serial "$SERIAL" --seconds 90 \
  --device-dir /opt/apps/demo/res --map "/opt/apps/demo/res=$HOME/demo/res" --compare
./image-tracker inventory --serial "$SERIAL" --device-dir /opt/apps/demo/res
```

예시 경로를 읽기 권한이 있는 실제 앱 하위 절대 경로로 바꿉니다. `--device-dir`은 여러 번 지정할 수 있습니다. `inventory`는 계측 없이 폴더만 검사합니다. 기기의 `find`, `sh`, `stat`으로 일반 파일을 탐색하고 `od`와 `tr`로 앞 32바이트를 기기 안에서 판독합니다. PC에는 경로·크기·형식만 보냅니다. 헤더 판독 명령을 쓸 수 없으면 확장자와 로그 경로에 의존하며 경고를 표시합니다. 폴더 경로에 공백은 허용하며 셸 특수문자와 상위 이동은 제한합니다.

`capture`는 `sdb dlog -v brief`를 읽습니다. 기기 버퍼에 남은 과거 로그도 들어올 수 있으므로 새 프로세스와 PID 필터를 권장합니다. 로그를 지우거나 권한을 바꾸지 않습니다. 이미지 로그가 없어도 파일 목록이 있으면 경고와 함께 보고서를 만듭니다.

## PC에서 재현하거나 기존 자료 분석하기

수정한 라이브러리를 로드하는 개발 환경에서 공개 TV Home 샘플로 확인할 수 있습니다. 출력 도중 줄이 섞이지 않게 표준 출력과 오류를 분리합니다. `--log`는 입력 순서대로 읽으므로 같은 세션에서만 결합하고, 다운로드 시작과 완료는 시간 순서가 보존된 로그를 사용하세요.

```sh
out="$(mktemp -d)"
res="$(cd ../../samples/tv-demo/tv-home/res && pwd)"
DALI_IMAGE_TRACKER=1 TV_HOME_RES="$res" \
  ../../samples/tv-demo/tv-home/run.sh --measure --mock --gaming-cycle --game-blur \
  >"$out/stdout.log" 2>"$out/stderr.log"
./image-tracker analyze --log "$out/stderr.log" --log "$out/stdout.log" \
  --images "$res" --compare --astc 8 --scale 1
```

기존 로그와 로컬 원본을 조합하는 예제입니다.

```sh
./image-tracker analyze --log session.log --map "/opt/apps/demo/res=$HOME/demo/res" \
  --har local.har --compare --quality 85 --astc 6 --scale 1
./image-tracker analyze --log - < session.log
```

- `--images DIR`은 PC 절대 경로, `--map DEVICE_DIR=LOCAL_DIR`은 기기에서 사용한 정확한 경로를 기준으로 연결합니다. 두 폴더의 상대 구조와 파일 버전이 같아야 합니다. 파일명이 같다는 이유로 연결하지 않습니다. 기기와 PC 파일 크기가 다르면 해당 변환 비교를 생략합니다.
- `--har`는 PC에 있는 HAR의 이미지 응답을 읽습니다. 원본 URL 전체의 키가 일치할 때만 계측과 결합합니다. 동일 URL의 본문이 바뀐 경우 비교에서 제외합니다. 전송량은 제공된 _transferSize, 캐시는 명시적인 캐시 표시만 사용합니다. 실제 포맷 검사와 변환에는 base64 응답 본문이 있어야 합니다. URL을 다시 요청하지 않습니다.
- `--log`는 Image Tracker v1, 기존 DALi의 `## DALI_TEXTURE_MEMORY_PROFILER` 전체 표, 디버그 빌드의 `TextureManager::RequestLoad`를 지원합니다. 기존 프로파일러는 지원 빌드에서 앱 시작 전 `DALI_GPU_MEMORY_PROFILE_ENABLED=1`로 켭니다. 상세 표에 경로가 잘리면 원본이나 출처가 불명확할 수 있습니다. 한 PID에 두 방식이 있으면 새 계측을 우선해 중복을 막습니다. PC 로그는 프로세스별로 분리하세요.
- `--cache-dir`은 `--images`와 같습니다. 하위 폴더의 일반 파일을 헤더·확장자·로그 경로로 판별하고 심볼릭 링크는 건너뜁니다. 확장자 없는 JPEG·PNG·WebP·ASTC 등도 찾습니다. PC에서는 SVG 판별을 위해 최대 4 KiB까지 확인합니다. 전용 컨테이너·DB 내부나 암호화된 파일은 놓칠 수 있습니다. PC 원본은 개별 64 MiB, 픽셀 변환은 16,777,216픽셀까지 처리합니다.

## 비교 결과를 읽는 법

| 항목 | 해석 |
| --- | --- |
| 출처 | DALi에 전달된 경로를 기준으로 로컬, 서버, 버퍼, 외부 텍스처를 나눕니다. 다운로드 이력이 없는 로컬 파일의 원래 서버 주소는 알 수 없습니다. |
| 다운로드 | 동기 다운로드는 성공 여부·수신 본문 크기·소요 시간을 기록합니다. 비동기는 제공자의 시작·완료를 연결합니다. 완료가 없는 시도에는 취소와 수집 종료 등이 포함됩니다. 서버 주소나 성공 기록만으로 실제 통신량을 알 수 없습니다. |
| 디코딩 | 실제 선택된 디코더와 헤더 크기, 출력 크기(첫 plane), plane 수를 기록합니다. 소요 시간에는 헤더 검사와 크기 조정이 포함됩니다. 주소 없는 버퍼는 시도별로 별도 집계합니다. |
| 요청 / 캐시 | `RequestLoadInternal` 호출과 기존 캐시 항목 일치 횟수입니다. 강제 갱신은 캐시 일치에서 제외합니다. 진행 중인 요청도 캐시에서 찾을 수 있습니다. |
| 업로드 / 제거 | `UploadTextures`에서 모든 plane의 업로드가 접수되면 한 건입니다. 캐시에서 ID를 회수할 때 제거를 기록합니다. 렌더 완료나 물리 GPU 해제를 의미하지 않습니다. |
| 최대 / 마지막 | 해당 시점의 캐시 ID별 기본 레벨 픽셀 바이트를 합산합니다. YUV는 plane별로 더하고 압축 텍스처는 업로드 버퍼 크기를 사용합니다. 프로세스 최대값은 시간순으로 집계합니다. 서로 다른 이미지의 최대값은 합산하지 않습니다. |
| 기존 프로파일러 | 완전한 표에 포함된 1xxx 이미지 행만 사용합니다. 표가 반복돼도 누적하지 않습니다. 압축 데이터는 표에 반올림된 값일 수 있습니다. |
| 무손실 후보 | `--compare`로 정적 이미지를 WebP로 인코딩하고 다시 디코딩합니다. RGB와 알파가 일치하고 더 작아진 경우만 후보입니다. 기존 WebP, 애니메이션, 고정밀 이미지, 일부 색상·방향 메타데이터가 있는 이미지는 제외합니다. 파일 크기가 줄어도 텍스처 크기는 같을 수 있습니다. |
| 손실 비교 | `--quality 85`로 무손실 비교와 함께 손실 WebP를 시험합니다. RGB PSNR은 디코딩된 원본과의 차이를 나타냅니다. 투명도 변화가 있는 결과는 제외합니다. 최종 화질은 TV에서 확인하세요. |
| ASTC 가정 | `--astc 4`, `6`, `8` 중 하나를 지정하면 로컬 RGB(A) 단일 업로드에 대해 두 축의 블록 수를 각각 올림해 곱하고 블록당 16바이트를 적용합니다. 실제 인코딩, 하드웨어 지원, 밉맵, 화질 검증은 별도입니다. |
| 축소 가정 | `--scale`은 레이아웃 단위당 물리 픽셀 수입니다. 가장 큰 단일 업로드와 관측 레이아웃의 축별 최댓값을 비교하고 종횡비를 유지합니다. 확대·마스크·화면 변환을 포함한 실제 표시 크기는 별도 검토하세요. ASTC와 축소 절감량은 독립 대안입니다. |

## 범위와 개인정보

- 계측 지점은 [요청 및 업로드](../../dali-ui-foundation/internal/texture-manager/texture-manager-impl.cpp), [캐시 제거](../../dali-ui-foundation/internal/texture-manager/texture-cache-manager.cpp), [레이아웃](../../dali-ui-foundation/internal/visuals/image/image-visual.cpp)입니다. 모든 프로세스의 이미지 목록을 보장하지 않습니다. 웹 엔진, 자체 GL, FastTrack, 일부 벡터·애니메이션 경로, 이미 상주하던 텍스처와 로그 유실분은 누락될 수 있습니다.
- PID와 URL의 64비트 FNV-1a 키로 그룹화하며 캐시 항목은 PID와 수명 내 textureId로 구분합니다. 해시 충돌이나 PID 재사용 가능성이 있습니다. 키는 보안용 익명화 수단이 아닙니다.
- 새 계측에 원본 경로와 쿼리는 기록하지 않습니다. 파일명, 식별 키, 측정값은 남고 폴더를 대조한 보고서에는 상대 경로가 포함됩니다. 기존 프로파일러 로그와 HAR에는 민감한 내용이 포함될 수 있습니다. 사내 자료·로그·결과는 허용된 로컬 환경에서만 관리하고 Git에 추가하지 마세요. 보고서는 외부 리소스나 서버 없이 열립니다.
- 계측을 켜면 로그 비용이 생깁니다. 성능 평가는 동일한 경로로 계측을 끈 실행을 별도로 비교하세요.
