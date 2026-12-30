# Time Gap City — исходный модуль

Исходный код для изучения C++ под Unreal Engine 5.9.0 и Windows x64. Игровых ресурсов и готовой сборки здесь нет. Сборка этой сокращённой версии не проверялась. Локальные тесты авторского проекта и трейлер относятся к полной рабочей копии.

## Что читать

В Source/TimeGapCoop файлы CoopSession.cpp и CoopGameplay.cpp описывают сессии и управление, Facility.cpp и FacilityControls.cpp — состояния и действия в залах, CityCar.cpp и CityTravel.cpp — поездки. В папке Private также есть внутренние проверки, вызываемые игровым модулем. Их сценарии и данные в комплект не входят. Не запускать режимы съёмки и QA без собственных входных данных.

## Проверка сборки в отдельной рабочей копии

1. Установить Unreal Engine 5.9.0 для Windows, Visual Studio с инструментами C++ для разработки игр, подходящие MSVC и Windows SDK. Нужен UBT из этой версии Unreal. Цели используют V8 и Unreal5_9.
2. Распаковать исходники в отдельный пустой каталог. Для CoopTemplateCpp.uproject выбрать установленный движок и Generate Visual Studio project files. В решении выбрать Development Editor и Win64, собрать CoopTemplateCppEditor. Альтернативно в PowerShell из корня копии, задав UE_ROOT равным пути к установленному движку, выполнить

    & "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" CoopTemplateCppEditor Win64 Development "-Project=$PWD\CoopTemplateCpp.uproject" -WaitMutex

3. Сначала проверить компиляцию и сообщения UBT, затем отдельно восстанавливать собственные зависимости. Карта по умолчанию — служебная Entry из движка. Дескриптор не содержит игровых карт. Полный запуск, прохождение и сетевые тесты здесь не заявлены.
4. Для восстановления нужны свои карты, режим игры, ресурсы, привязки и таблицы. Ссылки /Game/TimeGap в коде зависят от полного проекта. Заменить их на собственные перед запуском игровых классов. Приложение может обращаться к отсутствующим объектам и файлам. Не использовать для публичного сервера без отдельной проверки.

## Отличия

Вместо исходных настроек созданы минимальные конфиги. Включён Null, голос выключен. Оставлены четыре оси управления и лимит четырёх игроков. Настройки внешних сервисов и упаковки исключены.

SoleData.h, BootPads.h и StrideSpeed.h содержали калибровку по конкретным моделям и клипам. Они исключены. В CityRig.cpp высота опоры оценивается по костям стопы, без точной посадки подошвы и коррекции носка. В CoopGameplay.cpp и StreetCrowd.cpp используется исходная скорость воспроизведения. Возможны скольжение стоп и неточные контакты. Для восстановления точности потребуются измерения своих моделей. Класс съёмочного актёра TGFilmPerformer исключён вместе с его заголовком.

## Зависимости и исключения

Модуль использует Core, CoreUObject, Engine, InputCore, UMG, OnlineSubsystem, OnlineSubsystemUtils, Voice, AudioMixer, ImageWrapper, ImageCore, AnimGraphRuntime, RHI, RenderCore, Slate, SlateCore. Для редактора нужны EditorConfig, EditorSubsystem, UnrealEd. Подключены штатные OnlineSubsystem, OnlineSubsystemUtils и OnlineSubsystemNull. Код движка отдельно не поставляется.

Все плагины и ресурсы исключены. В полном проекте дополнительно включены PCG, PythonScriptPlugin, MovieRenderPipeline, SequencerScripting, ElectraPlayer, ImgMedia, MediaPlate, Kimodo, LevelSequenceEditor, EditorScriptingUtilities и TimeGapDirector. Здесь их нет в явных зависимостях дескриптора. Движок может включать свои стандартные плагины автоматически. OnlineSubsystemSteam, SteamSockets, CoopGraphAuthor и Fab были отключены в оригинале.

Исключены все файлы Content, включая 1458 пакетов uasset, 24 карты, 2815 JPEG и 3 скрипта. В TimeGap отсутствуют City, Coop, Environment, Facility, Film, Lineup, PCG. Карты этой группы

L_Alpha, L_Arc, L_Beta, L_City, L_CoopMenu, L_CoopWorkshop, L_Forum, L_Gamma, L_Gardens, L_Green, L_Institute, L_Marina, L_Shore, L_TG_AccessLobby, L_TG_EquipmentStorage, L_TG_OperationsHangar, L_TG_ServiceCorridor, L_TG_SystemsLaboratory, L_TimeGapPCGComplex, L_TimeGapRoomGenerator, L_Townscape, L_Trailer, L_Wharf.

Также исключены Demo с ShowcaseStage, Polar, ScienceLab, Movies, Python и оставшиеся каталоги Content. Не поставляются персонажи, анимации, текстуры, шрифты, интерфейс, Blueprint, постановочные сцены, звук и видео. Нет таблиц Authoring/Maps, сценариев QA, каталога Proof, включая Views/CityFrontDoor.png, инструментов и результатов проверок. Не включены исходные конфиги, редакторские плагины, локальные настройки, кеши и бинарные файлы.

## Лицензия

Собственный код и конфигурации этого репозитория доступны по [лицензии MIT](LICENSE). Она не распространяется на Unreal Engine, сторонние компоненты, модели, анимации, трейлер и другие материалы игры.

## Пример кооператива

В [Work.cpp](Source/TimeGapCoop/Private/Work.cpp) в ветке case 31 описан подъём колпака. Напарник может подготовить верхний привод, пока второй робот работает внизу. С двумя приводами подъём занимает 1,954 секунды, с одним — 2,79. Движение в сцене описано в [WorkshopMotion.cpp](Source/TimeGapCoop/Private/WorkshopMotion.cpp). Геометрия сцены в этот репозиторий не входит.
