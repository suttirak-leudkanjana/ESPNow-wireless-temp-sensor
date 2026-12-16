# ESP-NOW Dual Wireless Temperature Sensor

ระบบวัดอุณหภูมิ 2 ช่องผ่าน ESP-NOW โดยแยกเฟิร์มแวร์สำหรับจอ Master และบอร์ดเซนเซอร์ Slave เป็นคนละโปรเจกต์ PlatformIO

## การทำงาน Master / Slave

```text
MAX6675 #1 / #2 → ESP32-C3 Slave ── อุณหภูมิ 2 ช่อง ──→ ESP32 Master + จอสัมผัส LVGL
                           ←── สถานะสวิตช์จากหน้าจอ ──
```

- **Master:** รับค่าอุณหภูมิ แสดงตัวเลขและกราฟบนจอ 320 × 240 และส่งสถานะสวิตช์กลับไปควบคุม GPIO ของ Slave
- **Slave:** อ่าน MAX6675 สองตัวบน SPI bus เดียวกัน ส่งข้อมูลทุก 500 ms และควบคุมเอาต์พุต 4 ช่องตามคำสั่ง Master
- แพ็กเก็ตเซนเซอร์มีขนาด 16 ไบต์: ID, อุณหภูมิช่อง 1, อุณหภูมิช่อง 2 และหมายเลขการอ่าน
- ฝั่ง Master ยังใช้ชื่อฟิลด์เดิม `temp` / `hum` แต่ในโค้ดปัจจุบันทั้งสองฟิลด์ใช้แสดงอุณหภูมิ ไม่ใช่ความชื้น
- โค้ดนี้ใช้ Wi-Fi STA และ ESP-NOW โดยไม่ได้กำหนดให้เชื่อมต่อเราเตอร์

## โครงสร้าง repository

```text
.
├── ESP-Slave/              # เฟิร์มแวร์ ESP32-C3 และ MAX6675 สองช่อง
│   ├── platformio.ini
│   ├── src/main.cpp
│   ├── include/
│   ├── lib/
│   └── test/
├── ScreenLVGL-master/      # เฟิร์มแวร์ Master และหน้าจอ LVGL
│   ├── platformio.ini
│   ├── src/                # main.cpp และ ESPNOWConfig.h/.cpp
│   ├── lib/                # LVGL, TFT_eSPI, touchscreen และ UI
│   ├── backup/             # สำเนาโค้ดก่อนแก้ไขบางส่วน
│   ├── BUILD-NOTES.txt
│   └── BUILD-RESULT.txt
├── GetMACaddress/          # ตัวอย่างอ่าน MAC address
├── PCB/                    # KiCad: schematic, PCB, Gerber และไลบรารี (R1)
├── images/                 # ภาพบอร์ดและภาพประกอบ
├── LICENSE
└── README.md
```

Root เป็นที่รวมโปรเจกต์ จึงไม่มี `platformio.ini` ที่ root ต้องเลือกโฟลเดอร์ย่อยให้ถูกก่อน build/upload ไฟล์ใน `backup/` เป็นสำเนาอ้างอิง ไม่ใช่จุดเริ่มต้นของโปรเจกต์ปัจจุบัน

## บอร์ดและ environment

| โปรเจกต์ | PlatformIO environment | Board | Framework / platform | Serial |
| --- | --- | --- | --- | --- |
| Master | `esp32dev` | `esp32dev` | Arduino; `platformio/espressif32@6.9.0` | 115200 baud |
| Slave | `esp32c3` | `esp32-c3-devkitm-1` | Arduino; `espressif32` ไม่ได้ล็อกเวอร์ชัน | 115200 baud |

Master ล็อก platform เพื่อใช้ Arduino-ESP32 2.x / ESP-IDF 4.4 ตาม API ของโค้ด และกำหนด `LV_CONF_INCLUDE_SIMPLE` กับ `-Ilib` ไว้แล้ว ส่วน Slave เปิด USB CDC ผ่าน `ARDUINO_USB_MODE=1` และ `ARDUINO_USB_CDC_ON_BOOT=1`

## เตรียมก่อนใช้งาน

1. ติดตั้ง VS Code และส่วนขยาย **PlatformIO IDE** หรือใช้ PlatformIO Core ที่มีคำสั่ง `pio`
2. Clone repository ไปยังพาธสั้น เช่น `C:\esp\ESPNow-wireless-temp-sensor` เพื่อหลีกเลี่ยงปัญหาพาธยาวของไลบรารี LVGL บน Windows
3. ใช้สาย USB ที่ส่งข้อมูลได้ และตรวจว่าระบบมองเห็น serial port ของบอร์ด
4. ตั้ง MAC address และตรวจขาต่อด้านล่างก่อน upload ไปยังบอร์ดจริง

