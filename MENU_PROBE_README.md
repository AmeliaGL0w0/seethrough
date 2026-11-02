# SeeThrough v0.2.7 menu lifecycle diagnostics

The previous v0.2.3/v0.2.4 diagnostics are retained.

Expected logs under the legacy `Transparency` tag:

- `MENU_TOGGLE`: user toggled Main Menu Passthrough
- `MENU_SCENE`: entered the menu scene
- `MENU_TICKER`: persistent Update runner created, scene transition detected,
  or another bounded OVR overlay retry window started
- `MENU_PROBE`: diagnostic camera/menu renderer list
- `MENU_CLEANUP`: each tested scenery object disabled/restored
- `OVROverlay CreateLayer`: whether the compositor returned a valid layer ID
- `OVROverlay SubmitLayer`: ongoing submission during gameplay and menus

Test cases:

1. Start Beat Saber with Main Menu Passthrough already ON, and remain in the
   Solo / Party / Campaign main menu for a few seconds (no navigation).
2. Open Solo > player settings > Mods, toggle Main Menu Passthrough OFF then ON,
   and remain on that view. Passthrough should appear without backing out.
3. Navigate back to the main menu and return to the Mods tab.
4. Start a level and return to the menu. Verify that MenuEnvironmentCore
   is always restored before gameplay (the former debug toggle is removed).
5. Disable Main Menu Passthrough and confirm scenery is restored.

A layer ID of zero means the passthrough overlay is not yet ready.
The menu ticker periodically retries and should eventually log a nonzero ID;
if it does not, preserve the log for analysis.

No attempts are made here to fix GraphicsTweaks' UI alpha problem.

### v0.2.7 gameplay ring diagnostics

`TRACK_RING_SCAN detected=N active=M hidden=P tick=F` reports component
matches even when zero. `TRACK_RING path=Parent/Name` captures the first few
runtime parent/name combinations. Rerun DefaultEnvironment / The First after
boot, then OriginsEnvironment as a control; the logs can distinguish late
instantiation from hierarchy mismatches. Component discovery is gameplay-only.

### Final v0.2.7 Quest verification

On The First / DefaultEnvironment, the user reported no remaining rings.
The Quest log confirmed `TRACK_RING_SCAN detected=45 active=45 hidden=45`
and successive scans reported `detected=45 active=0 hidden=0`.
Menu cleanup also reported all seven intended scenery objects disabled.

The menu-core restore-before-level behavior is now unconditional. The old
`debug_restore_menu_core_before_level` config property is no longer read and
can be left in existing user config files without affecting behavior.
