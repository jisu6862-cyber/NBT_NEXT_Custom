# 만드는 방법

Docker가 필요해요. QNX SDP는 쓰지 않아요. 헤더와 시작 코드는 직접 쓴 것이고, 링크에는 차 라이브러리의 **함수 이름만** 담은 빈 껍데기를 써요.

1. 빌드 환경: `src/toolchain/qnx-xgcc`를 `qnx-xgcc`로, `src/toolchain/qnx65-x86`을 `qnx65-x86`으로 빌드해요. 뒤의 것은 GNU의 `gcc-8.5.0.tar.xz`를 `src/`에 두어야 해요.
2. HUD: `src/hud264`를 컨테이너의 `/w`에 두고 `sh /w/build-evo.sh`. 6WB용 카메라 프로그램은 `sh /w/build-feed.sh`. `build-evo.sh`의 결과를 512바이트 단위로 0으로 채우면 설치 파일의 `payload/hud264/hud264`가 돼요. 지금 배포된 6WA용 파일은 2026.12.25 소스로 만든 것이라, 지금 소스로 만들면 조금 달라요.
3. CarPlay / Android Auto: `src/carplay-aa-build`의 `build.ps1`과 `get.sh`를 보세요. FFmpeg, mbedTLS, lwIP, Monocypher, opus, FAAD2는 원래 프로젝트에서 받아요.
4. 앱: `src/apps/build-env/Dockerfile`로 환경을 만들고 `src/apps/nbt-next/build.sh`. 연결할 폴더는 파일 머리말에 있어요. 헤드유닛 라이브러리가 필요하고 저장소에는 없어요.
5. 설치 파일 묶음: 만든 파일을 `installer/Install info/payload`에 아래처럼 놓고 `python "installer/Install info/make_payload.py" 2026.12.25`를 실행해요. 확인용 목록 `manifest.json`이 생겨요.

| 폴더 | 내용 |
|---|---|
| `payload/slot/` | CarPlay / Android Auto 프로그램, `boot.sh`, 메뉴 파일, `version` |
| `payload/plugin/` | `libNbtAndroidAuto.so`(로더), `NbtAndroidAuto.manifest` |
| `payload/rt/` | `carplay.oem-icon.png` |
| `payload/hud264/` | `hud264`, `hud264-ctl.sh` |
| `payload/feed/` | 6WB용 `hud264` (`build-feed.sh`) |
| `payload/tank70/TripAndFuel/` | `TANK=70 sh build.sh trip-and-fuel`로 만든 것 중 다른 파일 |
| `payload/apps/<앱>/` | 앱마다 `build.sh`가 만든 `payload` 폴더의 내용 |

`nbt_carplay`, `oneplus_native`, `nbt_knob`, 메뉴 플러그인은 우리가 고쳐 빌드한 것이고, 그 밖의 프로그램은 valinet/nbt-aacp 2026.12.13.37 배포본이에요. 저장소를 정리한 뒤 전체를 처음부터 다시 빌드해 보지는 않았어요. 스크립트에 있는 PC 경로는 본인 환경에 맞게 바꾸세요.
