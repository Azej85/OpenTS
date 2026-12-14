---
title: Stop the crash when a voxel object is drawn larger than its drawing area
category: fix
release: 0.3.0
targets:
- type: format
  id: vxl-hva
  effect: changed
credit:
- Azej85
---

A voxel object whose drawn image is wider or taller than the 256 by 256 pixel voxel drawing area is now cut to that area. Before, the game copied and cached the image at its full size, reading and writing memory outside the area, which could crash the game.
