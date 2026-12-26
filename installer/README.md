# 설치 프로그램

설치파일은 Install Folder - Instal launcher를 참조하세요

```
pip install -r requirements.txt
python nbt_next_installer.py
```

창에서 F1x 또는 F3x를 고르고, 넣을 것을 확인하고 **설치 → 재시작**을 누르면 돼요.

완성 폴더(`Install_Launcher`)에는 접속용 인증 파일 3개(`payload/slot/ca.pem`, `cert.pem`, `key.pem`)가 없어요. [JayJay3071/nbt-android-auto](https://github.com/JayJay3071/nbt-android-auto) 배포본의 `payload` 안에 있는 같은 이름의 파일을 넣어야 설치돼요. 다른 파일이면 확인 단계에서 멈춰요.

## 명령줄

```
python nbt_next_installer.py --cli find
python nbt_next_installer.py --cli status    --host 169.254.199.99
python nbt_next_installer.py --cli hudtest   --host 169.254.199.99
python nbt_next_installer.py --cli install   --host 169.254.199.99 --engine n47
python nbt_next_installer.py --cli undo      --host 169.254.199.99
python nbt_next_installer.py --cli logs      --host 169.254.199.99
```

| 옵션 | 뜻 |
|---|---|
| `--engine n47/n55/other` | 엔진. N47과 N57은 n47 (같은 DDE7 값). n55는 DPF 앱을, other는 DPF와 부스트 앱을 빼요 |
| `--tank 50/70` | 연료 탱크 눈금 (F3x 50, F1x 70) |
| `--cluster 6wa/6wb` | HUD가 있는 차의 계기판 |
| `--no-hud` | HUD 부분 없이 |
| `--no-aa` | 앱만 |
| `--apps none` 또는 `--apps GForce,FaultCodes` | 앱 고르기 |
| `--recommended` | 권장 화면 설정도 (그 차에 없는 값만) |
| `--data 폴더` | 카메라 자료 폴더 (기본: `my-data`) |
| `--key 파일` | 비밀번호 대신 SSH 키(RSA) |

짧은 시간에 여러 번 접속하면 차가 재시작 전까지 접속을 막아요. 명령을 연달아 반복하지 마세요.
이미 이 프로그램으로 넣은 차에 새 버전을 넣으려면 먼저 되돌리세요.

## 차에서 바뀌는 곳

| 위치 (`/var/opt/hmi/data/rw/` 아래) | 내용 |
|---|---|
| `NbtAndroidAutoRT/` | CarPlay / Android Auto 슬롯, 설정, HUD |
| `Plugins/NbtAndroidAuto/` | 메뉴에 띄우는 로더 |
| `Plugins/<앱>/` | 앱 |
| `NbtNext/` | 되돌리기에 쓰는 원래 파일과 기록 |

## 시험

Docker와 `payload`가 있으면 가상 차에서 설치, 되돌리기, 거부, 전송 손상, 연결 끊김을 시험해요.

```
python tests/test_installer.py debian:bookworm-slim
python tests/test_installer.py alpine:3.20
```
