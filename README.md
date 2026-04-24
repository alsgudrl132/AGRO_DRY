# AGRO_DRY — 농산물 건조기 컨트롤러

음료수 냉장고를 개조한 농산물 건조기.
STM32F411RE Nucleo 보드 기반으로 온도/습도를 모니터링하고 열풍기를 자동 제어한다.
ESP32를 통해 외부 인터넷 환경에서 스마트폰으로 실시간 모니터링 및 원격 제어가 가능하다.

---

## 시스템 구조

```
STM32F411RE ──UART1──▶ ESP32 ──WiFi──▶ EMQX (클라우드 브로커) ──▶ Flutter 앱
     ▲                                                                  │
     └──────────────────────── 목표온도 / 릴레이 명령 ◀─────────────────┘
```

---

## 하드웨어

| 부품 | 역할 |
|------|------|
| STM32F411RET6 Nucleo | 메인 컨트롤러 |
| DHT11 | 온습도 센서 |
| JQC-3FF-S-Z 릴레이 모듈 | 열풍기 ON/OFF |
| HD44780 + PCF8574 LCD 16x2 | 상태 표시 |
| 버튼 x2 | 목표온도 조절 |
| 500W 열풍기 | 열원 |
| ESP32 DevKitC V4 | WiFi 통신 / MQTT 클라이언트 |

---

## 핀 배선

| Nucleo 핀 | 라벨 | 연결 대상 |
|-----------|------|---------|
| PA0 (A0) | RELAY | 릴레이 모듈 IN |
| PA1 (A1) | DHT11_PIN | DHT11 DATA |
| PB0 (A3) | BTN_UP | 버튼 UP (반대쪽 GND) |
| PC1 (A4) | BTN_DN | 버튼 DN (반대쪽 GND) |
| PB6 (D10) | I2C1_SCL | LCD SCL |
| PB7 (Morpho CN10) | I2C1_SDA | LCD SDA |
| PA9 (USART1_TX) | — | ESP32 GPIO16 (RX) |
| PA10 (USART1_RX) | — | ESP32 GPIO17 (TX) |
| 5V | — | 릴레이 VCC, LCD VCC |
| 3.3V | — | DHT11 VCC |
| GND | — | 공통 GND (ESP32 GND 포함) |

> 버튼은 대각선 핀(1↔4 또는 2↔3)을 GPIO와 GND에 연결

---

## MQTT 통신

| 항목 | 내용 |
|------|------|
| 브로커 | EMQX Serverless (무료) |
| 포트 | 8883 (TLS) |
| 송신 토픽 | `agrodry/sensor` — ESP32 → 앱 |
| 수신 토픽 | `agrodry/command` — 앱 → ESP32 |

### 센서 데이터 포맷 (2초 간격 전송)

```json
{"temp":24.0,"hum":33.0,"relay":1,"setpoint":40}
```

### 명령 포맷

```json
{"cmd":"SET","value":50}
{"cmd":"RELAY_ON"}
{"cmd":"RELAY_OFF"}
```

---

## Flutter 앱

스마트폰에서 실시간 온도/습도 모니터링 및 목표온도 원격 제어가 가능하다.

- MQTT 브로커 직접 연결 (백엔드 서버 없음)
- 현재 온도/습도/히터 상태 실시간 표시
- 목표온도 +/- 원격 조절
- 연결 상태 표시

---

## LCD 화면

```
T:24.0C S:40C         ← 현재온도 / 목표온도
H:33%  HEAT:ON        ← 현재습도 / 히터 상태
```

---

## 버튼 동작

| 버튼 | 동작 |
|------|------|
| BTN_UP (PB0) | 목표온도 +1°C |
| BTN_DN (PC1) | 목표온도 -1°C |

- 설정 범위: 30°C ~ 70°C
- 누른 즉시 LCD 반영

---

## 제어 로직

히스테리시스 방식으로 릴레이 ON/OFF 과잉 반복을 방지한다.

```
현재온도 < (목표 - 1°C)  →  히터 ON
현재온도 > (목표 + 1°C)  →  히터 OFF
그 사이               →  현재 상태 유지
```

---

## 안전 기능

| 기능 | 동작 |
|------|------|
| 센서 오류 즉시 차단 | DHT11 읽기 실패 시 릴레이 즉시 OFF |
| 연속 오류 잠금 | 5회 연속 오류 → 영구 잠금, 전원 재시작 필요 |
| 과열 소프트 리밋 | 온도 75°C 초과 → 영구 잠금, 전원 재시작 필요 |
| IWDG 와치독 | 코드 멈춤 시 4초 후 MCU 재시작 → 릴레이 OFF 초기화 |
| 설정 저장 | 버튼 조작 후 3초 뒤 플래시에 자동 저장, 전원 재인가 시 복원 |
| 부팅 시 릴레이 OFF | 전원 인가 즉시 릴레이 비활성화 확정 |
| Error_Handler | HAL 오류 시에도 릴레이 강제 OFF |

---

## IOC 설정 요약

| 항목 | 설정값 |
|------|--------|
| MCU | STM32F411RETx |
| HSE | Bypass Clock Source (ST-Link MCO 8MHz) |
| SYSCLK | 100MHz (PLLM=4, PLLN=100, PLLP=2) |
| TIM1 | HAL Timebase |
| TIM2 | µs 타이머 (Prescaler=99, Period=0xFFFFFFFF) |
| I2C1 | Standard 100kHz, PB6(SCL)/PB7(SDA) |
| USART1 | 115200bps, PA9(TX)/PA10(RX), ESP32 연결 |
| IWDG | Prescaler=64, Reload=1999 (타임아웃 ≈4초) |

---

## 빌드 환경

- STM32CubeIDE
- STM32Cube FW_F4 V1.28.3
- Compiler: GCC
- Arduino IDE (ESP32 펌웨어)

---

