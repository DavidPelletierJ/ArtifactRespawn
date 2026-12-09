# Somersloop & Mercer Sphere Respawn

A Satisfactory mod by Swift. Somersloops and Mercer Spheres you collect come back where they were after a time you choose.

## Settings (Mods menu)

Open **Mods** in the main menu or the pause menu and pick **Somersloop & Mercer Sphere Respawn**.

- **Respawn time (minutes)**: slider, 1–600, default 60. Counted in play time. Changes apply right away, also to artifacts already waiting.
- **Respawn Somersloops**: checkbox, default on.
- **Respawn Mercer Spheres**: checkbox, default on.

When a kind is turned off, collected ones of that kind stay gone. Turn it back on and any whose time is up come back.

## First load

The first time a save loads with this mod, every Somersloop and Mercer Sphere on the map comes back, including ones collected before the mod was installed (for each kind that's turned on).

## How it works

All C++, no editor Blueprints. When a player collects one, the pickup actor is kept in the world (empty and hidden) instead of being destroyed, and a subsystem refills it once its time is up. On load, Somersloops and Mercer Spheres are taken off the save's destroyed-actor lists. The object scanner is kept in step, so it only points at artifacts that are there.

## Multiplayer and servers

- Respawn timers run on the **host**. Other players see artifacts disappear and come back.
- Works in multiplayer and on **Windows dedicated servers**. Linux servers aren't supported yet.

## Changelog

- **1.1.0:** Multiplayer and Windows dedicated servers. Players who join now see artifacts disappear and come back. Also fixed: a returned Mercer Sphere could stay invisible, with only its hum to be heard, in single player too.
- **1.0.1:** The settings can now be changed from the pause menu too, not only from the main menu, and they are a list instead of one wide row.
- **1.0.0:** First release.
