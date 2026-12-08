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
