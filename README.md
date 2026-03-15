# AGRO_DRY — 농산물 건조기 컨트롤러

음료수 냉장고를 개조한 농산물 건조기.
STM32F411RE Nucleo 보드 기반으로 온도/습도를 모니터링하고 열풍기를 자동 제어한다.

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
| 5V | — | 릴레이 VCC, LCD VCC |
| 3.3V | — | DHT11 VCC |
| GND | — | 공통 GND |

> 버튼은 대각선 핀(1↔4 또는 2↔3)을 GPIO와 GND에 연결

---

## LCD 화면

```
T:24.0C S:40C         ← 현재온도 / 목표온도
H:33%  HEAT:ON        ← 현재습도 / 히터 상태
```

- **T** : 현재 온도 (DHT11 측정값)
- **S** : 설정 목표온도 (버튼으로 조절)
- **H** : 현재 습도
- **HEAT:ON/OFF** : 릴레이(열풍기) 상태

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

### 소프트웨어로 막을 수 없는 것

**릴레이 접점 고착(stuck ON)** — STM32가 OFF 신호를 보내도 기계적으로 붙어있으면 차단 불가.
→ 220V 회로에 **바이메탈 온도 퓨즈** (85°C 정격) 직렬 연결 권장.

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
| IWDG | Prescaler=64, Reload=1999 (타임아웃 ≈4초) |

---

## 빌드 환경

- STM32CubeIDE
- STM32Cube FW_F4 V1.28.3
- Compiler: GCC

---

## 트러블슈팅

| 증상 | 원인 | 해결 |
|------|------|------|
| `Check DHT11 wir.` | DHT11 미연결 또는 타이밍 오류 | 배선 확인, 10kΩ 풀업 저항 확인 |
| LCD 안 켜짐 | I2C 주소 불일치 | `lcd_i2c.c` 주소 `0x27` → `0x3F` 변경 |
| 버튼 동작 안 함 | 같은 쪽 핀 연결 | 대각선 핀(1↔4 또는 2↔3) 연결 |
| 부팅 안 됨 | HSE 설정 오류 | IOC에서 HSE → Bypass Clock Source 확인 |
| `!! OVERHEAT !!` | 75°C 초과 감지 | 전원 재시작 (냉각 후) |
| `!! SENSOR FAIL !` | DHT11 5회 연속 오류 | 배선 점검 후 전원 재시작 |