ครั้งแรก PlatformIO ต้องดาวน์โหลด platform, framework และ toolchain จึงต้องใช้อินเทอร์เน็ต

### MAC address และช่องสัญญาณ

- **Slave → Master:** แก้ `MasterAddress` ใน [ESP-Slave/src/main.cpp](ESP-Slave/src/main.cpp) ให้เป็น **STA MAC ของ Master**
- **Master → Slave:** แก้ `MACAddress` ใน [ScreenLVGL-master/src/ESPNOWConfig.cpp](ScreenLVGL-master/src/ESPNOWConfig.cpp) ให้เป็น **STA MAC ของ Slave**
- ตั้ง `BOARD_ID` ใน Slave ให้เป็นเลขมากกว่า 0 และไม่ซ้ำกันหากใช้งานหลายตัว
- ทั้งสองฝั่งตั้ง peer channel เป็น `0` ซึ่งใช้ช่องสัญญาณปัจจุบันของบอร์ด ดังนั้นบอร์ดทั้งสองต้องอยู่บน Wi-Fi channel เดียวกัน
- Serial ของแต่ละฝั่งพิมพ์ STA MAC เมื่อเริ่ม ESP-NOW สามารถใช้ตรวจค่าที่ต้องนำไปตั้งให้คู่สื่อสารได้

### ขาต่อ Slave ตามค่าปัจจุบันในโค้ด

| สัญญาณ | GPIO ESP32-C3 |
| --- | --- |
| MAX6675 SO / MISO ร่วม | 5 |
| MAX6675 SCK ร่วม | 4 |
| MAX6675 #1 CS | 7 |
| MAX6675 #2 CS | 8 |
| เอาต์พุต LED / relay ช่อง 1–4 | 0, 1, 10, 2 |

ให้ยึดค่าคงที่ `MAX6675_*_PIN` ในโค้ดเป็นหลัก: CS2 ปัจจุบันคือ GPIO8 แม้คอมเมนต์บางแห่งยังระบุ GPIO3 เชื่อมกราวด์ร่วมและตรวจแรงดันไฟ/ระดับสัญญาณให้เหมาะกับโมดูลและบอร์ดที่ใช้

สำหรับ Master ตรวจชนิดจอและขาใน [User_Setup.h](ScreenLVGL-master/lib/TFT_eSPI/User_Setup.h) รวมถึงขา touchscreen และ calibration ใน [src/main.cpp](ScreenLVGL-master/src/main.cpp) ให้ตรงกับฮาร์ดแวร์จริง โดยการตั้งค่า TFT ปัจจุบันเลือก `ST7789_DRIVER`

## Build / Upload ผ่าน VS Code

1. ใช้ **File → Open Folder** เปิด `ScreenLVGL-master` สำหรับ Master หรือ `ESP-Slave` สำหรับ Slave
2. ตรวจ environment ใน PlatformIO ให้ตรงกับตารางด้านบน
3. เลือก **PlatformIO: Build** หรือ **Project Tasks → environment → General → Build**
4. ต่อบอร์ดที่ต้องการ แล้วเลือก **PlatformIO: Upload**
5. เปิด **PlatformIO: Serial Monitor** ที่ 115200 baud

โปรเจกต์ทั้งสองใช้ Arduino framework ให้ใช้คำสั่งของ PlatformIO สำหรับ build/upload หากติดตั้ง ESP-IDF extension ไว้ด้วย อย่าใช้ `ESP-IDF: Build` กับโปรเจกต์เหล่านี้

## Build / Upload ผ่าน PlatformIO CLI

รันคำสั่งต่อไปนี้จาก **root ของ repository** ใน PlatformIO Terminal หรือ terminal ที่เรียก `pio` ได้

### Master

```powershell
# Build
pio run -d ScreenLVGL-master -e esp32dev

# Upload (ตรวจและเปลี่ยน COM3 เป็นพอร์ตของ Master)
pio run -d ScreenLVGL-master -e esp32dev -t upload --upload-port COM3

# Serial Monitor
pio device monitor -d ScreenLVGL-master -e esp32dev --port COM3 --baud 115200
```

### Slave

```powershell
# Build
pio run -d ESP-Slave -e esp32c3

# Upload (ตรวจและเปลี่ยน COM4 เป็นพอร์ตของ Slave)
pio run -d ESP-Slave -e esp32c3 -t upload --upload-port COM4

# Serial Monitor
pio device monitor -d ESP-Slave -e esp32c3 --port COM4 --baud 115200
```

