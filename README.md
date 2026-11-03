# SeeThrough — Quest 1.45.3

A Passthrough mod for the Quest Standalone version. Let's you toggle passthrough in the main menu and gameplay

## Gameplay environment cleanup

SeeThrough hides gameplay scenery using the existing EnvInfo/HUD-root logic,
while preserving gameplay systems, notes, sabers, and HUD. Some environments,
including **The First** (`DefaultEnvironment`), spawn animated rings outside
the usual `Environment` hierarchy. SeeThrough now detects the actual
`TrackLaneRing` components, hides their objects and periodically rescans
for rings created or reactivated after initialization.

Disabled gameplay objects are restored when leaving gameplay or switching
the relevant option off. `TRACK_RING_SCAN` logs report ring counts and
`TRACK_RING path=` entries sample runtime object names. The Quest test
confirmed 45 `TrackLaneRing` objects detected and deactivated on The First.

Campaign-specific transitions are still experimental and lower priority.

## Known limitation

Passthrough can make existing UI appear keyed-out. That compositing / alpha
issue is outside this mod's current scope, pending a GraphicsTweaks fix.

## Building

Run `.github/workflows/build.yml`. The workflow packages
`SeeThrough.qmod` and publishes the QMOD plus release/debug native libraries.
The Android NDK and QPM dependencies are required for local builds.

## Credits

Original Transparency mod by LazyCoder744. Original LICENSE preserved.
