# Fork module instructions

These instructions apply to `code/fork/` and to every hook a fork module adds to engine files. They add to
`AGENTS.md` and `code/AGENTS.md`. They record mistakes that were made in this folder and cost days to find.

## What a module is

A module is one feature in its own `fork/<name>.cpp` and `.h`. Engine files only call it through short hooks.
Every key a module reads is named with `FORK_INI_KEY("...")` and so starts with `Ext.`.

Without any `Ext.` key the game must behave as the original game does. A feature that is on by default is a
decision of the mod's author, never of the agent; list it in `MODRULES.INI` instead and say so.

## Checklist for a new or changed module

A module is finished only when every line that applies is true.

1. State kept for a type or an object is in a `SideTable` and has all three of `_Object_Destroyed`,
   `_Serialize` and `_Post_Load`, each called from `fork.cpp`. Types are deleted and created again at every
   scenario start and every load, so a table without `_Object_Destroyed` hands one type's values to another.
2. Every value read from `[General]` is reset when `&ini == RuleINI`, and is saved in `_Serialize`. A load
   does not read the rules again; a setting that is not saved is lost when a save is loaded in a new session.
3. A change to what is saved raises `FORK_SAVE_VERSION` in `fork.cpp`.
4. A table indexed by tile, cell or any number that belongs to one map or theater is cleared or rewritten
   when the next one loads.
5. A pointer to a game object held outside a `SideTable` is cleared in `Fork_Detach_All`.
6. Game logic reads only rules, the map and synced state. It does not read `ConfigINI [Options]`, the local
   player, the screen, a loaded image, or a random number other than `Scen->RandomNumber`. A loop with a
   limit ("the first four") does not run over an `unordered_map`.
7. Draw code changes no game state. Logic is not placed in draw code.
8. Two functions that must agree about a distance or a condition use one constant or one helper, not two
   literals. A unit drawn as a part of another unit takes that unit's draw state, so check both paths.
9. Removing or replacing an object goes through one helper that also updates every counter and link that
   refers to it (vein counts, trailer links, held cells). Search for every other place that sets the same
   field before adding one more.
10. Money is paid once per thing sold or delivered. A step that can be interrupted and ordered again must
    remember what it already paid on the thing itself.

The build fails on a variable that hides another one in this folder (C4456 to C4459). Do not switch that off;
rename the variable. A plane count hidden by a voxel count once drew train parts through a tunnel wall.

## When a result looks wrong

1. Reproduce it with a capture (`-CAPTURE=<absolute path>`) and measure it with a script: count the wrong
   pixels or read the log. Keep the script.
2. Change one input far past its sensible range. If the wrong result does not move at all, the code you are
   tuning does not produce it. Stop tuning and find the code path that does: another caller, a cached image,
   a unit drawn as part of another, a default taken when a key is missing.
3. Read the whole function that produces the result before changing a number in it.
4. Do not move a threshold back and forth. Two tries that do not converge mean the model of the problem is
   wrong.
5. A build that succeeds is not evidence. State only what a capture, a log or a test order showed.

## Testing

- `Game.exe -DATADIR=<dir> -USERDIR=<dir> -CAPTURE=<absolute path to ini>` runs a map without a window and
  exits by itself. The output folder must exist.
- A map's `[ForkTest]` section runs orders at given frames (`save`, `load`, `log` and others in
  `forktest.cpp`). Every module that saves state gets a map with a `save` and a later `load` order.
- After a change to shared code (voxel drawing, trailers, save), run the captures of the other modules that
  use it, not only your own.

## Committing

Follow the repository `AGENTS.md`: no AI attribution lines, no AI-written issue or pull request text. Remove
debug logging before a commit.
