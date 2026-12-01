# EyePet (Pip)

Waveshare **ESP32-S3-Touch-AMOLED-1.75C** платасындағы брелок «цифрлық дос».
Көздері эмоция көрсетеді, еңкейтуге, шайқауға және басуға жауап береді, ойыны, сағаты және түс тақырыптары бар.

## Сайт: прошивка және аты-жөн
Сайт (GitHub Pages) платаны USB-C арқылы қосып, прошивканы жазады және аты-жөнді экранға жібереді.
Chrome немесе Edge (компьютерде) қолдан. Бет https арқылы ашылуы керек.

Сайтты қосу: репозиторийде **Settings → Pages → Branch: main, папка: / (root) → Save**.
Сілтеме әдетте `https://<аккаунт>.github.io/<репозиторий>/` түрінде болады.

Жергілікті тексеру (GitHub-сыз): папкада `python -m http.server 8000` іске қосып, `http://localhost:8000` аш.

## Құрылым
- `index.html` - сайт беті
- `firmware/` - дайын прошивка (`manifest.json` + `.bin` файлдар)
- `vendor/esp-web-tools/` - ESP Web Tools 10.5.2 (Apache-2.0), сыртқы серверге тәуелсіз
- `src/EyePet/` - Arduino коды (`EyePet.ino`, `Face.h`, `PcControl.h`)
- `simulator/` - браузердегі көз симуляторы

## Прошивканы өзің құрастыру (Arduino IDE)
Arduino-ESP32 **3.3.11**, кітапханалар: Waveshare 1.75C репозиторийіндегі `examples/arduino/libraries`.
Tools: ESP32S3 Dev Module, Flash Size 32MB, Partition Scheme `32M Flash (4.8MB APP/22MB FATFS)`, PSRAM `OPI PSRAM`, USB CDC On Boot `Enabled`.
Содан кейін **Sketch → Export Compiled Binary**. Шыққан файлдарды `firmware/` ішіне ауыстыр:
`*.ino.bootloader.bin` -> `bootloader.bin`, `*.ino.partitions.bin` -> `partitions.bin`, `*.ino.bin` -> `EyePet.bin`.
(`boot_app0.bin` өзгермейді.) Жазу адрестері `firmware/manifest.json` ішінде.

## Назар аудар
`EyePet.ino` ішіндегі `WIFI_SSID` пен `WIFI_PASS` бос қалсын. Құпия сөзді репозиторийге жүктеме.

## Serial командалары (115200)
`hello`, `status`, `showname`, `clearname`, `namebmp W H HEX`.