`COM3` / `COM4` เป็นตัวอย่างเท่านั้น ตรวจพอร์ตจริงด้วย `pio device list` หากไม่ระบุ `--upload-port` PlatformIO จะพยายามตรวจพอร์ตอัตโนมัติ

ล้างผล build เก่าหลังเปลี่ยน platform หรือการตั้งค่า:

```powershell
pio run -d ScreenLVGL-master -e esp32dev -t clean
pio run -d ESP-Slave -e esp32c3 -t clean
```

จากนั้น build ใหม่ด้วยคำสั่งของโปรเจกต์นั้น

## ตรวจการทำงานหลัง upload

1. เปิด Serial Monitor ของทั้งสองบอร์ด แล้วตรวจ STA MAC และสถานะเริ่ม ESP-NOW
2. Slave ควรแสดง `MAX6675 Temp1` / `MAX6675 Temp2` และผลส่งแพ็กเก็ต
3. Master ควรแสดง `Sensor RX: ID=... Temp1=... Temp2=...` พร้อมค่าอุณหภูมิและกราฟบนจอ
4. ทดลองสวิตช์บน Master และตรวจเอาต์พุตของ Slave ตามการต่อวงจร
5. หาก Master ไม่ได้รับข้อมูลเกิน 6 วินาทีหลังเคยเชื่อมต่อ จอจะแสดง `Not found` และ `--`

เมื่อ Slave อ่าน MAX6675 ไม่สำเร็จ โค้ดปัจจุบันส่งค่า 0 °C แทน จึงควรอ่านข้อความ `ERROR`, `THERMOCOUPLE_OPEN`, `INVALID_FRAME` หรือ `NO_RESPONSE` ใน Serial ประกอบการวินิจฉัย ไม่ใช้ค่า 0 °C เพียงอย่างเดียวตัดสินว่าเซนเซอร์ทำงานปกติ

## ปัญหาที่พบบ่อย

- **เรียก `pio` ไม่ได้:** เปิด PlatformIO Terminal ภายใน VS Code หรือตรวจการติดตั้ง PlatformIO Core
- **ไม่พบ `platformio.ini`:** เปิดโฟลเดอร์โปรเจกต์ย่อย หรือใช้ `-d` ตามตัวอย่าง
- **Upload ไม่ผ่าน / พอร์ตถูกใช้งาน:** ปิด Serial Monitor และโปรแกรมที่ใช้พอร์ต ตรวจสาย USB กับหมายเลข COM แล้วลองใหม่
- **Build Slave ติดชนิด callback ของ ESP-NOW:** ตรวจเวอร์ชัน Arduino-ESP32 ที่ platform ติดตั้ง เพราะ API callback ของ Arduino-ESP32 2.x และ 3.x ต่างกัน และ Slave ยังไม่ได้ล็อกเวอร์ชัน platform อย่าคัดลอก header จาก ESP-IDF คนละรุ่นมาแก้ปัญหา
- **Master ไม่รับข้อมูล:** ตรวจ MAC address ทั้งสองทิศทาง, Wi-Fi channel, `BOARD_ID` และรูปแบบแพ็กเก็ต 16 ไบต์
- **จอ/สัมผัสผิดตำแหน่ง:** ตรวจ TFT driver, GPIO, rotation และ calibration ให้ตรงกับบอร์ด

ดูรายละเอียดเพิ่มเติมใน [BUILD-NOTES.txt](ScreenLVGL-master/BUILD-NOTES.txt) ของ Master

## เอกสารอ้างอิง

- [PlatformIO: pio run — environment, project directory และ upload port](https://docs.platformio.org/en/latest/core/userguide/cmd_run.html)
- [PlatformIO: Serial Monitor](https://docs.platformio.org/en/latest/core/userguide/device/cmd_monitor.html)

## PCB / KiCad

ไฟล์ออกแบบอยู่ใน [PCB/R1](PCB/R1/) เปิดโปรเจกต์ `Car Temp Sensor ESP32x2.kicad_pro` ด้วย KiCad เพื่อเข้าถึง schematic และ PCB layout

- `gerber/`: ไฟล์ Gerber และ drill ที่อยู่ในชุด local
- `libraries/`: symbol, footprint และ 3D model ที่มากับโปรเจกต์
- `fp-lib-table` / `sym-lib-table`: ตารางไลบรารีของโปรเจกต์
- อ่านวิธีใช้เพิ่มเติมใน [README-TH.txt](PCB/R1/README-TH.txt)

Git จะไม่เก็บ `.history/`, `*.kicad_prl` และไฟล์ล็อก ซึ่งเป็นประวัติ/สถานะเฉพาะเครื่อง

## License

ดู [LICENSE](LICENSE) ที่ root และไฟล์ license ของไลบรารีแต่ละตัวใน `lib/`
