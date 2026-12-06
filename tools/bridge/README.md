# Pip көпірі + MCP

Ноутбуктен Pip-ке карточка, хабар, эмоция жібереді. Сондай-ақ Claude-қа (MCP) құрал ретінде ашады. Командалар тізімі: [`docs/API.md`](../../docs/API.md).

```bash
cd tools/bridge
npm install
# Pip-ті USB-мен қос. Порт автоматты табылады (Espressif VID 303A), болмаса: export PIP_PORT=/dev/ttyACM0
node pip.js api
node pip.js toast "Билд дайын"
node pip.js card "Сабақ 10:40" "Кабинет 12. Дәптер ал" --color orange --sec 20
node pip.js mood happy 5
node pip.js listen            # EVT оқиғаларын көрсетеді
npm test                      # құрылғысыз сынау (mock)
```

## Claude-қа қосу (MCP)

`claude mcp add pip -- node /толық/жол/tools/bridge/mcp.js` не `.mcp.json`:

```json
{ "mcpServers": { "pip": { "command": "node", "args": ["/толық/жол/tools/bridge/mcp.js"], "env": { "PIP_PORT": "/dev/ttyACM0" } } } }
```

Құралдар: `pip_notify`, `pip_card`, `pip_mood`, `pip_state`, `pip_events`.

## Қосылым түрлері

- `PIP_TRANSPORT=serial` (әдепкі): USB. Сынақтан өтті, тек жалған порт арқылы (құрылғыда әлі тексерілмеген).
- `PIP_TRANSPORT=ble`: `npm i @abandonware/noble` керек. Тексерілмеген; Pip телефонмен BLE-де қосулы болса, екінші қосылым болмауы мүмкін.
- `PIP_TRANSPORT=mock`: сынау үшін.
