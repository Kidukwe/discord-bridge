# Сборка Discord Bridge 1.0.0 для Windows x64

Этот раздел нужен только тому, кто собирает плагин. Уже собранный Windows-комплект поставляется отдельным ZIP. Ниже описана повторная сборка из исходников. После сборки другу достаточно папки `Ready-to-install` и инструкции `START_HERE.html`. Исходный архив передаётся вместе с бинарным плагином по условиям GPLv3.

## Вариант 1. На Windows 11, через установщики

1. Установите **Build Tools for Visual Studio 2022** с [официального сайта](https://visualstudio.microsoft.com/downloads/). В установщике выберите нагрузку **Desktop development with C++ / Разработка классических приложений на C++**, компилятор MSVC v143 (x64/x86) и Windows 10/11 SDK. Нужен генератор Visual Studio 17 2022, даже если на компьютере стоит более новая версия Visual Studio.
2. Установите [CMake 3.22 или новее](https://cmake.org/download/) (x64 MSI для Windows). При установке выберите добавление CMake в PATH. Сборка на Windows рассчитана на MSVC и CMake. Для этой сборки нужен только штатный MSVC и Windows SDK.
3. Распакуйте весь архив в короткий локальный путь, например `C:\DiscordBridge`. Внутри должны быть `src`, `tests`, `third_party`, `CMakeLists.txt`. JUCE 7.0.12 и miniaudio 0.11.23 уже приложены, поэтому после установки инструментов загрузка библиотек не требуется.
4. Дважды щёлкните по `Build-Windows.cmd`. Дождитесь строки `SUCCESS`. Скрипт настроит x64 Release, соберёт VST3, запустит три теста и подготовит `Ready-to-install`. Он ничего не устанавливает в FL Studio.
5. После успеха передайте другу **всю** папку `Ready-to-install` (лучше ZIP) и этот исходный архив. В `Ready-to-install\Discord Bridge.vst3\Contents\x86_64-win\Discord Bridge.vst3` должен находиться файл x64. Нужна вся внешняя папка `.vst3`, включая ресурсы.
6. Друг закрывает FL Studio, щёлкает правой кнопкой на `Install.cmd` и выбирает «Запуск от имени администратора». Дальше открывает `START_HERE.html`.

Если установщик Visual Studio/CMake уже есть, шаги 1–2 не нужны. Права администратора нужны при копировании в системный каталог VST3 и при установке VB-CABLE.

### Эквивалентные команды для разработчика

Из каталога проекта:

```bat
cmake -S . -B build-win64 -G "Visual Studio 17 2022" -A x64
cmake --build build-win64 --config Release --target DiscordBridge_VST3 bridge_core_tests bridge_processor_tests bridge_vst3_probe --parallel
ctest --test-dir build-win64 -C Release --output-on-failure
```

Каталог сборки `build-win64\DiscordBridge_artefacts\Release\VST3\Discord Bridge.vst3`. Сборка с MSVC использует статическую библиотеку C++ runtime. `Build-Windows.cmd` выполняет эти команды и копирует комплект.

## Вариант 2. GitHub Actions без среды разработки у друга

В архиве есть `.github/workflows/windows.yml`: он предназначен для существующего или созданного вами GitHub-репозитория с этим исходным проектом. Владелец репозитория добавляет содержимое архива в корень репозитория (при необходимости в приватный репозиторий), включая скрытую папку `.github`. Затем в GitHub выбирает **Actions → Build Windows VST3 x64 → Run workflow**. После зелёного завершения сборки и тестов скачивает в **Artifacts** `DiscordBridge-Windows-x64`, распаковывает и передаёт другу. Исходники сохраняются рядом с полученной сборкой. Для варианта без приложенной папки JUCE CMake может скачать закреплённую версию из официального GitHub.

Workflow подготовлен, но в этой сессии не запускался в облачном Windows runner: репозиторий не создавался и файлы никуда автоматически не публиковались. Это способ выполнить MSVC-сборку на Windows без установки Visual Studio на компьютер друга.

## Диагностика сборки

- `cmake` не найден: закройте окно, установите CMake с PATH, запустите заново.
- `Could not find any instance of Visual Studio`: установите Build Tools 2022 и C++ workload, включая SDK.
- Проблемы с каталогом: используйте короткий путь на диске C без кириллицы и распакуйте архив полностью.
- Если сборка или тесты падают, сохраните текст ошибки. Не устанавливайте частично собранный пакет. Плагин должен присутствовать в `Ready-to-install` только после успешных тестов.

Лицензии и исходники зависимостей указаны в `THIRD_PARTY.md`. VB-CABLE загружается отдельно. Плагин не содержит драйвера и не меняет настройки Windows/Discord самостоятельно.


## Как получен приложенный Windows x64 бинарник

Он кросс-собран на macOS ARM64 с CMake 3.31.8, LLVM-MinGW 20261215 UCRT x86_64, JUCE 7.0.12 (плюс три небольших исправления совместимости Clang, приложены в `JUCE7-compat.patch`) и miniaudio 0.11.23. C++ runtime слинкован статически; UCRT и Win32 API являются компонентами Windows 11.

Для воспроизведения кросс-сборки на macOS загрузите официальный `llvm-mingw-20261215-ucrt-macos-universal.tar.xz` из [релиза LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215), распакуйте в отдельную папку, установите CMake 3.31.8. Для вспомогательной программы juceaide этой версии JUCE нужен macOS SDK с поддержкой прежних API. При сборке использовался SDK 14.4.

```sh
SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX14.4.sdk \
CPLUS_INCLUDE_PATH=/Library/Developer/CommandLineTools/SDKs/MacOSX14.4.sdk/usr/include/c++/v1 \
cmake -S . -B build-cross -DCMAKE_TOOLCHAIN_FILE="$PWD/toolchain/llvm-mingw-x64.cmake" \
  -DLLVM_MINGW_ROOT=/absolute/path/to/llvm-mingw-20261215-ucrt-macos-universal \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-cross --target DiscordBridge_VST3 bridge_core_tests bridge_processor_tests bridge_vst3_probe --parallel
```

Замените путь к инструменту и SDK на существующие на вашем Mac. В кросс-сборке автоматический запуск Windows manifest helper выключен: файл `moduleinfo.json` в приложенном пакете был создан на Windows-совместимом Wine при загрузке готового VST3. Для ручного получения metadata используйте JUCE VST3ManifestHelper или штатный MSVC build (он формирует metadata автоматически). Плагин содержит экспорт `GetPluginFactory`.

