# qnx65-x86 — NBT(x86, QNX 6.5.0)용 빌드 환경

luka-dev/qnx65-armv7-toolchain의 구성 방식을 참고해 x86용으로 새로 만들었어요. 그 저장소의 `sdp/` 폴더(QNX SDP 파일)는 쓰지 않았어요.

- 컴파일러: GCC 8.5.0 (GNU 공식 소스 + `gcc/`의 우리 설정). `i386-pc-nto-qnx6.5.0-gcc`, `-g++`
- 헤더, 시작 코드, 스레드 계층: 직접 작성 (`sysroot/`, `gcc/`)
- 상수값(오류 번호, 재귀 뮤텍스 등)은 차의 libc에서 확인한 값
- 링크용 라이브러리: 차의 libc / libm / libsocket 심볼 이름만 담은 빈 껍데기. 실행할 때는 차의 진짜 라이브러리를 써요.
- C++ 표준 라이브러리는 프로그램 안에 들어가요. 차에 따로 넣을 파일은 없어요.
- `qnx-lite-g++`: 예외와 RTTI가 없는 작은 버전(GCC 12). cphud를 만들던 설정과 같아요.

## 되는 것
- C, C++11~17, 예외(throw/catch), RTTI, iostream, fstream, std::thread / mutex / future, regex
- 공유 라이브러리(.so): 생성자/소멸자는 valinet 플러그인과 같은 DT_INIT / DT_FINI 방식

## 안 되는 것
- std::filesystem, wchar_t / std::wstring
- 예외를 .so 경계 너머로 던지기 (라이브러리마다 자기 예외 처리기를 가져요)
- BMW HMI C++ 클래스를 상속하는 플러그인(libNbtAndroidAutoMain.so): BMW와 QNX의 C++ 헤더(정식 SDP)가 필요해요

## valinet 빌드
- `C:\Users\ADMIN\nbt_aa\valinet-build\build.ps1` (소스는 그 안의 `src\`). 프로그램 14개가 빌드돼요.
- `bin/qcc`는 valinet 빌드 스크립트의 옵션을 우리 GCC용으로 바꿔 주는 스크립트예요. QNX의 qcc가 아니에요.
- `sys/usbdi.h` 등의 값은 공개된 valinet 실행 파일의 기계어를 소스와 나란히 놓고 읽은 값이에요.
- 빌드하지 않는 것: 메뉴 플러그인과 로더, accessory_window, nbt_decoder (공개된 파일을 그대로 써요)

## 검증
- `qnx65.ps1 test`: 빌드 + 차 로더 기준 검사 + PC 흉내 실행
- PC 흉내 실행은 컴파일러와 C++ 라이브러리를 시험해요. 차에서의 실행은 따로 확인해야 해요.