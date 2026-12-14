---
title: Load loose aprons and demand-loaded animations a map file adds
category: fix
release: 0.3.0
targets:
- type: key
  id: BibShape
  effect: changed
- type: key
  id: DemandLoad
  scope: animtype
  effect: changed
credit:
- Azej85
---

A structure's `BibShape` apron is now also read from a loose file or a non-cached archive. Before, such an apron was not drawn.

An animation type with `DemandLoad=yes` that a scenario's map file adds or changes now loads its shape when the map file's rules are read. Before, the map file's rules were read after demand-loaded art was loaded, so the animation drew nothing.
