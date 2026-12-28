# Hotseat and local lobby

English · [Русский](../../ru/guide/hotseat.md)

The optional `local_lobby` component manages device assignments in an `input::ActionMap`.
The game supplies its own actions, joining policy and response to device loss.

## Install the local component

Install `local_lobby` alongside the base `sdk` component. Request it with
`find_package(like-nes 0.2 CONFIG REQUIRED COMPONENTS local_lobby)` and link
`like-nes::local_lobby`. See [SDK setup](sdk-and-your-game.md) for the prefix commands.

Include `lobby.hpp` and construct `framework::input::Lobby` with an `ActionMap`, a seat count
and an optional observer. `assign(player, devices)` assigns explicitly. `leave(player)`
releases a seat. Call `update(device_state)` to detect a disconnected pad.
`state(player)` reports `Free`, `Present` or `Lost`. The observer gets `Assigned`, `Released`
and `DeviceLost` events. The game decides what to assign after losing a device and whether to pause.

## Joining a running level

The game maps the seat to a simulation entity and chooses a spawn position. Networked session
negotiation is available as the separate `net_lobby` component. The previous hotseat policy
is recorded in the [Neon Rumble snapshot](https://github.com/n0sfer666/like-nes/tree/188ba588373bbb899fe7b9284efb8aa4c7d27451/games/neon-rumble).
