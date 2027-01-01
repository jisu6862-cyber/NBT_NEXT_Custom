# NBT NEXT Custom

BMW 순정 **NBT 헤드유닛(x86, QNX)** 에 유선 **CarPlay / Android Auto**, **HUD 길안내**, **과속카메라 HUD 안내**, **차량 진단·계기 앱 7가지**를 넣는 프로그램이에요. 노트북을 ENET 케이블로 연결하고 설치 프로그램에서 고르면 돼요. 부품을 바꾸지 않고, 넣은 것은 버튼 하나로 되돌릴 수 있어요.

[English summary](#english)

![HUD 과속카메라와 구간단속 화면](docs/images/hud-cameras.png)

![License](https://img.shields.io/badge/license-GPL--3.0%20%2B%20PolyForm%20NC-blue) ![Head unit](https://img.shields.io/badge/head%20unit-BMW%20NBT%20(x86%20QNX)-black) ![Use](https://img.shields.io/badge/use-noncommercial-orange)

> [!WARNING]
> 취미 프로젝트예요. BMW, Apple, Google과 관계없어요. 실제 차에서 확인한 것은 **F31 2014 디젤 N47** 엔진에서 테스트했습니다.

## 기능

| 기능 | 내용 | 상태 (F07 N47, 2026-12-25) |
|---|---|---|
| CarPlay | 유선. 화면, 소리, 통화, iDrive 조작 | 
| Android Auto | 유선. 화면, 소리, 통화, iDrive 조작 |
| 안내 중 음악 크기 | 100 / 70 / 50 / 30 / Mute, 안내 음량 따로 조절 |
| 차 GPS 전달 | 차의 위치와 바퀴 속도를 폰에 전달, 터널 내부 GPS 신호가 끊겼을 경우 차량의 속도를 Android Auto/Carplay로 전달하여 네비게이션 속도 유지 |
| HUD 길안내 | 화살표, 거리, 도로명 (6WA 계기판 + HUD) | 
| 과속카메라 HUD | 제한속도 표지, 남은 거리, 구간단속 평균속도. 80 이하 도로 600 m, 100 이상 1.1 km 전부터 | F30,31 6WA 전용 테스트 완료 (2026-5 Load Map 기준 데이터 적용 완료) |
| HUD 메뉴 | 차량정보에서 화살표 테두리, 카메라 색상, 6WA / 6WB 선택, USB로 카메라 업데이트 | 소스만 공개, 차에서 확인 전 |
| 진단·계기 앱 7가지 | 아래 표 |

### 앱 7가지

| 앱 | 내용 | 엔진 |
|---|---|---|
| DPF 상태 | 매연 축적량, 재 양, 재생 이력, **재생 요청** 버튼 | N47 (DDE7) |
| 고장 코드 | 여러 제어기의 고장 코드 읽기와 지우기 | 공통 |
| 부스트/토크 | 과급압과 토크 | N47, N55 |
| 퍼포먼스 | 출력과 토크 | 공통 |
| 주행/연비 | iDrive 단위를 따름. 탱크 50 L 기준 | 공통 |
| 가속 시간 측정 | 구간별 가속 시간 | 공통 |
| G-포스 | 가속도 | 공통 |

| DPF 재생 요청 | 안내 중 음악 크기 |
|---|---|
| ![DPF 재생 요청](docs/images/dpf-request.png) | ![음악 크기 메뉴](docs/images/music-level.png) |

| 부스트/토크 | 퍼포먼스 | 주행/연비 |
|---|---|---|
| ![](docs/images/app-boost-and-torque.png) | ![](docs/images/app-performance-boost.png) | ![](docs/images/app-trip-and-fuel.png) |

| 가속 시간 | G-포스 | 안내 음량 |
|---|---|---|
| ![](docs/images/app-acceleration-timer.png) | ![](docs/images/app-g-force.png) | ![](docs/images/navigation-volume.png) |

HUD 그림은 프로그램이 실제로 보내는 도형을 PC에서 그린 것이고, 메뉴와 DPF 화면은 PC 에뮬레이터 화면이에요. 앱 미리보기 5장은 [myNBT-iD4-Apps](https://github.com/Kammelleon/myNBT-iD4-Apps)의 그림이에요.

### 실제 차 시험 사진

#### 길안내: Android Auto

| 초기 1 (12-02) | 초기 2 (12-02) | 12-15 |
|---|---|---|
| ![Android Auto 초기 길안내 사진 1](docs/images/car-route-1202-a.png) | ![Android Auto 초기 길안내 사진 2](docs/images/car-route-1202-b.png) | ![Android Auto HUD 길안내 사진](docs/images/car-hud-route-1215.png) |

#### 길안내: CarPlay

| 주행 중 | 정차 중 |
|---|---|
| ![CarPlay HUD 길안내, 주행 중](docs/images/car-hud-carplay-1.jpg) | ![CarPlay HUD 길안내, 정차 중](docs/images/car-hud-carplay-2.jpg) |

#### 과속카메라

| 만드는 과정 (12-23) | 실제 주행 화면 |
|---|---|
| ![HUD 과속카메라 표시를 만드는 과정 사진](docs/images/car-hud-camera-1223.png) | ![HUD 과속카메라 안내, 실제 주행](docs/images/car-hud-camera-drive.jpg) |

초기 사진과 만드는 과정 사진은 지금 화면과 달라요.

## 맞는 차

- **NBT (x86, QNX 6.5)** 만 돼요. NBT EVO, CIC, MGU는 안 돼요. 설치 프로그램이 확인하고 멈춰요.
- 헤드유닛에 SSH로 root 접속이 되고, `REMOTE_HMI`와 `TERMINALUI`가 코딩되어 있어야 해요. 접속을 여는 방법은 다루지 않아요.
- HUD 부분은 **6WA 계기판 + HUD**에 맞춰져 있어요. 다르면 HUD를 빼고 설치하세요.
- 6WB 계기판은 HUD 항목을 제외하고 설치하세요.
- DPF 앱의 값과 재생 요청은 **N47 (DDE7)** 에서만 확인했어요. 다른 엔진을 고르면 넣지 않아요.

## 설치

설치 파일 묶음은 Installer 폴더의 Setup Launcher를 다운받고 압축을 해제하세요.
1. Setup Launcher 프로그램을 실행해요.
2. 먼저 SSH를 활성화해주세요.
3. 차를 P에 두고 시동을 켠 뒤 ENET 케이블을 연결해요.
4. **주소 찾기** → 비밀번호 입력 → **상태 보기**.
5. 자신의 차량을 선택하고 설치를 눌러주세요.
6. 헤드유닛을 재시작하고, 처음 한 번은 2분 넘게 켜 두세요. **BACK을 길게** 누르면 CarPlay / Android Auto가 열려요. 앱은 차량 정보 메뉴에 있어요.

명령줄로도 돼요. 자세한 것은 [installer/Install info/README.md](installer/Install%20info/README.md)를 보세요.

### 설치 프로그램이 지키는 것

- PC(SHA-256)와 차(cksum)에서 파일을 확인한 뒤에만 바꿔요. 하나라도 다르면 아무것도 바꾸지 않아요.
- 이미 CarPlay / Android Auto가 있는 차는 **돌고 있지 않은 슬롯**에 넣어서, 지금 버전이 예비로 남아요.
- 원래 있던 것은 차 안 `NbtNext/backup`에 두고 되돌릴 때 돌려놓아요.
- 주행 중이거나 공간이 부족하거나 NBT가 아니면 멈춰요. 비밀번호는 저장하지 않아요.

## 되돌리기

**되돌리기**를 누르세요. 원래 CarPlay / Android Auto가 있던 차는 안내에 따라 재시작한 뒤 한 번 더 눌러야 끝나요. 아무것도 없던 차는 폰 연결 정보까지 지워져요.

SSH도 안 되면 FAT32 USB에 `disable_aacp.txt`라는 빈 파일을 넣고 꽂은 채 재시작하세요. CarPlay / Android Auto 전체가 꺼져요.

## 카메라 자료
>Camera Data를 GPS와 연동하여 구현해줘요 주행중인 도로 코드와 맵핑된 카메라 정보를 GPS 신호에 따라 감지하고 안내해줘요

실제 표지판과 다를 수 있어요. **항상 도로의 표지판을 따르세요.**

## DPF 재생 요청

엔진에 "재생이 필요하다"고 알리는 요청이에요. 태우는 시점은 엔진이 정하고, 달리는 동안 진행돼요. 정차, 엔진 가동, 냉각수 75도 초과, 관련 고장 코드 없음 등 조건이 맞을 때만 보내요.

> [!CAUTION]
> 재생 중에는 배기가스가 매우 뜨거워요. 마른 풀이나 탈 것 위에 세우지 말고, 실내에서 하지 마세요. 매연이 자주 쌓인다면 원인을 먼저 고치세요.

## 폴더

| 폴더 | 내용 |
|---|---|
| [installer](installer) | 설치 프로그램과 시험 |
| [src/carplay-aa](src/carplay-aa) | CarPlay / Android Auto 소스 (valinet/nbt-aacp + 우리 변경) |
| [src/hud264](src/hud264) | HUD 길안내와 과속카메라 |
| [src/hud-menu](src/hud-menu) | 차량정보의 HUD 메뉴 |
| [src/apps](src/apps) | 앱 7가지 (myNBT-iD4-Apps + DPF, 고장 코드) |
| [src/toolchain](src/toolchain) | QNX SDP 없이 쓰는 빌드 환경 |

## 참고자료.

이 프로젝트는 아래 작업 위에 만들었어요.

- [JayJay3071/nbt-android-auto](https://github.com/JayJay3071/nbt-android-auto): NBT Android Auto와 설치 프로그램
- [valinet/nbt-aacp](https://github.com/valinet/nbt-aacp) (Valentin Radu): CarPlay, 디코더
- [NBT-AAD](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto) (nanaisu): Android Auto 핵심부, HUD 연결
- Based on myNBT-iD4-Apps by Kamil Bugla (Kammelleon), https://github.com/Kammelleon
- [FreZZZeR/nbtevo-diag](https://github.com/FreZZZeR/nbtevo-diag), [Hubert-Rybak/bmw-apps](https://github.com/Hubert-Rybak/bmw-apps): 디젤 값과 DPF 요청 자료


## 라이선스

부분마다 달라요. **전체로는 비상업용만** 돼요. [LICENSE.md](LICENSE.md)와 [NOTICE.md](NOTICE.md)를 보세요. BMW, QNX, NVIDIA의 파일은 들어 있지 않아요.

## English

Wired CarPlay and Android Auto, turn guidance and speed cameras on the head-up display, and 7 vehicle apps (DPF, fault codes, boost, performance, trip, acceleration, G-force) for the **BMW NBT head unit (x86 QNX, not NBT EVO)**, with an installer that runs on Windows or with Python over ENET and SSH.

- Used on one car so far: F07 2014, N47 diesel, 6WA cluster with HUD. The installer itself is only tested against a simulated car.
- You need root SSH access and `REMOTE_HMI` / `TERMINALUI` coded. Install only while parked.
- Files are verified on the PC and on the head unit before anything changes. A running CarPlay / Android Auto version stays as the fallback slot. **Undo** restores what was there.
- The repository has the sources. The ready-made files for the head unit and the camera files are not included, see [docs/BUILD.md](docs/BUILD.md).
- DPF values and the regeneration request are for N47 (DDE7) only.
- If it helped you, you can support it through [GitHub Sponsors](https://github.com/sponsors/jisu6862-cyber). Voluntary, nothing is sold.
- Noncommercial use only, see [LICENSE.md](LICENSE.md). No warranty. Not affiliated with BMW, Apple or Google.
