# 설치 프로그램

차에 들어갈 파일은 `payload` 폴더에 있어야 해요 (저장소에는 없음, [만드는 방법](../docs/BUILD.md)).

```
pip install -r requirements.txt
python nbt_next_installer.py
```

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
| `--engine n47/n55/other` | 엔진. n55는 DPF 앱을, other는 DPF와 부스트 앱을 빼요 |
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
