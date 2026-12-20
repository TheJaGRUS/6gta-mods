# 6GTA Mods

Канонические исходники нативного мода 6GTA Online для VODKA и ScriptHook VI.

## Состав

- `online-native/` — исходники ASI: `character-scene.cpp`, `local-bridge.cpp`, `remote-players.cpp`, `world-objects.cpp`, панели, хуки и заголовки.
- `shvi-sdk/restored/include/shvi/` — восстановленные заголовки публичного ABI ScriptHook VI, с которыми собираются моды и тесты.
- `tools/test-online-native.ps1` — сборка и запуск всех нативных тестов `online-native/tests/*.test.cpp` через MSVC Build Tools.

## Тесты

Требуются Windows, Visual Studio Build Tools с компонентом C++ и Node.js (для `npm test`).

```powershell
npm test
# или напрямую:
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\test-online-native.ps1
```

Скрипт сам находит Build Tools через `vswhere`, собирает каждый `*.test.cpp` в отдельный EXE во временном каталоге и запускает его. Для `crowd-bridge.test.cpp` дополнительно компилируется `local-bridge.cpp`; `world-settings.inc` для тестов генерируется с минимальным набором настроек.

## Сборка ASI

Полная сборка `6gta-character-scene.asi`, `6gta-hook-loader.dll` и `6gta-online-world-probe.asi` пока выполняется скриптом `tools/build-online-native.ps1` из репозитория лаунчера: ему нужны SDK ScriptHook VI и каталоги `character-presets.json`, `npc-taxonomy.json`, `world-settings.json` из окружения сайта. Этот репозиторий — единственный источник `online-native`; дубликат в лаунчере должен быть удалён задачей `task-fm-protocol-package`.

## Правила

Не коммить игровые бинарники, EXE/DLL/ASI, дампы, ключи, `.env`, логи и пользовательские данные. Не меняй восстановленные заголовки без сверки с исходниками SHVI. При изменении сигнатур обновляй тесты. Публикация выпусков — только через окружение 6GTA.PRO на srv910.
