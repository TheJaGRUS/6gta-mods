# Текущее состояние

- Дата записи: 21.12.2026.
- Репозиторий: `TheJaGRUS/6gta-mods`, ветка `main`.
- Версия: `0.1.0` (package.json), исходники ABI ScriptHook VI.
- Последний коммит на момент записи: `e738bc6` — `feat: add optional hook loader diagnostics`.
- Текущая задача: `task-fm-ci` — CI, `AGENTS.md` и `docs/CURRENT.md` во всех репозиториях.
- Изменяемые файлы: `.github/workflows/ci.yml`, `README.md`, `AGENTS.md`, `docs/CURRENT.md`, `package.json`, `tools/test-online-native.ps1`, `online-native/tests/player-map.test.cpp`, `online-native/tests/wanted-protection.test.cpp`, `online-native/dev-console.hpp`.
- Проверки: `tools/test-online-native.ps1` — 15/15 нативных тестов проходят через MSVC Build Tools; в CI — windows-latest, Node 24.
- Блокеры: полная сборка ASI требует внешнего SDK ScriptHook VI и каталогов `character-presets.json`, `npc-taxonomy.json`, `world-settings.json`, которых нет в репозитории; защита `main` недоступна на текущем тарифе GitHub для приватного репозитория.
- Следующее действие: проверить CI после push; затем вынести сборку ASI в общий пакет/скрипт и убрать дубль `online-native` из лаунчера (`task-fm-protocol-package`).
