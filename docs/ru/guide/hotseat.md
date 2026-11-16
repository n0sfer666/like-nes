<!-- en-sha256: 0ad1a523c2d3be208e9a1e4a4384f5ae89d3e2a0ddb1392f76b60c254673b0f6 -->

# Хотсит и локальное лобби

[English](../../en/guide/hotseat.md) · Русский

Дополнительный компонент `local_lobby` управляет назначениями устройств в `input::ActionMap`.
Игра определяет действия, правила входа и реакцию на потерю устройства.

## Установка локального компонента

Установите `local_lobby` вместе с базовым компонентом `sdk`. Запросите его через
`find_package(like-nes 0.2 CONFIG REQUIRED COMPONENTS local_lobby)` и свяжите цель
`like-nes::local_lobby`. Команды установки приведены в [руководстве SDK](sdk-and-your-game.md).

Подключите `lobby.hpp` и создайте `framework::input::Lobby`, передав `ActionMap`,
число мест и необязательного наблюдателя. `assign(player, devices)` явно назначает
устройства, `leave(player)` освобождает место, `update(device_state)` обнаруживает отключение пада.
`state(player)` возвращает `Free`, `Present` или `Lost`. Наблюдатель получает события
`Assigned`, `Released` и `DeviceLost`. При потере пада игра решает, какое устройство
назначить дальше и нужна ли пауза.

## Вход в идущий уровень

Игра связывает место с сущностью симуляции и выбирает точку появления.
Для согласования сетевой сессии доступен отдельный компонент `net_lobby`.
Прежняя политика хотсита видна в [снимке Neon Rumble](https://github.com/n0sfer666/like-nes/tree/188ba588373bbb899fe7b9284efb8aa4c7d27451/games/neon-rumble).
