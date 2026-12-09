# Pip дауыс сервері

Pip микрофоннан жазған дыбысты осы серверге жібереді. Сервер Gemini арқылы сөйлеуді түсініп, қысқа жауап жазады, оны дыбыстап (TTS) қайтарады. Gemini кілті тек осында тұрады.

## Нұсқа 1: Cloudflare Worker (тегін, https, ұсынылады)

```
cd tools/voice
npx wrangler login
npx wrangler secret put GEMINI_API_KEY     # Google AI Studio кілті
npx wrangler secret put PIP_KEY            # өзің ойлап тапқан кілт, 8-64 таңба: a-z 0-9 _ -
npx wrangler deploy
```

Шыққан мекенжайды Link бетінде («Дауыс») `https://pip-voice.<аккаунт>.workers.dev/v1/voice` деп, кілтпен бірге сақта.

## Нұсқа 2: ноутбукте (Node 18+)

```
cd tools/voice
GEMINI_API_KEY=... PIP_KEY=mykey12345 node server.js
```

Pip-ке `http://<ноутбуктің IP>:8787/v1/voice` бер (Pip мен ноутбук бір Wi-Fi-да). Бұл жағдайда кілт желіде ашық жүреді.

## Баптау (қосымша env)

`GEMINI_MODEL` (әдепкі `gemini-3.8-flash`), `GEMINI_TTS_MODEL` (`gemini-3.8-flash-tts`), `GEMINI_VOICE` (`Kore`). Gemini модельдерінің атаулары жиі өзгереді: қате шықса, алдымен осыларды тексер. Қазақ тілінің дыбыстауын (TTS) нақты тексермедім, қолдау болмаса `set tts 0` (тек мәтін).

## Протокол

`POST /v1/voice`, тақырыптар: `X-Pip-Key`, `X-Pip-Mode: audio|text`, `X-Pip-Gate: 1` (тек «Пип»-ке арналған сөйлеуге жауап бер), `X-Pip-Tts: 0|1`, `X-Pip-Tz` (минут). Дене: 16 кГц 16-бит моно PCM немесе UTF-8 мәтін (ең көбі 400 КБ). Жауап: `PIPV` | ver | flags | u16 мәтін ұзындығы | u16 команда ұзындығы | u32 pcm ұзындығы | мәтін | командалар | PCM (16 кГц моно).

Сервер әрекеттерді (`timer`, `cancel_timer`, `calendar`, `rates`, `mood`) ақ тізімнен ғана Pip командасына айналдырады; Pip оларды қайта тексереді.

## Сынау

`node test.js`: жалған Gemini сервері арқылы бүкіл жолды тексереді (кілт керек емес).
