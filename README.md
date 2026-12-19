<!-- Добавь изображения в папку docs/ под указанными ниже именами. -->
<p align="center">
  <img src="docs/banner.png" alt="Баннер bleed2vst" width="100%">
</p>

<p align="center">
  <a href="https://github.com/bleed2u/bleed2vst/releases/latest"><img src="https://img.shields.io/badge/СКАЧАТЬ-ПОСЛЕДНИЙ%20РЕЛИЗ-E2231A?style=for-the-badge&logo=windows&logoColor=white" alt="Скачать последний релиз"></a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Windows-10%20%7C%2011-222222?style=for-the-badge&logo=windows&logoColor=white" alt="Windows 10 и 11">
  <img src="https://img.shields.io/badge/Plugin-VST3-222222?style=for-the-badge" alt="VST3">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-AGPL--3.0-222222?style=for-the-badge" alt="Лицензия AGPL-3.0"></a>
</p>

<p align="center">
  **Простой плагин для загрузки аудио с YouTube прямо в FL Studio.**<br>
  Вставь ссылку, получи аудио, BPM и тональность — и перетащи сэмпл в свой проект.
</p>

<p align="center">
  <img src="docs/screenshot.png" alt="Скриншот плагина bleed2vst" width="520">
</p>

## Возможности

- Загрузка аудио с YouTube в форматах WAV и MP3.
- Определение BPM и музыкальной тональности сэмпла.
- Отображение обозначения Camelot и родственной тональности.
- Перетаскивание сэмплов прямо в FL Studio.
- Анализ собственных аудиофайлов.
- yt-dlp, FFmpeg и Node.js уже включены в установщик.

## Скачать и установить

1. Скачай последнюю версию установщика `bleed2vst-installer` со страницы [Releases](../../releases/latest).
2. Закрой FL Studio и запусти установщик.
3. В FL Studio открой **Options → Manage plugins → Find installed plugins**.
4. Найди **bleed2vst** и добавь плагин на канал микшера.

**Требования:** Windows 10/11 (64-bit) и FL Studio 20 или новее. Плагин также может работать в других VST3-хостах.

> **Внимание:** Установщик не имеет цифровой подписи, поэтому Windows может показать предупреждение SmartScreen. Запускай установщики только со страницы Releases этого репозитория.

## Как пользоваться

1. Открой bleed2vst в FL Studio.
2. Вставь ссылку на YouTube.
3. Дождись окончания загрузки и анализа.
4. Перетащи готовый сэмпл в свой проект.

<p align="center">
  <img src="docs/drop.png" alt="Перетаскивание аудиофайла в bleed2vst" width="420">
</p>

Также можно перетащить на плагин локальный файл WAV, MP3, FLAC, OGG или AIFF — bleed2vst проанализирует его.

## Где хранятся файлы

| Что | Расположение |
| --- | --- |
| VST3-плагин | `C:\\Program Files\\Common Files\\VST3\\bleed2vst.vst3` |
| Загруженные сэмплы | `Documents\\Image-Line\\FL Studio\\Audio\\bleed2vst` |
| Файлы yt-dlp | `%APPDATA%\\bleed2vst` |

## Сборка проекта

### Через GitHub Actions

Отправь изменения в ветку `main`, чтобы запустить workflow **Build installer**. После завершения открой запуск workflow и скачай установщик из раздела **Artifacts**.

Чтобы опубликовать релиз, отправь тег версии, например `v1.0.0`.

### Локальная сборка

Понадобятся Visual Studio 2022 с компонентами для разработки на C++, CMake 3.22+, Node.js 18+ и Inno Setup 6.

```powershell
cmake -B build -A x64
cmake --build build --config Release --target Bleed2VST_VST3
powershell -File installer\\build.ps1
```

Готовый установщик появится в папке `installer\\Output\\`.

## Структура проекта

| Папка / файл | Описание |
| --- | --- |
| `source/` | Исходный код VST3-плагина |
| `engine/` | Анализ BPM и тональности |
| `installer/` | Файлы установщика для Windows |
| `.github/workflows/` | Сценарии сборки GitHub Actions |
| `docs/` | Баннер и скриншоты для README |

<sub>bleed2vst не связан с Image-Line, YouTube или Google и не поддерживается этими компаниями. Загружай только те аудиоматериалы, на использование которых у тебя есть права.</sub>
